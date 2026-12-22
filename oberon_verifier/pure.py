"""Pure Oberon-07 mode (``--pure``): contracts from executable code only.

No ``(*@ ... *)`` comment is allowed in the source.  Every contract role is
read from ordinary Oberon-07 code by convention, and then handed to the
normal contract-mode verifier as if it had been written as an annotation:

* **Preconditions.**  The leading ``ASSERT`` statements of a procedure body
  (before the first statement that is not an ``ASSERT``, an entry snapshot
  or a call of an invariant procedure) that mention only parameters, module
  variables and constants.
* **Postconditions.**  The trailing ``ASSERT`` statements: right before the
  final ``RETURN`` of a function, or at the end of a proper procedure.  The
  local returned by ``RETURN r`` is read as ``result``; a local snapshot (see
  below) is read as ``old e``.  A trailing ``ASSERT`` that still mentions
  another local cannot be a contract clause: it stays a local check.
* **old values.**  An assignment ``l := e`` in the entry prefix, where ``l``
  is a local that is never written again and ``e`` reads only parameters,
  module variables and constants (no calls), is a snapshot: ``l`` means
  ``old e`` in a postcondition.
* **Loop invariants.**  The leading ``ASSERT`` statements of a loop body (as
  in the default Oberon-07 role source).
* **Type invariants.**  A procedure ``<T>Inv`` or ``<T>Invariant`` (or
  ``Inv``/``Invariant`` when the module has a single record type) with one
  ``VAR`` parameter of record type ``T`` and a body of ``ASSERT`` statements
  only is linked to ``T``.
* **Termination.**  ``decreases`` is inferred: simple ranking functions are
  derived from the loop condition (``b - a`` for ``a < b``, ``b - a + 1`` for
  ``a <= b``, both directions for ``#``, the conjuncts of ``&``, the
  negated ``UNTIL`` condition of a ``REPEAT``) and each candidate is tried
  with Z3 (the usual ``loop variant`` obligations).  The first candidate
  whose obligations are all PROVED is kept; when none is, the loop gets a
  ``loop termination`` obligation that is UNKNOWN.

Soundness: the derived clauses are ordinary contract clauses; the verifier
proves them exactly like annotated ones.  The ``ASSERT`` statements stay in
the body and are checked at their program point as well.  A wrong guess can
only make a contract weaker (fewer clauses) or unprovable, never make a
false obligation PROVED.
"""

from __future__ import annotations

import copy
import dataclasses
from dataclasses import dataclass, field
from typing import Callable, Optional

from .errors import Pos, SemanticError
from .oberon_ast import (
    AnnotationBlock,
    Assert,
    Assign,
    BinOp,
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
    LoopAnnotation,
    Module,
    NamedTypeExpr,
    ProcDecl,
    RecordTypeExpr,
    Repeat,
    Return,
    Stmt,
    UnOp,
    While,
    Deref,
    TypeGuard,
)
from .parser import Parser, parse_module
from .printer import expr_to_source


# ---------------------------------------------------------------------------
# Small AST utilities
# ---------------------------------------------------------------------------


def _children(node) -> list:
    out = []
    if not dataclasses.is_dataclass(node):
        return out
    for f in dataclasses.fields(node):
        value = getattr(node, f.name)
        if isinstance(value, list):
            for item in value:
                if isinstance(item, tuple):
                    out.extend(x for x in item if x is not None)
                elif item is not None:
                    out.append(item)
        elif isinstance(value, tuple):
            out.extend(x for x in value if x is not None)
        elif dataclasses.is_dataclass(value):
            out.append(value)
    return out


def _walk(node):
    yield node
    for child in _children(node):
        yield from _walk(child)


def free_idents(expr: Expr) -> set[str]:
    return {n.name for n in _walk(expr) if isinstance(n, Ident)}


def has_call(expr: Expr) -> bool:
    return any(isinstance(n, CallExpr) for n in _walk(expr))


