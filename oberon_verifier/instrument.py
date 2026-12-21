"""Preprocessor that turns contract annotations into runtime ASSERTs.

``requires`` clauses become one-argument Oberon-07 assertions
``ASSERT(cond) (*@ requires #i *)`` at the start of a procedure body;
``ensures`` clauses become ``ASSERT(cond) (*@ ensures #i *)`` before the
single final RETURN of a function or at the end of a proper procedure.  The
role is kept visible as a role tag comment (see :mod:`oberon_verifier.roles`).
``old`` operands are snapshotted into fresh local variables at entry, and a
``result`` pseudo-variable is represented by a fresh local in functions.

The transformation is source-to-source: the instrumented module is printed by
:mod:`oberon_verifier.printer`.  Ordinary comments are not preserved because
the parser discards them; contract annotations are preserved.
"""

from __future__ import annotations

import copy
from typing import Iterable, Iterator, Optional

from .errors import InstrumentationError, Pos
from .oberon_ast import (
    ArrayTypeExpr,
    Assert,
    Assign,
    BinOp,
    BoolLit,
    CallExpr,
    CallStmt,
    Case,
    Expr,
    Field,
    For,
    Ident,
    If,
    Index,
    IntLit,
    Module,
    NamedTypeExpr,
    OldExpr,
    ProcDecl,
    QuantExpr,
    Repeat,
    ResultExpr,
    RecordTypeExpr,
    Return,
    Stmt,
    TypeDecl,
    TypeExpr,
    UnOp,
    VarDecl,
    While,
)
from .parser import parse_module
from .printer import module_to_source
from .semantics import ModuleInfo, ProcInfo, analyze_module
from .typesys import BOOL, INT, ArrayType, PrimType, RecordType, Type


def _walk_expr(expr: Expr) -> Iterator[Expr]:
    yield expr
    if isinstance(expr, OldExpr):
        yield from _walk_expr(expr.inner)
    elif isinstance(expr, QuantExpr):
        yield from _walk_expr(expr.domain)
        yield from _walk_expr(expr.body)
    elif isinstance(expr, Field):
        yield from _walk_expr(expr.base)
    elif isinstance(expr, Index):
        yield from _walk_expr(expr.base)
        yield from _walk_expr(expr.index)
    elif isinstance(expr, CallExpr):
        yield from _walk_expr(expr.callee)
        for arg in expr.args:
            yield from _walk_expr(arg)
    elif isinstance(expr, BinOp):
        yield from _walk_expr(expr.left)
        yield from _walk_expr(expr.right)
    elif isinstance(expr, UnOp):
        yield from _walk_expr(expr.operand)


def _contains(expr: Expr, cls: type) -> bool:
    return any(isinstance(node, cls) for node in _walk_expr(expr))


def _outer_old_nodes(expr: Expr) -> Iterator[OldExpr]:
    """Yield maximal (outermost) old nodes; nested old is handled inside them."""
    if isinstance(expr, OldExpr):
        yield expr
        return
    if isinstance(expr, Field):
        yield from _outer_old_nodes(expr.base)
    elif isinstance(expr, Index):
        yield from _outer_old_nodes(expr.base)
        yield from _outer_old_nodes(expr.index)
    elif isinstance(expr, CallExpr):
        yield from _outer_old_nodes(expr.callee)
        for arg in expr.args:
            yield from _outer_old_nodes(arg)
    elif isinstance(expr, BinOp):
        yield from _outer_old_nodes(expr.left)
        yield from _outer_old_nodes(expr.right)
    elif isinstance(expr, UnOp):
        yield from _outer_old_nodes(expr.operand)


