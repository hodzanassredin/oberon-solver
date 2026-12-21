"""Helper procedures: real Oberon-07 functions used in specifications.

A *helper* is an ordinary Oberon-07 function procedure that is called from a
specification: from a contract annotation (``requires``/``ensures``/
``definition``/loop-head ``invariant``), or from an ``ASSERT`` condition when
the function has no ``requires``/``ensures`` of its own.  A function that
carries a ``(*@ definition: ... *)`` clause is a helper as well.  Because a
helper is real code, the module still compiles and runtime ``ASSERT`` checks
work.

The verifier checks that a helper is pure and terminating and derives its
logical meaning from its code (this derivation belongs to the trusted bridge,
see ``TCB.md``):

* loop-free body (assignments to locals, final ``RETURN e``): the derived
  definition is ``e`` with the assignments substituted;
* one ``WHILE`` loop (assignments before the loop, leading invariant
  ``ASSERT``s and assignments in the body, final ``RETURN``): the derived
  definition is a recursive function over the loop variables::

      H(p) = H$loop(q, init)
      H$loop(q, v) = IF cond THEN H$loop(q, update) ELSE result

  where ``q`` are the parameters that the loop (condition, updates, result)
  actually reads.  A parameter that only feeds the initial values is not a
  parameter of ``H$loop``, so ``H(a, i, s)`` with ``i``/``s`` copied into the
  loop variables unfolds to the same ``H$loop`` term for every start state
  (this lets a caller state "finishing the fold from here gives the answer"
  as a loop invariant).  Dropping an unread argument does not change the
  function, so this is sound.

  It is emitted to Z3 as ``define-fun-rec``.

Anything else is rejected with an "unsupported helper shape" error.
"""

from __future__ import annotations

from dataclasses import dataclass, field
from typing import TYPE_CHECKING, Optional

from .errors import Pos, SemanticError
from .oberon_ast import (
    Assert,
    Assign,
    BinOp,
    BoolLit,
    CallExpr,
    Expr,
    Field,
    Ident,
    Index,
    IntLit,
    QuantExpr,
    Return,
    Stmt,
    UnOp,
    While,
)
from .typesys import ArrayType, PrimType, Type

if TYPE_CHECKING:  # pragma: no cover
    from .oberon_ast import ProcDecl
    from .semantics import ConstValue, ProcInfo, SpecFunction


@dataclass
class DerivedLoop:
    """Recursive definition derived from a single-WHILE helper."""

    loop_vars: list[tuple[str, Type]]
    init: list[Expr]
    cond: Expr
    updates: list[Expr]
    result: Expr
    # Parameters read by the loop condition, updates or result (in order).
    loop_params: list[str] = field(default_factory=list)


@dataclass
class HelperInfo:
    name: str
    derived_body: Optional[Expr] = None
    derived_loop: Optional[DerivedLoop] = None
    derived_text: str = ""
    calls: set[str] = field(default_factory=set)


# Builtins that a helper may call: pure, total on their checked domain (the
# helper body is verified like any procedure, so shift counts etc. are
# proved there), and modelled exactly by the verifier.
PURE_BUILTINS = {"LEN", "ORD", "ODD", "ABS", "ASR", "LSL"}


def free_idents(expr: Expr) -> set[str]:
    """Identifiers read by *expr* (callee names excluded)."""
    found: set[str] = set()

    def rec(e: Expr) -> None:
        if isinstance(e, Ident):
            found.add(e.name)
        elif isinstance(e, Index):
            rec(e.base)
            rec(e.index)
        elif isinstance(e, Field):
            rec(e.base)
        elif isinstance(e, CallExpr):
            for arg in e.args:
                rec(arg)
        elif isinstance(e, BinOp):
            rec(e.left)
            rec(e.right)
        elif isinstance(e, UnOp):
            rec(e.operand)

    rec(expr)
    return found


def _err(message: str, pos: Pos) -> SemanticError:
    return SemanticError(message, pos.line, pos.col)


def substitute(expr: Expr, env: dict[str, Expr], *, unassigned: set[str], helper: str) -> Expr:
    """Replace local identifiers by their current symbolic expressions."""

    def rec(e: Expr) -> Expr:
        if isinstance(e, (IntLit, BoolLit)):
            return e
        if isinstance(e, Ident):
            if e.name in env:
                return env[e.name]
            if e.name in unassigned:
                raise _err(
                    f"helper {helper!r}: local {e.name!r} is used before it is assigned",
                    e.pos,
                )
            return e
        if isinstance(e, Index):
            return Index(rec(e.base), rec(e.index), e.pos)
        if isinstance(e, Field):
            return Field(rec(e.base), e.name, e.pos)
        if isinstance(e, CallExpr):
            return CallExpr(e.callee, [rec(a) for a in e.args], e.pos)
        if isinstance(e, BinOp):
            return BinOp(e.op, rec(e.left), rec(e.right), e.pos)
        if isinstance(e, UnOp):
            return UnOp(e.op, rec(e.operand), e.pos)
        raise _err(f"helper {helper!r}: unsupported expression in helper code", e.pos)

    return rec(expr)