def designator_root(expr: Expr) -> Optional[str]:
    while isinstance(expr, (Field, Index, Deref, TypeGuard)):
        expr = expr.base
    return expr.name if isinstance(expr, Ident) else None


def _stmts(body: list[Stmt]):
    """Every statement of *body*, nested ones included."""
    for stmt in body:
        yield stmt
        if isinstance(stmt, If):
            for _, branch in stmt.branches:
                yield from _stmts(branch)
            yield from _stmts(stmt.else_body)
        elif isinstance(stmt, Case):
            for branch in stmt.branches:
                yield from _stmts(branch.body)
            yield from _stmts(stmt.else_body)
        elif isinstance(stmt, (While, Repeat, For)):
            yield from _stmts(stmt.body)


# Procedure name -> by_var flags of its parameters (procedures of the module
# being purified); calls of other procedures count every argument as written.
_SIGNATURES: dict[str, list[bool]] = {}

_PURE_BUILTINS = {"LEN", "ABS", "ODD", "ORD", "CHR"}


def _call_writes(callee: Expr, args: list[Expr], out: set[str]) -> None:
    flags = _SIGNATURES.get(callee.name) if isinstance(callee, Ident) else None
    if isinstance(callee, Ident) and callee.name in _PURE_BUILTINS:
        return
    for k, arg in enumerate(args):
        if flags is not None and k < len(flags) and not flags[k]:
            continue
        root = designator_root(arg)
        if root:
            out.add(root)


def written_roots(body: list[Stmt], skip: set[int] = frozenset()) -> set[str]:
    """Root names that *body* may write (assignment targets, FOR variables,
    VAR arguments; every argument of an unknown procedure)."""
    out: set[str] = set()
    for stmt in _stmts(body):
        if id(stmt) in skip:
            continue
        if isinstance(stmt, Assign):
            root = designator_root(stmt.target)
            if root:
                out.add(root)
        elif isinstance(stmt, For):
            out.add(stmt.var.name)
        elif isinstance(stmt, CallStmt):
            _call_writes(stmt.callee, stmt.args, out)
        # Function calls in expressions may take VAR arguments too.
        for node in _walk(stmt) if not isinstance(stmt, (If, Case, While, Repeat, For)) else []:
            if isinstance(node, CallExpr):
                _call_writes(node.callee, node.args, out)
    for stmt in _stmts(body):
        if isinstance(stmt, (If, While, Repeat)):
            conds = [c for c, _ in stmt.branches] if isinstance(stmt, If) else [stmt.cond]
            for cond in conds:
                for node in _walk(cond):
                    if isinstance(node, CallExpr):
                        _call_writes(node.callee, node.args, out)
    return out


def _is_snapshot_value(expr: Expr) -> bool:
    """A designator, or LEN of one: what 'old' can be taken of."""
    if isinstance(expr, CallExpr):
        return (
            isinstance(expr.callee, Ident)
            and expr.callee.name == "LEN"
            and len(expr.args) == 1
            and designator_root(expr.args[0]) is not None
            and not any(isinstance(n, CallExpr) for n in _walk(expr.args[0]))
        )
    return designator_root(expr) is not None and not has_call(expr)


def _replace(expr: Expr, fn: Callable[[Expr], Optional[Expr]]) -> Expr:
    """Copy *expr*, replacing every node for which *fn* returns a node."""
    new = fn(expr)
    if new is not None:
        return new
    if not dataclasses.is_dataclass(expr):
        return expr
    kwargs = {}
    for f in dataclasses.fields(expr):
        value = getattr(expr, f.name)
        if dataclasses.is_dataclass(value) and isinstance(value, Expr):
            kwargs[f.name] = _replace(value, fn)
        elif isinstance(value, list):
            kwargs[f.name] = [
                _replace(v, fn) if isinstance(v, Expr) else v for v in value
            ]
        else:
            kwargs[f.name] = value
    return type(expr)(**kwargs)


def _raw(text: str, pos: Pos) -> Ident:
    """An identifier node that prints as *text* (spec-only syntax)."""
    return Ident(text, pos)


