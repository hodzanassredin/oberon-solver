"""Nested procedures: lifting to module level with scope-correct renaming.

A nested procedure ``N`` declared in ``P`` becomes the module-level
procedure ``P.N`` (a name no Oberon identifier can take).  Every local
entity (parameter, constant, type, variable) whose name clashes with a
module-level name or with a name declared in an enclosing procedure gets a
unique internal name ``name$k``; all uses in the scope are renamed.  After
this pass every variable name is unique along a chain of enclosing
procedures, so a nested procedure can see the variables of its enclosing
procedures by name (``ProcInfo.outer``).

Revised Oberon-07 forbids access to variables of enclosing procedures
(only constants and types are visible; OBNC rejects it), but the verifier
supports it so that Oberon-2-style code can be analysed as well.
"""

from __future__ import annotations

from typing import Optional

from .oberon_ast import (
    ArrayTypeExpr,
    Assert,
    Assign,
    BinOp,
    CallExpr,
    CallStmt,
    Case,
    Deref,
    Field,
    For,
    Ident,
    If,
    Index,
    NamedTypeExpr,
    OldExpr,
    PointerTypeExpr,
    ProcDecl,
    QuantExpr,
    RecordTypeExpr,
    Repeat,
    Return,
    SetLit,
    TypeGuard,
    UnOp,
    While,
)


def rename_expr(expr, m: dict[str, str]) -> None:
    """Rename identifiers of *expr* in place according to *m*."""
    if expr is None:
        return
    if isinstance(expr, Ident):
        expr.name = m.get(expr.name, expr.name)
    elif isinstance(expr, (Field, Deref)):
        rename_expr(expr.base, m)
    elif isinstance(expr, TypeGuard):
        rename_expr(expr.base, m)
        expr.type_name = m.get(expr.type_name, expr.type_name)
    elif isinstance(expr, Index):
        rename_expr(expr.base, m)
        rename_expr(expr.index, m)
    elif isinstance(expr, CallExpr):
        rename_expr(expr.callee, m)
        for arg in expr.args:
            rename_expr(arg, m)
    elif isinstance(expr, BinOp):
        rename_expr(expr.left, m)
        rename_expr(expr.right, m)
    elif isinstance(expr, UnOp):
        rename_expr(expr.operand, m)
    elif isinstance(expr, OldExpr):
        rename_expr(expr.inner, m)
    elif isinstance(expr, QuantExpr):
        inner = {k: v for k, v in m.items() if k not in expr.vars}
        rename_expr(expr.domain, inner)
        rename_expr(expr.body, inner)
    elif isinstance(expr, SetLit):
        for first, last in expr.elements:
            rename_expr(first, m)
            rename_expr(last, m)


def rename_type(texpr, m: dict[str, str]) -> None:
    if isinstance(texpr, NamedTypeExpr):
        texpr.name = m.get(texpr.name, texpr.name)
    elif isinstance(texpr, ArrayTypeExpr):
        for length in texpr.lengths:
            rename_expr(length, m)
        rename_type(texpr.elem, m)
    elif isinstance(texpr, RecordTypeExpr):
        if texpr.base is not None:
            texpr.base = m.get(texpr.base, texpr.base)
        for fd in texpr.fields:
            rename_type(fd.type_expr, m)
    elif isinstance(texpr, PointerTypeExpr):
        rename_type(texpr.target, m)


def rename_stmts(stmts, m: dict[str, str]) -> None:
    for stmt in stmts:
        if isinstance(stmt, Assign):
            rename_expr(stmt.target, m)
            rename_expr(stmt.value, m)
        elif isinstance(stmt, CallStmt):
            rename_expr(stmt.callee, m)
            for arg in stmt.args:
                rename_expr(arg, m)
        elif isinstance(stmt, Assert):
            rename_expr(stmt.cond, m)
        elif isinstance(stmt, If):
            for cond, body in stmt.branches:
                rename_expr(cond, m)
                rename_stmts(body, m)
            rename_stmts(stmt.else_body, m)
        elif isinstance(stmt, (While, Repeat)):
            rename_expr(stmt.cond, m)
            rename_stmts(stmt.body, m)
            ann = stmt.loop_annotation
            if ann is not None:
                rename_expr(ann.variant, m)
                for inv in ann.invariants:
                    rename_expr(inv, m)
        elif isinstance(stmt, Case):
            rename_expr(stmt.expr, m)
            for branch in stmt.branches:
                for label in branch.labels:
                    rename_expr(label.start, m)
                    rename_expr(label.end, m)
                rename_stmts(branch.body, m)
            rename_stmts(stmt.else_body, m)
        elif isinstance(stmt, For):
            rename_expr(stmt.var, m)
            rename_expr(stmt.start, m)
            rename_expr(stmt.end, m)
            rename_expr(stmt.step, m)
            rename_stmts(stmt.body, m)
        elif isinstance(stmt, Return):
            rename_expr(stmt.value, m)