def _check_pure_expr(
    expr: Expr,
    *,
    helper: str,
    allowed: set[str],
    helper_names: set[str],
    calls: set[str],
) -> None:
    def rec(e: Expr) -> None:
        if isinstance(e, (IntLit, BoolLit)):
            return
        if isinstance(e, Ident):
            if e.name not in allowed:
                raise _err(
                    f"helper {helper!r} is not pure: it reads {e.name!r}, which is not a "
                    "parameter, local variable or constant (helpers may not read globals)",
                    e.pos,
                )
            return
        if isinstance(e, QuantExpr):
            raise _err(f"helper {helper!r}: quantifiers are not executable code", e.pos)
        if isinstance(e, Index):
            rec(e.base)
            rec(e.index)
            return
        if isinstance(e, Field):
            if isinstance(e.base, Ident) and e.base.name == "SYSTEM":
                raise _err(f"helper {helper!r} is not pure: it uses SYSTEM", e.pos)
            rec(e.base)
            return
        if isinstance(e, CallExpr):
            callee = e.callee
            if isinstance(callee, Field) and isinstance(callee.base, Ident) and callee.base.name == "SYSTEM":
                raise _err(f"helper {helper!r} is not pure: it uses SYSTEM.{callee.name}", e.pos)
            if not isinstance(callee, Ident):
                raise _err(f"helper {helper!r}: unsupported call", e.pos)
            if callee.name in PURE_BUILTINS:
                for arg in e.args:
                    rec(arg)
                return
            if callee.name not in helper_names:
                raise _err(
                    f"helper {helper!r} is not pure: it calls {callee.name!r}, which is not a "
                    "helper (only the builtins " + ", ".join(sorted(PURE_BUILTINS)) + " and other "
                    "pure helper functions may be called)",
                    e.pos,
                )
            calls.add(callee.name)
            for arg in e.args:
                rec(arg)
            return
        if isinstance(e, BinOp):
            rec(e.left)
            rec(e.right)
            return
        if isinstance(e, UnOp):
            rec(e.operand)
            return
        raise _err(f"helper {helper!r}: unsupported expression", getattr(e, "pos", Pos(0, 0)))

    rec(expr)


