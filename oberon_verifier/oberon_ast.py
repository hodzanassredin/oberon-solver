"""AST for the Phase-1 Oberon-07 subset."""

from __future__ import annotations

from dataclasses import dataclass, field
from typing import Optional

from .errors import Pos


# ---------------------------------------------------------------------------
# Expressions
# ---------------------------------------------------------------------------


class Expr:
    pos: Pos


@dataclass
class IntLit(Expr):
    value: int
    pos: Pos


@dataclass
class BoolLit(Expr):
    value: bool
    pos: Pos


@dataclass
class CharLit(Expr):
    """A character constant written as ``41X`` (hexadecimal code)."""

    value: int
    pos: Pos


@dataclass
class StrLit(Expr):
    """A string literal ``"..."``.

    A one-character string is also a CHAR constant (Oberon-07); a string used
    as an ARRAY OF CHAR value has an implicit 0X terminator.
    """

    value: str
    pos: Pos


@dataclass
class RealLit(Expr):
    """A REAL literal (kept as text; REAL arithmetic is not interpreted)."""

    text: str
    pos: Pos


@dataclass
class NilLit(Expr):
    pos: Pos


@dataclass
class SetLit(Expr):
    """``{a, b..c}``: elements are (start, end) pairs, end None for a single element."""

    elements: list[tuple[Expr, Optional[Expr]]]
    pos: Pos


@dataclass
class Deref(Expr):
    """Explicit pointer dereference ``p^``."""

    base: Expr
    pos: Pos


@dataclass
class TypeGuard(Expr):
    """Type guard ``v(T)`` (T a possibly qualified type name)."""

    base: Expr
    type_name: str
    pos: Pos


@dataclass
class Ident(Expr):
    name: str
    pos: Pos


@dataclass
class Field(Expr):
    base: Expr
    name: str
    pos: Pos


@dataclass
class Index(Expr):
    base: Expr
    index: Expr
    pos: Pos


@dataclass
class CallExpr(Expr):
    callee: Expr
    args: list[Expr]
    pos: Pos


@dataclass
class BinOp(Expr):
    op: str
    left: Expr
    right: Expr
    pos: Pos


@dataclass
class UnOp(Expr):
    op: str
    operand: Expr
    pos: Pos


@dataclass
class OldExpr(Expr):
    inner: Expr
    pos: Pos


@dataclass
class QuantExpr(Expr):
    kind: str
    vars: tuple[str, ...]
    domain: Expr
    body: Expr
    pos: Pos


@dataclass
class ResultExpr(Expr):
    pos: Pos


# ---------------------------------------------------------------------------
# Type expressions and declarations
# ---------------------------------------------------------------------------


class TypeExpr:
    pos: Pos


@dataclass
class NamedTypeExpr(TypeExpr):
    name: str
    pos: Pos


@dataclass
class ArrayTypeExpr(TypeExpr):
    lengths: list[Optional[Expr]]
    elem: TypeExpr
    pos: Pos


@dataclass
class FieldDecl:
    name: str
    type_expr: TypeExpr
    pos: Pos
    exported: bool = False


@dataclass
class RecordTypeExpr(TypeExpr):
    fields: list[FieldDecl]
    base: Optional[str]
    pos: Pos


@dataclass
class PointerTypeExpr(TypeExpr):
    target: TypeExpr
    pos: Pos


@dataclass
class ProcTypeExpr(TypeExpr):
    """``PROCEDURE (formals): T``."""

    pos: Pos
    params: list["Param"] = field(default_factory=list)
    return_type: Optional["TypeExpr"] = None


@dataclass
class ConstDecl:
    name: str
    expr: Expr
    pos: Pos
    exported: bool = False


@dataclass
class TypeDecl:
    name: str
    type_expr: TypeExpr
    pos: Pos
    exported: bool = False
    annotations: list["AnnotationBlock"] = field(default_factory=list)


@dataclass
class VarDecl:
    name: str
    type_expr: TypeExpr
    pos: Pos
    exported: bool = False


@dataclass
class Param:
    name: str
    type_expr: TypeExpr
    by_var: bool
    pos: Pos


@dataclass
class AnnotationBlock:
    content: str
    line: int
    col: int
    # Annotation layer (``--annotations``): ``(*@ procedure Name ... *)``
    # carries a contract for procedure ``Name`` (see load_annotation_layer).
    target: Optional[str] = None


# ---------------------------------------------------------------------------
# Statements
# ---------------------------------------------------------------------------


class Stmt:
    pos: Pos


@dataclass
class Assign(Stmt):
    target: Expr
    value: Expr
    pos: Pos


@dataclass
class CallStmt(Stmt):
    callee: Expr
    args: list[Expr]
    pos: Pos


@dataclass
class Assert(Stmt):
    """``ASSERT(cond)``.

    ``trap`` is the optional second argument.  Oberon-07 ``ASSERT`` has exactly
    one argument, so the Oberon-07 parser always leaves it ``None``; the field
    is the seam for a future Component Pascal / BlackBox role source, where
    the trap code carries the role (see :mod:`oberon_verifier.roles`).
    ``tag`` is the role tag written as ``ASSERT(cond) (*@ tag *)``.
    """

    cond: Expr
    trap: Optional[Expr]
    pos: Pos
    tag: Optional[str] = None


