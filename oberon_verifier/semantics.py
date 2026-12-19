"""Semantic analysis for the Phase-1 Oberon-07 subset.

The pass resolves constants, types, procedure signatures, local declarations,
contract annotations and the Conservative "modified globals" effect for each
procedure.
"""

from __future__ import annotations

import re
from dataclasses import dataclass, field
from typing import Optional, Union

from .errors import Pos, SemanticError
from .oberon_ast import (
    AnnotationBlock,
    ArrayTypeExpr,
    Assert,
    Assign,
    BinOp,
    BoolLit,
    CallExpr,
    CallStmt,
    Contract,
    Expr,
    Field,
    Ident,
    If,
    Index,
    IntLit,
    Module,
    NamedTypeExpr,
    OldExpr,
    PointerTypeExpr,
    RecordTypeExpr,
    ResultExpr,
    Return,
    Stmt,
    TypeExpr,
    UnOp,
    While,
)
from .parser import Parser
from .typesys import (
    BOOL,
    INT,
    ArrayType,
    Field as FieldInfo,
    PrimType,
    RecordType,
    Type,
)

RESERVED = {"INTEGER", "BOOLEAN", "LEN", "ASSERT"}


@dataclass(frozen=True)
class ConstValue:
    value: Union[int, bool]
    type: PrimType


@dataclass
class VarInfo:
    name: str
    type: Type
    pos: Pos
    is_global: bool = False


@dataclass
class ParamInfo:
    name: str
    type: Type
    by_var: bool
    pos: Pos


@dataclass
class ProcInfo:
    name: str
    params: list[ParamInfo]
    return_type: Optional[Type]
    consts: dict[str, ConstValue]
    types: dict[str, Type]
    locals: dict[str, VarInfo]
    body: list[Stmt]
    contract: Contract
    pos: Pos
    is_module_body: bool = False
    modified_globals: set[str] = field(default_factory=set)

    @property
    def param_names(self) -> list[str]:
        return [p.name for p in self.params]

    def param_map(self) -> dict[str, ParamInfo]:
        return {p.name: p for p in self.params}

    def all_var_names(self) -> set[str]:
        return set(self.param_names) | set(self.locals)


@dataclass
class ModuleInfo:
    name: str
    filename: str
    constants: dict[str, ConstValue]
    types: dict[str, Type]
    globals: dict[str, VarInfo]
    procs: dict[str, ProcInfo]
    proc_order: list[str]
    module_body: ProcInfo
    imports: list[str]


# ---------------------------------------------------------------------------
# Constants
# ---------------------------------------------------------------------------