def analyze_helper(
    proc: "ProcInfo",
    decl: "ProcDecl",
    helper_names: set[str],
    constants: dict[str, "ConstValue"],
) -> HelperInfo:
    """Check purity/termination/shape of a helper and derive its definition."""
    name = proc.name
    pos = proc.pos
    if proc.return_type is None or not (
        isinstance(proc.return_type, PrimType) and proc.return_type.kind in {"int", "bool"}
    ):
        raise _err(f"helper {name!r} must be a function returning INTEGER or BOOLEAN", pos)
    for param in proc.params:
        if param.by_var:
            raise _err(
                f"helper {name!r} is not pure: VAR parameter {param.name!r} "
                "(helpers take value parameters only)",
                param.pos,
            )
        ok = (isinstance(param.type, PrimType) and param.type.kind in {"int", "bool"}) or (
            isinstance(param.type, ArrayType) and param.type.elem.kind in {"int", "char"}
        )
        if not ok:
            raise _err(
                f"helper {name!r}: parameter {param.name!r} must be INTEGER, BOOLEAN or an "
                "array of INTEGER or CHAR",
                param.pos,
            )
    if proc.contract.requires or proc.contract.ensures:
        raise _err(
            f"helper {name!r} must not have requires/ensures: its meaning is its code "
            "(state the intended meaning with '(*@ definition: ... *)')",
            pos,
        )
    for local in proc.locals.values():
        if not (isinstance(local.type, PrimType) and local.type.kind in {"int", "bool"}):
            raise _err(
                f"helper {name!r}: local {local.name!r} must be INTEGER or BOOLEAN",
                local.pos,
            )

    params = {p.name for p in proc.params}
    locals_ = set(proc.locals)
    allowed = params | locals_ | set(constants)
    calls: set[str] = set()

    def pure(e: Expr) -> None:
        _check_pure_expr(e, helper=name, allowed=allowed, helper_names=helper_names, calls=calls)

    body = list(proc.body)
    if not body or not isinstance(body[-1], Return) or body[-1].value is None:
        raise _err(f"helper {name!r} must end with RETURN expression", pos)
    ret_expr = body[-1].value
    body = body[:-1]

    shape_msg = (
        f"unsupported helper shape in {name!r}: supported are (a) assignments to local "
        "variables followed by RETURN, and (b) assignments, one WHILE loop whose body is "
        "leading invariant ASSERTs plus assignments to locals, then RETURN"
    )

    def check_assign(stmt: Stmt) -> Assign:
        if not isinstance(stmt, Assign):
            raise _err(shape_msg, stmt.pos)
        if not isinstance(stmt.target, Ident) or stmt.target.name not in locals_:
            raise _err(
                f"helper {name!r} is not pure: it assigns to something other than a "
                "local variable",
                stmt.pos,
            )
        pure(stmt.value)
        return stmt

    loops = [s for s in body if isinstance(s, While)]
    if len(loops) > 1:
        raise _err(shape_msg + " (more than one loop)", loops[1].pos)

    unassigned = set(locals_)
    env: dict[str, Expr] = {}
    idx = 0
    while idx < len(body) and not isinstance(body[idx], While):
        stmt = check_assign(body[idx])
        target = stmt.target.name  # type: ignore[union-attr]
        env[target] = substitute(stmt.value, env, unassigned=unassigned, helper=name)
        unassigned.discard(target)
        idx += 1
    pure(ret_expr)

    if idx == len(body):
        derived = substitute(ret_expr, env, unassigned=unassigned, helper=name)
        from .printer import expr_to_source

        args = ", ".join(p.name for p in proc.params)
        return HelperInfo(
            name,
            derived_body=derived,
            derived_text=f"{name}({args}) = {expr_to_source(derived)}",
            calls=calls,
        )

    loop = body[idx]
    assert isinstance(loop, While)
    if idx != len(body) - 1:
        raise _err(shape_msg + " (statements after the loop)", body[idx + 1].pos)
    if loop.loop_annotation is None or loop.loop_annotation.variant is None:
        raise _err(
            f"helper {name!r} must terminate: its loop needs a variant annotation "
            "'(*@ decreases: V *)' right after 'WHILE ... DO'",
            loop.pos,
        )
    pure(loop.cond)
    pure(loop.loop_annotation.variant)
    loop_body = list(loop.body)
    while loop_body and isinstance(loop_body[0], Assert):
        loop_body.pop(0)
    loop_vars: list[str] = []
    for stmt in loop_body:
        assign = check_assign(stmt)
        target = assign.target.name  # type: ignore[union-attr]
        if target not in loop_vars:
            loop_vars.append(target)
    for var in loop_vars:
        if var in unassigned:
            raise _err(
                f"helper {name!r}: loop variable {var!r} must be initialised before the loop",
                loop.pos,
            )
    loop_env = dict(env)
    for var in loop_vars:
        loop_env[var] = Ident(var, loop.pos)
    cond = substitute(loop.cond, loop_env, unassigned=unassigned, helper=name)
    current = dict(loop_env)
    for stmt in loop_body:
        assert isinstance(stmt, Assign) and isinstance(stmt.target, Ident)
        current[stmt.target.name] = substitute(stmt.value, current, unassigned=unassigned, helper=name)
    updates = [current[var] for var in loop_vars]
    result = substitute(ret_expr, loop_env, unassigned=unassigned, helper=name)
    init = [env[var] for var in loop_vars]
    read: set[str] = set()
    for e in [cond, result, *updates]:
        read |= free_idents(e)
    loop_params = [p.name for p in proc.params if p.name in read]

    from .printer import expr_to_source

    pnames = [p.name for p in proc.params]
    loop_name = f"{name}$loop"
    outer = (
        f"{name}({', '.join(pnames)}) = "
        f"{loop_name}({', '.join(loop_params + [expr_to_source(e) for e in init])})"
    )
    inner = (
        f"{loop_name}({', '.join(loop_params + loop_vars)}) = IF {expr_to_source(cond)} THEN "
        f"{loop_name}({', '.join(loop_params + [expr_to_source(e) for e in updates])}) "
        f"ELSE {expr_to_source(result)}"
    )
    return HelperInfo(
        name,
        derived_loop=DerivedLoop(
            loop_vars=[(var, proc.locals[var].type) for var in loop_vars],
            init=init,
            loop_params=loop_params,
            cond=cond,
            updates=updates,
            result=result,
        ),
        derived_text=f"{outer}; {inner}",
        calls=calls,
    )


__all__ = ["DerivedLoop", "HelperInfo", "analyze_helper", "free_idents", "substitute"]