def _expr_key(expr: Expr):
    """Position-independent structural key for deduplicating old operands."""
    if isinstance(expr, IntLit):
        return ("int", expr.value)
    if isinstance(expr, BoolLit):
        return ("bool", expr.value)
    if isinstance(expr, Ident):
        return ("id", expr.name)
    if isinstance(expr, Field):
        return ("field", _expr_key(expr.base), expr.name)
    if isinstance(expr, Index):
        return ("index", _expr_key(expr.base), _expr_key(expr.index))
    if isinstance(expr, CallExpr):
        return (
            "call",
            _expr_key(expr.callee),
            tuple(_expr_key(arg) for arg in expr.args),
        )
    if isinstance(expr, BinOp):
        return ("bin", expr.op, _expr_key(expr.left), _expr_key(expr.right))
    if isinstance(expr, UnOp):
        return ("un", expr.op, _expr_key(expr.operand))
    if isinstance(expr, OldExpr):
        return ("old", _expr_key(expr.inner))
    if isinstance(expr, ResultExpr):
        return ("result",)
    if isinstance(expr, QuantExpr):
        return (
            "quant",
            expr.kind,
            tuple(expr.vars),
            _expr_key(expr.domain),
            _expr_key(expr.body),
        )
    raise TypeError(f"cannot key expression {expr!r}")


def _flatten_old(expr: Expr) -> Expr:
    """Replace nested old nodes by their inner expressions (at entry)."""
    if isinstance(expr, OldExpr):
        return _flatten_old(expr.inner)
    if isinstance(expr, (IntLit, BoolLit, Ident, ResultExpr)):
        return expr
    if isinstance(expr, Field):
        return Field(_flatten_old(expr.base), expr.name, expr.pos)
    if isinstance(expr, Index):
        return Index(
            _flatten_old(expr.base),
            _flatten_old(expr.index),
            expr.pos,
        )
    if isinstance(expr, CallExpr):
        return CallExpr(
            _flatten_old(expr.callee),
            [_flatten_old(arg) for arg in expr.args],
            expr.pos,
        )
    if isinstance(expr, BinOp):
        return BinOp(
            expr.op,
            _flatten_old(expr.left),
            _flatten_old(expr.right),
            expr.pos,
        )
    if isinstance(expr, UnOp):
        return UnOp(expr.op, _flatten_old(expr.operand), expr.pos)
    if isinstance(expr, QuantExpr):
        return QuantExpr(
            expr.kind,
            expr.vars,
            _flatten_old(expr.domain),
            _flatten_old(expr.body),
            expr.pos,
        )
    raise TypeError(f"cannot flatten expression {expr!r}")


