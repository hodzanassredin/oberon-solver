"""Translate Oberon specification helper definitions into FOL definitions.

The main verifier still evaluates helper calls to SMT terms for the direct Z3
query.  For the proof handoff we keep the helper names as formal definitions:
the agent sees ``AllLess(a, lo, key)`` together with its definition instead of
only the unfolded quantifier formula, and the proof kernel unfolds definitions
when it checks a proof.
"""

from __future__ import annotations

from typing import TYPE_CHECKING

from .fol import (
    ARRAY_INT,
    BOOL,
    INT,
    App,
    BoolConst,
    Definition,
    Exists,
    Forall,
    IntConst,
    Var,
    validate_definitions,
)
from .oberon_ast import (
    BinOp,
    BoolLit,
    CallExpr,
    Field,
    Ident,
    Index,
    IntLit,
    OldExpr,
    QuantExpr,
    ResultExpr,
    UnOp,
)
from .typesys import ArrayType, PrimType

if TYPE_CHECKING:  # pragma: no cover - typing only
    from .semantics import ModuleInfo, SpecFunction


_FOL_BUILTINS = {
    "and",
    "or",
    "not",
    "=>",
    "=",
    "+",
    "-",
    "*",
    "div",
    "mod",
    "select",
    "store",
    "len",
    "<",
    "<=",
    ">",
    ">=",
}


def _sort_of_type(typ) -> str:
    if isinstance(typ, PrimType):
        if typ.kind == "int":
            return INT
        if typ.kind == "bool":
            return BOOL
    if isinstance(typ, ArrayType) and typ.elem.kind == "int":
        return ARRAY_INT
    raise ValueError(f"specification helper type {typ!r} cannot be translated to FOL")


def _translate_expr(
    expr,
    env: dict[str, str],
    constants: dict,
    functions: dict[str, "SpecFunction"],
):
    if isinstance(expr, IntLit):
        return IntConst(expr.value)
    if isinstance(expr, BoolLit):
        return BoolConst(expr.value)
    if isinstance(expr, Ident):
        if expr.name in env:
            return Var(expr.name, env[expr.name])
        cv = constants.get(expr.name)
        if cv is not None:
            if cv.type.kind == "int":
                return IntConst(int(cv.value))
            if cv.type.kind == "bool":
                return BoolConst(bool(cv.value))
        raise ValueError(f"unknown identifier {expr.name!r} in specification definition")
    if isinstance(expr, Field):
        raise ValueError("record fields are not supported in specification definitions")
    if isinstance(expr, Index):
        base = _translate_expr(expr.base, env, constants, functions)
        index = _translate_expr(expr.index, env, constants, functions)
        return App("select", (base, index), INT)
    if isinstance(expr, CallExpr):
        if not isinstance(expr.callee, Ident):
            raise ValueError("method calls are not supported in specification definitions")
        name = expr.callee.name
        args = tuple(
            _translate_expr(arg, env, constants, functions) for arg in expr.args
        )
        if name == "LEN":
            if len(args) != 1:
                raise ValueError("LEN expects one argument")
            return App("len", args, INT)
        function = functions.get(name)
        if function is not None:
            if name in _FOL_BUILTINS:
                raise ValueError(f"specification helper {name!r} conflicts with a FOL builtin")
            return App(name, args, _sort_of_type(function.return_type))
        raise ValueError(f"unsupported call {name!r} in specification definition")
    if isinstance(expr, BinOp):
        op = expr.op
        left = _translate_expr(expr.left, env, constants, functions)
        right = _translate_expr(expr.right, env, constants, functions)
        if op == "&":
            return App("and", (left, right), BOOL)
        if op in {"|", "OR"}:
            return App("or", (left, right), BOOL)
        if op == "->":
            return App("=>", (left, right), BOOL)
        if op == "=":
            return App("=", (left, right), BOOL)
        if op == "#":
            return App("not", (App("=", (left, right), BOOL),), BOOL)
        if op in {"<", "<=", ">", ">="}:
            return App(op, (left, right), BOOL)
        if op in {"+", "-", "*"}:
            return App(op, (left, right), INT)
        if op == "DIV":
            return App("div", (left, right), INT)
        if op == "MOD":
            return App("mod", (left, right), INT)
        raise ValueError(f"unsupported operator {op!r} in specification definition")
    if isinstance(expr, UnOp):
        operand = _translate_expr(expr.operand, env, constants, functions)
        if expr.op == "-":
            return App("-", (operand,), INT)
        if expr.op == "~":
            return App("not", (operand,), BOOL)
        raise ValueError(f"unsupported unary operator {expr.op!r}")
    if isinstance(expr, QuantExpr):
        env2 = dict(env)
        for name in expr.vars:
            env2[name] = INT
        domain = _translate_expr(expr.domain, env2, constants, functions)
        body = _translate_expr(expr.body, env2, constants, functions)
        if expr.kind == "forall":
            translated = App("=>", (domain, body), BOOL)
            for name in reversed(expr.vars):
                translated = Forall(Var(name, INT), translated)
        elif expr.kind == "exists":
            translated = App("and", (domain, body), BOOL)
            for name in reversed(expr.vars):
                translated = Exists(Var(name, INT), translated)
        else:
            raise ValueError(f"unsupported quantifier kind {expr.kind!r}")
        return translated
    if isinstance(expr, (OldExpr, ResultExpr)):
        raise ValueError(f"{type(expr).__name__} is not allowed in specification definitions")
    raise ValueError(f"unsupported expression {type(expr).__name__}")


def spec_function_definitions(module: "ModuleInfo") -> list[Definition]:
    """Return formal FOL definitions for all helper functions of a module."""
    definitions: list[Definition] = []
    functions = module.spec_functions
    for name, function in functions.items():
        if name in _FOL_BUILTINS:
            raise ValueError(
                f"specification helper {name!r} conflicts with a FOL builtin"
            )
        env = {
            param.name: _sort_of_type(param.type) for param in function.params
        }
        params = tuple(
            Var(param.name, _sort_of_type(param.type)) for param in function.params
        )
        body = _translate_expr(
            function.body,
            env,
            module.constants,
            functions,
        )
        definitions.append(
            Definition(
                name,
                params,
                _sort_of_type(function.return_type),
                body,
            )
        )
    # Let FOL validate signatures, bodies and recursive cycles before the
    # definitions are handed to the proof packet.
    validate_definitions(definitions)
    return definitions


__all__ = ["spec_function_definitions"]
