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
    Case,
    CharLit,
    Contract,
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
    PointerTypeExpr,
    QuantExpr,
    RecordTypeExpr,
    Repeat,
    ResultExpr,
    Return,
    Stmt,
    StrLit,
    TypeExpr,
    UnOp,
    While,
)
from .parser import Parser
from .roles import DEFAULT_ROLE_SOURCE
from .typesys import (
    BOOL,
    CHAR,
    CHAR_MAX,
    INT,
    ArrayType,
    Field as FieldInfo,
    PrimType,
    RecordType,
    Type,
    param_accepts,
)

RESERVED = {"INTEGER", "BOOLEAN", "CHAR", "ADDRESS", "BYTE", "LEN", "ASSERT"}

# Predeclared function procedures supported in expressions (unless a module
# declares a procedure with the same name, which then shadows the builtin).
BUILTIN_FUNCTIONS = {"ABS", "ODD", "LSL", "ASR", "ROR", "ORD", "CHR", "LEN"}
# Predeclared proper procedures.  INC/DEC are supported; the others are
# rejected with a clear message.
BUILTIN_PROCEDURES = {"INC", "DEC"}
UNSUPPORTED_BUILTIN_PROCEDURES = {
    "INCL": "INCL/EXCL need the SET type, which is not supported in this prototype",
    "EXCL": "INCL/EXCL need the SET type, which is not supported in this prototype",
    "NEW": "NEW needs pointers, which are not supported in this prototype",
    "PACK": "PACK/UNPK need REAL, which is not supported in this prototype",
    "UNPK": "PACK/UNPK need REAL, which is not supported in this prototype",
}
UNSUPPORTED_BUILTIN_FUNCTIONS = {
    "FLOOR": "FLOOR/FLT need REAL, which is not supported in this prototype",
    "FLT": "FLOOR/FLT need REAL, which is not supported in this prototype",
}


def is_builtin_function(name: str, procs) -> bool:
    return name in BUILTIN_FUNCTIONS and name not in procs


def is_builtin_procedure(name: str, procs) -> bool:
    return (name in BUILTIN_PROCEDURES or name in UNSUPPORTED_BUILTIN_PROCEDURES) and name not in procs

# Names that cannot be used for specification helper functions because the FOL
# proof IR / SMT-LIB printer treats them as built-ins or reserved forms.
_SPEC_FUNCTION_RESERVED = {
    "and",
    "or",
    "not",
    "div",
    "mod",
    "select",
    "store",
    "len",
    "true",
    "false",
    "forall",
    "exists",
    "let",
}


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
    writes_memory: bool = False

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
    type_invariants: dict[RecordType, "InvariantInfo"] = field(default_factory=dict)
    # Invariant procedures by name (linked via ``(*@ invariant: Name *)``).
    invariant_procs: dict[str, "InvariantInfo"] = field(default_factory=dict)
    spec_functions: dict[str, "SpecFunction"] = field(default_factory=dict)
    # Names of helper procedures (also present in ``spec_functions``).
    helper_procs: set[str] = field(default_factory=set)


@dataclass
class SpecFunction:
    """A module-level, non-recursive specification function.

    ``kind`` is ``"ghost"`` for an annotation-only ``function:``/``definition:``
    pair, or ``"helper"`` for a real Oberon-07 function procedure used in
    specifications (see :mod:`oberon_verifier.helpers`).  For a helper,
    ``body`` is the explicit ``definition:`` when one is given (``explicit``),
    otherwise the definition derived from the code; a helper whose code has a
    loop has ``body is None`` and a recursive ``derived_loop`` instead.
    """

    name: str
    params: list[ParamInfo]
    return_type: Type
    body: Optional[Expr]
    pos: Pos
    kind: str = "ghost"
    explicit: bool = False
    derived_body: Optional[Expr] = None
    derived_loop: Optional[object] = None
    derived_text: str = ""


@dataclass
class InvariantInfo:
    """A type invariant: an ordinary procedure ``P(VAR r: T)`` whose body is
    a sequence of ASSERTs, linked to ``T`` by ``(*@ invariant: P *)``."""

    record_type: RecordType
    proc_name: str
    proc: ProcInfo
    param_name: str
    predicates: list[Expr]
    pos: Pos


def invariant_info_for(module: "ModuleInfo", typ: Type) -> Optional[InvariantInfo]:
    """Return the most specific Invariant method for a record type."""
    if not isinstance(typ, RecordType):
        return None
    current: Optional[RecordType] = typ
    while current is not None:
        found = module.type_invariants.get(current)
        if found is not None:
            return found
        current = current.base
    return None


# ---------------------------------------------------------------------------
# Constants
# ---------------------------------------------------------------------------