class _TypeInference:
    """Type inference for contract expressions (not executable code)."""

    def __init__(self, module: ModuleInfo, proc: ProcInfo) -> None:
        self.module = module
        self.proc = proc
        self.types: dict[str, Type] = dict(module.types)
        self.types.update(proc.types)

    def resolve_type_name(self, name: str, expr: Expr) -> Type:
        if name == "INTEGER":
            return INT
        if name == "BOOLEAN":
            return BOOL
        if name in {"ADDRESS", "BYTE"}:
            return INT
        if name in self.proc.types:
            return self.proc.types[name]
        if name in self.module.types:
            return self.module.types[name]
        raise InstrumentationError(
            f"unknown type name {name!r} in contract expression",
            expr.pos.line,
            expr.pos.col,
        )

    def infer(self, expr: Expr) -> Type:
        if isinstance(expr, IntLit):
            return INT
        if isinstance(expr, BoolLit):
            return BOOL
        if isinstance(expr, Ident):
            for param in self.proc.params:
                if param.name == expr.name:
                    return param.type
            if expr.name in self.proc.locals:
                return self.proc.locals[expr.name].type
            if expr.name in self.module.globals:
                return self.module.globals[expr.name].type
            if expr.name in self.proc.consts:
                return self.proc.consts[expr.name].type
            raise InstrumentationError(
                f"cannot infer the type of {expr.name!r}",
                expr.pos.line,
                expr.pos.col,
            )
        if isinstance(expr, Field):
            base = self.infer(expr.base)
            if not isinstance(base, RecordType):
                raise InstrumentationError(
                    f"field {expr.name!r} is selected from a non-record value",
                    expr.pos.line,
                    expr.pos.col,
                )
            field = base.field(expr.name)
            if field is None:
                raise InstrumentationError(
                    f"record {base.name!r} has no field {expr.name!r}",
                    expr.pos.line,
                    expr.pos.col,
                )
            return field.type
        if isinstance(expr, Index):
            base = self.infer(expr.base)
            if not isinstance(base, ArrayType):
                raise InstrumentationError(
                    "index selection requires an array",
                    expr.pos.line,
                    expr.pos.col,
                )
            index_type = self.infer(expr.index)
            if not isinstance(index_type, PrimType) or index_type.kind != "int":
                raise InstrumentationError(
                    "array index must have type INTEGER",
                    expr.pos.line,
                    expr.pos.col,
                )
            return base.elem
        if isinstance(expr, CallExpr):
            return self._infer_call(expr)
        if isinstance(expr, BinOp):
            left = self.infer(expr.left)
            right = self.infer(expr.right)
            op = expr.op
            if op in {"+", "-", "*", "DIV", "MOD"}:
                if not (isinstance(left, PrimType) and left.kind == "int" and isinstance(right, PrimType) and right.kind == "int"):
                    raise InstrumentationError(
                        f"operator {op!r} requires INTEGER operands",
                        expr.pos.line,
                        expr.pos.col,
                    )
                return INT
            if op in {"&", "OR", "->"}:
                if not (isinstance(left, PrimType) and left.kind == "bool" and isinstance(right, PrimType) and right.kind == "bool"):
                    raise InstrumentationError(
                        f"operator {op!r} requires BOOLEAN operands",
                        expr.pos.line,
                        expr.pos.col,
                    )
                return BOOL
            if op in {"<", "<=", ">", ">="}:
                if not (isinstance(left, PrimType) and left.kind == "int" and isinstance(right, PrimType) and right.kind == "int"):
                    raise InstrumentationError(
                        f"operator {op!r} requires INTEGER operands",
                        expr.pos.line,
                        expr.pos.col,
                    )
                return BOOL
            if op in {"=", "#"}:
                if not (
                    isinstance(left, PrimType)
                    and isinstance(right, PrimType)
                    and left.kind == right.kind
                ):
                    raise InstrumentationError(
                        f"operator {op!r} requires operands of the same primitive type",
                        expr.pos.line,
                        expr.pos.col,
                    )
                return BOOL
            raise InstrumentationError(
                f"operator {op!r} is not supported in a runtime assertion",
                expr.pos.line,
                expr.pos.col,
            )
        if isinstance(expr, UnOp):
            operand = self.infer(expr.operand)
            if expr.op == "-":
                if not (isinstance(operand, PrimType) and operand.kind == "int"):
                    raise InstrumentationError(
                        "unary '-' requires an INTEGER operand",
                        expr.pos.line,
                        expr.pos.col,
                    )
                return INT
            if expr.op == "~":
                if not (isinstance(operand, PrimType) and operand.kind == "bool"):
                    raise InstrumentationError(
                        "unary '~' requires a BOOLEAN operand",
                        expr.pos.line,
                        expr.pos.col,
                    )
                return BOOL
            raise InstrumentationError(
                f"operator {expr.op!r} is not supported",
                expr.pos.line,
                expr.pos.col,
            )
        if isinstance(expr, OldExpr):
            return self.infer(expr.inner)
        if isinstance(expr, ResultExpr):
            if self.proc.return_type is None:
                raise InstrumentationError(
                    "result is not available in a procedure without a return type",
                    expr.pos.line,
                    expr.pos.col,
                )
            return self.proc.return_type
        raise InstrumentationError(
            f"cannot infer the type of expression {expr!r}",
            getattr(expr, "pos", Pos(0, 0)).line,
            getattr(expr, "pos", Pos(0, 0)).col,
        )

    def _infer_call(self, expr: CallExpr) -> Type:
        callee = expr.callee
        if isinstance(callee, Ident):
            if callee.name == "LEN":
                if len(expr.args) != 1:
                    raise InstrumentationError(
                        "LEN expects one argument",
                        expr.pos.line,
                        expr.pos.col,
                    )
                arg_type = self.infer(expr.args[0])
                if not isinstance(arg_type, ArrayType):
                    raise InstrumentationError(
                        "LEN expects an array argument",
                        expr.pos.line,
                        expr.pos.col,
                    )
                return INT
            proc = self.module.procs.get(callee.name)
            if proc is not None and proc.return_type is not None:
                for arg in expr.args:
                    self.infer(arg)
                return proc.return_type
            raise InstrumentationError(
                f"cannot infer the type of function call {callee.name!r}",
                expr.pos.line,
                expr.pos.col,
            )
        if (
            isinstance(callee, Field)
            and isinstance(callee.base, Ident)
            and callee.base.name == "SYSTEM"
        ):
            name = callee.name
            if name == "GET":
                if not expr.args:
                    raise InstrumentationError(
                        "SYSTEM.GET expects an address",
                        expr.pos.line,
                        expr.pos.col,
                    )
                for arg in expr.args:
                    self.infer(arg)
                return INT
            if name == "SIZE":
                if len(expr.args) != 1 or not isinstance(expr.args[0], Ident):
                    raise InstrumentationError(
                        "SYSTEM.SIZE expects a type name",
                        expr.pos.line,
                        expr.pos.col,
                    )
                self.resolve_type_name(expr.args[0].name, expr.args[0])
                return INT
            if name == "VAL":
                if len(expr.args) != 2 or not isinstance(expr.args[0], Ident):
                    raise InstrumentationError(
                        "SYSTEM.VAL expects a type name and an expression",
                        expr.pos.line,
                        expr.pos.col,
                    )
                target = self.resolve_type_name(expr.args[0].name, expr.args[0])
                self.infer(expr.args[1])
                return target
            if name == "ADR":
                for arg in expr.args:
                    self.infer(arg)
                return INT
            raise InstrumentationError(
                f"SYSTEM.{name} cannot be used in a contract expression",
                expr.pos.line,
                expr.pos.col,
            )
        raise InstrumentationError(
            "cannot infer the type of this call in a contract expression",
            expr.pos.line,
            expr.pos.col,
        )

    def type_expr(self, typ: Type, pos: Pos) -> TypeExpr:
        if isinstance(typ, PrimType):
            return NamedTypeExpr(typ.name, pos)
        if isinstance(typ, ArrayType):
            if typ.length is None:
                raise InstrumentationError(
                    "cannot snapshot an old expression of open-array type",
                    pos.line,
                    pos.col,
                )
            return ArrayTypeExpr(
                [IntLit(typ.length, pos)],
                self.type_expr(typ.elem, pos),
                pos,
            )
        if isinstance(typ, RecordType):
            name = self.visible_record_name(typ, pos)
            return NamedTypeExpr(name, pos)
        raise InstrumentationError(
            "cannot declare a local snapshot of this type",
            pos.line,
            pos.col,
        )

    def visible_record_name(self, typ: RecordType, pos: Pos) -> str:
        for name in sorted(self.types):
            if self.types[name] is typ:
                return name
        raise InstrumentationError(
            f"cannot snapshot an old expression of unnamed record type {typ.name!r}",
            pos.line,
            pos.col,
        )


