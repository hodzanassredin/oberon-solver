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
    LoopAnnotation,
    FieldDecl,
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
    Deref,
    NilLit,
    ProcDecl,
    ProcTypeExpr,
    RealLit,
    SetLit,
    TypeGuard,
    VarDecl,
    Param,
    ConstDecl,
    TypeDecl,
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
    NIL_TYPE,
    REAL,
    SET,
    SET_BITS,
    STRING,
    PointerType,
    ProcType,
    UnsupportedType,
    ArrayType,
    Field as FieldInfo,
    PrimType,
    RecordType,
    Type,
    param_accepts,
)

RESERVED = {"INTEGER", "BOOLEAN", "CHAR", "ADDRESS", "BYTE", "LEN", "ASSERT", "SET", "REAL"}

# Predeclared function procedures supported in expressions (unless a module
# declares a procedure with the same name, which then shadows the builtin).
BUILTIN_FUNCTIONS = {"ABS", "ODD", "LSL", "ASR", "ROR", "ORD", "CHR", "LEN", "FLOOR", "FLT"}
# Predeclared proper procedures.
BUILTIN_PROCEDURES = {"INC", "DEC", "INCL", "EXCL", "NEW", "PACK", "UNPK"}
UNSUPPORTED_BUILTIN_PROCEDURES: dict[str, str] = {}
UNSUPPORTED_BUILTIN_FUNCTIONS: dict[str, str] = {}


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
    # int for INTEGER/CHAR, bool for BOOLEAN, the bit mask (0..2^32-1) for
    # SET, float for REAL.
    value: Union[int, bool, float]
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
    # Pointer heap: the procedure (or a callee) writes a field of a heap
    # object or allocates with NEW.
    writes_heap: bool = False
    # Imported procedure (declared in a stub; no body).
    is_imported: bool = False
    # Call of a procedure of an imported module without a stub: nothing is
    # known about its signature.
    opaque: bool = False
    # Nested procedures: the lifted name of the enclosing procedure and the
    # variables of the enclosing procedures visible here (by internal name).
    parent: Optional[str] = None
    outer: dict[str, "VarInfo"] = field(default_factory=dict)
    # Source name of the procedure (nested procedures are lifted as "P.N").
    source_name: str = ""
    # Exported top-level procedure (an entry point of the module).
    exported: bool = False
    # The procedure is used as a value (assigned to a procedure variable or
    # passed as a procedure-typed argument): it may be called from anywhere.
    escapes: bool = False

    @property
    def entry_point(self) -> bool:
        """Callable from outside the module (directly or through a procedure
        variable): assumes the module invariant on entry and re-establishes
        it on exit."""
        return (self.exported or self.escapes) and not self.is_imported and not self.is_module_body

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
    # Variables exported by imported modules ("M.v"); read-only here.
    imported_vars: dict[str, VarInfo] = field(default_factory=dict)
    # Import aliases without a stub: their procedures have unknown signatures.
    opaque_imports: set[str] = field(default_factory=set)
    # Procedures that use unsupported constructs (lenient analysis only):
    # name -> error message.
    unsupported: dict[str, str] = field(default_factory=dict)
    # Record types declared in imported modules (their fields may be changed
    # by imported procedures).
    imported_records: set[int] = field(default_factory=set)
    # Informational messages about stubs (dropped declarations, ...).
    stub_notes: list[str] = field(default_factory=list)
    # ``(*@ module invariant: P *)`` predicates over module variables.
    module_invariants: list[Expr] = field(default_factory=list)
    # ``(*@ global invariant: P *)``: holds at entry and exit of *every*
    # top-level procedure of the module (not only entry points), so it may
    # also be assumed after a call that is not inlined.
    global_invariants: list[Expr] = field(default_factory=list)
    # ``(*@ object invariant T: P *)``: P (over ``self``) holds for every
    # allocated object of pointer type T at entry and exit of every
    # procedure (see TCB.md, "Инварианты объектов").
    object_invariants: list["ObjectInvariant"] = field(default_factory=list)
    # (id(record), field) of record fields declared in this module without
    # an export mark: the only fields an object invariant may read.
    private_fields: set = field(default_factory=set)
    # ``(*@ ghost field T.f: O links: .. roots: .. *)``: ownership ghost
    # fields (see GhostOwner and TCB.md, "Владение").
    ghost_owners: list["GhostOwner"] = field(default_factory=list)

    @property
    def has_summary_invariants(self) -> bool:
        return bool(self.global_invariants or self.object_invariants)


@dataclass
class GhostOwner:
    """``(*@ ghost field Piece.owner: Text links: next, prev roots: trailer *)``.

    A ghost pointer field *field* of the records of pointer type *ptype*
    (the "owned" objects), holding an object of pointer type *owner* or
    NIL.  Program code cannot name it; NEW sets it to NIL, record
    assignment ``p^ := r`` leaves it unchanged.  It changes only by two
    automatic ghost updates (verifier.py, ``_ghost_claims``):

    * link claim: ``a.l := v`` for a link field l: if a is owned and v is a
      non-NIL unowned object, v gets a's owner;
    * root claim: ``X.r := v`` (X of type *owner*, r a root field): if v is
      non-NIL and unowned, v gets owner X; then each unowned non-NIL
      ``v.l`` (l a link field) gets owner X too (one step).

    Ghost state never influences the program, so any update rule is sound;
    the rule only decides which object invariants over ``owner`` can be
    proved."""

    type_name: str
    ptype: PointerType
    record: RecordType
    field: str
    owner_name: str
    owner: PointerType
    links: tuple[str, ...]
    roots: tuple[str, ...]
    pos: Pos


_GHOST_RE = re.compile(
    r"\s*ghost\s+field\s+([A-Za-z][A-Za-z0-9_]*)\.([A-Za-z][A-Za-z0-9_]*)\s*:\s*([A-Za-z][A-Za-z0-9_]*)"
    r"((?:\s+(?:links|roots)\s*:\s*[A-Za-z][A-Za-z0-9_]*(?:\s*,\s*[A-Za-z][A-Za-z0-9_]*)*)*)\s*\Z",
    re.DOTALL,
)


def _ghost_record_expr(module: Module, tname: str):
    """The RECORD expression of pointer type *tname* of *module*."""
    decls = {td.name: td for td in module.types}
    td = decls.get(tname)
    if td is None or not isinstance(td.type_expr, PointerTypeExpr):
        return None
    target = td.type_expr.target
    if isinstance(target, NamedTypeExpr):
        rd = decls.get(target.name)
        target = rd.type_expr if rd is not None else None
    return target if isinstance(target, RecordTypeExpr) else None