def const_eval(expr: Expr, constants: dict[str, ConstValue]) -> ConstValue:
    if isinstance(expr, IntLit):
        return ConstValue(expr.value, INT)
    if isinstance(expr, CharLit):
        return ConstValue(expr.value, CHAR)
    if isinstance(expr, StrLit):
        if len(expr.value) == 1 and ord(expr.value) <= CHAR_MAX:
            return ConstValue(ord(expr.value), CHAR)
        raise SemanticError(
            "string constants other than one-character strings are not supported "
            "in constant declarations",
            expr.pos.line,
            expr.pos.col,
        )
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
            if left.type.kind != right.type.kind or left.type.kind not in {"int", "char"}:
                raise SemanticError(f"operator {op!r} requires INTEGER or CHAR operands", expr.pos.line, expr.pos.col)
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
        if isinstance(expr.callee, Ident) and expr.callee.name in {"ORD", "CHR", "ABS", "ODD"} and len(expr.args) == 1:
            arg = const_eval(expr.args[0], constants)
            name = expr.callee.name
            if name == "ORD":
                if arg.type.kind == "bool":
                    return ConstValue(1 if arg.value else 0, INT)
                return ConstValue(int(arg.value), INT)
            if arg.type.kind != "int":
                raise SemanticError(f"{name} requires an INTEGER argument", expr.pos.line, expr.pos.col)
            if name == "CHR":
                if not 0 <= int(arg.value) <= CHAR_MAX:
                    raise SemanticError(f"CHR argument {arg.value} is out of range 0..{CHAR_MAX}", expr.pos.line, expr.pos.col)
                return ConstValue(int(arg.value), CHAR)
            if name == "ABS":
                return ConstValue(abs(int(arg.value)), INT)
            return ConstValue(int(arg.value) % 2 == 1, BOOL)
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
        if texpr.name == "CHAR":
            return CHAR
        if texpr.name == "SET":
            raise SemanticError(
                "type SET is not supported in this prototype (so INCL/EXCL/IN are rejected too)",
                texpr.pos.line,
                texpr.pos.col,
            )
        if texpr.name in {"REAL", "LONGREAL"}:
            raise SemanticError(
                f"type {texpr.name} is not supported in this prototype",
                texpr.pos.line,
                texpr.pos.col,
            )
        if texpr.name in {"ADDRESS", "BYTE"}:
            # Phase-4 prototype: addresses and bytes are represented as
            # mathematical integers, one memory cell per address.
            return INT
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
        base_type: Optional[RecordType] = None
        if texpr.base is not None:
            base = types.get(texpr.base)
            if base is None:
                raise SemanticError(f"unknown base type {texpr.base!r}", texpr.pos.line, texpr.pos.col)
            if not isinstance(base, RecordType):
                raise SemanticError(
                    f"base type {texpr.base!r} is not a record type",
                    texpr.pos.line,
                    texpr.pos.col,
                )
            base_type = base
        name = owner_name or f"<anonymous record at {texpr.pos}>"
        fields: list[FieldInfo] = []
        seen: set[str] = set()
        for fd in texpr.fields:
            if fd.name in seen:
                raise SemanticError(f"duplicate record field {fd.name!r}", fd.pos.line, fd.pos.col)
            if base_type is not None and base_type.field(fd.name) is not None:
                raise SemanticError(
                    f"field {fd.name!r} is already inherited from {base_type.name}",
                    fd.pos.line,
                    fd.pos.col,
                )
            seen.add(fd.name)
            ftype = resolve_type_expr(fd.type_expr, types, constants, allow_open=False, owner_name=f"{name}.{fd.name}")
            if isinstance(ftype, ArrayType) and ftype.length is None:
                raise SemanticError("record fields cannot be open arrays", fd.pos.line, fd.pos.col)
            fields.append(FieldInfo(fd.name, ftype))
        return RecordType(name, tuple(fields), base_type)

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
    r"^(requires|ensures|variant|decreases|modifies|reads|invariant|function|definition|axiom|lemma)\s*:\s*(.*)$",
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
    type_names: Optional[set[str]] = None,
    system_available: bool = False,
    spec_functions: Optional[dict[str, SpecFunction]] = None,
    bound: Optional[set[str]] = None,
) -> None:
    type_names = set(type_names or ())
    spec_functions = spec_functions or {}
    spec_names = set(spec_functions)

    def rec(expr: Expr, in_old: bool, bound_names: set[str]) -> None:
        if isinstance(expr, (IntLit, BoolLit, CharLit, StrLit)):
            return
        if isinstance(expr, Ident):
            if expr.name in bound_names or expr.name in allowed:
                return
            if expr.name in local_names:
                raise SemanticError(
                    f"local variable {expr.name!r} may not be referenced in {where}",
                    expr.pos.line,
                    expr.pos.col,
                )
            raise SemanticError(
                f"unknown identifier {expr.name!r} in {where}",
                expr.pos.line,
                expr.pos.col,
            )
        if isinstance(expr, QuantExpr):
            if expr.kind not in {"forall", "exists"}:
                raise SemanticError(
                    f"unknown quantifier {expr.kind!r} in {where}",
                    expr.pos.line,
                    expr.pos.col,
                )
            if not expr.vars or len(expr.vars) != len(set(expr.vars)):
                raise SemanticError(
                    "quantifier bound variables must be distinct and non-empty",
                    expr.pos.line,
                    expr.pos.col,
                )
            for var in expr.vars:
                if var in spec_names:
                    raise SemanticError(
                        f"quantifier variable {var!r} collides with a specification function",
                        expr.pos.line,
                        expr.pos.col,
                    )
            inner_bound = bound_names | set(expr.vars)
            rec(expr.domain, in_old, inner_bound)
            rec(expr.body, in_old, inner_bound)
            return
        if isinstance(expr, ResultExpr):
            if not allow_result:
                raise SemanticError(
                    f"'result' is not allowed in {where}",
                    expr.pos.line,
                    expr.pos.col,
                )
            if in_old:
                raise SemanticError(
                    "'result' cannot appear inside 'old(...)'",
                    expr.pos.line,
                    expr.pos.col,
                )
            return
        if isinstance(expr, OldExpr):
            if not allow_old:
                raise SemanticError(
                    f"'old' is not allowed in {where}",
                    expr.pos.line,
                    expr.pos.col,
                )
            rec(expr.inner, True, bound_names)
            return
        if isinstance(expr, Field):
            rec(expr.base, in_old, bound_names)
            return
        if isinstance(expr, Index):
            rec(expr.base, in_old, bound_names)
            rec(expr.index, in_old, bound_names)
            return
        if isinstance(expr, CallExpr):
            if isinstance(expr.callee, Ident) and expr.callee.name == "LEN":
                if len(expr.args) != 1:
                    raise SemanticError(
                        "LEN expects exactly one argument",
                        expr.pos.line,
                        expr.pos.col,
                    )
                for arg in expr.args:
                    rec(arg, in_old, bound_names)
                return
            if isinstance(expr.callee, Ident) and expr.callee.name in {"ORD", "CHR", "ABS", "ODD"}:
                for arg in expr.args:
                    rec(arg, in_old, bound_names)
                return
            if isinstance(expr.callee, Ident) and expr.callee.name in spec_names:
                function = spec_functions[expr.callee.name]
                if len(expr.args) != len(function.params):
                    raise SemanticError(
                        f"specification function {function.name!r} expects "
                        f"{len(function.params)} argument(s), got {len(expr.args)}",
                        expr.pos.line,
                        expr.pos.col,
                    )
                for arg in expr.args:
                    rec(arg, in_old, bound_names)
                return
            if (
                isinstance(expr.callee, Field)
                and isinstance(expr.callee.base, Ident)
                and expr.callee.base.name == "SYSTEM"
            ):
                if not system_available:
                    raise SemanticError(
                        "SYSTEM is not imported in this module",
                        expr.pos.line,
                        expr.pos.col,
                    )
                name = expr.callee.name
                if name == "GET":
                    if len(expr.args) != 1:
                        raise SemanticError(
                            "SYSTEM.GET in a specification expects exactly one address argument",
                            expr.pos.line,
                            expr.pos.col,
                        )
                    rec(expr.args[0], in_old, bound_names)
                    return
                if name == "SIZE":
                    if (
                        len(expr.args) != 1
                        or not isinstance(expr.args[0], Ident)
                        or expr.args[0].name not in type_names
                    ):
                        raise SemanticError(
                            "SYSTEM.SIZE expects a known type name",
                            expr.pos.line,
                            expr.pos.col,
                        )
                    return
                if name == "VAL":
                    if (
                        len(expr.args) != 2
                        or not isinstance(expr.args[0], Ident)
                        or expr.args[0].name not in type_names
                    ):
                        raise SemanticError(
                            "SYSTEM.VAL expects a known type name and a value expression",
                            expr.pos.line,
                            expr.pos.col,
                        )
                    rec(expr.args[1], in_old, bound_names)
                    return
                raise SemanticError(
                    f"SYSTEM.{name} is not allowed in specifications "
                    "(only GET/SIZE/VAL are supported)",
                    expr.pos.line,
                    expr.pos.col,
                )
            raise SemanticError(
                "user-defined function calls in specifications are not supported "
                "in this prototype (only declared specification helpers are allowed)",
                expr.pos.line,
                expr.pos.col,
            )
        if isinstance(expr, (BinOp, UnOp)):
            operands = (
                [expr.left, expr.right]
                if isinstance(expr, BinOp)
                else [expr.operand]
            )
            for operand in operands:
                rec(operand, in_old, bound_names)
            return
        raise SemanticError(
            f"unsupported expression in {where}",
            expr.pos.line,
            expr.pos.col,
        )

    rec(expr, in_old, set(bound or ()))