def const_eval(expr: Expr, constants: dict[str, ConstValue]) -> ConstValue:
    if isinstance(expr, IntLit):
        return ConstValue(expr.value, INT)
    if isinstance(expr, BoolLit):
        return ConstValue(expr.value, BOOL)
    if isinstance(expr, Ident):
        if expr.name in constants:
            return constants[expr.name]
        raise SemanticError(f"unknown constant {expr.name!r}", expr.pos.line, expr.pos.col)
    if isinstance(expr, UnOp):
        inner = const_eval(expr.operand, constants)
        if expr.op == "-":
            if inner.type.kind != "int":
                raise SemanticError("unary '-' requires an INTEGER operand", expr.pos.line, expr.pos.col)
            return ConstValue(-int(inner.value), INT)
        if expr.op == "~":
            if inner.type.kind != "bool":
                raise SemanticError("unary '~' requires a BOOLEAN operand", expr.pos.line, expr.pos.col)
            return ConstValue(not bool(inner.value), BOOL)
        raise SemanticError(f"unsupported unary operator {expr.op!r} in constant expression", expr.pos.line, expr.pos.col)
    if isinstance(expr, BinOp):
        left = const_eval(expr.left, constants)
        right = const_eval(expr.right, constants)
        op = expr.op
        if op in {"+", "-", "*", "DIV", "MOD"}:
            if left.type.kind != "int" or right.type.kind != "int":
                raise SemanticError(f"operator {op!r} requires INTEGER operands", expr.pos.line, expr.pos.col)
            a, b = int(left.value), int(right.value)
            if op == "+":
                return ConstValue(a + b, INT)
            if op == "-":
                return ConstValue(a - b, INT)
            if op == "*":
                return ConstValue(a * b, INT)
            if b <= 0:
                raise SemanticError(f"{op} with non-positive constant divisor {b}", expr.pos.line, expr.pos.col)
            if op == "DIV":
                return ConstValue(a // b, INT)
            return ConstValue(a % b, INT)
        if op in {"=", "#"}:
            if left.type.kind != right.type.kind:
                raise SemanticError(f"cannot compare {left.type.name} and {right.type.name}", expr.pos.line, expr.pos.col)
            equal = left.value == right.value
            return ConstValue(equal if op == "=" else not equal, BOOL)
        if op in {"<", "<=", ">", ">="}:
            if left.type.kind != "int" or right.type.kind != "int":
                raise SemanticError(f"operator {op!r} requires INTEGER operands", expr.pos.line, expr.pos.col)
            a, b = int(left.value), int(right.value)
            result = {"<": a < b, "<=": a <= b, ">": a > b, ">=": a >= b}[op]
            return ConstValue(result, BOOL)
        if op in {"&", "|", "OR"}:
            if left.type.kind != "bool" or right.type.kind != "bool":
                raise SemanticError(f"operator {op!r} requires BOOLEAN operands", expr.pos.line, expr.pos.col)
            if op == "&":
                return ConstValue(bool(left.value) and bool(right.value), BOOL)
            return ConstValue(bool(left.value) or bool(right.value), BOOL)
        raise SemanticError(f"operator {op!r} is not allowed in a constant expression", expr.pos.line, expr.pos.col)
    if isinstance(expr, CallExpr):
        raise SemanticError("function calls are not allowed in constant expressions", expr.pos.line, expr.pos.col)
    raise SemanticError("this expression is not a constant expression", expr.pos.line, expr.pos.col)


def const_int(expr: Expr, constants: dict[str, ConstValue], what: str = "constant") -> int:
    cv = const_eval(expr, constants)
    if cv.type.kind != "int":
        raise SemanticError(f"{what} must be an INTEGER", expr.pos.line, expr.pos.col)
    return int(cv.value)


# ---------------------------------------------------------------------------
# Type resolution
# ---------------------------------------------------------------------------


def resolve_type_expr(
    texpr: TypeExpr,
    types: dict[str, Type],
    constants: dict[str, ConstValue],
    *,
    allow_open: bool,
    owner_name: str = "",
) -> Type:
    if isinstance(texpr, NamedTypeExpr):
        if texpr.name in types:
            return types[texpr.name]
        if texpr.name == "INTEGER":
            return INT
        if texpr.name == "BOOLEAN":
            return BOOL
        raise SemanticError(f"unknown type {texpr.name!r}", texpr.pos.line, texpr.pos.col)

    if isinstance(texpr, ArrayTypeExpr):
        if len(texpr.lengths) != 1:
            raise SemanticError(
                "multi-dimensional arrays are not supported in the Phase-1 prototype",
                texpr.pos.line,
                texpr.pos.col,
            )
        length_expr = texpr.lengths[0]
        if length_expr is None:
            if not allow_open:
                raise SemanticError(
                    "open arrays are only allowed as formal parameter types",
                    texpr.pos.line,
                    texpr.pos.col,
                )
            length: Optional[int] = None
        else:
            length = const_int(length_expr, constants, "array length")
            if length < 0:
                raise SemanticError("array length must be non-negative", length_expr.pos.line, length_expr.pos.col)
        elem = resolve_type_expr(texpr.elem, types, constants, allow_open=allow_open, owner_name=owner_name)
        if not isinstance(elem, PrimType):
            raise SemanticError(
                "arrays of records or nested arrays are not supported in the Phase-1 prototype",
                texpr.elem.pos.line,
                texpr.elem.pos.col,
            )
        return ArrayType(length, elem)

    if isinstance(texpr, RecordTypeExpr):
        if texpr.base is not None:
            raise SemanticError(
                "record type extension and subtype dispatch are Phase-2 features",
                texpr.pos.line,
                texpr.pos.col,
            )
        name = owner_name or f"<anonymous record at {texpr.pos}>"
        fields: list[FieldInfo] = []
        seen: set[str] = set()
        for fd in texpr.fields:
            if fd.name in seen:
                raise SemanticError(f"duplicate record field {fd.name!r}", fd.pos.line, fd.pos.col)
            seen.add(fd.name)
            ftype = resolve_type_expr(fd.type_expr, types, constants, allow_open=False, owner_name=f"{name}.{fd.name}")
            if isinstance(ftype, ArrayType) and ftype.length is None:
                raise SemanticError("record fields cannot be open arrays", fd.pos.line, fd.pos.col)
            fields.append(FieldInfo(fd.name, ftype))
        return RecordType(name, tuple(fields))

    if isinstance(texpr, PointerTypeExpr):
        raise SemanticError(
            "pointers are not supported in the Phase-1 prototype",
            texpr.pos.line,
            texpr.pos.col,
        )

    raise SemanticError("unsupported type expression", texpr.pos.line, texpr.pos.col)


# ---------------------------------------------------------------------------
# Contract annotations
# ---------------------------------------------------------------------------

_CLAUSE_RE = re.compile(
    r"^(requires|ensures|variant|decreases|modifies|reads|invariant|function|axiom|lemma)\s*:\s*(.*)$",
    re.IGNORECASE,
)

SUPPORTED_CLAUSES = {"requires", "ensures"}


@dataclass
class RawClause:
    keyword: str
    text: str
    line: int


def split_annotation(block: AnnotationBlock) -> list[RawClause]:
    """Split an annotation body into ``keyword: expression`` clauses."""
    clauses: list[RawClause] = []
    current: Optional[RawClause] = None
    for idx, raw in enumerate(block.content.splitlines()):
        line_no = block.line + idx
        text = raw.strip()
        if not text:
            continue
        match = _CLAUSE_RE.match(text)
        if match:
            if current is not None:
                clauses.append(current)
            current = RawClause(match.group(1).lower(), match.group(2).strip(), line_no)
        else:
            if current is None:
                raise SemanticError(
                    "annotation must start with a clause keyword (requires/ensures/...)",
                    line_no,
                    block.col,
                )
            current.text = (current.text + " " + text).strip()
    if current is not None:
        clauses.append(current)
    return clauses


def _check_contract_expr(
    expr: Expr,
    *,
    allowed: set[str],
    local_names: set[str],
    allow_old: bool,
    allow_result: bool,
    where: str,
    in_old: bool = False,
) -> None:
    if isinstance(expr, (IntLit, BoolLit)):
        return
    if isinstance(expr, Ident):
        if expr.name in allowed:
            return
        if expr.name in local_names:
            raise SemanticError(
                f"local variable {expr.name!r} may not be referenced in {where}",
                expr.pos.line,
                expr.pos.col,
            )
        raise SemanticError(f"unknown identifier {expr.name!r} in {where}", expr.pos.line, expr.pos.col)
    if isinstance(expr, ResultExpr):
        if not allow_result:
            raise SemanticError(f"'result' is not allowed in {where}", expr.pos.line, expr.pos.col)
        if in_old:
            raise SemanticError("'result' cannot appear inside 'old(...)'", expr.pos.line, expr.pos.col)
        return
    if isinstance(expr, OldExpr):
        if not allow_old:
            raise SemanticError(f"'old' is not allowed in {where}", expr.pos.line, expr.pos.col)
        _check_contract_expr(
            expr.inner,
            allowed=allowed,
            local_names=local_names,
            allow_old=allow_old,
            allow_result=allow_result,
            where=where,
            in_old=True,
        )
        return
    if isinstance(expr, Field):
        _check_contract_expr(
            expr.base,
            allowed=allowed,
            local_names=local_names,
            allow_old=allow_old,
            allow_result=allow_result,
            where=where,
            in_old=in_old,
        )
        return
    if isinstance(expr, Index):
        _check_contract_expr(
            expr.base,
            allowed=allowed,
            local_names=local_names,
            allow_old=allow_old,
            allow_result=allow_result,
            where=where,
            in_old=in_old,
        )
        _check_contract_expr(
            expr.index,
            allowed=allowed,
            local_names=local_names,
            allow_old=allow_old,
            allow_result=allow_result,
            where=where,
            in_old=in_old,
        )
        return
    if isinstance(expr, CallExpr):
        if isinstance(expr.callee, Ident) and expr.callee.name == "LEN":
            for arg in expr.args:
                _check_contract_expr(
                    arg,
                    allowed=allowed,
                    local_names=local_names,
                    allow_old=allow_old,
                    allow_result=allow_result,
                    where=where,
                    in_old=in_old,
                )
            return
        raise SemanticError(
            "user-defined function calls in specifications are not supported in the Phase-1 prototype",
            expr.pos.line,
            expr.pos.col,
        )
    if isinstance(expr, (BinOp, UnOp)):
        operands = [expr.left, expr.right] if isinstance(expr, BinOp) else [expr.operand]
        for operand in operands:
            _check_contract_expr(
                operand,
                allowed=allowed,
                local_names=local_names,
                allow_old=allow_old,
                allow_result=allow_result,
                where=where,
                in_old=in_old,
            )
        return
    raise SemanticError(f"unsupported expression in {where}", expr.pos.line, expr.pos.col)


def build_contract(
    proc_name: str,
    blocks: list[AnnotationBlock],
    params: list[ParamInfo],
    global_names: set[str],
    constants: dict[str, ConstValue],
    local_names: set[str],
    has_result: bool,
) -> Contract:
    requires: list[Expr] = []
    ensures: list[Expr] = []
    for block in blocks:
        for clause in split_annotation(block):
            if clause.keyword not in SUPPORTED_CLAUSES:
                raise SemanticError(
                    f"annotation keyword {clause.keyword!r} is not supported in the Phase-1 prototype",
                    clause.line,
                    block.col,
                )
            if not clause.text:
                raise SemanticError(f"empty {clause.keyword} clause", clause.line, block.col)
            expr = Parser.parse_spec_expression(clause.text, clause.line)
            allowed = {p.name for p in params} | global_names | set(constants)
            if clause.keyword == "requires":
                _check_contract_expr(
                    expr,
                    allowed=allowed,
                    local_names=local_names,
                    allow_old=False,
                    allow_result=False,
                    where=f"requires of {proc_name}",
                )
                requires.append(expr)
            else:
                _check_contract_expr(
                    expr,
                    allowed=allowed,
                    local_names=local_names,
                    allow_old=True,
                    allow_result=has_result,
                    where=f"ensures of {proc_name}",
                )
                ensures.append(expr)
    return Contract(requires=requires, ensures=ensures)


# ---------------------------------------------------------------------------
# Effects: which module-level variables can a procedure modify?
# ---------------------------------------------------------------------------


def root_ident(expr: Expr) -> Optional[Ident]:
    while isinstance(expr, (Field, Index)):
        expr = expr.base
    return expr if isinstance(expr, Ident) else None


def _iter_stmts(stmts: list[Stmt]):
    for stmt in stmts:
        yield stmt
        if isinstance(stmt, If):
            for _, body in stmt.branches:
                yield from _iter_stmts(body)
            yield from _iter_stmts(stmt.else_body)
        elif isinstance(stmt, While):
            yield from _iter_stmts(stmt.body)


def _iter_expr_calls(expr: Expr):
    """Yield every user-visible CallExpr nested in *expr*."""
    if isinstance(expr, (IntLit, BoolLit, Ident, ResultExpr)):
        return
    if isinstance(expr, OldExpr):
        yield from _iter_expr_calls(expr.inner)
    elif isinstance(expr, Field):
        yield from _iter_expr_calls(expr.base)
    elif isinstance(expr, Index):
        yield from _iter_expr_calls(expr.base)
        yield from _iter_expr_calls(expr.index)
    elif isinstance(expr, UnOp):
        yield from _iter_expr_calls(expr.operand)
    elif isinstance(expr, BinOp):
        yield from _iter_expr_calls(expr.left)
        yield from _iter_expr_calls(expr.right)
    elif isinstance(expr, CallExpr):
        yield expr
        if not isinstance(expr.callee, (Ident, Field)):
            yield from _iter_expr_calls(expr.callee)
        for arg in expr.args:
            yield from _iter_expr_calls(arg)


def _resolve_statement_callee(module: ModuleInfo, callee: Expr, pos: Pos) -> ProcInfo:
    if isinstance(callee, Ident):
        proc = module.procs.get(callee.name)
        if proc is not None:
            return proc
        raise SemanticError(f"undefined procedure {callee.name!r}", pos.line, pos.col)
    if isinstance(callee, Field):
        raise SemanticError(
            "method calls and imported procedure calls are not supported in the Phase-1 prototype",
            pos.line,
            pos.col,
        )
    raise SemanticError("invalid procedure call", pos.line, pos.col)


def compute_effects(module: ModuleInfo) -> None:
    direct: dict[str, set[str]] = {name: set() for name in module.procs}
    edges: dict[str, set[str]] = {name: set() for name in module.procs}
    var_global_actuals: dict[str, set[str]] = {name: set() for name in module.procs}

    def visit_expression(owner: str, expr: Expr) -> None:
        for call in _iter_expr_calls(expr):
            if isinstance(call.callee, Ident):
                if call.callee.name == "LEN":
                    continue
                callee = module.procs.get(call.callee.name)
                if callee is None:
                    raise SemanticError(f"undefined function {call.callee.name!r}", call.pos.line, call.pos.col)
                if callee.return_type is None:
                    raise SemanticError(
                        f"procedure {call.callee.name!r} has no return value and cannot be used in an expression",
                        call.pos.line,
                        call.pos.col,
                    )
                if len(call.args) != len(callee.params):
                    raise SemanticError(
                        f"function {callee.name!r} expects {len(callee.params)} argument(s), got {len(call.args)}",
                        call.pos.line,
                        call.pos.col,
                    )
                edges[owner].add(callee.name)
                for formal, actual in zip(callee.params, call.args):
                    if formal.by_var:
                        root = root_ident(actual)
                        if root is not None and root.name in module.globals:
                            var_global_actuals[owner].add(root.name)
                continue
            raise SemanticError(
                "method calls and imported function calls are not supported in the Phase-1 prototype",
                call.pos.line,
                call.pos.col,
            )

    for pname, proc in module.procs.items():
        for stmt in _iter_stmts(proc.body):
            if isinstance(stmt, Assign):
                root = root_ident(stmt.target)
                if root is not None and root.name in module.globals:
                    direct[pname].add(root.name)
                visit_expression(pname, stmt.target)
                visit_expression(pname, stmt.value)
            elif isinstance(stmt, CallStmt):
                callee = _resolve_statement_callee(module, stmt.callee, stmt.pos)
                edges[pname].add(callee.name)
                if len(stmt.args) != len(callee.params):
                    raise SemanticError(
                        f"procedure {callee.name!r} expects {len(callee.params)} argument(s), got {len(stmt.args)}",
                        stmt.pos.line,
                        stmt.pos.col,
                    )
                for formal, actual in zip(callee.params, stmt.args):
                    if formal.by_var:
                        root = root_ident(actual)
                        if root is not None and root.name in module.globals:
                            var_global_actuals[pname].add(root.name)
                        if root is None:
                            raise SemanticError(
                                "a VAR argument must be a variable designator",
                                actual.pos.line,
                                actual.pos.col,
                            )
                    visit_expression(pname, actual)
            elif isinstance(stmt, Assert):
                visit_expression(pname, stmt.cond)
                if stmt.trap is not None:
                    visit_expression(pname, stmt.trap)
            elif isinstance(stmt, If):
                for cond, _ in stmt.branches:
                    visit_expression(pname, cond)
            elif isinstance(stmt, While):
                visit_expression(pname, stmt.cond)
            elif isinstance(stmt, Return):
                if stmt.value is not None:
                    visit_expression(pname, stmt.value)

    modified = {name: set(direct[name]) | set(var_global_actuals[name]) for name in module.procs}
    changed = True
    while changed:
        changed = False
        for pname in module.procs:
            for callee_name in edges[pname]:
                new = modified[callee_name] - modified[pname]
                if new:
                    modified[pname] |= new
                    changed = True
    for pname, proc in module.procs.items():
        proc.modified_globals = modified[pname]


# ---------------------------------------------------------------------------
# Module analysis
# ---------------------------------------------------------------------------


def _check_name(name: str, pos: Pos, seen: set[str], kind: str, module_name: Optional[str] = None) -> None:
    if name in RESERVED:
        raise SemanticError(f"{kind} {name!r} shadows a predeclared identifier", pos.line, pos.col)
    if name in seen:
        raise SemanticError(f"duplicate declaration of {name!r} in this scope", pos.line, pos.col)
    seen.add(name)


def analyze_module(module: Module, filename: str = "<input>") -> ModuleInfo:
    if module.imports:
        raise SemanticError(
            "IMPORT is not supported in the Phase-1 prototype (SYSTEM arrives in Phase 4)",
            module.pos.line,
            module.pos.col,
        )

    module_names: set[str] = set()
    constants: dict[str, ConstValue] = {}
    for cd in module.consts:
        _check_name(cd.name, cd.pos, module_names, "constant")
        if cd.name in RESERVED:
            raise SemanticError(f"cannot redeclare predeclared constant {cd.name!r}", cd.pos.line, cd.pos.col)
        constants[cd.name] = const_eval(cd.expr, constants)

    types: dict[str, Type] = {}
    for td in module.types:
        _check_name(td.name, td.pos, module_names, "type")
        types[td.name] = resolve_type_expr(
            td.type_expr,
            types,
            constants,
            allow_open=False,
            owner_name=td.name,
        )

    globals_: dict[str, VarInfo] = {}
    for vd in module.vars:
        _check_name(vd.name, vd.pos, module_names, "variable")
        vtype = resolve_type_expr(
            vd.type_expr,
            types,
            constants,
            allow_open=False,
            owner_name=f"variable {vd.name}",
        )
        globals_[vd.name] = VarInfo(vd.name, vtype, vd.pos, is_global=True)

    procs: dict[str, ProcInfo] = {}
    for pd in module.procs:
        _check_name(pd.name, pd.pos, module_names, "procedure")
        if pd.receiver is not None:
            raise SemanticError(
                "type-bound procedures (and type invariants) are Phase-2 features; "
                "they are parsed but not supported in the Phase-1 prototype",
                pd.pos.line,
                pd.pos.col,
            )
        params: list[ParamInfo] = []
        param_names: set[str] = set()
        for param in pd.params:
            if param.name in param_names:
                raise SemanticError(f"duplicate formal parameter {param.name!r}", param.pos.line, param.pos.col)
            if param.name in module_names:
                raise SemanticError(
                    f"formal parameter {param.name!r} shadows a module-level identifier",
                    param.pos.line,
                    param.pos.col,
                )
            param_names.add(param.name)
            ptype = resolve_type_expr(
                param.type_expr,
                types,
                constants,
                allow_open=True,
                owner_name=f"{pd.name}.{param.name}",
            )
            if not isinstance(ptype, (PrimType, ArrayType, RecordType)):
                raise SemanticError("unsupported parameter type", param.pos.line, param.pos.col)
            params.append(ParamInfo(param.name, ptype, param.by_var, param.pos))
        return_type = None
        if pd.return_type is not None:
            return_type = resolve_type_expr(
                pd.return_type,
                types,
                constants,
                allow_open=False,
                owner_name=f"{pd.name}.result",
            )
        if return_type is not None and not isinstance(return_type, (PrimType, ArrayType, RecordType)):
            raise SemanticError("unsupported return type", pd.pos.line, pd.pos.col)
        procs[pd.name] = ProcInfo(
            name=pd.name,
            params=params,
            return_type=return_type,
            consts={},
            types={},
            locals={},
            body=pd.body,
            contract=Contract(),
            pos=pd.pos,
        )

    # Per-procedure local declarations and contracts.
    for pd in module.procs:
        proc = procs[pd.name]
        local_names: set[str] = set()
        # Formal parameters and local declarations share one scope.
        for p in proc.params:
            local_names.add(p.name)
        for name in list(local_names):
            if name in module_names:
                raise SemanticError(
                    f"local identifier {name!r} shadows a module-level identifier",
                    proc.pos.line,
                    proc.pos.col,
                )

        local_consts: dict[str, ConstValue] = {}
        for cd in pd.consts:
            if cd.name in local_names or cd.name in module_names or cd.name in RESERVED:
                raise SemanticError(
                    f"duplicate or shadowing local constant {cd.name!r}",
                    cd.pos.line,
                    cd.pos.col,
                )
            local_names.add(cd.name)
            local_consts[cd.name] = const_eval(cd.expr, {**constants, **local_consts})

        merged_consts = {**constants, **local_consts}
        local_types: dict[str, Type] = dict(types)
        for td in pd.types:
            if td.name in local_names or td.name in module_names or td.name in RESERVED:
                raise SemanticError(
                    f"duplicate or shadowing local type {td.name!r}",
                    td.pos.line,
                    td.pos.col,
                )
            local_names.add(td.name)
            local_types[td.name] = resolve_type_expr(
                td.type_expr,
                local_types,
                merged_consts,
                allow_open=False,
                owner_name=f"{pd.name}.{td.name}",
            )

        local_vars: dict[str, VarInfo] = {}
        for vd in pd.vars:
            if vd.name in local_names or vd.name in module_names or vd.name in RESERVED:
                raise SemanticError(
                    f"duplicate or shadowing local variable {vd.name!r}",
                    vd.pos.line,
                    vd.pos.col,
                )
            local_names.add(vd.name)
            vtype = resolve_type_expr(
                vd.type_expr,
                local_types,
                merged_consts,
                allow_open=False,
                owner_name=f"{pd.name}.{vd.name}",
            )
            local_vars[vd.name] = VarInfo(vd.name, vtype, vd.pos)

        proc.consts = merged_consts
        proc.types = local_types
        proc.locals = local_vars
        proc.contract = build_contract(
            proc.name,
            pd.annotations,
            proc.params,
            set(globals_),
            merged_consts,
            set(local_vars),
            proc.return_type is not None,
        )

    module_body = ProcInfo(
        name="<module>",
        params=[],
        return_type=None,
        consts=constants,
        types=types,
        locals={},
        body=module.body,
        contract=Contract(),
        pos=module.pos,
        is_module_body=True,
    )

    info = ModuleInfo(
        name=module.name,
        filename=filename,
        constants=constants,
        types=types,
        globals=globals_,
        procs=procs,
        proc_order=[pd.name for pd in module.procs],
        module_body=module_body,
        imports=module.imports,
    )
    compute_effects(info)
    return info


__all__ = [
    "ConstValue",
    "VarInfo",
    "ParamInfo",
    "ProcInfo",
    "ModuleInfo",
    "const_eval",
    "const_int",
    "resolve_type_expr",
    "split_annotation",
    "RawClause",
    "analyze_module",
    "compute_effects",
    "root_ident",
]