def _used_names(info: ModuleInfo, proc: ProcInfo, decl: ProcDecl) -> set[str]:
    used: set[str] = set()
    used.update(info.constants)
    used.update(info.types)
    used.update(info.globals)
    used.update(info.procs)
    used.update(info.imports)
    used.update(proc.consts)
    used.update(proc.types)
    used.update(proc.locals)
    used.update(proc.param_names)
    used.add(decl.name)
    used.update(var.name for var in decl.vars)
    return used


def _fresh_name(used: set[str], base: str) -> str:
    counter = 1
    while True:
        name = f"rt{base.capitalize()}{counter}"  # Oberon-07 identifiers have no "_"
        if name not in used:
            used.add(name)
            return name
        counter += 1


def _named_array_type(
    module: Module,
    decl: ProcDecl,
    inner: Expr,
    inference: "_TypeInference",
    used: set[str],
) -> Optional[NamedTypeExpr]:
    """A type name for snapshotting the fixed-size array designated by *inner*.

    Oberon-07 assigns arrays only between variables of the same (named) type:
    a local ``ARRAY N OF T`` snapshot of a record field declared as an
    anonymous ``ARRAY N OF T`` is rejected by OBNC ("incompatible types in
    assignment").  If the designated variable/field is declared with a named
    type, that name is reused; if it is declared with an anonymous array
    type, a named type is generated and the declaration is rewritten to use
    it (the type itself is unchanged).
    """
    texpr_owner = None  # object with a .type_expr attribute
    insert_into: Optional[list] = None
    insert_before = None
    if isinstance(inner, Ident):
        for param in decl.params:
            if param.name == inner.name:
                texpr_owner = param
        for var in decl.vars:
            if var.name == inner.name:
                texpr_owner, insert_into = var, decl.types
        for var in module.vars:
            if texpr_owner is None and var.name == inner.name:
                texpr_owner, insert_into = var, module.types
    elif isinstance(inner, Field):
        base_type = inference.infer(inner.base)
        if not isinstance(base_type, RecordType):
            return None
        type_lists = [decl.types, module.types]
        record_decl = None
        record_list = None
        name = next((n for n in sorted(inference.types) if inference.types[n] is base_type), None)
        while name is not None and texpr_owner is None:
            for candidates in type_lists:
                for td in candidates:
                    if td.name == name and isinstance(td.type_expr, RecordTypeExpr):
                        record_decl, record_list = td, candidates
            if record_decl is None or not isinstance(record_decl.type_expr, RecordTypeExpr):
                return None
            for fd in record_decl.type_expr.fields:
                if fd.name == inner.name:
                    texpr_owner, insert_into, insert_before = fd, record_list, record_decl
            name = record_decl.type_expr.base
            record_decl = None
    if texpr_owner is None:
        return None
    texpr = texpr_owner.type_expr
    if isinstance(texpr, NamedTypeExpr):
        return NamedTypeExpr(texpr.name, texpr.pos)
    if not isinstance(texpr, ArrayTypeExpr) or insert_into is None:
        return None
    name = _fresh_name(used, "arr")
    new_decl = TypeDecl(name, texpr, texpr.pos)
    index = len(insert_into)
    if insert_before is not None and insert_before in insert_into:
        index = insert_into.index(insert_before)
    insert_into.insert(index, new_decl)
    texpr_owner.type_expr = NamedTypeExpr(name, texpr.pos)
    return NamedTypeExpr(name, texpr.pos)