def build_contract(
    proc_name: str,
    blocks: list[AnnotationBlock],
    params: list[ParamInfo],
    global_names: set[str],
    constants: dict[str, ConstValue],
    local_names: set[str],
    has_result: bool,
    *,
    type_names: Optional[set[str]] = None,
    system_available: bool = False,
    spec_functions: Optional[dict[str, SpecFunction]] = None,
) -> Contract:
    requires: list[Expr] = []
    ensures: list[Expr] = []
    for block in blocks:
        for clause in split_annotation(block):
            if clause.keyword in {"function", "definition"}:
                # Module-level specification helpers are collected separately.
                continue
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
                    type_names=type_names,
                    system_available=system_available,
                    spec_functions=spec_functions,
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
                    type_names=type_names,
                    system_available=system_available,
                    spec_functions=spec_functions,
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
        elif isinstance(stmt, Case):
            for branch in stmt.branches:
                yield from _iter_stmts(branch.body)
            yield from _iter_stmts(stmt.else_body)
        elif isinstance(stmt, For):
            yield from _iter_stmts(stmt.body)
        elif isinstance(stmt, Repeat):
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
            f"call of {callee.name!r} through a field designator is not supported: Oberon-07 has no "
            "type-bound procedures (use an ordinary procedure; for type invariants link it with "
            "(*@ invariant: Name *) and call Name(x)), and imported procedures are not supported",
            pos.line,
            pos.col,
        )
    raise SemanticError("invalid procedure call", pos.line, pos.col)