# ---------------------------------------------------------------------------
# Report structures
# ---------------------------------------------------------------------------


@dataclass
class ClauseNote:
    proc: str
    line: int
    role: str  # "requires" | "ensures" | "check" (not expressible)
    text: str
    reason: str = ""


@dataclass
class LoopInfo:
    proc: str
    stmt: Stmt
    candidates: list[str]
    chosen: Optional[str] = None


@dataclass
class PureInfo:
    clauses: list[ClauseNote] = field(default_factory=list)
    invariant_links: list[tuple[str, str]] = field(default_factory=list)
    loops: list[LoopInfo] = field(default_factory=list)
    helpers: set[str] = field(default_factory=set)

    def counts(self) -> dict[str, int]:
        out = {"requires": 0, "ensures": 0, "check": 0}
        for c in self.clauses:
            out[c.role] += 1
        return out


# ---------------------------------------------------------------------------
# Ranking-function candidates
# ---------------------------------------------------------------------------


def _conjuncts(expr: Expr, op: str) -> list[Expr]:
    if isinstance(expr, BinOp) and expr.op == op:
        return _conjuncts(expr.left, op) + _conjuncts(expr.right, op)
    return [expr]


def _negate_cmp(op: str) -> Optional[str]:
    return {"<": ">=", "<=": ">", ">": "<=", ">=": "<", "=": "#", "#": "="}.get(op)


def ranking_candidates(cond: Expr, *, until: bool = False, written: Optional[set[str]] = None) -> list[str]:
    """Candidate ranking functions for a loop that runs while *cond* holds
    (for ``REPEAT ... UNTIL cond``: while ``~cond``)."""
    comparisons: list[tuple[str, Expr, Expr]] = []
    if until:
        for part in _conjuncts(cond, "OR"):
            if isinstance(part, BinOp) and _negate_cmp(part.op):
                comparisons.append((_negate_cmp(part.op), part.left, part.right))  # type: ignore[arg-type]
    else:
        for part in _conjuncts(cond, "&"):
            if isinstance(part, BinOp) and part.op in {"<", "<=", ">", ">=", "#"}:
                comparisons.append((part.op, part.left, part.right))
    out: list[str] = []

    def add(text: str) -> None:
        if text not in out:
            out.append(text)

    # A bound that is a literal (``0 <= i``) rarely gives the measure: try
    # the comparisons with two non-literal sides first.
    from .oberon_ast import CharLit, StrLit

    comparisons = [
        c for c in comparisons
        if not any(isinstance(side, (CharLit, StrLit)) for side in c[1:])
    ]
    if written is not None:
        # A measure that reads no variable the body changes cannot decrease.
        comparisons = [
            c for c in comparisons
            if (free_idents(c[1]) | free_idents(c[2])) & written
        ]
    comparisons.sort(key=lambda c: isinstance(c[1], IntLit) or isinstance(c[2], IntLit))
    for op, left, right in comparisons:
        a, b = expr_to_source(left), expr_to_source(right)
        if op == "<":
            add(f"{b} - {a}")
        elif op == "<=":
            add(f"{b} - {a} + 1")
        elif op == ">":
            add(f"{a} - {b}")
        elif op == ">=":
            add(f"{a} - {b} + 1")
        elif op == "#":
            add(f"{b} - {a}")
            add(f"{a} - {b}")
    return out


# ---------------------------------------------------------------------------
# The transformation
# ---------------------------------------------------------------------------


def reject_annotations(source: str) -> None:
    idx = source.find("(*@")
    if idx >= 0:
        line = source.count("\n", 0, idx) + 1
        raise SemanticError(
            "--pure: (*@ ... *) annotations are not allowed; contracts come from code only",
            line,
            idx - source.rfind("\n", 0, idx),
        )