_MAX_EXPANDED_ARRAY = 256


def _expand_array_equality(expr: Expr, inference: "_TypeInference") -> Expr:
    """Rewrite ``a = b`` on fixed-size arrays into element-wise equalities.

    Oberon-07 has no array comparison (OBNC: "incompatible types in relation
    '='"), so the runtime ASSERT compares the elements one by one.
    """
    if isinstance(expr, BinOp):
        left = _expand_array_equality(expr.left, inference)
        right = _expand_array_equality(expr.right, inference)
        if expr.op in {"=", "#"}:
            ltype = inference.infer(expr.left)
            if isinstance(ltype, ArrayType):
                if ltype.length is None or ltype.length > _MAX_EXPANDED_ARRAY:
                    raise InstrumentationError(
                        "runtime ASSERT for equality of open or large arrays is not supported",
                        expr.pos.line,
                        expr.pos.col,
                    )
                conj: Optional[Expr] = None
                for k in range(ltype.length):
                    part = BinOp(
                        "=",
                        Index(left, IntLit(k, expr.pos), expr.pos),
                        Index(right, IntLit(k, expr.pos), expr.pos),
                        expr.pos,
                    )
                    conj = part if conj is None else BinOp("&", conj, part, expr.pos)
                if conj is None:
                    conj = BoolLit(True, expr.pos)
                return conj if expr.op == "=" else UnOp("~", conj, expr.pos)
        return BinOp(expr.op, left, right, expr.pos)
    if isinstance(expr, UnOp):
        return UnOp(expr.op, _expand_array_equality(expr.operand, inference), expr.pos)
    return expr