def compute_effects(module: ModuleInfo) -> None:
    direct: dict[str, set[str]] = {name: set() for name in module.procs}
    edges: dict[str, set[str]] = {name: set() for name in module.procs}
    var_global_actuals: dict[str, set[str]] = {name: set() for name in module.procs}
    direct_memory: set[str] = set()

    def visit_expression(owner: str, expr: Expr) -> None:
        for call in _iter_expr_calls(expr):
            if (
                isinstance(call.callee, Field)
                and isinstance(call.callee.base, Ident)
                and call.callee.base.name == "SYSTEM"
            ):
                # SYSTEM calls are trusted primitives.  Their memory effects
                # are collected from statement positions below.
                continue
            if isinstance(call.callee, Ident):
                if is_builtin_function(call.callee.name, module.procs):
                    continue
                if call.callee.name in UNSUPPORTED_BUILTIN_FUNCTIONS and call.callee.name not in module.procs:
                    raise SemanticError(
                        UNSUPPORTED_BUILTIN_FUNCTIONS[call.callee.name], call.pos.line, call.pos.col
                    )
                if call.callee.name in module.spec_functions:
                    # Specification helpers are pure formal definitions.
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
                if isinstance(stmt.callee, Ident) and is_builtin_procedure(stmt.callee.name, module.procs):
                    name = stmt.callee.name
                    if name in UNSUPPORTED_BUILTIN_PROCEDURES:
                        raise SemanticError(UNSUPPORTED_BUILTIN_PROCEDURES[name], stmt.pos.line, stmt.pos.col)
                    if not 1 <= len(stmt.args) <= 2:
                        raise SemanticError(f"{name} expects one or two arguments", stmt.pos.line, stmt.pos.col)
                    root = root_ident(stmt.args[0])
                    if root is None:
                        raise SemanticError(
                            f"the first argument of {name} must be a variable",
                            stmt.args[0].pos.line,
                            stmt.args[0].pos.col,
                        )
                    if root.name in module.globals:
                        direct[pname].add(root.name)
                    for arg in stmt.args:
                        visit_expression(pname, arg)
                    continue
                if isinstance(stmt.callee, Ident) and stmt.callee.name in module.invariant_procs:
                    if len(stmt.args) != 1:
                        raise SemanticError(
                            f"type invariant procedure {stmt.callee.name!r} takes exactly one argument",
                            stmt.pos.line,
                            stmt.pos.col,
                        )
                    visit_expression(pname, stmt.args[0])
                    continue
                if (
                    isinstance(stmt.callee, Field)
                    and isinstance(stmt.callee.base, Ident)
                    and stmt.callee.base.name == "SYSTEM"
                ):
                    name = stmt.callee.name
                    if name in {"PUT", "MOVE", "COPY"}:
                        direct_memory.add(pname)
                    if name == "GET" and len(stmt.args) >= 2:
                        root = root_ident(stmt.args[1])
                        if root is not None and root.name in module.globals:
                            direct[pname].add(root.name)
                    for arg in stmt.args:
                        visit_expression(pname, arg)
                    continue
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
            elif isinstance(stmt, Case):
                visit_expression(pname, stmt.expr)
                for branch in stmt.branches:
                    for label in branch.labels:
                        visit_expression(pname, label.start)
                        if label.end is not None:
                            visit_expression(pname, label.end)
            elif isinstance(stmt, For):
                if stmt.var.name in module.globals:
                    direct[pname].add(stmt.var.name)
                visit_expression(pname, stmt.start)
                visit_expression(pname, stmt.end)
                if stmt.step is not None:
                    visit_expression(pname, stmt.step)
            elif isinstance(stmt, Repeat):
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

    memory_writers = set(direct_memory)
    changed = True
    while changed:
        changed = False
        for pname in module.procs:
            if pname in memory_writers:
                continue
            if any(callee_name in memory_writers for callee_name in edges[pname]):
                memory_writers.add(pname)
                changed = True
    for pname, proc in module.procs.items():
        proc.writes_memory = pname in memory_writers


# ---------------------------------------------------------------------------
# Module analysis
# ---------------------------------------------------------------------------


def _check_name(name: str, pos: Pos, seen: set[str], kind: str, module_name: Optional[str] = None) -> None:
    if name in RESERVED:
        raise SemanticError(f"{kind} {name!r} shadows a predeclared identifier", pos.line, pos.col)
    if name in seen:
        raise SemanticError(f"duplicate declaration of {name!r} in this scope", pos.line, pos.col)
    seen.add(name)


def _spec_same_type(a: Type, b: Type) -> bool:
    if isinstance(a, PrimType) and isinstance(b, PrimType):
        return a.kind == b.kind
    if isinstance(a, ArrayType) and isinstance(b, ArrayType):
        return a.elem.kind == b.elem.kind and a.length == b.length
    return a is b


def _spec_comparable(a: Type, b: Type) -> bool:
    if isinstance(a, PrimType) and isinstance(b, PrimType):
        return a.kind == b.kind
    if isinstance(a, ArrayType) and isinstance(b, ArrayType):
        return a.elem.kind == b.elem.kind
    return False


def _spec_expr_calls(expr: Expr) -> set[str]:
    calls: set[str] = set()

    def walk(expr: Expr) -> None:
        if isinstance(expr, CallExpr):
            if isinstance(expr.callee, Ident):
                calls.add(expr.callee.name)
            walk(expr.callee)
            for arg in expr.args:
                walk(arg)
            return
        if isinstance(expr, QuantExpr):
            walk(expr.domain)
            walk(expr.body)
            return
        if isinstance(expr, OldExpr):
            walk(expr.inner)
        elif isinstance(expr, Field):
            walk(expr.base)
        elif isinstance(expr, Index):
            walk(expr.base)
            walk(expr.index)
        elif isinstance(expr, BinOp):
            walk(expr.left)
            walk(expr.right)
        elif isinstance(expr, UnOp):
            walk(expr.operand)

    walk(expr)
    return calls