def _inject_ghost_fields(module: Module) -> list[tuple]:
    """Add the ghost fields declared by ``(*@ ghost field T.f: O ... *)``
    blocks to the record declarations (not exported, so only this module's
    specifications see them).  Returns (type, field, owner, links, roots,
    pos) per declaration; the blocks are removed."""
    out: list[tuple] = []
    kept: list[AnnotationBlock] = []
    for block in module.annotations:
        m = _GHOST_RE.match(block.content)
        if m is None:
            if re.match(r"\s*ghost\s+field\b", block.content):
                raise SemanticError("malformed ghost field declaration (expected "
                                    "'ghost field T.f: O links: l1, l2 roots: r1')", block.line, block.col)
            kept.append(block)
            continue
        tname, fname, oname, rest = m.group(1), m.group(2), m.group(3), m.group(4)
        links: list[str] = []
        roots: list[str] = []
        for kind, names in re.findall(r"(links|roots)\s*:\s*([A-Za-z0-9_,\s]+?)(?=\s+(?:links|roots)\s*:|\s*\Z)", rest):
            (links if kind == "links" else roots).extend(n.strip() for n in names.split(",") if n.strip())
        rexpr = _ghost_record_expr(module, tname)
        if rexpr is None:
            raise SemanticError(f"ghost field: {tname!r} is not a pointer-to-record type of this module",
                                block.line, block.col)
        if any(fd.name == fname for fd in rexpr.fields):
            raise SemanticError(f"ghost field {tname}.{fname}: the record already has a field {fname!r}",
                                block.line, block.col)
        # Program code must not name the ghost field (it does not exist for
        # the compiler); a source that does is rejected.
        # The owner type may be declared after the record: move its pointer
        # declaration (whose target may be a forward reference) in front.
        order = [td.name for td in module.types]
        odecl = next((td for td in module.types if td.name == oname), None)
        if odecl is not None and isinstance(odecl.type_expr, PointerTypeExpr):
            first = min(i for i, td in enumerate(module.types)
                        if td.name == tname or td.type_expr is rexpr)
            if order.index(oname) > first:
                module.types.remove(odecl)
                module.types.insert(first, odecl)
        rexpr.fields.append(FieldDecl(fname, NamedTypeExpr(oname, Pos(block.line, block.col)),
                                      Pos(block.line, block.col), exported=False))
        out.append((tname, fname, oname, tuple(links), tuple(roots), Pos(block.line, block.col)))
    module.annotations = kept
    if out:
        names = {o[1] for o in out}
        stack: list = [module.procs, module.body]
        seen: set = set()
        while stack:
            n = stack.pop()
            if isinstance(n, (list, tuple)):
                stack.extend(n)
                continue
            if not hasattr(n, "__dataclass_fields__") or isinstance(n, type) or id(n) in seen:
                continue
            seen.add(id(n))
            if isinstance(n, (AnnotationBlock, LoopAnnotation)):
                continue  # specifications may name it
            if isinstance(n, Field) and n.name in names:
                raise SemanticError(f"ghost field {n.name!r} is used by program code", n.pos.line, n.pos.col)
            for f in n.__dataclass_fields__:
                stack.append(getattr(n, f, None))
    return out


def _resolve_ghost_owners(specs: list[tuple], types: dict) -> list[GhostOwner]:
    out: list[GhostOwner] = []
    for tname, fname, oname, links, roots, pos in specs:
        ptype = types.get(tname)
        owner = types.get(oname)
        if not isinstance(owner, PointerType) or owner.target is None:
            raise SemanticError(f"ghost field {tname}.{fname}: owner {oname!r} is not a pointer-to-record type "
                                "of this module", pos.line, pos.col)
        assert isinstance(ptype, PointerType) and ptype.target is not None
        rec = ptype.target
        for l in links:
            fld = rec.field(l)
            if fld is None or not isinstance(fld.type, PointerType) or fld.type.target is not rec:
                raise SemanticError(f"ghost field {tname}.{fname}: link {l!r} is not a field of type {tname}",
                                    pos.line, pos.col)
        for r in roots:
            fld = owner.target.field(r)
            if fld is None or not isinstance(fld.type, PointerType) or fld.type.target is not rec:
                raise SemanticError(f"ghost field {tname}.{fname}: root {r!r} is not a field of {oname} of type {tname}",
                                    pos.line, pos.col)
        out.append(GhostOwner(tname, ptype, rec, fname, oname, owner, links, roots, pos))
    return out


@dataclass
class ObjectInvariant:
    type_name: str
    ptype: PointerType
    expr: Expr
    pos: Pos
    client_allocatable: bool = True


_OBJINV_RE = re.compile(r"\s*object\s+invariant\s+([A-Za-z][A-Za-z0-9_]*)\s*:(.*)\Z", re.IGNORECASE | re.DOTALL)


def _private_fields(module: Module, types: dict) -> set:
    """(id(record), name) of the non-exported fields of this module's
    record types (named records and records of named pointer types)."""
    out: set = set()
    for td in module.types:
        texpr = td.type_expr if hasattr(td, "type_expr") else getattr(td, "texpr", None)
        rec = types.get(td.name)
        if isinstance(texpr, PointerTypeExpr):
            texpr = texpr.target
            rec = rec.target if isinstance(rec, PointerType) else None
        if isinstance(texpr, RecordTypeExpr) and isinstance(rec, RecordType):
            for fd in texpr.fields:
                if not fd.exported:
                    out.add((id(rec), fd.name))
    return out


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


def _set_mask(lo: int, hi: int, expr: Expr) -> int:
    if not (0 <= lo <= SET_BITS - 1 and 0 <= hi <= SET_BITS - 1):
        raise SemanticError(f"set element out of range 0..{SET_BITS - 1}", expr.pos.line, expr.pos.col)
    mask = 0
    for k in range(lo, hi + 1):
        mask |= 1 << k
    return mask