def _to_code(
    expr: Expr,
    old_map: dict[object, str],
    result_name: Optional[str],
) -> Expr:
    if isinstance(expr, OldExpr):
        key = _expr_key(expr.inner)
        if key not in old_map:
            raise InstrumentationError(
                "old is not allowed in this position",
                expr.pos.line,
                expr.pos.col,
            )
        return Ident(old_map[key], expr.pos)
    if isinstance(expr, ResultExpr):
        if result_name is None:
            raise InstrumentationError(
                "result is not available here",
                expr.pos.line,
                expr.pos.col,
            )
        return Ident(result_name, expr.pos)
    if isinstance(expr, (IntLit, BoolLit, Ident)):
        return expr
    if isinstance(expr, Field):
        return Field(_to_code(expr.base, old_map, result_name), expr.name, expr.pos)
    if isinstance(expr, Index):
        return Index(
            _to_code(expr.base, old_map, result_name),
            _to_code(expr.index, old_map, result_name),
            expr.pos,
        )
    if isinstance(expr, CallExpr):
        return CallExpr(
            _to_code(expr.callee, old_map, result_name),
            [_to_code(arg, old_map, result_name) for arg in expr.args],
            expr.pos,
        )
    if isinstance(expr, BinOp):
        left = _to_code(expr.left, old_map, result_name)
        right = _to_code(expr.right, old_map, result_name)
        if expr.op == "->":
            return BinOp(
                "OR",
                UnOp("~", left, expr.pos),
                right,
                expr.pos,
            )
        return BinOp(expr.op, left, right, expr.pos)
    if isinstance(expr, UnOp):
        return UnOp(expr.op, _to_code(expr.operand, old_map, result_name), expr.pos)
    raise InstrumentationError(
        f"cannot translate expression {expr!r} into runtime code",
        getattr(expr, "pos", Pos(0, 0)).line,
        getattr(expr, "pos", Pos(0, 0)).col,
    )


def _uses_spec_features(expr: Expr, spec_names: set[str]) -> bool:
    for node in _walk_expr(expr):
        if isinstance(node, QuantExpr):
            return True
        if (
            isinstance(node, CallExpr)
            and isinstance(node.callee, Ident)
            and node.callee.name in spec_names
        ):
            return True
    return False


def _stmt_uses_spec_features(stmt: Stmt, spec_names: set[str]) -> bool:
    if isinstance(stmt, Assign):
        return _uses_spec_features(stmt.target, spec_names) or _uses_spec_features(
            stmt.value, spec_names
        )
    if isinstance(stmt, CallStmt):
        return _uses_spec_features(stmt.callee, spec_names) or any(
            _uses_spec_features(arg, spec_names) for arg in stmt.args
        )
    if isinstance(stmt, Assert):
        return _uses_spec_features(stmt.cond, spec_names) or (
            stmt.trap is not None and _uses_spec_features(stmt.trap, spec_names)
        )
    if isinstance(stmt, If):
        for cond, body in stmt.branches:
            if _uses_spec_features(cond, spec_names):
                return True
            if any(_stmt_uses_spec_features(s, spec_names) for s in body):
                return True
        return any(_stmt_uses_spec_features(s, spec_names) for s in stmt.else_body)
    if isinstance(stmt, While):
        return _uses_spec_features(stmt.cond, spec_names) or any(
            _stmt_uses_spec_features(s, spec_names) for s in stmt.body
        )
    if isinstance(stmt, Case):
        if _uses_spec_features(stmt.expr, spec_names):
            return True
        for branch in stmt.branches:
            for label in branch.labels:
                if _uses_spec_features(label.start, spec_names):
                    return True
                if label.end is not None and _uses_spec_features(label.end, spec_names):
                    return True
            if any(_stmt_uses_spec_features(s, spec_names) for s in branch.body):
                return True
        return any(_stmt_uses_spec_features(s, spec_names) for s in stmt.else_body)
    if isinstance(stmt, For):
        expressions = [stmt.start, stmt.end]
        if stmt.step is not None:
            expressions.append(stmt.step)
        return any(_uses_spec_features(e, spec_names) for e in expressions) or any(
            _stmt_uses_spec_features(s, spec_names) for s in stmt.body
        )
    if isinstance(stmt, Repeat):
        return _uses_spec_features(stmt.cond, spec_names) or any(
            _stmt_uses_spec_features(s, spec_names) for s in stmt.body
        )
    if isinstance(stmt, Return):
        return stmt.value is not None and _uses_spec_features(stmt.value, spec_names)
    return False


def _has_old(exprs: Iterable[Expr]) -> bool:
    return any(_contains(expr, OldExpr) for expr in exprs)


