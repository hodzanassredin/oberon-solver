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
class Receiver:
    by_var: bool
    name: str
    type_name: str
    pos: Pos


@dataclass
class AnnotationBlock:
    content: str
    line: int
    col: int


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
    cond: Expr
    trap: Optional[Expr]
    pos: Pos


@dataclass
class If(Stmt):
    branches: list[tuple[Expr, list[Stmt]]]
    else_body: list[Stmt]
    pos: Pos


@dataclass
class While(Stmt):
    cond: Expr
    body: list[Stmt]
    pos: Pos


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
    receiver: Optional[Receiver]
    params: list[Param]
    return_type: Optional[TypeExpr]
    consts: list[ConstDecl]
    types: list[TypeDecl]
    vars: list[VarDecl]
    body: list[Stmt]
    annotations: list[AnnotationBlock]
    exported: bool
    pos: Pos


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


# ---------------------------------------------------------------------------
# Contract representation (filled in by the semantic pass)
# ---------------------------------------------------------------------------


@dataclass
class Contract:
    requires: list[Expr] = field(default_factory=list)
    ensures: list[Expr] = field(default_factory=list)


__all__ = [
    "Expr",
    "IntLit",
    "BoolLit",
    "Ident",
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
    "ConstDecl",
    "TypeDecl",
    "VarDecl",
    "Param",
    "Receiver",
    "AnnotationBlock",
    "Stmt",
    "Assign",
    "CallStmt",
    "Assert",
    "If",
    "While",
    "Return",
    "ProcDecl",
    "Module",
    "Contract",
]
