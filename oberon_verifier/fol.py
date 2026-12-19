"""First-order formulas for the Phase-3 proof subsystem.

The formula language is intentionally small: integers, booleans, arrays
``(Array Int Int)``, quantifiers, arithmetic, equality and named definitions.
It is used by the classifier, the handoff packet, the agent and the proof
kernel.  Formulas are serialised to JSON, and after definition unfolding they
can be sent to Z3 as SMT-LIB.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass
from typing import Iterable, Optional, Union

INT = "Int"
BOOL = "Bool"
ARRAY_INT = "ArrayIntInt"

SORTS = {INT, BOOL, ARRAY_INT}


def smt_sort(sort: str) -> str:
    if sort == INT:
        return "Int"
    if sort == BOOL:
        return "Bool"
    if sort == ARRAY_INT:
        return "(Array Int Int)"
    raise ValueError(f"unknown sort {sort!r}")


# ---------------------------------------------------------------------------
# Formula nodes
# ---------------------------------------------------------------------------


@dataclass(frozen=True)
class IntConst:
    value: int
    sort: str = INT


@dataclass(frozen=True)
class BoolConst:
    value: bool
    sort: str = BOOL


@dataclass(frozen=True)
class Var:
    name: str
    sort: str


@dataclass(frozen=True)
class App:
    name: str
    args: tuple["Expr", ...]
    sort: str


@dataclass(frozen=True)
class Quant:
    kind: str  # "forall" or "exists"
    var: Var
    body: "Expr"
    sort: str = BOOL


Expr = Union[IntConst, BoolConst, Var, App, Quant]


@dataclass(frozen=True)
class Definition:
    name: str
    params: tuple[Var, ...]
    ret_sort: str
    body: Expr


# ---------------------------------------------------------------------------
# Constructors
# ---------------------------------------------------------------------------


def int_val(value: int) -> IntConst:
    return IntConst(int(value))


def bool_val(value: bool) -> BoolConst:
    return BoolConst(bool(value))


def v(name: str, sort: str = INT) -> Var:
    return Var(name, sort)


def app(name: str, *args: Expr) -> App:
    return App(name, tuple(args), _builtin_return_sort(name, args))


def true() -> BoolConst:
    return BoolConst(True)


def false() -> BoolConst:
    return BoolConst(False)


def Not(a: Expr) -> App:
    return App("not", (a,), BOOL)


def And(*args: Expr) -> App:
    if not args:
        return App("and", (), BOOL)
    return App("and", tuple(args), BOOL)


def Or(*args: Expr) -> App:
    if not args:
        return App("or", (), BOOL)
    return App("or", tuple(args), BOOL)


def Implies(a: Expr, b: Expr) -> App:
    return App("=>", (a, b), BOOL)


def Iff(a: Expr, b: Expr) -> App:
    return App("=", (a, b), BOOL)


def Eq(a: Expr, b: Expr) -> App:
    return App("=", (a, b), BOOL)


def Neq(a: Expr, b: Expr) -> App:
    return Not(Eq(a, b))


def Lt(a: Expr, b: Expr) -> App:
    return App("<", (a, b), BOOL)


def Le(a: Expr, b: Expr) -> App:
    return App("<=", (a, b), BOOL)


def Gt(a: Expr, b: Expr) -> App:
    return App(">", (a, b), BOOL)


def Ge(a: Expr, b: Expr) -> App:
    return App(">=", (a, b), BOOL)


def Add(*args: Expr) -> App:
    return App("+", tuple(args), INT)


def Sub(a: Expr, b: Expr) -> App:
    return App("-", (a, b), INT)


def Neg(a: Expr) -> App:
    return App("-", (a,), INT)


def Mul(*args: Expr) -> App:
    return App("*", tuple(args), INT)


def Div(a: Expr, b: Expr) -> App:
    return App("div", (a, b), INT)


def Mod(a: Expr, b: Expr) -> App:
    return App("mod", (a, b), INT)


def Forall(var: Var, body: Expr) -> Quant:
    return Quant("forall", var, body, BOOL)


def Exists(var: Var, body: Expr) -> Quant:
    return Quant("exists", var, body, BOOL)


def Select(arr: Expr, index: Expr) -> App:
    return App("select", (arr, index), INT)


def Store(arr: Expr, index: Expr, value: Expr) -> App:
    return App("store", (arr, index, value), ARRAY_INT)


def Len(arr: Expr) -> App:
    return App("len", (arr,), INT)


_BUILTIN_NAMES = {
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
    "<",
    "<=",
    ">",
    ">=",
    "select",
    "store",
    "len",
}


def _builtin_return_sort(name: str, args: tuple[Expr, ...]) -> str:
    if name in {"and", "or", "not", "=>", "<", "<=", ">", ">=", "="}:
        return BOOL
    if name in {"+", "-", "*", "div", "mod"}:
        return INT
    if name == "select":
        return INT
    if name == "store":
        return ARRAY_INT
    if name == "len":
        return INT
    # User-defined function names get their sort supplied by the caller via
    # an explicit App construction; `app` is only for builtins.
    return ""


# ---------------------------------------------------------------------------
# Free variables and substitution
# ---------------------------------------------------------------------------


AllVarNames = set[str]


def free_vars(expr: Expr) -> dict[str, str]:
    if isinstance(expr, (IntConst, BoolConst)):
        return {}
    if isinstance(expr, Var):
        return {expr.name: expr.sort}
    if isinstance(expr, App):
        out: dict[str, str] = {}
        for arg in expr.args:
            for name, sort in free_vars(arg).items():
                if name in out and out[name] != sort:
                    raise ValueError(f"variable {name!r} used with conflicting sorts")
                out[name] = sort
        return out
    if isinstance(expr, Quant):
        out = free_vars(expr.body)
        out.pop(expr.var.name, None)
        return out
    raise TypeError(f"not a formula node: {expr!r}")


def _fresh_name(base: str, used: set[str]) -> str:
    name = base
    counter = 1
    while name in used:
        name = f"{base}_{counter}"
        counter += 1
    used.add(name)
    return name


def subst(expr: Expr, mapping: dict[str, Expr]) -> Expr:
    """Capture-avoiding substitution of free variables."""
    if isinstance(expr, (IntConst, BoolConst)):
        return expr
    if isinstance(expr, Var):
        return mapping.get(expr.name, expr)
    if isinstance(expr, App):
        return App(
            expr.name,
            tuple(subst(arg, mapping) for arg in expr.args),
            expr.sort,
        )
    if isinstance(expr, Quant):
        # The binder shadows an entry of the same name.
        mapping1 = {k: t for k, t in mapping.items() if k != expr.var.name}
        used: set[str] = set(free_vars(expr.body))
        for term in mapping1.values():
            used.update(free_vars(term))
        used.add(expr.var.name)
        # Capture avoidance: if the binder name occurs free in a substituted
        # term, rename the binder.
        if any(expr.var.name in free_vars(term) for term in mapping1.values()):
            new_name = _fresh_name(expr.var.name, used)
            new_var = Var(new_name, expr.var.sort)
            renamed = subst(expr.body, {expr.var.name: new_var})
            return Quant(expr.kind, new_var, subst(renamed, mapping1), expr.sort)
        return Quant(expr.kind, expr.var, subst(expr.body, mapping1), expr.sort)
    raise TypeError(f"not a formula node: {expr!r}")


def forall_instantiate(expr: Expr, term: Expr) -> Expr:
    if not isinstance(expr, Quant) or expr.kind != "forall":
        raise ValueError("forall_elim requires a universally quantified formula")
    if term.sort != expr.var.sort:
        raise ValueError(
            f"forall_elim sort mismatch: {term.sort} substituted for {expr.var.sort}"
        )
    return subst(expr.body, {expr.var.name: term})


# ---------------------------------------------------------------------------
# Type checking
# ---------------------------------------------------------------------------


def _sig(definitions: dict[str, Definition] | None) -> dict[str, tuple[tuple[str, ...], str]]:
    if definitions is None:
        return {}
    return {
        name: (tuple(p.sort for p in definition.params), definition.ret_sort)
        for name, definition in definitions.items()
    }


def typecheck_expr(
    expr: Expr,
    env: Optional[dict[str, str]] = None,
    definitions: Optional[dict[str, Definition]] = None,
) -> str:
    env = dict(env or {})
    defs = _sig(definitions)

    if isinstance(expr, IntConst):
        if expr.sort != INT:
            raise ValueError("IntConst has a non-INT sort tag")
        return INT
    if isinstance(expr, BoolConst):
        if expr.sort != BOOL:
            raise ValueError("BoolConst has a non-BOOL sort tag")
        return BOOL
    if isinstance(expr, Var):
        if expr.name in env:
            if env[expr.name] != expr.sort:
                raise ValueError(
                    f"variable {expr.name!r} has sort {expr.sort}, expected {env[expr.name]}"
                )
            return expr.sort
        raise ValueError(f"undeclared variable {expr.name!r}")
    if isinstance(expr, Quant):
        if expr.sort != BOOL:
            raise ValueError("quantifier must have sort BOOL")
        if expr.kind not in {"forall", "exists"}:
            raise ValueError(f"unknown quantifier {expr.kind!r}")
        if expr.var.sort not in SORTS:
            raise ValueError(f"unknown sort {expr.var.sort!r}")
        body_env = dict(env)
        body_env[expr.var.name] = expr.var.sort
        body_sort = typecheck_expr(expr.body, body_env, definitions)
        if body_sort != BOOL:
            raise ValueError("quantifier body must be BOOL")
        return BOOL
    if isinstance(expr, App):
        name = expr.name
        arg_sorts = [typecheck_expr(arg, env, definitions) for arg in expr.args]
        def _ret(sort: str) -> str:
            if expr.sort != sort:
                raise ValueError(
                    f"application {name!r} has sort tag {expr.sort}, expected {sort}"
                )
            return sort
        if name in {"and", "or"}:
            if not arg_sorts:
                raise ValueError(f"{name} needs at least one argument")
            if any(s != BOOL for s in arg_sorts):
                raise ValueError(f"{name} expects BOOL arguments")
            return _ret(BOOL)
        if name == "not":
            if arg_sorts != [BOOL]:
                raise ValueError("not expects one BOOL argument")
            return _ret(BOOL)
        if name == "=>":
            if arg_sorts != [BOOL, BOOL]:
                raise ValueError("=> expects two BOOL arguments")
            return _ret(BOOL)
        if name == "=":
            if len(arg_sorts) != 2 or arg_sorts[0] != arg_sorts[1]:
                raise ValueError("= expects two arguments of the same sort")
            return _ret(BOOL)
        if name in {"<", "<=", ">", ">="}:
            if arg_sorts != [INT, INT]:
                raise ValueError(f"{name} expects two INT arguments")
            return _ret(BOOL)
        if name in {"+", "*"}:
            if len(arg_sorts) < 2 or any(s != INT for s in arg_sorts):
                raise ValueError(f"{name} expects at least two INT arguments")
            return _ret(INT)
        if name == "-":
            if len(arg_sorts) not in {1, 2} or any(s != INT for s in arg_sorts):
                raise ValueError("- expects one or two INT arguments")
            return _ret(INT)
        if name in {"div", "mod"}:
            if arg_sorts != [INT, INT]:
                raise ValueError(f"{name} expects two INT arguments")
            return _ret(INT)
        if name == "select":
            if arg_sorts != [ARRAY_INT, INT]:
                raise ValueError("select expects (ArrayIntInt, Int)")
            return _ret(INT)
        if name == "store":
            if arg_sorts != [ARRAY_INT, INT, INT]:
                raise ValueError("store expects (ArrayIntInt, Int, Int)")
            return _ret(ARRAY_INT)
        if name == "len":
            if arg_sorts != [ARRAY_INT]:
                raise ValueError("len expects an ArrayIntInt")
            return _ret(INT)
        if name in defs:
            param_sorts, ret_sort = defs[name]
            if tuple(arg_sorts) != param_sorts:
                raise ValueError(
                    f"definition {name!r} expects {param_sorts}, got {tuple(arg_sorts)}"
                )
            if expr.sort != ret_sort:
                raise ValueError(
                    f"definition {name!r} has result sort {ret_sort}, got {expr.sort}"
                )
            return _ret(ret_sort)
        raise ValueError(f"unknown function {name!r}")
    raise TypeError(f"not a formula node: {expr!r}")


def typecheck_formula(
    expr: Expr,
    env: Optional[dict[str, str]] = None,
    definitions: Optional[dict[str, Definition]] = None,
) -> None:
    sort = typecheck_expr(expr, env, definitions)
    if sort != BOOL:
        raise ValueError("formula must have sort BOOL")


# ---------------------------------------------------------------------------
# Definitions and unfolding
# ---------------------------------------------------------------------------


def validate_definitions(definitions: Iterable[Definition]) -> dict[str, Definition]:
    result: dict[str, Definition] = {}
    for definition in definitions:
        if definition.name in _BUILTIN_NAMES:
            raise ValueError(
                f"definition name {definition.name!r} conflicts with a builtin"
            )
        if definition.name in result:
            raise ValueError(f"duplicate definition {definition.name!r}")
        result[definition.name] = definition

    # Names of definitions used by each body (to reject recursion).
    used: dict[str, set[str]] = {}
    for name, definition in result.items():
        used[name] = _called_user_names(definition.body, result)

    visiting: set[str] = set()
    done: set[str] = set()

    def dfs(name: str) -> None:
        if name in done:
            return
        if name in visiting:
            raise ValueError(f"recursive definition cycle involving {name!r}")
        visiting.add(name)
        for callee in used.get(name, set()):
            dfs(callee)
        visiting.remove(name)
        done.add(name)

    for name in result:
        dfs(name)

    # Typecheck each body with parameters in scope.  All signatures are known
    # at this point, so forward references are allowed.
    for name, definition in result.items():
        param_names = [p.name for p in definition.params]
        if len(param_names) != len(set(param_names)):
            raise ValueError(f"duplicate parameter in definition {name!r}")
        env = {p.name: p.sort for p in definition.params}
        body_sort = typecheck_expr(definition.body, env, result)
        if body_sort != definition.ret_sort:
            raise ValueError(
                f"definition {name!r} declares {definition.ret_sort}, body has {body_sort}"
            )
        free = free_vars(definition.body)
        for var_name, sort in free.items():
            if var_name not in env:
                raise ValueError(
                    f"definition {name!r} has free variable {var_name!r}"
                )
            if env[var_name] != sort:
                raise ValueError(
                    f"definition {name!r}: conflicting sort for {var_name!r}"
                )
    return result


def _called_user_names(expr: Expr, defs: dict[str, Definition]) -> set[str]:
    if isinstance(expr, (IntConst, BoolConst, Var)):
        return set()
    if isinstance(expr, App):
        out: set[str] = set()
        if expr.name in defs:
            out.add(expr.name)
        for arg in expr.args:
            out |= _called_user_names(arg, defs)
        return out
    if isinstance(expr, Quant):
        return _called_user_names(expr.body, defs)
    raise TypeError(f"not a formula node: {expr!r}")


def unfold(expr: Expr, definitions: dict[str, Definition], *, fuel: int = 1000) -> Expr:
    """Replace defined function applications by their bodies."""
    if fuel <= 0:
        raise ValueError("definition unfolding exceeded fuel (recursive definition?)")
    if isinstance(expr, (IntConst, BoolConst, Var)):
        return expr
    if isinstance(expr, Quant):
        return Quant(expr.kind, expr.var, unfold(expr.body, definitions, fuel=fuel - 1), expr.sort)
    if isinstance(expr, App):
        args = tuple(unfold(arg, definitions, fuel=fuel - 1) for arg in expr.args)
        definition = definitions.get(expr.name)
        if definition is None:
            return App(expr.name, args, expr.sort)
        if len(args) != len(definition.params):
            raise ValueError(
                f"definition {expr.name!r} expects {len(definition.params)} args, got {len(args)}"
            )
        mapping = {param.name: arg for param, arg in zip(definition.params, args)}
        body = subst(definition.body, mapping)
        return unfold(body, definitions, fuel=fuel - 1)
    raise TypeError(f"not a formula node: {expr!r}")


def contains_quantifier(expr: Expr) -> bool:
    if isinstance(expr, Quant):
        return True
    if isinstance(expr, App):
        return any(contains_quantifier(arg) for arg in expr.args)
    return False


def count_nodes(expr: Expr) -> int:
    if isinstance(expr, (IntConst, BoolConst, Var)):
        return 1
    if isinstance(expr, App):
        return 1 + sum(count_nodes(arg) for arg in expr.args)
    if isinstance(expr, Quant):
        return 1 + count_nodes(expr.body)
    return 1


# ---------------------------------------------------------------------------
# SMT-LIB encoding (for formulas without user definitions)
# ---------------------------------------------------------------------------


def smt_of_expr(expr: Expr, var_names: dict[str, str]) -> str:
    return _smt_of_expr(expr, var_names, set(var_names.values()))


def _smt_of_expr(expr: Expr, var_names: dict[str, str], used: set[str]) -> str:
    if isinstance(expr, IntConst):
        return _smt_int(expr.value)
    if isinstance(expr, BoolConst):
        return "true" if expr.value else "false"
    if isinstance(expr, Var):
        if expr.name not in var_names:
            raise ValueError(f"missing SMT name for variable {expr.name!r}")
        return var_names[expr.name]
    if isinstance(expr, Quant):
        base = "q_" + re.sub(r"[^A-Za-z0-9_]", "_", expr.var.name)
        name = base
        counter = 1
        while name in used:
            name = f"{base}_{counter}"
            counter += 1
        new_used = set(used)
        new_used.add(name)
        new_map = dict(var_names)
        new_map[expr.var.name] = name
        return (
            f"({expr.kind} (({name} {smt_sort(expr.var.sort)})) "
            f"{_smt_of_expr(expr.body, new_map, new_used)})"
        )
    if isinstance(expr, App):
        name = expr.name
        args = [_smt_of_expr(arg, var_names, used) for arg in expr.args]
        if name in {"and", "or", "+", "*"}:
            if not args:
                return "true" if name == "and" else ("false" if name == "or" else "")
            return f"({name} {' '.join(args)})"
        if name in {"not", "=>", "=", "<", "<=", ">", ">=", "-", "div", "mod", "select", "store", "len"}:
            return f"({name} {' '.join(args)})"
        raise ValueError(f"unknown function in unfolded formula: {name!r}")
    raise TypeError(f"not a formula node: {expr!r}")


def _smt_int(value: int) -> str:
    return str(value) if value >= 0 else f"(- {abs(value)})"


# ---------------------------------------------------------------------------
# Rendering and JSON
# ---------------------------------------------------------------------------


def expr_str(expr: Expr) -> str:
    """A compact human-readable rendering (SMT-like)."""
    if isinstance(expr, IntConst):
        return str(expr.value)
    if isinstance(expr, BoolConst):
        return "true" if expr.value else "false"
    if isinstance(expr, Var):
        return f"{expr.name}:{expr.sort}"
    if isinstance(expr, Quant):
        return f"{expr.kind} {expr.var.name}:{expr.var.sort}. {expr_str(expr.body)}"
    if isinstance(expr, App):
        if expr.name == "not" and len(expr.args) == 1:
            return f"~{expr_str(expr.args[0])}"
        if expr.name in {"and", "or", "=>,", "=>"}:
            op = " & " if expr.name == "and" else (" | " if expr.name == "or" else " -> ")
            return "(" + op.join(expr_str(a) for a in expr.args) + ")"
        if expr.name in {"+", "-", "*", "<", "<=", ">", ">=", "=", "div", "mod"}:
            if expr.name == "-" and len(expr.args) == 1:
                return f"-{expr_str(expr.args[0])}"
            return "(" + f" {expr.name} ".join(expr_str(a) for a in expr.args) + ")"
        return f"{expr.name}(" + ", ".join(expr_str(a) for a in expr.args) + ")"
    return repr(expr)


def expr_to_dict(expr: Expr) -> dict:
    if isinstance(expr, IntConst):
        return {"node": "int", "value": expr.value}
    if isinstance(expr, BoolConst):
        return {"node": "bool", "value": expr.value}
    if isinstance(expr, Var):
        return {"node": "var", "name": expr.name, "sort": expr.sort}
    if isinstance(expr, App):
        return {
            "node": "app",
            "name": expr.name,
            "sort": expr.sort,
            "args": [expr_to_dict(arg) for arg in expr.args],
        }
    if isinstance(expr, Quant):
        return {
            "node": "quant",
            "kind": expr.kind,
            "var": {"name": expr.var.name, "sort": expr.var.sort},
            "body": expr_to_dict(expr.body),
        }
    raise TypeError(f"not a formula node: {expr!r}")


def expr_from_dict(data: dict) -> Expr:
    node = data.get("node")
    if node == "int":
        return IntConst(int(data["value"]))
    if node == "bool":
        return BoolConst(bool(data["value"]))
    if node == "var":
        return Var(str(data["name"]), str(data["sort"]))
    if node == "app":
        return App(
            str(data["name"]),
            tuple(expr_from_dict(arg) for arg in data.get("args", [])),
            str(data["sort"]),
        )
    if node == "quant":
        var = Var(str(data["var"]["name"]), str(data["var"]["sort"]))
        return Quant(str(data["kind"]), var, expr_from_dict(data["body"]), BOOL)
    raise ValueError(f"unknown formula node kind {node!r}")


def definition_to_dict(definition: Definition) -> dict:
    return {
        "name": definition.name,
        "params": [{"name": p.name, "sort": p.sort} for p in definition.params],
        "ret_sort": definition.ret_sort,
        "body": expr_to_dict(definition.body),
    }


def definition_from_dict(data: dict) -> Definition:
    params = tuple(Var(str(p["name"]), str(p["sort"])) for p in data.get("params", []))
    return Definition(
        str(data["name"]),
        params,
        str(data["ret_sort"]),
        expr_from_dict(data["body"]),
    )


def canonical_json(obj) -> str:
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=False)


def formula_key(expr: Expr) -> str:
    return canonical_json(expr_to_dict(expr))


__all__ = [
    "INT",
    "BOOL",
    "ARRAY_INT",
    "SORTS",
    "IntConst",
    "BoolConst",
    "Var",
    "App",
    "Quant",
    "Expr",
    "Definition",
    "int_val",
    "bool_val",
    "v",
    "app",
    "true",
    "false",
    "Not",
    "And",
    "Or",
    "Implies",
    "Iff",
    "Eq",
    "Neq",
    "Lt",
    "Le",
    "Gt",
    "Ge",
    "Add",
    "Sub",
    "Neg",
    "Mul",
    "Div",
    "Mod",
    "Forall",
    "Exists",
    "Select",
    "Store",
    "Len",
    "free_vars",
    "subst",
    "forall_instantiate",
    "typecheck_expr",
    "typecheck_formula",
    "validate_definitions",
    "unfold",
    "contains_quantifier",
    "count_nodes",
    "smt_of_expr",
    "expr_str",
    "expr_to_dict",
    "expr_from_dict",
    "definition_to_dict",
    "definition_from_dict",
    "canonical_json",
    "formula_key",
]