def _transform_statement(
    stmt: Stmt,
    ensure_codes: list[tuple[Expr, Pos, str]],
    *,
    result_name: Optional[str],
    needs_result: bool,
    is_function: bool,
    function_name: str,
) -> list[Stmt]:
    if isinstance(stmt, Return):
        if is_function:
            if stmt.value is None:
                raise InstrumentationError(
                    f"function {function_name!r} has a RETURN without a value",
                    stmt.pos.line,
                    stmt.pos.col,
                )
            result_assign: list[Stmt] = []
            result_ident = Ident(result_name, stmt.pos) if needs_result else None
            if needs_result:
                assert result_ident is not None
                result_assign.append(Assign(result_ident, stmt.value, stmt.pos))
            asserts = [
                Assert(expr, None, pos, tag=tag)
                for expr, pos, tag in ensure_codes
            ]
            return_value = result_ident if result_ident is not None else stmt.value
            return [*result_assign, *asserts, Return(return_value, stmt.pos)]
        # The parser enforces Oberon-07's single final RETURN, which only
        # function procedures have; proper procedures get their postcondition
        # ASSERTs appended at the end of the body (see _instrument_proc).
        raise InstrumentationError(
            f"procedure {function_name!r} has a RETURN (not allowed in a proper procedure)",
            stmt.pos.line,
            stmt.pos.col,
        )
    if isinstance(stmt, If):
        return [
            If(
                [
                    (
                        cond,
                        _transform_statements(
                            body,
                            ensure_codes,
                            result_name=result_name,
                            needs_result=needs_result,
                            is_function=is_function,
                            function_name=function_name,
                        ),
                    )
                    for cond, body in stmt.branches
                ],
                _transform_statements(
                    stmt.else_body,
                    ensure_codes,
                    result_name=result_name,
                    needs_result=needs_result,
                    is_function=is_function,
                    function_name=function_name,
                ),
                stmt.pos,
            )
        ]
    if isinstance(stmt, While):
        return [
            While(
                stmt.cond,
                _transform_statements(
                    stmt.body,
                    ensure_codes,
                    result_name=result_name,
                    needs_result=needs_result,
                    is_function=is_function,
                    function_name=function_name,
                ),
                stmt.pos,
            )
        ]
    if isinstance(stmt, Case):
        transformed_branches = []
        for branch in stmt.branches:
            transformed_branches.append(
                type(branch)(
                    branch.labels,
                    _transform_statements(
                        branch.body,
                        ensure_codes,
                        result_name=result_name,
                        needs_result=needs_result,
                        is_function=is_function,
                        function_name=function_name,
                    ),
                    branch.pos,
                )
            )
        return [
            Case(
                stmt.expr,
                transformed_branches,
                _transform_statements(
                    stmt.else_body,
                    ensure_codes,
                    result_name=result_name,
                    needs_result=needs_result,
                    is_function=is_function,
                    function_name=function_name,
                ),
                stmt.has_else,
                stmt.pos,
            )
        ]
    if isinstance(stmt, For):
        return [
            For(
                stmt.var,
                stmt.start,
                stmt.end,
                stmt.step,
                _transform_statements(
                    stmt.body,
                    ensure_codes,
                    result_name=result_name,
                    needs_result=needs_result,
                    is_function=is_function,
                    function_name=function_name,
                ),
                stmt.pos,
            )
        ]
    if isinstance(stmt, Repeat):
        return [
            Repeat(
                _transform_statements(
                    stmt.body,
                    ensure_codes,
                    result_name=result_name,
                    needs_result=needs_result,
                    is_function=is_function,
                    function_name=function_name,
                ),
                stmt.cond,
                stmt.pos,
            )
        ]
    return [stmt]


def _transform_statements(
    stmts: list[Stmt],
    ensure_codes: list[tuple[Expr, Pos, str]],
    *,
    result_name: Optional[str],
    needs_result: bool,
    is_function: bool,
    function_name: str,
) -> list[Stmt]:
    out: list[Stmt] = []
    for stmt in stmts:
        out.extend(
            _transform_statement(
                stmt,
                ensure_codes,
                result_name=result_name,
                needs_result=needs_result,
                is_function=is_function,
                function_name=function_name,
            )
        )
    return out