def _infer_spec_type(
    expr: Expr,
    env: dict[str, Type],
    spec_functions: dict[str, SpecFunction],
    where: str,
) -> Type:
    if isinstance(expr, IntLit):
        return INT
    if isinstance(expr, BoolLit):
        return BOOL
    if isinstance(expr, CharLit):
        return CHAR
    if isinstance(expr, StrLit) and len(expr.value) == 1:
        return CHAR
    if isinstance(expr, Ident):
        if expr.name not in env:
            raise SemanticError(
                f"unknown identifier {expr.name!r} in {where}",
                expr.pos.line,
                expr.pos.col,
            )
        return env[expr.name]
    if isinstance(expr, QuantExpr):
        if not expr.vars or len(expr.vars) != len(set(expr.vars)):
            raise SemanticError(
                "quantifier bound variables must be distinct and non-empty",
                expr.pos.line,
                expr.pos.col,
            )
        for var in expr.vars:
            if var in spec_functions:
                raise SemanticError(
                    f"quantifier variable {var!r} collides with a specification function",
                    expr.pos.line,
                    expr.pos.col,
                )
        env2 = dict(env)
        for var in expr.vars:
            env2[var] = INT
        domain_type = _infer_spec_type(expr.domain, env2, spec_functions, where)
        body_type = _infer_spec_type(expr.body, env2, spec_functions, where)
        if not (isinstance(domain_type, PrimType) and domain_type.kind == "bool"):
            raise SemanticError(
                "quantifier domain must be BOOLEAN",
                expr.domain.pos.line,
                expr.domain.pos.col,
            )
        if not (isinstance(body_type, PrimType) and body_type.kind == "bool"):
            raise SemanticError(
                "quantifier body must be BOOLEAN",
                expr.body.pos.line,
                expr.body.pos.col,
            )
        return BOOL
    if isinstance(expr, Field):
        base = _infer_spec_type(expr.base, env, spec_functions, where)
        if not isinstance(base, RecordType):
            raise SemanticError(
                f"field {expr.name!r} is selected from a non-record value",
                expr.pos.line,
                expr.pos.col,
            )
        field = base.field(expr.name)
        if field is None:
            raise SemanticError(
                f"record {base.name!r} has no field {expr.name!r}",
                expr.pos.line,
                expr.pos.col,
            )
        return field.type
    if isinstance(expr, Index):
        base = _infer_spec_type(expr.base, env, spec_functions, where)
        index = _infer_spec_type(expr.index, env, spec_functions, where)
        if not isinstance(base, ArrayType):
            raise SemanticError(
                "index selection requires an array",
                expr.pos.line,
                expr.pos.col,
            )
        if not (isinstance(index, PrimType) and index.kind == "int"):
            raise SemanticError(
                "array index must have type INTEGER",
                expr.index.pos.line,
                expr.index.pos.col,
            )
        return base.elem
    if isinstance(expr, CallExpr):
        callee = expr.callee
        if isinstance(callee, Ident) and callee.name == "LEN":
            if len(expr.args) != 1:
                raise SemanticError(
                    "LEN expects one argument",
                    expr.pos.line,
                    expr.pos.col,
                )
            arg_type = _infer_spec_type(expr.args[0], env, spec_functions, where)
            if not isinstance(arg_type, ArrayType):
                raise SemanticError(
                    "LEN expects an array argument",
                    expr.args[0].pos.line,
                    expr.args[0].pos.col,
                )
            return INT
        if isinstance(callee, Ident) and callee.name in spec_functions:
            function = spec_functions[callee.name]
            if len(expr.args) != len(function.params):
                raise SemanticError(
                    f"specification function {function.name!r} expects "
                    f"{len(function.params)} argument(s), got {len(expr.args)}",
                    expr.pos.line,
                    expr.pos.col,
                )
            for formal, arg in zip(function.params, expr.args):
                actual = _infer_spec_type(arg, env, spec_functions, where)
                if not param_accepts(formal.type, actual):
                    raise SemanticError(
                        f"argument for {formal.name!r} of specification function "
                        f"{function.name!r}: expected {formal.type}, got {actual}",
                        arg.pos.line,
                        arg.pos.col,
                    )
            return function.return_type
        raise SemanticError(
            f"only LEN and declared specification helpers may be called in {where}",
            expr.pos.line,
            expr.pos.col,
        )
    if isinstance(expr, BinOp):
        left = _infer_spec_type(expr.left, env, spec_functions, where)
        right = _infer_spec_type(expr.right, env, spec_functions, where)
        if expr.op in {"+", "-", "*", "DIV", "MOD"}:
            if not (
                isinstance(left, PrimType)
                and left.kind == "int"
                and isinstance(right, PrimType)
                and right.kind == "int"
            ):
                raise SemanticError(
                    f"operator {expr.op!r} requires INTEGER operands",
                    expr.pos.line,
                    expr.pos.col,
                )
            return INT
        if expr.op in {"&", "OR", "->"}:
            if not (
                isinstance(left, PrimType)
                and left.kind == "bool"
                and isinstance(right, PrimType)
                and right.kind == "bool"
            ):
                raise SemanticError(
                    f"operator {expr.op!r} requires BOOLEAN operands",
                    expr.pos.line,
                    expr.pos.col,
                )
            return BOOL
        if expr.op in {"<", "<=", ">", ">="}:
            if not (
                isinstance(left, PrimType)
                and left.kind == "int"
                and isinstance(right, PrimType)
                and right.kind == "int"
            ):
                raise SemanticError(
                    f"operator {expr.op!r} requires INTEGER operands",
                    expr.pos.line,
                    expr.pos.col,
                )
            return BOOL
        if expr.op in {"=", "#"}:
            if not _spec_comparable(left, right):
                raise SemanticError(
                    f"operator {expr.op!r} requires compatible operands",
                    expr.pos.line,
                    expr.pos.col,
                )
            return BOOL
        raise SemanticError(
            f"operator {expr.op!r} is not supported in {where}",
            expr.pos.line,
            expr.pos.col,
        )
    if isinstance(expr, UnOp):
        operand = _infer_spec_type(expr.operand, env, spec_functions, where)
        if expr.op == "-":
            if not (isinstance(operand, PrimType) and operand.kind == "int"):
                raise SemanticError(
                    "unary '-' requires an INTEGER operand",
                    expr.pos.line,
                    expr.pos.col,
                )
            return INT
        if expr.op == "~":
            if not (isinstance(operand, PrimType) and operand.kind == "bool"):
                raise SemanticError(
                    "unary '~' requires a BOOLEAN operand",
                    expr.pos.line,
                    expr.pos.col,
                )
            return BOOL
        raise SemanticError(
            f"operator {expr.op!r} is not supported in {where}",
            expr.pos.line,
            expr.pos.col,
        )
    raise SemanticError(
        f"expression is not allowed in {where}",
        getattr(expr, "pos", Pos(0, 0)).line,
        getattr(expr, "pos", Pos(0, 0)).col,
    )