def _assert_callees(module: Module) -> set[str]:
    names: set[str] = set()

    def procs(pds):
        for pd in pds:
            yield pd
            yield from procs(pd.nested)

    bodies = [pd.body for pd in procs(module.procs)] + [module.body]
    for body in bodies:
        for stmt in _stmts(body):
            if isinstance(stmt, Assert):
                for node in _walk(stmt.cond):
                    if isinstance(node, CallExpr) and isinstance(node.callee, Ident):
                        names.add(node.callee.name)
    return names


def _link_invariants(module: Module, info: PureInfo) -> set[str]:
    records = [td for td in module.types if isinstance(td.type_expr, RecordTypeExpr)]
    linked: set[str] = set()
    for td in records:
        names = [td.name + "Inv", td.name + "Invariant"]
        if len(records) == 1:
            names += ["Inv", "Invariant"]
        for pd in module.procs:
            if pd.name not in names or pd.return_type is not None or len(pd.params) != 1:
                continue
            param = pd.params[0]
            if not param.by_var or not isinstance(param.type_expr, NamedTypeExpr):
                continue
            if param.type_expr.name != td.name:
                continue
            if not pd.body or not all(isinstance(s, Assert) for s in pd.body):
                continue
            td.annotations.append(AnnotationBlock(f"invariant: {pd.name}", td.pos.line, td.pos.col))
            info.invariant_links.append((td.name, pd.name))
            linked.add(pd.name)
            break
    return linked


def _purify_proc(
    pd: ProcDecl,
    globals_: set[str],
    consts: set[str],
    inv_procs: set[str],
    helpers: set[str],
    info: PureInfo,
) -> None:
    for nested in pd.nested:
        _purify_proc(nested, globals_ | {p.name for p in pd.params} | {v.name for v in pd.vars},
                     consts | {c.name for c in pd.consts}, inv_procs, helpers, info)
    if pd.name in inv_procs or pd.name in helpers or pd.heading_only:
        return
    locals_ = {v.name for v in pd.vars}
    value_params = {p.name for p in pd.params if not p.by_var}
    body = pd.body

    def is_inv_call(stmt: Stmt) -> bool:
        return (
            isinstance(stmt, CallStmt)
            and isinstance(stmt.callee, Ident)
            and stmt.callee.name in inv_procs
        )

    result_local: Optional[str] = None
    if pd.return_type is not None and body and isinstance(body[-1], Return):
        ret = body[-1].value
        if isinstance(ret, Ident) and ret.name in locals_:
            result_local = ret.name

    # -- entry prefix: preconditions and snapshots -------------------------
    snapshots: dict[str, Expr] = {}
    prefix: list[Stmt] = []
    pre_asserts: list[Assert] = []
    for stmt in body:
        if isinstance(stmt, Assert):
            pre_asserts.append(stmt)
            prefix.append(stmt)
            continue
        if is_inv_call(stmt):
            prefix.append(stmt)
            continue
        if (
            isinstance(stmt, Assign)
            and isinstance(stmt.target, Ident)
            and stmt.target.name in locals_
            and stmt.target.name not in snapshots
            and stmt.target.name != result_local
            and _is_snapshot_value(stmt.value)
            and not (free_idents(stmt.value) & locals_)
        ):
            snapshots[stmt.target.name] = stmt.value
            prefix.append(stmt)
            continue
        break
    # A snapshot local must never be written again.
    others_written = written_roots(body, skip={id(s) for s in prefix})
    for name in list(snapshots):
        if name in others_written:
            del snapshots[name]
    blocks: list[AnnotationBlock] = []
    for stmt in pre_asserts:
        text = expr_to_source(stmt.cond)
        if free_idents(stmt.cond) & locals_:
            info.clauses.append(ClauseNote(pd.name, stmt.pos.line, "check", text, "mentions a local"))
            continue
        stmt.tag = "requires"
        blocks.append(AnnotationBlock(f"requires: {text}", stmt.pos.line, stmt.pos.col))
        info.clauses.append(ClauseNote(pd.name, stmt.pos.line, "requires", text))

    # -- exit suffix: postconditions ----------------------------------------
    end = len(body)
    if pd.return_type is not None and body and isinstance(body[-1], Return):
        end -= 1
    start = end
    while start > len(prefix) and (isinstance(body[start - 1], Assert) or is_inv_call(body[start - 1])):
        start -= 1
    post_asserts = [s for s in body[start:end] if isinstance(s, Assert)]
    if pd.return_type is not None and result_local is None and post_asserts:
        # RETURN of an expression: the result is not named by a local.
        pass
    modified_value_params = value_params & written_roots(body)
    for stmt in post_asserts:
        src = expr_to_source(stmt.cond)
        ok = True
        reason = ""

        def subst(node: Expr) -> Optional[Expr]:
            nonlocal ok, reason
            root = designator_root(node) if isinstance(node, (Ident, Field, Index, Deref, TypeGuard)) else None
            if root is None:
                return None
            if root == result_local and isinstance(node, Ident):
                return _raw("result", node.pos)
            if root in snapshots:
                # The whole designator is an old value when its index
                # expressions read only snapshots and constants.
                inner_ids = free_idents(node) - {root}
                if inner_ids - set(snapshots) - consts:
                    ok, reason = False, "index of an old value reads a current value"
                    return None
                replaced = _replace(
                    node,
                    lambda n: copy.deepcopy(snapshots[n.name]) if isinstance(n, Ident) and n.name in snapshots else None,
                )
                return _raw(f"old ({expr_to_source(replaced)})", node.pos)
            return None

        new_cond = _replace(stmt.cond, subst)
        text = expr_to_source(new_cond)
        remaining = free_idents(new_cond) & locals_
        if ok and remaining:
            ok, reason = False, f"mentions local(s) {', '.join(sorted(remaining))}"
        if ok and free_idents(new_cond) & modified_value_params:
            ok, reason = False, "mentions a value parameter that the body changes"
        if not ok:
            info.clauses.append(ClauseNote(pd.name, stmt.pos.line, "check", src, reason))
            continue
        stmt.tag = "ensures"
        blocks.append(AnnotationBlock(f"ensures: {text}", stmt.pos.line, stmt.pos.col))
        info.clauses.append(ClauseNote(pd.name, stmt.pos.line, "ensures", text))
    pd.annotations.extend(blocks)