def _instrument_proc(
    decl: ProcDecl,
    proc: ProcInfo,
    info: ModuleInfo,
    module: Optional[Module] = None,
) -> None:
    requires = proc.contract.requires
    ensures = proc.contract.ensures
    if not requires and not ensures:
        return
    # Helper procedures are real Oberon-07 functions and may be called at
    # runtime; only annotation-only (ghost) functions cannot be instrumented.
    spec_names = set(info.spec_functions) - set(info.helper_procs)
    if (
        any(_uses_spec_features(req, spec_names) for req in requires)
        or any(_uses_spec_features(ens, spec_names) for ens in ensures)
        or any(_stmt_uses_spec_features(stmt, spec_names) for stmt in decl.body)
    ):
        raise InstrumentationError(
            "runtime ASSERT instrumentation does not support quantified or "
            "specification-helper expressions",
            proc.pos.line,
            proc.pos.col,
        )
    if _has_old(requires):
        raise InstrumentationError(
            "old is not allowed in a requires clause",
            proc.pos.line,
            proc.pos.col,
        )
    if any(_contains(req, ResultExpr) for req in requires):
        raise InstrumentationError(
            "result is not allowed in a requires clause",
            proc.pos.line,
            proc.pos.col,
        )

    inference = _TypeInference(info, proc)
    is_function = proc.return_type is not None
    used = _used_names(info, proc, decl)

    # Collect unique old operands from ensures.  Nested old nodes are
    # flattened into the entry-time evaluation of the outermost operand.
    old_infos: list[tuple[object, str, Expr, Pos]] = []
    seen_old = set()
    for ens in ensures:
        for node in _outer_old_nodes(ens):
            if _contains(node.inner, ResultExpr):
                raise InstrumentationError(
                    "old result is not supported by the preprocessor",
                    node.pos.line,
                    node.pos.col,
                )
            key = _expr_key(node.inner)
            if key in seen_old:
                continue
            seen_old.add(key)
            typ = inference.infer(node.inner)
            type_expr = None
            if module is not None and isinstance(typ, ArrayType) and typ.length is not None:
                type_expr = _named_array_type(module, decl, node.inner, inference, used)
            if type_expr is None:
                type_expr = inference.type_expr(typ, node.pos)
            name = _fresh_name(used, "old")
            old_infos.append((key, name, _flatten_old(node.inner), node.pos))
            decl.vars.append(VarDecl(name, type_expr, node.pos))
    old_map = {key: name for key, name, _, _ in old_infos}

    needs_result = is_function and any(
        _contains(ens, ResultExpr) for ens in ensures
    )
    result_name: Optional[str] = None
    if needs_result:
        assert proc.return_type is not None
        result_name = _fresh_name(used, "result")
        decl.vars.append(
            VarDecl(
                result_name,
                inference.type_expr(proc.return_type, proc.pos),
                proc.pos,
            )
        )

    code_requires = [
        Assert(_to_code(req, {}, None), None, req.pos, tag=f"requires #{idx + 1}")
        for idx, req in enumerate(requires)
    ]
    ensure_codes: list[tuple[Expr, Pos, str]] = []
    for idx, ens in enumerate(ensures):
        ensure_codes.append(
            (
                _to_code(_expand_array_equality(ens, inference), old_map, result_name),
                ens.pos,
                f"ensures #{idx + 1}",
            )
        )

    snapshot_assignments = [
        Assign(Ident(name, pos), _to_code(inner, {}, None), pos)
        for _, name, inner, pos in old_infos
    ]
    body = _transform_statements(
        decl.body,
        ensure_codes,
        result_name=result_name,
        needs_result=needs_result,
        is_function=is_function,
        function_name=proc.name,
    )
    if not is_function:
        body.extend(
            Assert(expr, None, pos, tag=tag)
            for expr, pos, tag in ensure_codes
        )
    decl.body = [*code_requires, *snapshot_assignments, *body]


def instrument_module(module: Module, info: ModuleInfo) -> Module:
    """Return a source-level instrumented copy of *module*."""
    result = copy.deepcopy(module)
    for decl in result.procs:
        proc = info.procs.get(decl.name)
        if proc is None or proc.is_module_body:
            continue
        _instrument_proc(decl, proc, info, result)
    return result


def instrument_source(source: str, filename: str = "<input>") -> str:
    """Parse, analyse and instrument *source*, returning Oberon source text."""
    module = parse_module(source)
    info = analyze_module(module, filename)
    instrumented = instrument_module(module, info)
    return module_to_source(instrumented)


__all__ = [
    "instrument_module",
    "instrument_source",
]