def const_eval(expr: Expr, constants: dict[str, ConstValue]) -> ConstValue:
    if isinstance(expr, IntLit):
        return ConstValue(expr.value, INT)
    if isinstance(expr, RealLit):
        return ConstValue(float(expr.text), REAL)
    if isinstance(expr, SetLit):
        mask = 0
        for first, last in expr.elements:
            lo = const_int(first, constants, "set element")
            hi = lo if last is None else const_int(last, constants, "set element")
            mask |= _set_mask(lo, hi, first)
        return ConstValue(mask, SET)
    if isinstance(expr, CharLit):
        return ConstValue(expr.value, CHAR)
    if isinstance(expr, StrLit):
        if len(expr.value) == 1 and ord(expr.value) <= CHAR_MAX:
            return ConstValue(ord(expr.value), CHAR)
        return ConstValue(expr.value, STRING)  # type: ignore[arg-type]
    if isinstance(expr, BoolLit):
        return ConstValue(expr.value, BOOL)
    if isinstance(expr, Ident):
        if expr.name in constants:
            return constants[expr.name]
        raise SemanticError(f"unknown constant {expr.name!r}", expr.pos.line, expr.pos.col)
    if isinstance(expr, UnOp):
        inner = const_eval(expr.operand, constants)
        if expr.op == "-":
            if inner.type.kind == "real":
                return ConstValue(-float(inner.value), REAL)
            if inner.type.kind == "set":
                return ConstValue((~int(inner.value)) & 0xFFFFFFFF, SET)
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
        if op in {"+", "-", "*", "/"} and left.type.kind == "set" and right.type.kind == "set":
            a, b = int(left.value), int(right.value)
            val = {"+": a | b, "-": a & ~b, "*": a & b, "/": a ^ b}[op]
            return ConstValue(val & 0xFFFFFFFF, SET)
        if op in {"+", "-", "*", "/"} and left.type.kind == "real" and right.type.kind == "real":
            x, y = float(left.value), float(right.value)
            if op == "/" and y == 0.0:
                raise SemanticError("REAL constant division by zero", expr.pos.line, expr.pos.col)
            return ConstValue({"+": x + y, "-": x - y, "*": x * y, "/": (x / y) if op == "/" else 0.0}[op], REAL)
        if op == "IN" and left.type.kind == "int" and right.type.kind == "set":
            k = int(left.value)
            if not 0 <= k < SET_BITS:
                raise SemanticError("set element out of range", expr.pos.line, expr.pos.col)
            return ConstValue(bool((int(right.value) >> k) & 1), BOOL)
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
            if left.type.kind != right.type.kind or left.type.kind not in {"int", "char", "real"}:
                raise SemanticError(f"operator {op!r} requires INTEGER or CHAR operands", expr.pos.line, expr.pos.col)
            a, b = left.value, right.value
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
        if isinstance(expr.callee, Ident) and expr.callee.name in {"ORD", "CHR", "ABS", "ODD", "FLT", "FLOOR"} and len(expr.args) == 1:
            arg = const_eval(expr.args[0], constants)
            name = expr.callee.name
            if name == "ORD":
                if arg.type.kind == "bool":
                    return ConstValue(1 if arg.value else 0, INT)
                if arg.type.kind == "set":
                    v = int(arg.value)
                    return ConstValue(v - (1 << 32) if v >= 1 << 31 else v, INT)
                return ConstValue(int(arg.value), INT)
            if name == "FLT" and arg.type.kind == "int":
                return ConstValue(float(arg.value), REAL)
            if name == "FLOOR" and arg.type.kind == "real":
                import math

                return ConstValue(int(math.floor(float(arg.value))), INT)
            if name == "ABS" and arg.type.kind == "real":
                return ConstValue(abs(float(arg.value)), REAL)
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
    pending: Optional[list] = None,
) -> Type:
    """Resolve a type expression.

    *pending* collects pointer types whose base type is not declared yet
    (``POINTER TO T`` may refer to a record declared later in the same TYPE
    section); the caller resolves them with :func:`resolve_pending_pointers`.
    """
    if isinstance(texpr, NamedTypeExpr):
        if texpr.name in types:
            found = types[texpr.name]
            if isinstance(found, UnsupportedType):
                raise SemanticError(
                    f"type {texpr.name} is not supported: {found.reason}", texpr.pos.line, texpr.pos.col
                )
            return found
        if texpr.name == "INTEGER":
            return INT
        if texpr.name == "BOOLEAN":
            return BOOL
        if texpr.name == "CHAR":
            return CHAR
        if texpr.name == "SET":
            return SET
        if texpr.name in {"REAL", "LONGREAL"}:
            return REAL
        if texpr.name == "LONGINT":
            # Project Oberon's compiler (ORB) enters LONGINT as a synonym of INTEGER.
            return INT
        if texpr.name in {"ADDRESS", "BYTE"}:
            # Phase-4 prototype: addresses and bytes are represented as
            # mathematical integers, one memory cell per address.
            return INT
        raise SemanticError(f"unknown type {texpr.name!r}", texpr.pos.line, texpr.pos.col)

    if isinstance(texpr, ProcTypeExpr):
        params: list[ParamInfo] = []
        seen: set[str] = set()
        for prm in texpr.params:
            if prm.name in seen:
                raise SemanticError(f"duplicate formal parameter {prm.name!r}", prm.pos.line, prm.pos.col)
            seen.add(prm.name)
            ptype = resolve_type_expr(
                prm.type_expr, types, constants, allow_open=True, owner_name=f"{owner_name}.{prm.name}", pending=pending
            )
            if isinstance(ptype, UnsupportedType):
                raise SemanticError(f"unsupported parameter type: {ptype.reason}", prm.pos.line, prm.pos.col)
            params.append(ParamInfo(prm.name, ptype, prm.by_var, prm.pos))
        ret = None
        if texpr.return_type is not None:
            ret = resolve_type_expr(
                texpr.return_type, types, constants, allow_open=False, owner_name=f"{owner_name}.result", pending=pending
            )
        name = owner_name if owner_name and "." not in owner_name and " " not in owner_name else "PROCEDURE"
        return ProcType(name, params, ret)

    if isinstance(texpr, ArrayTypeExpr):
        if len(texpr.lengths) > 1:
            # ARRAY m, n OF T  =  ARRAY m OF ARRAY n OF T
            inner = ArrayTypeExpr(texpr.lengths[1:], texpr.elem, texpr.pos)
            outer = ArrayTypeExpr(texpr.lengths[:1], inner, texpr.pos)
            return resolve_type_expr(
                outer, types, constants, allow_open=allow_open, owner_name=owner_name, pending=pending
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
        elem = resolve_type_expr(
            texpr.elem, types, constants, allow_open=allow_open, owner_name=owner_name, pending=pending
        )
        if isinstance(elem, ArrayType) and elem.length is None:
            raise SemanticError(
                "open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported",
                texpr.elem.pos.line,
                texpr.elem.pos.col,
            )
        if not isinstance(elem, (PrimType, PointerType, ArrayType, RecordType)):
            raise SemanticError(
                "arrays of this element type are not supported",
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
            if isinstance(base, PointerType) and base.target is not None:
                base = base.target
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
            try:
                ftype = resolve_type_expr(
                    fd.type_expr, types, constants, allow_open=False, owner_name=f"{name}.{fd.name}", pending=pending
                )
            except SemanticError as exc:
                if not LENIENT_FIELDS[0]:
                    raise
                # Lenient analysis: the field exists but any access to it
                # is rejected (RecordType.field raises).
                ftype = UnsupportedType(f"{name}.{fd.name}", exc.message)
            if isinstance(ftype, ArrayType) and ftype.length is None:
                raise SemanticError("record fields cannot be open arrays", fd.pos.line, fd.pos.col)
            fields.append(FieldInfo(fd.name, ftype))
        return RecordType(name, tuple(fields), base_type)

    if isinstance(texpr, PointerTypeExpr):
        ptr = PointerType(owner_name or f"POINTER at {texpr.pos}")
        target = texpr.target
        if isinstance(target, NamedTypeExpr) and target.name not in types:
            if pending is None:
                raise SemanticError(f"unknown pointer base type {target.name!r}", target.pos.line, target.pos.col)
            pending.append((ptr, target))
            return ptr
        resolved = resolve_type_expr(
            target, types, constants, allow_open=False, owner_name=f"{owner_name}^" if owner_name else "", pending=pending
        )
        if isinstance(resolved, PointerType):
            raise SemanticError("pointer to pointer is not Oberon-07", texpr.pos.line, texpr.pos.col)
        if not isinstance(resolved, RecordType):
            raise SemanticError(
                "only pointers to records are supported (Oberon-07 pointer base types are records)",
                texpr.pos.line,
                texpr.pos.col,
            )
        ptr.target = resolved
        return ptr

    raise SemanticError("unsupported type expression", texpr.pos.line, texpr.pos.col)


def resolve_pending_pointers(pending: list, types: dict[str, Type]) -> None:
    """Fill in the base types of forward-declared pointer types."""
    for ptr, target in pending:
        resolved = types.get(target.name)
        if resolved is None:
            raise SemanticError(f"unknown pointer base type {target.name!r}", target.pos.line, target.pos.col)
        if isinstance(resolved, PointerType) or not isinstance(resolved, RecordType):
            raise SemanticError(
                "only pointers to records are supported (Oberon-07 pointer base types are records)",
                target.pos.line,
                target.pos.col,
            )
        ptr.target = resolved
    pending.clear()


# Lenient analysis (--keep-going, stubs): record fields of unsupported type
# are kept as UnsupportedType placeholders instead of rejecting the record.
LENIENT_FIELDS = [False]


def resolve_type_section(
    decls: list[TypeDecl],
    types: dict[str, Type],
    constants: dict[str, ConstValue],
    *,
    prefix: str = "",
    on_error=None,
) -> None:
    """Resolve a TYPE section in place (forward pointer bases allowed).

    *prefix* is prepended to record/pointer names (for unique names of local
    and imported types).  *on_error(decl, exc)*, if given, is called instead
    of raising for a declaration that cannot be resolved (stubs).
    """
    pending: list = []
    for td in decls:
        try:
            types[td.name] = resolve_type_expr(
                td.type_expr, types, constants, allow_open=False, owner_name=prefix + td.name, pending=pending
            )
        except SemanticError as exc:
            if on_error is None:
                raise
            on_error(td, exc)
    unresolved = []
    for ptr, target in pending:
        try:
            resolve_pending_pointers([(ptr, target)], types)
        except SemanticError as exc:
            if on_error is None:
                raise
            unresolved.append(ptr)
    if unresolved:
        for name in [n for n, t in types.items() if any(t is u for u in unresolved)]:
            types[name] = UnsupportedType(name, "pointer base type cannot be resolved")


# ---------------------------------------------------------------------------
# Contract annotations
# ---------------------------------------------------------------------------

_CLAUSE_RE = re.compile(
    r"^(module\s+invariant|global\s+invariant|requires|ensures|variant|decreases|modifies|reads|invariant|function|definition|axiom|lemma)\s*:\s*(.*)$",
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
            current = RawClause(" ".join(match.group(1).lower().split()), match.group(2).strip(), line_no)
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
        if isinstance(expr, (IntLit, BoolLit, CharLit, StrLit, NilLit, RealLit)):
            return
        if isinstance(expr, (Deref, TypeGuard)):
            rec(expr.base, in_old, bound_names)
            return
        if isinstance(expr, SetLit):
            for lo, hi in expr.elements:
                rec(lo, in_old, bound_names)
                if hi is not None:
                    rec(hi, in_old, bound_names)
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
            if (
                isinstance(expr.callee, Ident)
                and expr.callee.name in ("Reach", "ListLen")
                and expr.callee.name not in spec_names
            ):
                # Ghost list-segment functions: Reach(x, y, field).
                if len(expr.args) != 3 or not isinstance(expr.args[2], Ident):
                    raise SemanticError(
                        f"{expr.callee.name} expects (x, y, field): two pointers and a pointer field name",
                        expr.pos.line,
                        expr.pos.col,
                    )
                rec(expr.args[0], in_old, bound_names)
                rec(expr.args[1], in_old, bound_names)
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

def _attach_layer_contracts(module: Module) -> None:
    """Move ``(*@ procedure Name ... *)`` blocks of an annotation layer to
    the declaration of procedure Name (top level or nested)."""
    kept: list[AnnotationBlock] = []

    def find(decls, name):
        for pd in decls:
            if pd.name == name:
                return pd
            hit = find(pd.nested, name)
            if hit is not None:
                return hit
        return None

    for block in module.annotations:
        if block.target is None or "." in block.target:
            # Contracts of imported procedures (``M.P``) are attached when
            # the interface is loaded.
            kept.append(block)
            continue
        pd = find(module.procs, block.target)
        if pd is None:
            raise SemanticError(f"annotation layer: no procedure {block.target!r}", block.line, block.col)
        pd.annotations.append(block)
    module.annotations = kept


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
    rename: Optional[dict[str, str]] = None,
) -> Contract:
    requires: list[Expr] = []
    ensures: list[Expr] = []
    summary: list[Expr] = []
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
            if rename:
                from .scopes import rename_expr

                rename_expr(expr, rename)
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
                if block.target is not None:
                    summary.append(expr)
    return Contract(requires=requires, ensures=ensures, summary_ensures=summary)


# ---------------------------------------------------------------------------
# Effects: which module-level variables can a procedure modify?
# ---------------------------------------------------------------------------


def root_ident(expr: Expr) -> Optional[Ident]:
    while isinstance(expr, (Field, Index, Deref, TypeGuard)):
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
    elif isinstance(expr, (Field, Deref, TypeGuard)):
        yield from _iter_expr_calls(expr.base)
    elif isinstance(expr, SetLit):
        for first, last in expr.elements:
            yield from _iter_expr_calls(first)
            if last is not None:
                yield from _iter_expr_calls(last)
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


def resolve_proc_name(module: "ModuleInfo", name: str, pos: Pos) -> ProcInfo:
    """Look up a procedure by (internal or qualified) name; a procedure of an
    imported module without a stub gets an opaque descriptor."""
    proc = module.procs.get(name)
    if proc is not None:
        return proc
    alias = name.split(".", 1)[0] if "." in name else None
    if alias is not None and alias in module.opaque_imports:
        return ProcInfo(
            name=name,
            params=[],
            return_type=None,
            consts={},
            types={},
            locals={},
            body=[],
            contract=Contract(),
            pos=pos,
            is_imported=True,
            opaque=True,
            source_name=name,
        )
    skipped = getattr(module, "unsupported", {}) or {}
    if name in skipped:
        raise SemanticError(f"calls {name}, which was skipped: {skipped[name]}", pos.line, pos.col)
    raise SemanticError(f"undefined procedure {name!r}", pos.line, pos.col)


def _resolve_statement_callee(module: ModuleInfo, callee: Expr, pos: Pos) -> ProcInfo:
    if isinstance(callee, Ident):
        return resolve_proc_name(module, callee.name, pos)
    if isinstance(callee, Field):
        raise SemanticError(
            f"call of {callee.name!r} through a field designator is not supported: Oberon-07 has no "
            "type-bound procedures, and procedure variables are not supported",
            pos.line,
            pos.col,
        )
    raise SemanticError("invalid procedure call", pos.line, pos.col)


def variable_type(module: "ModuleInfo", proc: Optional[ProcInfo], name: str) -> Optional[Type]:
    if proc is not None:
        if name in proc.locals:
            return proc.locals[name].type
        for prm in proc.params:
            if prm.name == name:
                return prm.type
        if name in proc.outer:
            return proc.outer[name].type
    if name in module.globals:
        return module.globals[name].type
    if name in module.imported_vars:
        return module.imported_vars[name].type
    return None


def designator_type(module: "ModuleInfo", proc: Optional[ProcInfo], expr: Expr) -> Optional[Type]:
    """Static type of a designator, or None if it cannot be determined."""
    if isinstance(expr, Ident):
        return variable_type(module, proc, expr.name)
    if isinstance(expr, Field):
        base = designator_type(module, proc, expr.base)
        if isinstance(base, PointerType):
            base = base.target
        if isinstance(base, RecordType):
            fld = base.field(expr.name)
            return fld.type if fld is not None else None
        return None
    if isinstance(expr, Index):
        base = designator_type(module, proc, expr.base)
        return base.elem if isinstance(base, ArrayType) else None
    if isinstance(expr, Deref):
        base = designator_type(module, proc, expr.base)
        return base.target if isinstance(base, PointerType) else None
    if isinstance(expr, TypeGuard):
        types = proc.types if proc is not None else module.types
        return types.get(expr.type_name)
    return None


def designator_on_heap(module: "ModuleInfo", proc: Optional[ProcInfo], expr: Expr) -> bool:
    """Whether the designator may denote (part of) a heap object.
    Conservative: True when a type on the path is unknown."""
    if isinstance(expr, Ident):
        return False
    if isinstance(expr, Deref):
        return True
    if isinstance(expr, Field):
        base = designator_type(module, proc, expr.base)
        if base is None or isinstance(base, PointerType):
            return True
        return designator_on_heap(module, proc, expr.base)
    if isinstance(expr, (Index, TypeGuard)):
        return designator_on_heap(module, proc, expr.base)
    return True


_VAR_BUILTINS = {"INC", "DEC", "INCL", "EXCL", "NEW", "PACK", "UNPK"}


def compute_effects(module: ModuleInfo, *, lenient: bool = False) -> None:
    """Modified module variables (incl. variables of enclosing procedures
    and of imported modules), SYSTEM memory and heap writes, transitively."""
    own = [name for name, p in module.procs.items() if not p.is_imported]
    direct: dict[str, set[str]] = {name: set() for name in own}
    edges: dict[str, set[str]] = {name: set() for name in own}
    var_global_actuals: dict[str, set[str]] = {name: set() for name in own}
    direct_memory: set[str] = set()
    direct_heap: set[str] = set()
    imported_names = set(module.imported_vars)

    def shared(pname: str) -> set[str]:
        return set(module.globals) | set(module.procs[pname].outer)

    # Procedures used as values (assigned, passed, compared): they may be
    # called through procedure variables from anywhere.
    from .scopes import visit_stmt_exprs

    escaping: set[str] = set()

    def scan_escapes(stmts, proc: Optional[ProcInfo]) -> None:
        callee_ids: set[int] = set()

        def callees(e) -> None:
            if isinstance(e, CallExpr):
                callee_ids.add(id(e.callee))

        visit_stmt_exprs(stmts, callees)
        for st in _iter_stmts(stmts):
            if isinstance(st, CallStmt):
                callee_ids.add(id(st.callee))

        def mark(e) -> None:
            if (
                isinstance(e, Ident)
                and id(e) not in callee_ids
                and e.name in module.procs
                and not module.procs[e.name].is_imported
                and variable_type(module, proc, e.name) is None
            ):
                escaping.add(e.name)

        visit_stmt_exprs(stmts, mark)

    for pname in own:
        scan_escapes(module.procs[pname].body, module.procs[pname])
    scan_escapes(module.module_body.body, None)
    for pname in escaping:
        module.procs[pname].escapes = True

    def indirect_type(pname: str, callee: Expr) -> Optional[ProcType]:
        proc = module.procs[pname]
        if isinstance(callee, Ident):
            t = variable_type(module, proc, callee.name)
        elif isinstance(callee, (Field, Index, Deref, TypeGuard)):
            if isinstance(callee, Field) and isinstance(callee.base, Ident) and callee.base.name == "SYSTEM":
                return None
            t = designator_type(module, proc, callee)
        else:
            return None
        return t if isinstance(t, ProcType) else None

    def note_indirect(pname: str, ptype: ProcType, args: list[Expr], pos: Pos) -> None:
        if len(args) != len(ptype.params):
            raise SemanticError(
                f"procedure of type {ptype.name} expects {len(ptype.params)} argument(s), got {len(args)}",
                pos.line,
                pos.col,
            )
        edges[pname] |= {n for n in escaping if module.procs[n].parent is None}
        direct[pname] |= imported_names
        direct_heap.add(pname)
        for formal, actual in zip(ptype.params, args):
            if formal.by_var:
                if root_ident(actual) is None:
                    raise SemanticError("a VAR argument must be a variable designator", actual.pos.line, actual.pos.col)
                note_write(pname, actual)

    def note_write(pname: str, target: Expr) -> None:
        root = root_ident(target)
        on_heap = designator_on_heap(module, module.procs[pname], target)
        if root is not None and root.name in shared(pname) and not on_heap:
            direct[pname].add(root.name)
        if root is not None and root.name in imported_names and not on_heap:
            raise SemanticError(
                f"imported variable {root.name!r} is read-only", target.pos.line, target.pos.col
            )
        if on_heap:
            direct_heap.add(pname)

    def note_call(pname: str, callee: ProcInfo, args: list[Expr], pos: Pos) -> None:
        if callee.opaque:
            # Unknown signature: every designator argument may be a VAR.
            for actual in args:
                root = root_ident(actual)
                if root is not None:
                    try:
                        note_write(pname, actual)
                    except SemanticError:
                        pass
            direct[pname] |= imported_names
            direct_heap.add(pname)
            return
        if len(args) != len(callee.params):
            raise SemanticError(
                f"procedure {callee.name!r} expects {len(callee.params)} argument(s), got {len(args)}",
                pos.line,
                pos.col,
            )
        if callee.is_imported:
            direct[pname] |= imported_names
            direct_heap.add(pname)
        else:
            edges[pname].add(callee.name)
        for formal, actual in zip(callee.params, args):
            if formal.by_var:
                root = root_ident(actual)
                if root is None:
                    raise SemanticError(
                        "a VAR argument must be a variable designator",
                        actual.pos.line,
                        actual.pos.col,
                    )
                if root.name in shared(pname) and not designator_on_heap(module, module.procs[pname], actual):
                    var_global_actuals[pname].add(root.name)
                if root.name in imported_names and not designator_on_heap(module, module.procs[pname], actual):
                    raise SemanticError(
                        f"imported variable {root.name!r} is read-only", actual.pos.line, actual.pos.col
                    )
                if designator_on_heap(module, module.procs[pname], actual):
                    direct_heap.add(pname)

    def visit_expression(owner: str, expr: Expr) -> None:
        for call in _iter_expr_calls(expr):
            if (
                isinstance(call.callee, Field)
                and isinstance(call.callee.base, Ident)
                and call.callee.base.name == "SYSTEM"
            ):
                continue
            ptype = indirect_type(owner, call.callee)
            if ptype is not None:
                if ptype.return_type is None:
                    raise SemanticError("a proper procedure cannot be called in an expression", call.pos.line, call.pos.col)
                note_indirect(owner, ptype, call.args, call.pos)
                continue
            if isinstance(call.callee, Ident):
                name = call.callee.name
                if is_builtin_function(name, module.procs):
                    continue
                if name in module.spec_functions:
                    continue
                if variable_type(module, module.procs[owner], name) is not None:
                    continue  # type guard v(T)
                callee = module.procs.get(name)
                if callee is None:
                    resolve_proc_name(module, name, call.pos)  # explains skipped callees
                    raise SemanticError(f"undefined function {name!r}", call.pos.line, call.pos.col)
                if callee.return_type is None:
                    raise SemanticError(
                        f"procedure {name!r} has no return value and cannot be used in an expression",
                        call.pos.line,
                        call.pos.col,
                    )
                note_call(owner, callee, call.args, call.pos)
                continue
            raise SemanticError(
                "calls through procedure variables or fields are not supported",
                call.pos.line,
                call.pos.col,
            )

    def visit_proc(pname: str, proc: ProcInfo) -> None:
        for stmt in _iter_stmts(proc.body):
            if isinstance(stmt, Assign):
                note_write(pname, stmt.target)
                visit_expression(pname, stmt.target)
                visit_expression(pname, stmt.value)
            elif isinstance(stmt, CallStmt):
                if isinstance(stmt.callee, Ident) and is_builtin_procedure(stmt.callee.name, module.procs):
                    name = stmt.callee.name
                    if not stmt.args:
                        raise SemanticError(f"{name} expects arguments", stmt.pos.line, stmt.pos.col)
                    written = stmt.args[:2] if name == "UNPK" else stmt.args[:1]
                    for target in written:
                        if root_ident(target) is None:
                            raise SemanticError(
                                f"the first argument of {name} must be a variable",
                                target.pos.line,
                                target.pos.col,
                            )
                        note_write(pname, target)
                    if name == "NEW":
                        direct_heap.add(pname)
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
                        note_write(pname, stmt.args[1])
                    for arg in stmt.args:
                        visit_expression(pname, arg)
                    continue
                ptype = indirect_type(pname, stmt.callee)
                if ptype is not None:
                    note_indirect(pname, ptype, stmt.args, stmt.pos)
                    for actual in stmt.args:
                        visit_expression(pname, actual)
                    continue
                callee = _resolve_statement_callee(module, stmt.callee, stmt.pos)
                note_call(pname, callee, stmt.args, stmt.pos)
                for actual in stmt.args:
                    visit_expression(pname, actual)
            elif isinstance(stmt, Assert):
                visit_expression(pname, stmt.cond)
            elif isinstance(stmt, If):
                for cond, _ in stmt.branches:
                    visit_expression(pname, cond)
            elif isinstance(stmt, While):
                visit_expression(pname, stmt.cond)
            elif isinstance(stmt, Case):
                visit_expression(pname, stmt.expr)
            elif isinstance(stmt, For):
                note_write(pname, stmt.var)
                visit_expression(pname, stmt.start)
                visit_expression(pname, stmt.end)
                if stmt.step is not None:
                    visit_expression(pname, stmt.step)
            elif isinstance(stmt, Repeat):
                visit_expression(pname, stmt.cond)
            elif isinstance(stmt, Return):
                if stmt.value is not None:
                    visit_expression(pname, stmt.value)

    for pname in list(own):
        try:
            visit_proc(pname, module.procs[pname])
        except SemanticError as exc:
            if not lenient:
                raise
            module.unsupported[pname] = exc.message
            del module.procs[pname]
            own.remove(pname)
            if pname in module.proc_order:
                module.proc_order.remove(pname)
    for pname in own:
        edges[pname] = {c for c in edges[pname] if c in module.procs}

    modified = {name: set(direct[name]) | set(var_global_actuals[name]) for name in own}
    changed = True
    while changed:
        changed = False
        for pname in own:
            for callee_name in edges[pname]:
                new = modified[callee_name] - modified[pname]
                if new:
                    modified[pname] |= new
                    changed = True
    for pname in own:
        module.procs[pname].modified_globals = modified[pname]

    def closure(seed: set[str]) -> set[str]:
        result = set(seed)
        changed = True
        while changed:
            changed = False
            for pname in own:
                if pname not in result and any(c in result for c in edges[pname]):
                    result.add(pname)
                    changed = True
        return result

    memory_writers = closure(direct_memory)
    heap_writers = closure(direct_heap)
    for pname in own:
        module.procs[pname].writes_memory = pname in memory_writers
        module.procs[pname].writes_heap = pname in heap_writers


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
        if isinstance(a.elem, RecordType) or isinstance(b.elem, RecordType):
            return a.elem is b.elem and a.length == b.length
        return a.elem.kind == b.elem.kind and a.length == b.length
    return a is b


def _spec_comparable(a: Type, b: Type) -> bool:
    if isinstance(a, PrimType) and isinstance(b, PrimType):
        return a.kind == b.kind
    if isinstance(a, ArrayType) and isinstance(b, ArrayType):
        if isinstance(a.elem, RecordType) or isinstance(b.elem, RecordType):
            return False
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


def _find_helper_procedures(
    module: Module, procs: dict[str, ProcInfo], *, asserts_make_helpers: bool = True
) -> set[str]:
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
    for pd in module.procs if asserts_make_helpers else []:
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


def analyze_module(
    module: Module,
    filename: str = "<input>",
    *,
    stub_dirs: Optional[list[str]] = None,
    stub_loader=None,
    lenient: bool = False,
    asserts_make_helpers: bool = True,
) -> ModuleInfo:
    saved = LENIENT_FIELDS[0]
    LENIENT_FIELDS[0] = lenient
    try:
        return _analyze_module(
            module,
            filename,
            stub_dirs=stub_dirs,
            stub_loader=stub_loader,
            lenient=lenient,
            asserts_make_helpers=asserts_make_helpers,
        )
    finally:
        LENIENT_FIELDS[0] = saved


def _analyze_module(
    module: Module,
    filename: str = "<input>",
    *,
    stub_dirs: Optional[list[str]] = None,
    stub_loader=None,
    lenient: bool = False,
    asserts_make_helpers: bool = True,
) -> ModuleInfo:
    """Resolve declarations, contracts and effects of *module*.

    *stub_dirs* / *stub_loader*: where interfaces of imported modules are
    found (see :mod:`oberon_verifier.stubs`).  With *lenient*, a procedure
    that uses an unsupported construct is recorded in
    ``ModuleInfo.unsupported`` instead of failing the whole module.
    *asserts_make_helpers*: a function procedure called in an ASSERT is a
    specification helper (contract mode); safety mode passes False, since
    there every ASSERT is just a runtime check.
    """
    import copy

    from .scopes import lift_procedures, rename_expr
    from .stubs import StubLoader

    module = copy.deepcopy(module)
    if module.is_definition:
        raise SemanticError("a DEFINITION module is an interface; pass it with --stubs", module.pos.line, module.pos.col)
    loader = stub_loader if stub_loader is not None else StubLoader(stub_dirs)
    system_available = "SYSTEM" in module.imports
    unsupported: dict[str, str] = {}
    _attach_layer_contracts(module)
    ghost_specs = _inject_ghost_fields(module)

    constants: dict[str, ConstValue] = {}
    types: dict[str, Type] = {}
    imported_vars: dict[str, VarInfo] = {}
    imported_procs: dict[str, ProcInfo] = {}
    opaque_imports: set[str] = set()
    stub_notes: list[str] = []
    import_map = module.import_map or {name: name for name in module.imports}
    for alias in module.imports:
        real = import_map.get(alias, alias)
        if real == "SYSTEM":
            continue
        try:
            stub = loader.load(real)
        except SemanticError as exc:
            if not lenient:
                raise
            # Lenient: an interface we cannot read is treated like a missing
            # one (every use is opaque).
            stub_notes.append(f"import {real} treated as opaque: {exc.message}")
            stub = None
        if stub is None:
            opaque_imports.add(alias)
            continue
        for k, v in stub.constants.items():
            constants[f"{alias}.{k}"] = v
        for k, v in stub.types.items():
            types[f"{alias}.{k}"] = v
        for k, v in stub.vars.items():
            imported_vars[f"{alias}.{k}"] = VarInfo(f"{alias}.{k}", v.type, v.pos, is_global=True)
        for k, v in stub.procs.items():
            layer_blocks = [b for b in module.annotations if b.target == f"{alias}.{k}"]
            if layer_blocks:
                # Annotation layer: a contract for a procedure of a
                # third-party interface, in the interface's own names.
                extra = build_contract(
                    f"{alias}.{k}", layer_blocks, v.params, set(), v.consts, set(), v.return_type is not None
                )
                v = copy.copy(v)
                v.contract = Contract(
                    requires=list(v.contract.requires) + extra.requires,
                    ensures=list(v.contract.ensures) + extra.ensures,
                )
            imported_procs[f"{alias}.{k}"] = ProcInfo(
                name=f"{alias}.{k}",
                params=v.params,
                return_type=v.return_type,
                consts=v.consts,
                types=v.types,
                locals={},
                body=[],
                contract=v.contract,
                pos=v.pos,
                is_imported=True,
                source_name=f"{alias}.{k}",
            )
        for k, msg in stub.dropped.items():
            stub_notes.append(f"stub {real}: {k} dropped ({msg})")
    for block in module.annotations:
        if block.target is not None and block.target not in imported_procs:
            raise SemanticError(f"annotation layer: no imported procedure {block.target!r}", block.line, block.col)
    module.annotations = [b for b in module.annotations if b.target is None]
    imported_records: set[int] = set()
    for stub in loader.cache.values():
        if stub is not None:
            imported_records |= stub.records

    module_names: set[str] = set()
    for cd in module.consts:
        _check_name(cd.name, cd.pos, module_names, "constant")
        if cd.name in RESERVED:
            raise SemanticError(f"cannot redeclare predeclared constant {cd.name!r}", cd.pos.line, cd.pos.col)
        try:
            constants[cd.name] = const_eval(cd.expr, constants)
        except SemanticError:
            if not lenient:
                raise
            # Lenient: the constant is left undeclared; procedures using it
            # are reported as unsupported.

    for td in module.types:
        _check_name(td.name, td.pos, module_names, "type")
    unsupported_decls: dict[str, str] = {}

    def unsupported_type(td, exc) -> None:
        unsupported_decls[td.name] = exc.message
        types[td.name] = UnsupportedType(td.name, exc.message)

    resolve_type_section(module.types, types, constants, on_error=unsupported_type if lenient else None)

    globals_: dict[str, VarInfo] = {}
    for vd in module.vars:
        _check_name(vd.name, vd.pos, module_names, "variable")
        try:
            vtype = resolve_type_expr(
                vd.type_expr,
                types,
                constants,
                allow_open=False,
                owner_name=f"variable {vd.name}",
            )
        except SemanticError as exc:
            if not lenient:
                raise
            unsupported_decls[vd.name] = exc.message
            vtype = UnsupportedType(vd.name, exc.message)
        globals_[vd.name] = VarInfo(vd.name, vtype, vd.pos, is_global=True)

    for pd in module.procs:
        _check_name(pd.name, pd.pos, module_names, "procedure")

    # Nested procedures are lifted to module level ("P.N"); locals that
    # shadow outer names are renamed (see scopes.py).
    lifted = lift_procedures(module.procs, module_names | set(imported_procs) | set(constants) | set(types))
    module.procs = [pd for pd, _ in lifted]
    lifted_names = {pd.name for pd in module.procs} | set(imported_procs)
    from .scopes import calls_misparsed_as_guards

    for pd in module.procs:
        calls_misparsed_as_guards(pd.body, lambda n: n in lifted_names)
    calls_misparsed_as_guards(module.body, lambda n: n in lifted_names)

    # First pass: per procedure (enclosing procedures first) the local
    # constants and types, the signature and the local variables.
    procs: dict[str, ProcInfo] = {}
    for pd, parent in lifted:
        try:
            if parent is not None and parent not in procs:
                raise SemanticError(
                    f"enclosing procedure {parent!r} is not supported: {unsupported.get(parent, '')}",
                    pd.pos.line,
                    pd.pos.col,
                )
            if parent is None:
                base_consts, base_types, outer = constants, types, {}
            else:
                pinfo = procs[parent]
                base_consts, base_types = pinfo.consts, pinfo.types
                outer = dict(pinfo.outer)
                for prm in pinfo.params:
                    outer[prm.name] = VarInfo(prm.name, prm.type, prm.pos)
                outer.update(pinfo.locals)
            params: list[ParamInfo] = []
            param_names: set[str] = set()
            for param in pd.params:
                if param.name in param_names:
                    raise SemanticError(f"duplicate formal parameter {param.name!r}", param.pos.line, param.pos.col)
                param_names.add(param.name)
                ptype = resolve_type_expr(
                    param.type_expr,
                    base_types,
                    base_consts,
                    allow_open=True,
                    owner_name=f"{pd.name}.{param.name}",
                )
                if not isinstance(ptype, (PrimType, ArrayType, RecordType, PointerType, ProcType)):
                    raise SemanticError("unsupported parameter type", param.pos.line, param.pos.col)
                params.append(ParamInfo(param.name, ptype, param.by_var, param.pos))
            return_type = None
            if pd.return_type is not None:
                return_type = resolve_type_expr(
                    pd.return_type,
                    base_types,
                    base_consts,
                    allow_open=False,
                    owner_name=f"{pd.name}.result",
                )
            local_names: set[str] = set(param_names)
            local_consts: dict[str, ConstValue] = {}
            for cd in pd.consts:
                if cd.name in local_names or cd.name in RESERVED:
                    raise SemanticError(f"duplicate or shadowing local constant {cd.name!r}", cd.pos.line, cd.pos.col)
                local_names.add(cd.name)
                local_consts[cd.name] = const_eval(cd.expr, {**base_consts, **local_consts})
            merged_consts = {**base_consts, **local_consts}
            local_types: dict[str, Type] = dict(base_types)
            for td in pd.types:
                if td.name in local_names or td.name in RESERVED:
                    raise SemanticError(f"duplicate or shadowing local type {td.name!r}", td.pos.line, td.pos.col)
                local_names.add(td.name)
            resolve_type_section(pd.types, local_types, merged_consts, prefix=f"{pd.name}.")
            local_vars: dict[str, VarInfo] = {}
            for vd in pd.vars:
                if vd.name in local_names or vd.name in RESERVED:
                    raise SemanticError(f"duplicate or shadowing local variable {vd.name!r}", vd.pos.line, vd.pos.col)
                local_names.add(vd.name)
                vtype = resolve_type_expr(
                    vd.type_expr,
                    local_types,
                    merged_consts,
                    allow_open=False,
                    owner_name=f"{pd.name}.{vd.name}",
                )
                local_vars[vd.name] = VarInfo(vd.name, vtype, vd.pos)
            procs[pd.name] = ProcInfo(
                name=pd.name,
                params=params,
                return_type=return_type,
                consts=merged_consts,
                types=local_types,
                locals=local_vars,
                body=pd.body,
                contract=Contract(),
                pos=pd.pos,
                parent=parent,
                outer=outer,
                source_name=getattr(pd, "source_name", pd.name),
                exported=bool(pd.exported) and parent is None,
            )
        except SemanticError as exc:
            if not lenient:
                raise
            unsupported[pd.name] = exc.message

    from .helpers import analyze_helper

    proc_decls_by_name = {pd.name: pd for pd in module.procs if pd.name in procs}
    helper_names = _find_helper_procedures(module, procs, asserts_make_helpers=asserts_make_helpers)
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

    # Contracts (and name checks against specification functions).
    for pd in module.procs:
        proc = procs.get(pd.name)
        if proc is None:
            continue
        try:
            for name in [p.name for p in proc.params] + list(proc.locals):
                if name in spec_functions:
                    raise SemanticError(
                        f"local identifier {name!r} collides with a specification function",
                        proc.pos.line,
                        proc.pos.col,
                    )
            proc.contract = build_contract(
                proc.name,
                pd.annotations,
                proc.params,
                set(globals_) | set(proc.outer) | set(imported_vars),
                proc.consts,
                set(proc.locals),
                proc.return_type is not None,
                type_names=set(proc.types) | {"INTEGER", "BOOLEAN", "ADDRESS", "BYTE"},
                system_available=system_available,
                spec_functions=spec_functions,
                rename=getattr(pd, "rename_map", None),
            )
        except SemanticError as exc:
            if not lenient:
                raise
            unsupported[pd.name] = exc.message
            del procs[pd.name]
    procs.update(imported_procs)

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
        if pd.name in procs:
            try:
                DEFAULT_ROLE_SOURCE.validate_body(pd.body)
            except SemanticError as exc:
                if not lenient:
                    raise
                unsupported[pd.name] = exc.message
                del procs[pd.name]

    # Extract and validate type invariants.  A record type declaration may be
    # preceded by ``(*@ invariant: ProcName *)``; ProcName must be an ordinary
    # procedure ``ProcName(VAR r: T)`` whose body consists of ASSERTs only.
    # The invariant is the conjunction of those ASSERT conditions.
    type_invariants: dict[RecordType, InvariantInfo] = {}
    invariant_procs: dict[str, InvariantInfo] = {}
    proc_decls = {pd.name: pd for pd in module.procs}
    for td in module.types:
        ptype_decl = types.get(td.name)
        if isinstance(ptype_decl, ProcType):
            # Contract of a procedure type: requires/ensures over its formal
            # names (no module variables: the type may be used anywhere).
            ptype_decl.consts = constants
            if td.annotations and ptype_decl.name == td.name:
                ptype_decl.contract = build_contract(
                    td.name,
                    td.annotations,
                    ptype_decl.params,
                    set(),
                    constants,
                    set(),
                    ptype_decl.return_type is not None,
                    type_names=set(types) | {"INTEGER", "BOOLEAN", "ADDRESS", "BYTE"},
                    system_available=system_available,
                    spec_functions=spec_functions,
                )
            elif td.annotations:
                raise SemanticError(
                    f"a contract annotation must be on the declaration of the procedure type itself, not on {td.name}",
                    td.pos.line,
                    td.pos.col,
                )
            continue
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

    module_invariants: list[Expr] = []
    global_invariants: list[Expr] = []
    object_invariants: list[ObjectInvariant] = []
    private_fields = _private_fields(module, types)
    for block in module.annotations:
        objinv = _OBJINV_RE.match(block.content)
        if objinv is not None:
            tname, text = objinv.group(1), objinv.group(2).strip()
            line = block.line + block.content[: objinv.start(2)].count("\n")
            ptype = types.get(tname)
            if not isinstance(ptype, PointerType) or ptype.target is None:
                raise SemanticError(
                    f"object invariant: {tname!r} is not a pointer-to-record type of this module", line, block.col
                )
            if not text:
                raise SemanticError("empty object invariant", line, block.col)
            expr = Parser.parse_spec_expression(text, line)
            # Only module variables (not imported ones), constants and self:
            # nothing another module can write.
            _check_contract_expr(
                expr,
                allowed=set(globals_) | set(constants) | {"self"},
                local_names=set(),
                allow_old=False,
                allow_result=False,
                where=f"object invariant of {tname}",
                type_names=set(types) | {"INTEGER", "BOOLEAN", "ADDRESS", "BYTE"},
                system_available=system_available,
                spec_functions=spec_functions,
            )
            # Clients can allocate objects of the type with NEW if the
            # record type or a pointer type to it is exported.
            allocatable = any(
                td.exported and (types.get(td.name) is ptype.target or (
                    isinstance(types.get(td.name), PointerType) and types[td.name].target is ptype.target))
                for td in module.types
            )
            object_invariants.append(ObjectInvariant(tname, ptype, expr, Pos(line, block.col), allocatable))
            continue
        for clause in split_annotation(block):
            if clause.keyword not in ("module invariant", "global invariant"):
                raise SemanticError(
                    f"unsupported clause {clause.keyword!r} in a module annotation; "
                    "only 'module invariant: P' and 'global invariant: P' are allowed here",
                    clause.line,
                    block.col,
                )
            if not clause.text:
                raise SemanticError("empty module invariant", clause.line, block.col)
            expr = Parser.parse_spec_expression(clause.text, clause.line)
            _check_contract_expr(
                expr,
                allowed=set(globals_) | set(constants),
                local_names=set(),
                allow_old=False,
                allow_result=False,
                where="module invariant",
                type_names=set(types) | {"INTEGER", "BOOLEAN", "ADDRESS", "BYTE"},
                system_available=system_available,
                spec_functions=spec_functions,
            )
            if clause.keyword == "global invariant":
                global_invariants.append(expr)
            else:
                module_invariants.append(expr)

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
        proc_order=[
            pd.name for pd in module.procs if pd.name not in invariant_procs and pd.name in procs
        ],
        module_body=module_body,
        imports=module.imports,
        type_invariants=type_invariants,
        invariant_procs=invariant_procs,
        spec_functions=spec_functions,
        helper_procs=set(helper_stubs),
        imported_vars=imported_vars,
        opaque_imports=opaque_imports,
        unsupported=unsupported,
        imported_records=imported_records,
        stub_notes=stub_notes,
        module_invariants=module_invariants,
        global_invariants=global_invariants,
        object_invariants=object_invariants,
        private_fields=private_fields,
        ghost_owners=_resolve_ghost_owners(ghost_specs, types),
    )
    compute_effects(info, lenient=lenient)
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