def _collect_loops(proc_name: str, body: list[Stmt], info: PureInfo) -> None:
    for stmt in _stmts(body):
        if isinstance(stmt, While):
            written = written_roots(stmt.body)
            info.loops.append(LoopInfo(proc_name, stmt, ranking_candidates(stmt.cond, written=written)))
        elif isinstance(stmt, Repeat):
            written = written_roots(stmt.body)
            info.loops.append(LoopInfo(proc_name, stmt, ranking_candidates(stmt.cond, until=True, written=written)))


def purify(module: Module, choices: Optional[dict[int, Optional[int]]] = None) -> PureInfo:
    """Turn the code conventions of *module* into contract annotations.

    *choices* maps a loop's index (in :attr:`PureInfo.loops` order) to the
    candidate ranking function to use, or None for no variant (termination
    UNKNOWN).  A loop that is not in *choices* uses its first candidate.
    """
    choices = choices or {}
    info = PureInfo()
    inv_procs = _link_invariants(module, info)
    helpers = _assert_callees(module) - inv_procs
    info.helpers = helpers
    globals_ = {v.name for v in module.vars}
    consts = {c.name for c in module.consts}

    def procs(pds):
        for pd in pds:
            yield pd
            yield from procs(pd.nested)

    _SIGNATURES.clear()
    for pd in procs(module.procs):
        _SIGNATURES[pd.name] = [p.by_var for p in pd.params]
    for pd in module.procs:
        _purify_proc(pd, globals_, consts, inv_procs, helpers, info)
    for pd in procs(module.procs):
        _collect_loops(pd.name, pd.body, info)
    _collect_loops("<module>", module.body, info)
    for idx, loop in enumerate(info.loops):
        choice = choices.get(idx, 0 if loop.candidates else None)
        variant = None
        if choice is not None and choice < len(loop.candidates):
            loop.chosen = loop.candidates[choice]
            variant = Parser.parse_spec_expression(loop.chosen, loop.stmt.pos.line)
        annotation = LoopAnnotation(variant=variant, variant_pos=loop.stmt.pos if variant is not None else None)
        annotation.pure_no_variant = variant is None  # type: ignore[attr-defined]
        loop.stmt.loop_annotation = annotation
    return info