def _collect_spec_functions(
    module: Module,
    module_names: set[str],
    types: dict[str, Type],
    constants: dict[str, ConstValue],
    helper_stubs: Optional[dict[str, SpecFunction]] = None,
) -> dict[str, SpecFunction]:
    helper_stubs = helper_stubs or {}
    signatures: dict[str, tuple[list, TypeExpr, Pos]] = {}
    definitions: dict[str, tuple[list[str], Expr, Pos]] = {}
    helper_definitions: dict[str, tuple[list[str], Expr, Pos]] = {}
    all_proc_names = {pd.name for pd in module.procs}
    imports = set(module.imports)
    type_names = set(types) | {"INTEGER", "BOOLEAN", "ADDRESS", "BYTE"}

    for pd in module.procs:
        for block in pd.annotations:
            for clause in split_annotation(block):
                if clause.keyword == "function":
                    name, params, ret_expr = Parser.parse_spec_signature(
                        clause.text, clause.line
                    )
                    pos = Pos(clause.line, 1)
                    if name in signatures:
                        raise SemanticError(
                            f"duplicate specification function signature {name!r}",
                            pos.line,
                            pos.col,
                        )
                    if (
                        name in module_names
                        or name in RESERVED
                        or name in _SPEC_FUNCTION_RESERVED
                        or name in imports
                        or name in all_proc_names
                    ):
                        raise SemanticError(
                            f"specification function {name!r} collides with a module identifier",
                            pos.line,
                            pos.col,
                        )
                    signatures[name] = (params, ret_expr, pos)
                elif clause.keyword == "definition":
                    name, arg_names, body = Parser.parse_spec_definition(
                        clause.text, clause.line
                    )
                    pos = Pos(clause.line, 1)
                    if name in definitions or name in helper_definitions:
                        raise SemanticError(
                            f"duplicate specification function definition {name!r}",
                            pos.line,
                            pos.col,
                        )
                    if name in helper_stubs:
                        helper_definitions[name] = (arg_names, body, pos)
                    else:
                        definitions[name] = (arg_names, body, pos)

    if set(signatures) != set(definitions):
        missing = sorted(set(signatures) - set(definitions))
        extra = sorted(set(definitions) - set(signatures))
        details = []
        if missing:
            details.append("missing definition for " + ", ".join(repr(n) for n in missing))
        if extra:
            details.append("definition without signature for " + ", ".join(repr(n) for n in extra))
        first_pos = next(
            (pos for _, _, pos in signatures.values()),
            next((pos for _, _, pos in definitions.values()), Pos(1, 1)),
        )
        raise SemanticError(
            "specification function declarations are incomplete: " + "; ".join(details),
            first_pos.line,
            first_pos.col,
        )

    functions: dict[str, SpecFunction] = {}
    for name, (params_ast, ret_expr, pos) in signatures.items():
        arg_names, body, _ = definitions[name]
        param_names = [p.name for p in params_ast]
        if param_names != arg_names:
            raise SemanticError(
                f"definition of specification function {name!r} must use the same "
                "parameter names and order as its signature",
                pos.line,
                pos.col,
            )
        if len(param_names) != len(set(param_names)):
            raise SemanticError(
                f"duplicate parameter name in specification function {name!r}",
                pos.line,
                pos.col,
            )
        params: list[ParamInfo] = []
        for p in params_ast:
            if p.by_var:
                raise SemanticError(
                    f"specification function {name!r} may not have VAR parameters",
                    p.pos.line,
                    p.pos.col,
                )
            if p.name in RESERVED:
                raise SemanticError(
                    f"specification parameter {p.name!r} shadows a reserved identifier",
                    p.pos.line,
                    p.pos.col,
                )
            ptype = resolve_type_expr(
                p.type_expr,
                types,
                constants,
                allow_open=True,
                owner_name=f"spec.{name}.{p.name}",
            )
            if not (
                isinstance(ptype, PrimType)
                and ptype.kind in {"int", "bool"}
            ) and not (
                isinstance(ptype, ArrayType) and ptype.elem.kind == "int"
            ):
                raise SemanticError(
                    "specification helper parameters must be INTEGER, BOOLEAN, "
                    "or an array of INTEGER",
                    p.pos.line,
                    p.pos.col,
                )
            params.append(ParamInfo(p.name, ptype, False, p.pos))
        return_type = resolve_type_expr(
            ret_expr,
            types,
            constants,
            allow_open=False,
            owner_name=f"spec.{name}.result",
        )
        if not (isinstance(return_type, PrimType) and return_type.kind in {"int", "bool"}):
            raise SemanticError(
                "specification helpers must return INTEGER or BOOLEAN",
                pos.line,
                pos.col,
            )
        functions[name] = SpecFunction(
            name=name,
            params=params,
            return_type=return_type,
            body=body,
            pos=pos,
        )

    for name, stub in helper_stubs.items():
        if name in functions:
            raise SemanticError(
                f"specification function {name!r} collides with a module identifier",
                stub.pos.line,
                stub.pos.col,
            )
        functions[name] = stub
    for name, (arg_names, body, pos) in helper_definitions.items():
        stub = helper_stubs[name]
        if arg_names != [p.name for p in stub.params]:
            raise SemanticError(
                f"explicit definition of helper {name!r} must use the same parameter "
                "names and order as the procedure",
                pos.line,
                pos.col,
            )
        stub.body = body
        stub.explicit = True

    spec_names = set(functions)
    for function in functions.values():
        if function.body is None:
            continue
        for param in function.params:
            if param.name in spec_names:
                raise SemanticError(
                    f"parameter {param.name!r} of specification function "
                    f"{function.name!r} collides with a specification function",
                    param.pos.line,
                    param.pos.col,
                )
        _check_contract_expr(
            function.body,
            allowed={p.name for p in function.params} | set(constants),
            local_names=set(),
            allow_old=False,
            allow_result=False,
            where=f"definition of {function.name}",
            type_names=type_names,
            system_available=False,
            spec_functions=functions,
        )
        env = {name: value.type for name, value in constants.items()}
        env.update({p.name: p.type for p in function.params})
        body_type = _infer_spec_type(
            function.body,
            env,
            functions,
            f"definition of {function.name}",
        )
        if not _spec_same_type(function.return_type, body_type):
            raise SemanticError(
                f"definition of {function.name!r} has type {body_type}, "
                f"expected {function.return_type}",
                function.pos.line,
                function.pos.col,
            )

    # Reject recursive and mutually recursive definitions.
    dependencies: dict[str, set[str]] = {
        name: (_spec_expr_calls(function.body) & spec_names) if function.body is not None else set()
        for name, function in functions.items()
    }
    state: dict[str, int] = {}

    def visit(name: str) -> None:
        current = state.get(name, 0)
        if current == 2:
            return
        if current == 1:
            function = functions[name]
            raise SemanticError(
                f"recursive specification function {name!r} is not supported",
                function.pos.line,
                function.pos.col,
            )
        state[name] = 1
        for dep in sorted(dependencies[name]):
            visit(dep)
        state[name] = 2

    for name in sorted(functions):
        visit(name)

    return functions