def lift_procedures(procs: list[ProcDecl], module_names: set[str]) -> list[tuple[ProcDecl, Optional[str]]]:
    """Flatten nested procedures; returns ``(decl, parent internal name)``
    pairs, every parent before its nested procedures.  Declarations are
    renamed in place; ``decl.rename_map`` maps source names of the
    procedure's own parameters to internal names (for contracts)."""
    out: list[tuple[ProcDecl, Optional[str]]] = []
    counter = [0]

    def fresh(name: str, taken: set[str]) -> str:
        while True:
            counter[0] += 1
            candidate = f"{name}${counter[0]}"
            if candidate not in taken:
                return candidate

    def lift(pd: ProcDecl, internal: str, outer_map: dict[str, str], taken: set[str], parent: Optional[str]) -> None:
        local_map = dict(outer_map)
        own: list[str] = (
            [p.name for p in pd.params]
            + [c.name for c in pd.consts]
            + [t.name for t in pd.types]
            + [v.name for v in pd.vars]
        )
        chain_taken = set(taken)
        own_map: dict[str, str] = {}
        for name in own:
            if name in own_map:
                continue  # duplicates are reported by the semantic pass
            new = fresh(name, chain_taken) if name in chain_taken else name
            own_map[name] = new
            chain_taken.add(new)
        local_map.update(own_map)
        for nested in pd.nested:
            local_map[nested.name] = f"{internal}.{nested.name}"
        # Rename declarations and body.
        for prm in pd.params:
            rename_type(prm.type_expr, outer_map)
        for prm in pd.params:
            prm.name = own_map.get(prm.name, prm.name)
        if pd.return_type is not None:
            rename_type(pd.return_type, outer_map)
        for cd in pd.consts:
            rename_expr(cd.expr, local_map)
            cd.name = own_map.get(cd.name, cd.name)
        for td in pd.types:
            rename_type(td.type_expr, local_map)
            td.name = own_map.get(td.name, td.name)
        for vd in pd.vars:
            rename_type(vd.type_expr, local_map)
            vd.name = own_map.get(vd.name, vd.name)
        rename_stmts(pd.body, local_map)
        nested_list = list(pd.nested)
        pd.nested = []
        pd.source_name = pd.name  # type: ignore[attr-defined]
        pd.name = internal
        pd.rename_map = {k: v for k, v in local_map.items() if v != k}  # type: ignore[attr-defined]
        out.append((pd, parent))
        for nested in nested_list:
            lift(nested, local_map[nested.name], local_map, chain_taken, internal)

    for pd in procs:
        lift(pd, pd.name, {}, set(module_names), None)
    return out


__all__ = ["rename_expr", "rename_stmts", "rename_type", "lift_procedures"]


def _visit_expr(expr, fn) -> None:
    if expr is None:
        return
    if isinstance(expr, (Field, Deref, TypeGuard)):
        _visit_expr(expr.base, fn)
    elif isinstance(expr, Index):
        _visit_expr(expr.base, fn)
        _visit_expr(expr.index, fn)
    elif isinstance(expr, CallExpr):
        _visit_expr(expr.callee, fn)
        for arg in expr.args:
            _visit_expr(arg, fn)
    elif isinstance(expr, BinOp):
        _visit_expr(expr.left, fn)
        _visit_expr(expr.right, fn)
    elif isinstance(expr, UnOp):
        _visit_expr(expr.operand, fn)
    elif isinstance(expr, OldExpr):
        _visit_expr(expr.inner, fn)
    elif isinstance(expr, QuantExpr):
        _visit_expr(expr.domain, fn)
        _visit_expr(expr.body, fn)
    elif isinstance(expr, SetLit):
        for first, last in expr.elements:
            _visit_expr(first, fn)
            _visit_expr(last, fn)
    fn(expr)


def visit_stmt_exprs(stmts, fn) -> None:
    """Apply *fn* to every expression node of *stmts* (children first)."""
    for stmt in stmts:
        if isinstance(stmt, Assign):
            _visit_expr(stmt.target, fn)
            _visit_expr(stmt.value, fn)
        elif isinstance(stmt, CallStmt):
            _visit_expr(stmt.callee, fn)
            for arg in stmt.args:
                _visit_expr(arg, fn)
        elif isinstance(stmt, Assert):
            _visit_expr(stmt.cond, fn)
        elif isinstance(stmt, If):
            for cond, body in stmt.branches:
                _visit_expr(cond, fn)
                visit_stmt_exprs(body, fn)
            visit_stmt_exprs(stmt.else_body, fn)
        elif isinstance(stmt, (While, Repeat)):
            _visit_expr(stmt.cond, fn)
            visit_stmt_exprs(stmt.body, fn)
        elif isinstance(stmt, Case):
            _visit_expr(stmt.expr, fn)
            for branch in stmt.branches:
                visit_stmt_exprs(branch.body, fn)
            visit_stmt_exprs(stmt.else_body, fn)
        elif isinstance(stmt, For):
            _visit_expr(stmt.start, fn)
            _visit_expr(stmt.end, fn)
            _visit_expr(stmt.step, fn)
            visit_stmt_exprs(stmt.body, fn)
        elif isinstance(stmt, Return):
            _visit_expr(stmt.value, fn)


def calls_misparsed_as_guards(stmts, is_procedure) -> None:
    """``F(x).f`` is parsed as a type guard ``F(x)``; when ``F`` names a
    procedure it is a call followed by a selector.  Rewrite in place."""

    def fix(node) -> None:
        if isinstance(node, TypeGuard) and isinstance(node.base, Ident) and is_procedure(node.base.name):
            base, type_name, pos = node.base, node.type_name, node.pos
            node.__class__ = CallExpr
            del node.base
            del node.type_name
            node.callee = base
            node.args = [Ident(type_name, pos)]
            node.pos = base.pos

    visit_stmt_exprs(stmts, fix)