# ---------------------------------------------------------------------------
# Driver with ranking-function search
# ---------------------------------------------------------------------------


def _variant_status(report, pos: Pos) -> Optional[str]:
    """"failed" or "unknown" if a loop-variant obligation at *pos* is not
    PROVED, "proved" if all are, None if there is none."""
    seen = False
    worst = "proved"
    for proc in report.procedures:
        for res in proc.results:
            ob = res.obligation
            if ob.kind == "loop_variant" and ob.pos == pos:
                seen = True
                if res.status == "failed":
                    return "failed"
                if res.status != "proved" and not (res.reason or "").startswith("relies on helper"):
                    # (UNKNOWN only because a helper is not verified is a
                    # knock-on, not a verdict on this candidate.)
                    worst = "unknown"
    return worst if seen else None


def verify_pure(
    source: str,
    filename: str = "<input>",
    *,
    analyze_kwargs: Optional[dict] = None,
    verify_kwargs: Optional[dict] = None,
    max_rounds: int = 12,
):
    """Verify *source* in pure mode.  Returns ``(report, PureInfo)``."""
    from .semantics import analyze_module
    from .verifier import verify_module

    reject_annotations(source)
    analyze_kwargs = analyze_kwargs or {}
    verify_kwargs = verify_kwargs or {}
    choices: dict[int, Optional[int]] = {}
    report = info = None
    redo: Optional[set[str]] = None
    rounds = max_rounds
    done = 0
    while done <= rounds:
        done += 1
        module = parse_module(source)
        info = purify(module, choices)
        try:
            minfo = analyze_module(module, filename, **analyze_kwargs)
        except SemanticError as exc:
            # An ill-typed candidate (e.g. a CHAR difference): drop it.
            bad = [
                idx for idx, loop in enumerate(info.loops)
                if loop.chosen is not None and loop.stmt.pos.line == exc.line
            ]
            if not bad:
                raise
            for idx in bad:
                nxt = (choices.get(idx, 0) or 0) + 1
                choices[idx] = nxt if nxt < len(info.loops[idx].candidates) else None
            rounds += 1
            redo = None
            continue
        if report is None or redo is None:
            report = verify_module(minfo, **verify_kwargs)
        else:
            # Only the procedures whose loop got a new candidate (none of
            # them a helper, so no other procedure depends on them).
            partial = verify_module(minfo, only=redo, **verify_kwargs)
            fresh = {p.name: p for p in partial.procedures}
            report.procedures = [fresh.get(p.name, p) for p in report.procedures]
        # A FAILED candidate is rejected at once.  An UNKNOWN one may only
        # be a knock-on (a helper whose own loop has a wrong candidate makes
        # its users UNKNOWN), so it is rejected only in a round where no
        # candidate failed.
        failed, unknown = [], []
        for idx, loop in enumerate(info.loops):
            if loop.chosen is None:
                continue
            status = _variant_status(report, loop.stmt.pos)
            if status == "failed":
                failed.append(idx)
            elif status == "unknown":
                unknown.append(idx)
        changed = False
        redo = set()
        for idx in failed or unknown:
            loop = info.loops[idx]
            nxt = (choices.get(idx, 0) or 0) + 1
            choices[idx] = nxt if nxt < len(loop.candidates) else None
            changed = True
            redo.add(loop.proc)
        top = {pd.name for pd in module.procs}
        if redo & info.helpers or not redo <= top:
            redo = None
        rounds = max(rounds, max((len(l.candidates) for l in info.loops), default=0))
        if not changed:
            break
    return report, info


__all__ = ["purify", "verify_pure", "reject_annotations", "ranking_candidates", "PureInfo"]