def _annotation_spec_exprs(module: Module) -> list[Expr]:
    """Every specification expression written in a contract annotation."""
    exprs: list[Expr] = []
    for pd in module.procs:
        for block in pd.annotations:
            for clause in split_annotation(block):
                if clause.keyword in {"requires", "ensures"} and clause.text:
                    exprs.append(Parser.parse_spec_expression(clause.text, clause.line))
                elif clause.keyword == "definition":
                    exprs.append(Parser.parse_spec_definition(clause.text, clause.line)[2])
        for stmt in _iter_stmts(pd.body):
            annotation = getattr(stmt, "loop_annotation", None)
            if annotation is not None:
                exprs.extend(annotation.invariants)
                if annotation.variant is not None:
                    exprs.append(annotation.variant)
    return exprs


def _find_helper_procedures(module: Module, procs: dict[str, ProcInfo]) -> set[str]:
    """Function procedures used as specification helpers.

    A procedure is a helper if (a) it is called from a contract annotation
    (requires/ensures/definition/loop-head clauses), (b) it is called from an
    ASSERT condition and has no requires/ensures of its own, or (c) it carries
    a ``definition:`` clause naming itself.
    """
    has_contract: set[str] = set()
    defined: set[str] = set()
    for pd in module.procs:
        for block in pd.annotations:
            for clause in split_annotation(block):
                if clause.keyword in {"requires", "ensures"}:
                    has_contract.add(pd.name)
                elif clause.keyword == "definition":
                    name = Parser.parse_spec_definition(clause.text, clause.line)[0]
                    if name in procs:
                        defined.add(name)
    helpers: set[str] = set(defined)
    for expr in _annotation_spec_exprs(module):
        # A function with its own contract is used through that contract and
        # is not allowed in annotations (it is not a helper).
        helpers |= (_spec_expr_calls(expr) & set(procs)) - has_contract
    for pd in module.procs:
        for stmt in _iter_stmts(pd.body):
            if isinstance(stmt, Assert):
                for name in _spec_expr_calls(stmt.cond) & set(procs):
                    if name not in has_contract:
                        helpers.add(name)
    # Helpers called from helpers are helpers too.
    changed = True
    while changed:
        changed = False
        for pd in module.procs:
            if pd.name not in helpers:
                continue
            for stmt in _iter_stmts(pd.body):
                for expr in _stmt_exprs(stmt):
                    for name in _spec_expr_calls(expr) & set(procs):
                        if name not in helpers and name not in has_contract and procs[name].return_type is not None:
                            helpers.add(name)
                            changed = True
    return helpers


def _stmt_exprs(stmt: Stmt) -> list[Expr]:
    if isinstance(stmt, Assign):
        return [stmt.value]
    if isinstance(stmt, Assert):
        return [stmt.cond]
    if isinstance(stmt, (While, Repeat)):
        return [stmt.cond]
    if isinstance(stmt, If):
        return [cond for cond, _ in stmt.branches]
    if isinstance(stmt, Return) and stmt.value is not None:
        return [stmt.value]
    return []


def _reject_helper_recursion(calls: dict[str, set[str]], procs: dict[str, ProcInfo]) -> None:
    state: dict[str, int] = {}

    def visit(name: str) -> None:
        if state.get(name) == 2:
            return
        if state.get(name) == 1:
            proc = procs[name]
            raise SemanticError(
                f"helper {name!r} is recursive (directly or through other helpers); "
                "helpers must terminate, use a WHILE loop with '(*@ decreases: V *)'",
                proc.pos.line,
                proc.pos.col,
            )
        state[name] = 1
        for dep in sorted(calls.get(name, ())):
            visit(dep)
        state[name] = 2

    for name in sorted(calls):
        visit(name)