@dataclass
class If(Stmt):
    branches: list[tuple[Expr, list[Stmt]]]
    else_body: list[Stmt]
    pos: Pos


@dataclass
class LoopAnnotation:
    """Loop-head annotation ``(*@ decreases: V  invariant: P *)``.

    It is written right after ``WHILE cond DO`` (or ``REPEAT``).  ``invariants``
    are annotation-only (ghost) loop invariants for facts that executable code
    cannot express, e.g. quantifiers.
    """

    variant: Optional[Expr] = None
    variant_pos: Optional[Pos] = None
    invariants: list[Expr] = field(default_factory=list)


@dataclass
class While(Stmt):
    cond: Expr
    body: list[Stmt]
    pos: Pos
    loop_annotation: Optional[LoopAnnotation] = None


@dataclass
class CaseLabel:
    start: Expr
    end: Optional[Expr] = None


@dataclass
class CaseBranch:
    labels: list[CaseLabel]
    body: list[Stmt]
    pos: Pos


@dataclass
class Case(Stmt):
    expr: Expr
    branches: list[CaseBranch]
    else_body: list[Stmt]
    has_else: bool
    pos: Pos


@dataclass
class For(Stmt):
    var: Ident
    start: Expr
    end: Expr
    step: Optional[Expr]
    body: list[Stmt]
    pos: Pos


@dataclass
class Repeat(Stmt):
    body: list[Stmt]
    cond: Expr
    pos: Pos
    loop_annotation: Optional[LoopAnnotation] = None


@dataclass
class Return(Stmt):
    value: Optional[Expr]
    pos: Pos


# ---------------------------------------------------------------------------
# Declarations
# ---------------------------------------------------------------------------


@dataclass
class ProcDecl:
    name: str
    params: list[Param]
    return_type: Optional[TypeExpr]
    consts: list[ConstDecl]
    types: list[TypeDecl]
    vars: list[VarDecl]
    body: list[Stmt]
    annotations: list[AnnotationBlock]
    exported: bool
    pos: Pos
    # Nested procedure declarations (lifted to module level by the semantic
    # pass; see semantics.lift_nested_procedures).
    nested: list["ProcDecl"] = field(default_factory=list)
    # DEFINITION / stub interfaces: a heading without a body.
    heading_only: bool = False


@dataclass
class Module:
    name: str
    imports: list[str]
    consts: list[ConstDecl]
    types: list[TypeDecl]
    vars: list[VarDecl]
    procs: list[ProcDecl]
    body: list[Stmt]
    pos: Pos
    # alias -> imported module name (``IMPORT A := B`` gives {"A": "B"}).
    import_map: dict[str, str] = field(default_factory=dict)
    # True for a ``DEFINITION M; ... END M.`` interface.
    is_definition: bool = False
    # Module-level ``(*@ module invariant: P *)`` annotation blocks.
    annotations: list[AnnotationBlock] = field(default_factory=list)


# ---------------------------------------------------------------------------
# Contract representation (filled in by the semantic pass)
# ---------------------------------------------------------------------------


@dataclass
class Contract:
    requires: list[Expr] = field(default_factory=list)
    ensures: list[Expr] = field(default_factory=list)
    # For a helper procedure with an explicit ``definition:``: the expression
    # ``result = <explicit definition body>``.  Verifying the helper body
    # against it proves that the code (its derived definition) and the
    # explicit definition agree.
    helper_equivalence: Optional[Expr] = None
    # Postconditions that safety mode checks at the procedure's exit and
    # assumes after a call that is not inlined: those given by an
    # annotation layer, and inferred return facts (see verifier).
    summary_ensures: list[Expr] = field(default_factory=list)
    # Return facts inferred and proved by verifier.infer_return_facts (safety
    # mode): assumed after calls that are not inlined, not re-checked.
    inferred_ensures: list[Expr] = field(default_factory=list)


__all__ = [
    "Expr",
    "IntLit",
    "BoolLit",
    "CharLit",
    "StrLit",
    "Ident",
    "RealLit",
    "NilLit",
    "SetLit",
    "Deref",
    "TypeGuard",
    "Field",
    "Index",
    "CallExpr",
    "BinOp",
    "UnOp",
    "OldExpr",
    "QuantExpr",
    "ResultExpr",
    "TypeExpr",
    "NamedTypeExpr",
    "ArrayTypeExpr",
    "FieldDecl",
    "RecordTypeExpr",
    "PointerTypeExpr",
    "ProcTypeExpr",
    "ConstDecl",
    "TypeDecl",
    "VarDecl",
    "Param",
    "AnnotationBlock",
    "Stmt",
    "Assign",
    "CallStmt",
    "Assert",
    "If",
    "While",
    "LoopAnnotation",
    "Return",
    "ProcDecl",
    "Module",
    "Contract",
]