def analyze_module(module: Module, filename: str = "<input>") -> ModuleInfo:
    for import_name in module.imports:
        if import_name != "SYSTEM":
            raise SemanticError(
                f"import {import_name!r} is not supported; only SYSTEM is available",
                module.pos.line,
                module.pos.col,
            )
    system_available = "SYSTEM" in module.imports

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

    # First pass: procedure signatures.
    procs: dict[str, ProcInfo] = {}
    for pd in module.procs:
        _check_name(pd.name, pd.pos, module_names, "procedure")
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

    from .helpers import analyze_helper

    proc_decls_by_name = {pd.name: pd for pd in module.procs}
    helper_names = _find_helper_procedures(module, procs)
    helper_stubs = {
        name: SpecFunction(
            name=name,
            params=list(procs[name].params),
            return_type=procs[name].return_type,  # type: ignore[arg-type]
            body=None,
            pos=procs[name].pos,
            kind="helper",
        )
        for name in sorted(helper_names)
        if procs[name].return_type is not None
    }
    for name in sorted(helper_names):
        if procs[name].return_type is None:
            raise SemanticError(
                f"procedure {name!r} is used as a specification helper but is not a "
                "function procedure",
                procs[name].pos.line,
                procs[name].pos.col,
            )
    spec_functions = _collect_spec_functions(
        module, module_names, types, constants, helper_stubs
    )

    # Per-procedure local declarations and contracts for ordinary procedures.
    for pd in module.procs:
        proc = procs[pd.name]
        local_names: set[str] = set()
        # Formal parameters and local declarations share one scope.
        for p in proc.params:
            if p.name in spec_functions:
                raise SemanticError(
                    f"local identifier {p.name!r} collides with a specification function",
                    p.pos.line,
                    p.pos.col,
                )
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
            if (
                cd.name in local_names
                or cd.name in module_names
                or cd.name in RESERVED
                or cd.name in spec_functions
            ):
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
            if (
                td.name in local_names
                or td.name in module_names
                or td.name in RESERVED
                or td.name in spec_functions
            ):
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
            if (
                vd.name in local_names
                or vd.name in module_names
                or vd.name in RESERVED
                or vd.name in spec_functions
            ):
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
            type_names=set(local_types) | {"INTEGER", "BOOLEAN", "ADDRESS", "BYTE"},
            system_available=system_available,
            spec_functions=spec_functions,
        )

    # Helper procedures: purity, termination, supported shape, derived meaning.
    helper_calls: dict[str, set[str]] = {}
    for name, stub in helper_stubs.items():
        hinfo = analyze_helper(procs[name], proc_decls_by_name[name], set(helper_stubs), procs[name].consts)
        stub.derived_body = hinfo.derived_body
        stub.derived_loop = hinfo.derived_loop
        stub.derived_text = hinfo.derived_text
        helper_calls[name] = hinfo.calls
        if stub.explicit:
            assert stub.body is not None
            procs[name].contract.helper_equivalence = BinOp(
                "=", ResultExpr(stub.pos), stub.body, stub.pos
            )
        else:
            stub.body = hinfo.derived_body
    _reject_helper_recursion(helper_calls, procs)

    for pd in module.procs:
        DEFAULT_ROLE_SOURCE.validate_body(pd.body)

    # Extract and validate type invariants.  A record type declaration may be
    # preceded by ``(*@ invariant: ProcName *)``; ProcName must be an ordinary
    # procedure ``ProcName(VAR r: T)`` whose body consists of ASSERTs only.
    # The invariant is the conjunction of those ASSERT conditions.
    type_invariants: dict[RecordType, InvariantInfo] = {}
    invariant_procs: dict[str, InvariantInfo] = {}
    proc_decls = {pd.name: pd for pd in module.procs}
    for td in module.types:
        link: Optional[RawClause] = None
        for block in td.annotations:
            for clause in split_annotation(block):
                if clause.keyword != "invariant":
                    raise SemanticError(
                        f"unsupported annotation clause {clause.keyword!r} on type {td.name}; "
                        "only 'invariant: ProcName' is allowed here",
                        clause.line,
                        block.col,
                    )
                if link is not None:
                    raise SemanticError(
                        f"type {td.name} has more than one invariant annotation",
                        clause.line,
                        block.col,
                    )
                link = clause
        if link is None:
            continue
        record_type = types[td.name]
        if not isinstance(record_type, RecordType):
            raise SemanticError(
                f"invariant annotation on {td.name}: only record types can have a type invariant",
                td.pos.line,
                td.pos.col,
            )
        pname = link.text.strip()
        if not re.fullmatch(r"[A-Za-z][A-Za-z0-9]*", pname):
            raise SemanticError(
                f"invariant annotation on {td.name} must name a procedure: '(*@ invariant: ProcName *)'",
                link.line,
                td.pos.col,
            )
        proc = procs.get(pname)
        if proc is None:
            raise SemanticError(
                f"invariant procedure {pname!r} of type {td.name} is not declared",
                link.line,
                td.pos.col,
            )
        pd = proc_decls[pname]
        if (
            len(proc.params) != 1
            or not proc.params[0].by_var
            or proc.params[0].type is not record_type
            or proc.return_type is not None
        ):
            raise SemanticError(
                f"invariant procedure {pname!r} must have the signature "
                f"PROCEDURE {pname}(VAR x: {td.name}) (exactly one VAR parameter of the type, no result)",
                proc.pos.line,
                proc.pos.col,
            )
        if pname in invariant_procs:
            raise SemanticError(
                f"procedure {pname!r} is already the invariant of {invariant_procs[pname].record_type.name}",
                link.line,
                td.pos.col,
            )
        if pd.consts or pd.types or pd.vars:
            raise SemanticError(
                f"invariant procedure {pname!r} must not have local declarations",
                proc.pos.line,
                proc.pos.col,
            )
        if pd.annotations:
            raise SemanticError(
                f"annotations are not supported on invariant procedure {pname!r}; "
                "write ASSERT statements in its body",
                proc.pos.line,
                proc.pos.col,
            )
        if not proc.body or not all(isinstance(stmt, Assert) for stmt in proc.body):
            raise SemanticError(
                f"invariant procedure {pname!r} of {td.name} "
                "must consist of top-level ASSERT statements only",
                proc.pos.line,
                proc.pos.col,
            )
        param = proc.params[0]
        predicates = DEFAULT_ROLE_SOURCE.type_invariant_predicates(proc.body, pname, proc.pos)
        allowed = {param.name} | set(globals_) | set(constants)
        for pred in predicates:
            _check_contract_expr(
                pred,
                allowed=allowed,
                local_names=set(),
                allow_old=False,
                allow_result=False,
                where=f"invariant of {record_type.name}",
                spec_functions=spec_functions,
            )
        inv = InvariantInfo(
            record_type=record_type,
            proc_name=pname,
            proc=proc,
            param_name=param.name,
            predicates=predicates,
            pos=proc.pos,
        )
        type_invariants[record_type] = inv
        invariant_procs[pname] = inv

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
        # Invariant procedures are definitions, not verified bodies: their
        # meaning is checked by the strengthening obligation for extensions.
        proc_order=[pd.name for pd in module.procs if pd.name not in invariant_procs],
        module_body=module_body,
        imports=module.imports,
        type_invariants=type_invariants,
        invariant_procs=invariant_procs,
        spec_functions=spec_functions,
        helper_procs=set(helper_stubs),
    )
    compute_effects(info)
    return info


__all__ = [
    "ConstValue",
    "VarInfo",
    "ParamInfo",
    "ProcInfo",
    "ModuleInfo",
    "SpecFunction",
    "const_eval",
    "BUILTIN_FUNCTIONS",
    "BUILTIN_PROCEDURES",
    "is_builtin_function",
    "is_builtin_procedure",
    "const_int",
    "resolve_type_expr",
    "split_annotation",
    "RawClause",
    "analyze_module",
    "compute_effects",
    "root_ident",
]
