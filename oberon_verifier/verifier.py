"""Symbolic execution and verification-condition generation.

The implementation is a forward, path-sensitive formulation of Hoare logic:
each program point carries symbolic values and path assumptions.  Proof
obligations are produced for assertions, array bounds, positive divisors,
procedure preconditions, procedure postconditions and loop invariants.  The
generated conditions are checked with Z3 through :mod:`oberon_verifier.smt`.
"""

from __future__ import annotations

import re
from dataclasses import dataclass
from typing import Optional, Union

from .errors import Pos, SemanticError
from .oberon_ast import (
    Assert,
    Assign,
    BinOp,
    BoolLit,
    CallExpr,
    CallStmt,
    Expr,
    Field,
    Ident,
    If,
    Index,
    IntLit,
    OldExpr,
    ResultExpr,
    Return,
    Stmt,
    UnOp,
    While,
)
from .semantics import (
    ConstValue,
    ModuleInfo,
    ProcInfo,
    const_eval,
    root_ident,
)
from .smt import (
    Obligation,
    ObligationResult,
    SMTBuilder,
    SolverBackend,
    smt_and,
    smt_bool,
    smt_int,
    smt_or,
)
from .typesys import (
    BOOL,
    INT,
    ArrayType,
    PrimType,
    RecordType,
    Type,
    describe_type,
    param_accepts,
)


# ---------------------------------------------------------------------------
# Symbolic values
# ---------------------------------------------------------------------------


@dataclass(frozen=True)
class ScalarVal:
    term: str
    type: PrimType


@dataclass(frozen=True)
class ArrayVal:
    term: str
    length: str
    type: ArrayType


@dataclass(frozen=True)
class RecordVal:
    fields: dict[str, "Value"]
    type: RecordType


Value = Union[ScalarVal, ArrayVal, RecordVal]


def value_type(value: Value) -> Type:
    return value.type


@dataclass
class State:
    env: dict[str, Value]
    assumptions: list[str]

    def clone(self) -> "State":
        return State(dict(self.env), list(self.assumptions))


# ---------------------------------------------------------------------------
# Small SMT helpers
# ---------------------------------------------------------------------------


def smt_not(term: str) -> str:
    return f"(not {term})"


def literal_int(term: str) -> Optional[int]:
    term = term.strip()
    match = re.fullmatch(r"-?\d+", term)
    if match:
        return int(term)
    match = re.fullmatch(r"\(- (\d+)\)", term)
    if match:
        return -int(match.group(1))
    return None


# ---------------------------------------------------------------------------
# Verification report structures
# ---------------------------------------------------------------------------


@dataclass
class ProcedureReport:
    name: str
    proc: ProcInfo
    results: list[ObligationResult]
    is_module_body: bool = False


@dataclass
class ModuleReport:
    module: ModuleInfo
    procedures: list[ProcedureReport]

    def result_count(self) -> dict[str, int]:
        counts = {"proved": 0, "failed": 0, "unknown": 0}
        for report in self.procedures:
            for result in report.results:
                counts[result.status] += 1
        return counts

    @property
    def ok(self) -> bool:
        return self.result_count()["failed"] == 0 and self.result_count()["unknown"] == 0


# ---------------------------------------------------------------------------
# Per-procedure VC generator
# ---------------------------------------------------------------------------


class ProcedureVerifier:
    def __init__(self, module: ModuleInfo, proc: ProcInfo, builder: SMTBuilder) -> None:
        self.module = module
        self.proc = proc
        self.builder = builder
        self.obligations: list[Obligation] = []
        self._seq = 0
        self.old_env: dict[str, Value] = {}

    # -- obligations -------------------------------------------------------
    def add_obligation(
        self,
        kind: str,
        pos: Pos,
        assumptions: list[str],
        goal: str,
        *,
        trap_code: Optional[int] = None,
        label: Optional[str] = None,
        description: str = "",
    ) -> None:
        if goal == "true":
            return
        self._seq += 1
        self.obligations.append(
            Obligation(
                label=label or kind,
                kind=kind,
                pos=pos,
                assumptions=list(assumptions),
                goal=goal,
                trap_code=trap_code,
                proc_name=self.proc.name,
                description=description,
                seq=self._seq,
            )
        )

    # -- symbolic values ---------------------------------------------------
    def fresh_value(
        self,
        typ: Type,
        hint: str,
        origin: str,
        *,
        assumptions: Optional[list[str]] = None,
        length_override: Optional[str] = None,
    ) -> Value:
        if isinstance(typ, PrimType):
            name = self.builder.declare(hint, typ.sort, origin)
            return ScalarVal(name, typ)
        if isinstance(typ, ArrayType):
            if length_override is not None:
                length_term = length_override
            elif typ.length is not None:
                length_term = smt_int(typ.length)
            else:
                len_name = self.builder.declare(hint + "_len", "Int", origin + " (length)")
                length_term = len_name
                if assumptions is not None:
                    assumptions.append(f"(>= {len_name} 0)")
            name = self.builder.declare(hint, typ.sort, origin)
            return ArrayVal(name, length_term, typ)
        if isinstance(typ, RecordType):
            fields: dict[str, Value] = {}
            for fld in typ.fields:
                fields[fld.name] = self.fresh_value(
                    fld.type,
                    f"{hint}_{fld.name}",
                    f"{origin}.{fld.name}",
                    assumptions=assumptions,
                )
            return RecordVal(fields, typ)
        raise SemanticError(f"unsupported type {typ!r}")

    def contract_env(self, env: dict[str, Value]) -> dict[str, Value]:
        out: dict[str, Value] = {}
        for name in self.module.globals:
            if name in env:
                out[name] = env[name]
        for param in self.proc.params:
            if param.name in env:
                out[param.name] = env[param.name]
        return out

    # -- initial state and main entry point --------------------------------
    def initial_env(self) -> tuple[dict[str, Value], list[str]]:
        env: dict[str, Value] = {}
        assumptions: list[str] = []
        for name, info in self.module.globals.items():
            env[name] = self.fresh_value(info.type, f"{self.proc.name}_{name}", f"{self.proc.name}:{name}")
        for param in self.proc.params:
            env[param.name] = self.fresh_value(
                param.type,
                f"{self.proc.name}_{param.name}",
                f"{self.proc.name}:{param.name}",
                assumptions=assumptions,
            )
        for name, info in self.proc.locals.items():
            env[name] = self.fresh_value(info.type, f"{self.proc.name}_{name}", f"{self.proc.name}:{name}")
        return env, assumptions

    def verify(self) -> list[Obligation]:
        env, len_assumptions = self.initial_env()
        state = State(env, list(len_assumptions))
        self.old_env = self.contract_env(state.env)
        pre_env = self.contract_env(state.env)

        for idx, req in enumerate(self.proc.contract.requires, 1):
            value = self.eval_expr(
                req,
                pre_env,
                state.assumptions,
                emit_obligations=False,
                old_env=None,
                result_value=None,
                spec=True,
            )
            term = self.require_bool(value, req, f"precondition #{idx} of {self.proc.name}")
            state.assumptions.append(term)

        states = self.exec_block(self.proc.body, state)
        if self.proc.is_module_body:
            return self.obligations

        if self.proc.return_type is not None:
            for st in states:
                self.add_obligation(
                    "return",
                    self.proc.pos,
                    st.assumptions,
                    "false",
                    label="missing return",
                    description=f"function {self.proc.name} may complete without RETURN",
                )
        else:
            for st in states:
                self.check_postconditions(st, result_value=None)
        return self.obligations

    def check_postconditions(self, state: State, result_value: Optional[Value]) -> None:
        post_env = self.contract_env(state.env)
        for idx, ens in enumerate(self.proc.contract.ensures, 1):
            value = self.eval_expr(
                ens,
                post_env,
                state.assumptions,
                emit_obligations=False,
                old_env=self.old_env,
                result_value=result_value,
                spec=True,
            )
            term = self.require_bool(value, ens, f"postcondition #{idx} of {self.proc.name}")
            self.add_obligation(
                "postcondition",
                ens.pos,
                state.assumptions,
                term,
                label=f"postcondition #{idx}",
                description=f"postcondition #{idx} of {self.proc.name}",
            )

    # -- statements --------------------------------------------------------
    def exec_block(self, stmts: list[Stmt], state: State) -> list[State]:
        states = [state]
        for stmt in stmts:
            next_states: list[State] = []
            for st in states:
                next_states.extend(self.exec_stmt(stmt, st))
            states = next_states
            if not states:
                break
        return states

    def exec_stmt(self, stmt: Stmt, state: State) -> list[State]:
        if isinstance(stmt, Assign):
            value = self.eval_expr(stmt.value, state.env, state.assumptions, emit_obligations=True)
            self.write_lvalue(state, stmt.target, value)
            return [state]
        if isinstance(stmt, Assert):
            code = self.trap_code(stmt)
            value = self.eval_expr(stmt.cond, state.env, state.assumptions, emit_obligations=True)
            term = self.require_bool(value, stmt.cond, "ASSERT condition")
            label = f"ASSERT({code})" if code is not None else "ASSERT"
            description = f"assertion (trap {code})" if code is not None else "assertion"
            self.add_obligation(
                "assert",
                stmt.pos,
                state.assumptions,
                term,
                trap_code=code,
                label=label,
                description=description,
            )
            return [state]
        if isinstance(stmt, If):
            return self.exec_if(stmt, state)
        if isinstance(stmt, While):
            return self.exec_while(stmt, state)
        if isinstance(stmt, CallStmt):
            self.exec_call(stmt.callee, stmt.args, state, call_pos=stmt.pos)
            return [state]
        if isinstance(stmt, Return):
            return self.exec_return(stmt, state)
        raise SemanticError("unsupported statement", getattr(stmt, "pos", Pos(0, 0)).line, getattr(stmt, "pos", Pos(0, 0)).col)

    def exec_if(self, stmt: If, state: State) -> list[State]:
        results: list[State] = []
        remaining = state
        for cond_expr, body in stmt.branches:
            value = self.eval_expr(cond_expr, remaining.env, remaining.assumptions, emit_obligations=True)
            cond = self.require_bool(value, cond_expr, "IF condition")
            then_state = remaining.clone()
            then_state.assumptions.append(cond)
            results.extend(self.exec_block(body, then_state))
            rest = remaining.clone()
            rest.assumptions.append(smt_not(cond))
            remaining = rest
        results.extend(self.exec_block(stmt.else_body, remaining))
        return results

    def trap_code(self, stmt: Assert) -> Optional[int]:
        if stmt.trap is None:
            return None
        cv = const_eval(stmt.trap, self.proc.consts)
        if cv.type.kind != "int":
            raise SemanticError("trap code must be an INTEGER constant", stmt.trap.pos.line, stmt.trap.pos.col)
        return int(cv.value)

    def split_loop_invariants(self, stmt: While) -> tuple[list[Assert], list[Stmt]]:
        invariants: list[Assert] = []
        idx = 0
        while idx < len(stmt.body):
            candidate = stmt.body[idx]
            if isinstance(candidate, Assert):
                code = self.trap_code(candidate)
                if code is not None and 110 <= code <= 119:
                    invariants.append(candidate)
                    idx += 1
                    continue
            break
        if not invariants:
            raise SemanticError(
                "WHILE loop needs leading invariant ASSERTs with trap codes 110-119 "
                "at the beginning of its body",
                stmt.pos.line,
                stmt.pos.col,
            )
        return invariants, stmt.body[idx:]

    def exec_while(self, stmt: While, state: State) -> list[State]:
        invariants, body_rest = self.split_loop_invariants(stmt)

        # (1) Entry: the invariant must hold before the first iteration.
        for inv in invariants:
            value = self.eval_expr(inv.cond, state.env, state.assumptions, emit_obligations=False, spec=True)
            term = self.require_bool(value, inv.cond, "loop invariant")
            code = self.trap_code(inv)
            self.add_obligation(
                "loop_entry",
                inv.pos,
                state.assumptions,
                term,
                trap_code=code,
                label="loop invariant entry",
                description="loop invariant holds before entering the loop",
            )

        # (2) Loop head: all variables that may be modified by the loop body
        # are replaced with fresh symbolic values.  Facts that still mention
        # the old SMT constants are harmless: they describe pre-loop values
        # and do not constrain the fresh head values.  Only the invariants
        # constrain the head state.
        head = state.clone()
        modified = self.modified_vars_in_statements(body_rest)
        for name in sorted(modified):
            if name in head.env:
                head.env[name] = self.havoc_value(
                    head.env[name],
                    f"{self.proc.name}_{name}_loop",
                    f"{self.proc.name}:{name} (loop head)",
                )
        for inv in invariants:
            value = self.eval_expr(inv.cond, head.env, head.assumptions, emit_obligations=False, spec=True)
            term = self.require_bool(value, inv.cond, "loop invariant")
            head.assumptions.append(term)

        cond_value = self.eval_expr(stmt.cond, head.env, head.assumptions, emit_obligations=True)
        cond = self.require_bool(cond_value, stmt.cond, "WHILE condition")

        exit_state = head.clone()
        exit_state.assumptions.append(smt_not(cond))

        body_state = head.clone()
        body_state.assumptions.append(cond)
        final_states = self.exec_block(body_rest, body_state)
        # (3) Preservation: after one iteration the invariant must hold again.
        for final in final_states:
            for inv in invariants:
                value = self.eval_expr(inv.cond, final.env, final.assumptions, emit_obligations=False, spec=True)
                term = self.require_bool(value, inv.cond, "loop invariant")
                code = self.trap_code(inv)
                self.add_obligation(
                    "loop_preservation",
                    inv.pos,
                    final.assumptions,
                    term,
                    trap_code=code,
                    label="loop invariant preservation",
                    description="loop invariant is preserved by one iteration",
                )

        # (4) Exit: the code following the loop sees the invariant and !condition.
        return [exit_state]

    def havoc_value(self, value: Value, hint: str, origin: str) -> Value:
        if isinstance(value, ScalarVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            return ScalarVal(name, value.type)
        if isinstance(value, ArrayVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            return ArrayVal(name, value.length, value.type)
        if isinstance(value, RecordVal):
            fields: dict[str, Value] = {}
            for fld in value.type.fields:
                fields[fld.name] = self.havoc_value(
                    value.fields[fld.name],
                    f"{hint}_{fld.name}",
                    f"{origin}.{fld.name}",
                )
            return RecordVal(fields, value.type)
        raise SemanticError("unsupported value in loop havoc")

    def modified_vars_in_statements(self, stmts: list[Stmt]) -> set[str]:
        modified: set[str] = set()

        def walk(body: list[Stmt]) -> None:
            for stmt in body:
                if isinstance(stmt, Assign):
                    root = root_ident(stmt.target)
                    if root is not None:
                        modified.add(root.name)
                elif isinstance(stmt, CallStmt):
                    callee = self.resolve_callee(stmt.callee)
                    modified.update(callee.modified_globals)
                    for formal, arg in zip(callee.params, stmt.args):
                        if formal.by_var:
                            root = root_ident(arg)
                            if root is not None:
                                modified.add(root.name)
                elif isinstance(stmt, If):
                    for _, branch_body in stmt.branches:
                        walk(branch_body)
                    walk(stmt.else_body)
                elif isinstance(stmt, While):
                    walk(stmt.body)

        walk(stmts)
        return modified

    def exec_return(self, stmt: Return, state: State) -> list[State]:
        if self.proc.is_module_body:
            raise SemanticError("RETURN is not allowed in the module body", stmt.pos.line, stmt.pos.col)
        if self.proc.return_type is None:
            if stmt.value is not None:
                raise SemanticError(
                    f"procedure {self.proc.name} has no return type; RETURN must not have a value",
                    stmt.pos.line,
                    stmt.pos.col,
                )
            result_value: Optional[Value] = None
        else:
            if stmt.value is None:
                raise SemanticError(
                    f"function {self.proc.name} must return a value",
                    stmt.pos.line,
                    stmt.pos.col,
                )
            result_value = self.eval_expr(stmt.value, state.env, state.assumptions, emit_obligations=True)
            self.require_value(self.proc.return_type, result_value, stmt.value, "RETURN value")
        self.check_postconditions(state, result_value=result_value)
        return []

    # -- assignments and lvalues ------------------------------------------
    def value_matches(self, expected: Type, value: Value) -> bool:
        if isinstance(expected, PrimType):
            return isinstance(value, ScalarVal) and value.type.kind == expected.kind
        if isinstance(expected, ArrayType):
            if not isinstance(value, ArrayVal):
                return False
            if expected.elem.kind != value.type.elem.kind:
                return False
            if expected.length is None:
                return True
            return value.type.length == expected.length
        if isinstance(expected, RecordType):
            return isinstance(value, RecordVal) and value.type is expected
        return False

    def require_value(self, expected: Type, value: Value, expr: Expr, what: str) -> None:
        if not self.value_matches(expected, value):
            raise SemanticError(
                f"{what}: expected {describe_type(expected)}, got {describe_type(value_type(value))}",
                expr.pos.line,
                expr.pos.col,
            )

    def write_lvalue(self, state: State, target: Expr, value: Value, *, allow_open_array: bool = False) -> None:
        if isinstance(target, Ident):
            name = target.name
            if name not in state.env:
                raise SemanticError(f"cannot assign to {name!r}: not a variable", target.pos.line, target.pos.col)
            current = state.env[name]
            expected = value_type(current)
            if (
                isinstance(current, ArrayVal)
                and current.type.length is None
                and isinstance(value, ArrayVal)
                and not allow_open_array
            ):
                raise SemanticError(
                    "assignment to a whole open array is not supported in the Phase-1 prototype",
                    target.pos.line,
                    target.pos.col,
                )
            self.require_value(expected, value, target, f"assignment to {name}")
            state.env[name] = value
            return
        if isinstance(target, Field):
            base_val = self.eval_expr(target.base, state.env, state.assumptions, emit_obligations=True)
            if not isinstance(base_val, RecordVal):
                raise SemanticError("field selection on a non-record value", target.pos.line, target.pos.col)
            fld = base_val.type.field(target.name)
            if fld is None:
                raise SemanticError(
                    f"record {base_val.type.name} has no field {target.name!r}",
                    target.pos.line,
                    target.pos.col,
                )
            self.require_value(fld.type, value, target, f"assignment to field {target.name}")
            new_fields = dict(base_val.fields)
            new_fields[target.name] = value
            self.write_lvalue(
                state,
                target.base,
                RecordVal(new_fields, base_val.type),
                allow_open_array=allow_open_array,
            )
            return
        if isinstance(target, Index):
            arr_val = self.eval_expr(target.base, state.env, state.assumptions, emit_obligations=True)
            if not isinstance(arr_val, ArrayVal):
                raise SemanticError("indexing a non-array value", target.pos.line, target.pos.col)
            idx_val = self.eval_expr(target.index, state.env, state.assumptions, emit_obligations=True)
            idx_term = self.require_int(idx_val, target.index, "array index")
            self.add_bounds_obligation(arr_val, idx_term, target.pos, "array element assignment", state.assumptions)
            if not self.value_matches(arr_val.type.elem, value):
                raise SemanticError(
                    f"array element assignment: expected {describe_type(arr_val.type.elem)}, "
                    f"got {describe_type(value_type(value))}",
                    target.pos.line,
                    target.pos.col,
                )
            if not isinstance(value, ScalarVal):
                raise SemanticError("array elements of record/array type are not supported", target.pos.line, target.pos.col)
            new_term = f"(store {arr_val.term} {idx_term} {value.term})"
            new_arr = ArrayVal(new_term, arr_val.length, arr_val.type)
            self.write_lvalue(state, target.base, new_arr, allow_open_array=True)
            return
        raise SemanticError("invalid assignment target", target.pos.line, target.pos.col)

    # -- calls -------------------------------------------------------------
    @staticmethod
    def _var_actual_chain(expr: Expr) -> tuple[str, list[str]]:
        chain: list[str] = []
        current = expr
        while isinstance(current, (Field, Index)):
            if isinstance(current, Index):
                raise SemanticError(
                    "array elements as VAR arguments are not supported in the Phase-1 prototype",
                    current.pos.line,
                    current.pos.col,
                )
            chain.append(current.name)
            current = current.base
        if not isinstance(current, Ident):
            raise SemanticError("a VAR argument must be a variable designator", expr.pos.line, expr.pos.col)
        chain.reverse()
        return current.name, chain

    @staticmethod
    def _chains_alias(root_a: str, chain_a: list[str], root_b: str, chain_b: list[str]) -> bool:
        if root_a != root_b:
            return False
        for a, b in zip(chain_a, chain_b):
            if a != b:
                return False
        # One location is a prefix of the other (or they are identical).
        return True

    def resolve_callee(self, callee: Expr) -> ProcInfo:
        if isinstance(callee, Ident):
            proc = self.module.procs.get(callee.name)
            if proc is None:
                raise SemanticError(f"undefined procedure {callee.name!r}", callee.pos.line, callee.pos.col)
            return proc
        raise SemanticError(
            "method calls and imported procedure calls are not supported in the Phase-1 prototype",
            callee.pos.line,
            callee.pos.col,
        )

    def exec_call(self, callee_expr: Expr, args: list[Expr], state: State, *, call_pos: Pos) -> None:
        callee = self.resolve_callee(callee_expr)
        if callee.is_module_body:
            raise SemanticError("cannot call the module body", callee_expr.pos.line, callee_expr.pos.col)
        if len(args) != len(callee.params):
            raise SemanticError(
                f"procedure {callee.name!r} expects {len(callee.params)} argument(s), got {len(args)}",
                call_pos.line,
                call_pos.col,
            )

        actual_values: list[Value] = []
        actual_chains: list[Optional[tuple[str, list[str]]]] = []
        for formal, arg in zip(callee.params, args):
            value = self.eval_expr(arg, state.env, state.assumptions, emit_obligations=True)
            if not param_accepts(formal.type, value_type(value)):
                raise SemanticError(
                    f"argument for {formal.name!r} of {callee.name!r}: expected {describe_type(formal.type)}, "
                    f"got {describe_type(value_type(value))}",
                    arg.pos.line,
                    arg.pos.col,
                )
            if formal.by_var:
                chain = self._var_actual_chain(arg)
                actual_chains.append(chain)
            else:
                actual_chains.append(None)
            actual_values.append(value)

        # Conservative aliasing check: two VAR actuals must not overlap.
        var_actuals = [
            (idx, chain)
            for idx, (formal, chain) in enumerate(zip(callee.params, actual_chains))
            if formal.by_var and chain is not None
        ]
        for i in range(len(var_actuals)):
            for j in range(i + 1, len(var_actuals)):
                idx_a, chain_a = var_actuals[i]
                idx_b, chain_b = var_actuals[j]
                if self._chains_alias(chain_a[0], chain_a[1], chain_b[0], chain_b[1]):
                    raise SemanticError(
                        "aliasing VAR arguments are not supported in the Phase-1 prototype",
                        args[idx_b].pos.line,
                        args[idx_b].pos.col,
                    )

        # Snapshot the pre-call state for old(...) and for by-value formals.
        pre_globals = {
            name: state.env[name] for name in self.module.globals if name in state.env
        }

        # Precondition obligations (caller must prove them).
        pre_formal_env: dict[str, Value] = dict(pre_globals)
        for formal, value in zip(callee.params, actual_values):
            pre_formal_env[formal.name] = value
        for idx, req in enumerate(callee.contract.requires, 1):
            value = self.eval_expr(
                req,
                pre_formal_env,
                state.assumptions,
                emit_obligations=False,
                old_env=None,
                result_value=None,
                spec=True,
                consts=callee.consts,
            )
            term = self.require_bool(value, req, f"precondition #{idx} of {callee.name}")
            self.add_obligation(
                "precondition",
                call_pos,
                state.assumptions,
                term,
                label=f"precondition #{idx} of {callee.name}",
                description=f"call of {callee.name}: requires clause #{idx}",
            )

        # Havoc the globals that may be modified by the callee.  A module
        # global passed as a VAR actual is automatically included as well.
        havoc_globals = set(callee.modified_globals)
        for formal, chain in zip(callee.params, actual_chains):
            if formal.by_var and chain is not None:
                root, _ = chain
                if root in self.module.globals:
                    havoc_globals.add(root)
        for name in sorted(havoc_globals):
            info = self.module.globals.get(name)
            if info is None:
                continue
            state.env[name] = self.fresh_value(
                info.type,
                f"{self.proc.name}_{name}_post_{callee.name}",
                f"{self.proc.name}:{name} (after {callee.name})",
            )

        # Havoc VAR actuals.  Globals were already havoced above, so for a
        # global-rooted actual we read the fresh value from its location.
        post_formal_values: dict[str, Value] = {}
        for idx, (formal, arg) in enumerate(zip(callee.params, args)):
            if not formal.by_var:
                post_formal_values[formal.name] = actual_values[idx]
                continue
            chain = actual_chains[idx]
            assert chain is not None
            root, _ = chain
            if root in self.module.globals:
                post_value = self.eval_expr(arg, state.env, state.assumptions, emit_obligations=True)
                self.require_value(formal.type, post_value, arg, f"VAR argument for {formal.name!r}")
                post_formal_values[formal.name] = post_value
            else:
                actual_type = value_type(actual_values[idx])
                length_override = None
                if isinstance(actual_values[idx], ArrayVal):
                    length_override = actual_values[idx].length
                fresh = self.fresh_value(
                    actual_type,
                    f"{self.proc.name}_{formal.name}_post_{callee.name}",
                    f"{self.proc.name}:{root}{'.' + '.'.join(chain[1]) if len(chain) > 1 else ''} "
                    f"(after {callee.name})",
                    length_override=length_override,
                )
                self.write_lvalue(state, arg, fresh, allow_open_array=True)
                post_formal_values[formal.name] = fresh

        post_globals = {
            name: state.env[name] for name in self.module.globals if name in state.env
        }
        post_env: dict[str, Value] = dict(post_globals)
        post_env.update(post_formal_values)

        old_env: dict[str, Value] = dict(pre_globals)
        for formal, value in zip(callee.params, actual_values):
            old_env[formal.name] = value

        result_value: Optional[Value] = None
        if callee.return_type is not None:
            result_value = self.fresh_value(
                callee.return_type,
                f"{self.proc.name}_{callee.name}_result",
                f"{self.proc.name}: result of {callee.name}",
            )

        # The callee's postconditions are assumptions for the caller.
        for ens in callee.contract.ensures:
            value = self.eval_expr(
                ens,
                post_env,
                state.assumptions,
                emit_obligations=False,
                old_env=old_env,
                result_value=result_value,
                spec=True,
                consts=callee.consts,
            )
            term = self.require_bool(value, ens, f"ensures of {callee.name}")
            state.assumptions.append(term)

    # -- expressions -------------------------------------------------------
    def require_bool(self, value: Value, expr: Expr, what: str) -> str:
        if not isinstance(value, ScalarVal) or value.type.kind != "bool":
            raise SemanticError(
                f"{what} must be BOOLEAN, got {describe_type(value_type(value))}",
                expr.pos.line,
                expr.pos.col,
            )
        return value.term

    def require_int(self, value: Value, expr: Expr, what: str) -> str:
        if not isinstance(value, ScalarVal) or value.type.kind != "int":
            raise SemanticError(
                f"{what} must be INTEGER, got {describe_type(value_type(value))}",
                expr.pos.line,
                expr.pos.col,
            )
        return value.term

    def add_bounds_obligation(
        self,
        arr: ArrayVal,
        idx_term: str,
        pos: Pos,
        what: str,
        assumptions: list[str],
    ) -> None:
        idx_lit = literal_int(idx_term)
        len_lit = literal_int(arr.length)
        if idx_lit is not None and len_lit is not None and 0 <= idx_lit < len_lit:
            return
        self.add_obligation(
            "bounds",
            pos,
            assumptions,
            f"(and (>= {idx_term} 0) (< {idx_term} {arr.length}))",
            label="array bounds",
            description=f"{what}: index in [0, {arr.length})",
        )

    def eval_expr(
        self,
        expr: Expr,
        env: dict[str, Value],
        assumptions: list[str],
        *,
        emit_obligations: bool = True,
        old_env: Optional[dict[str, Value]] = None,
        result_value: Optional[Value] = None,
        spec: bool = False,
        consts: Optional[dict[str, ConstValue]] = None,
        in_old: bool = False,
    ) -> Value:
        consts = self.proc.consts if consts is None else consts
        if isinstance(expr, IntLit):
            return ScalarVal(smt_int(expr.value), INT)
        if isinstance(expr, BoolLit):
            return ScalarVal(smt_bool(expr.value), BOOL)
        if isinstance(expr, Ident):
            if expr.name in env:
                return env[expr.name]
            if expr.name in consts:
                cv = consts[expr.name]
                return ScalarVal(smt_int(int(cv.value)) if cv.type.kind == "int" else smt_bool(bool(cv.value)), cv.type)
            raise SemanticError(f"undefined variable {expr.name!r}", expr.pos.line, expr.pos.col)
        if isinstance(expr, ResultExpr):
            if result_value is None:
                raise SemanticError("'result' is only available when checking a function's return", expr.pos.line, expr.pos.col)
            if in_old:
                raise SemanticError("'result' cannot appear inside 'old(...)'", expr.pos.line, expr.pos.col)
            return result_value
        if isinstance(expr, OldExpr):
            if old_env is None:
                raise SemanticError("'old' is only available in postconditions", expr.pos.line, expr.pos.col)
            return self.eval_expr(
                expr.inner,
                old_env,
                assumptions,
                emit_obligations=False,
                old_env=old_env,
                result_value=None,
                spec=True,
                consts=consts,
                in_old=True,
            )
        if isinstance(expr, Field):
            base = self.eval_expr(
                expr.base,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                old_env=old_env,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
            )
            if not isinstance(base, RecordVal):
                raise SemanticError("field selection on a non-record value", expr.pos.line, expr.pos.col)
            fld = base.type.field(expr.name)
            if fld is None:
                raise SemanticError(
                    f"record {base.type.name} has no field {expr.name!r}",
                    expr.pos.line,
                    expr.pos.col,
                )
            return base.fields[expr.name]
        if isinstance(expr, Index):
            base = self.eval_expr(
                expr.base,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                old_env=old_env,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
            )
            if not isinstance(base, ArrayVal):
                raise SemanticError("indexing a non-array value", expr.pos.line, expr.pos.col)
            index_value = self.eval_expr(
                expr.index,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                old_env=old_env,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
            )
            index_term = self.require_int(index_value, expr.index, "array index")
            if emit_obligations:
                idx_lit = literal_int(index_term)
                len_lit = literal_int(base.length)
                if not (idx_lit is not None and len_lit is not None and 0 <= idx_lit < len_lit):
                    self.add_obligation(
                        "bounds",
                        expr.pos,
                        assumptions,
                        f"(and (>= {index_term} 0) (< {index_term} {base.length}))",
                        label="array bounds",
                        description="array index bounds",
                    )
            return ScalarVal(f"(select {base.term} {index_term})", base.type.elem)
        if isinstance(expr, CallExpr):
            if isinstance(expr.callee, Ident) and expr.callee.name == "LEN":
                if len(expr.args) != 1:
                    raise SemanticError("LEN expects exactly one argument", expr.pos.line, expr.pos.col)
                arg = self.eval_expr(
                    expr.args[0],
                    env,
                    assumptions,
                    emit_obligations=emit_obligations,
                    old_env=old_env,
                    result_value=result_value,
                    spec=spec,
                    consts=consts,
                    in_old=in_old,
                )
                if not isinstance(arg, ArrayVal):
                    raise SemanticError("LEN requires an array argument", expr.args[0].pos.line, expr.args[0].pos.col)
                return ScalarVal(arg.length, INT)
            return self.eval_user_function_call(
                expr,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                spec=spec,
                consts=consts,
            )
        if isinstance(expr, UnOp):
            operand = self.eval_expr(
                expr.operand,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                old_env=old_env,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
            )
            if expr.op == "-":
                term = self.require_int(operand, expr.operand, "unary '-'")
                return ScalarVal(f"(- {term})", INT)
            if expr.op == "~":
                term = self.require_bool(operand, expr.operand, "unary '~'")
                return ScalarVal(smt_not(term), BOOL)
            raise SemanticError(f"unsupported unary operator {expr.op!r}", expr.pos.line, expr.pos.col)
        if isinstance(expr, BinOp):
            left = self.eval_expr(
                expr.left,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                old_env=old_env,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
            )
            right = self.eval_expr(
                expr.right,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                old_env=old_env,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
            )
            return self.eval_binop(expr, left, right, assumptions, emit_obligations)
        raise SemanticError("unsupported expression", expr.pos.line, expr.pos.col)

    def eval_user_function_call(
        self,
        expr: CallExpr,
        env: dict[str, Value],
        assumptions: list[str],
        *,
        emit_obligations: bool,
        spec: bool,
        consts: dict[str, ConstValue],
    ) -> Value:
        if spec:
            raise SemanticError(
                "user-defined function calls in specifications are not supported in the Phase-1 prototype",
                expr.pos.line,
                expr.pos.col,
            )
        if not isinstance(expr.callee, Ident):
            raise SemanticError(
                "method calls and imported function calls are not supported in the Phase-1 prototype",
                expr.pos.line,
                expr.pos.col,
            )
        callee = self.module.procs.get(expr.callee.name)
        if callee is None:
            raise SemanticError(f"undefined function {expr.callee.name!r}", expr.pos.line, expr.pos.col)
        if callee.return_type is None:
            raise SemanticError(
                f"procedure {callee.name!r} does not return a value and cannot be used in an expression",
                expr.pos.line,
                expr.pos.col,
            )
        if any(param.by_var for param in callee.params):
            raise SemanticError(
                f"function {callee.name!r} has VAR parameters and cannot be called in an expression "
                "in the Phase-1 prototype",
                expr.pos.line,
                expr.pos.col,
            )
        if callee.modified_globals:
            raise SemanticError(
                f"function {callee.name!r} may modify module-level variables and cannot be called in an expression",
                expr.pos.line,
                expr.pos.col,
            )
        if len(expr.args) != len(callee.params):
            raise SemanticError(
                f"function {callee.name!r} expects {len(callee.params)} argument(s), got {len(expr.args)}",
                expr.pos.line,
                expr.pos.col,
            )

        actual_values: list[Value] = []
        for formal, arg in zip(callee.params, expr.args):
            value = self.eval_expr(
                arg,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                spec=False,
                consts=consts,
            )
            if not param_accepts(formal.type, value_type(value)):
                raise SemanticError(
                    f"argument for {formal.name!r} of {callee.name!r}: expected {describe_type(formal.type)}, "
                    f"got {describe_type(value_type(value))}",
                    arg.pos.line,
                    arg.pos.col,
                )
            actual_values.append(value)

        pre_globals = {name: env[name] for name in self.module.globals if name in env}
        formal_env: dict[str, Value] = dict(pre_globals)
        for formal, value in zip(callee.params, actual_values):
            formal_env[formal.name] = value

        for idx, req in enumerate(callee.contract.requires, 1):
            value = self.eval_expr(
                req,
                formal_env,
                assumptions,
                emit_obligations=False,
                old_env=None,
                result_value=None,
                spec=True,
                consts=callee.consts,
            )
            term = self.require_bool(value, req, f"precondition #{idx} of {callee.name}")
            self.add_obligation(
                "precondition",
                expr.pos,
                assumptions,
                term,
                label=f"precondition #{idx} of {callee.name}",
                description=f"call of {callee.name} in an expression: requires clause #{idx}",
            )

        result = self.fresh_value(
            callee.return_type,
            f"{self.proc.name}_{callee.name}_expr_result",
            f"{self.proc.name}: result of call to {callee.name}",
        )

        # A pure function may only read globals and by-value parameters, so
        # the post-state environment equals the pre-state environment.
        for ens in callee.contract.ensures:
            value = self.eval_expr(
                ens,
                formal_env,
                assumptions,
                emit_obligations=False,
                old_env=formal_env,
                result_value=result,
                spec=True,
                consts=callee.consts,
            )
            term = self.require_bool(value, ens, f"ensures of {callee.name}")
            assumptions.append(term)
        return result

    def _value_equality(self, a: Value, b: Value, expr: Expr) -> str:
        if isinstance(a, ScalarVal) and isinstance(b, ScalarVal):
            if a.type.kind != b.type.kind:
                raise SemanticError(
                    f"cannot compare {a.type.name} and {b.type.name}",
                    expr.pos.line,
                    expr.pos.col,
                )
            return f"(= {a.term} {b.term})"
        if isinstance(a, ArrayVal) and isinstance(b, ArrayVal):
            if a.type.elem.kind != b.type.elem.kind:
                raise SemanticError("cannot compare arrays of different element types", expr.pos.line, expr.pos.col)
            return smt_and([f"(= {a.length} {b.length})", f"(= {a.term} {b.term})"])
        if isinstance(a, RecordVal) and isinstance(b, RecordVal):
            if a.type is not b.type:
                raise SemanticError("cannot compare records of different types", expr.pos.line, expr.pos.col)
            parts: list[str] = []
            for fld in a.type.fields:
                parts.append(self._value_equality(a.fields[fld.name], b.fields[fld.name], expr))
            return smt_and(parts)
        raise SemanticError("cannot compare values of different types", expr.pos.line, expr.pos.col)

    def eval_binop(
        self,
        expr: BinOp,
        left: Value,
        right: Value,
        assumptions: list[str],
        emit_obligations: bool,
    ) -> Value:
        op = expr.op
        if op in {"+", "-", "*", "DIV", "MOD"}:
            a = self.require_int(left, expr.left, f"left operand of {op}")
            b = self.require_int(right, expr.right, f"right operand of {op}")
            if op in {"DIV", "MOD"}:
                if emit_obligations:
                    lit = literal_int(b)
                    if lit is None or lit <= 0:
                        self.add_obligation(
                            "division",
                            expr.pos,
                            assumptions,
                            f"(> {b} 0)",
                            label="positive divisor",
                            description=f"{op} requires a positive divisor",
                        )
                return ScalarVal(f"({op.lower()} {a} {b})", INT)
            return ScalarVal(f"({op} {a} {b})", INT)
        if op in {"&", "|", "OR"}:
            a = self.require_bool(left, expr.left, f"left operand of {op}")
            b = self.require_bool(right, expr.right, f"right operand of {op}")
            if op == "&":
                return ScalarVal(smt_and([a, b]), BOOL)
            return ScalarVal(smt_or([a, b]), BOOL)
        if op == "->":
            a = self.require_bool(left, expr.left, "left operand of '->'")
            b = self.require_bool(right, expr.right, "right operand of '->'")
            return ScalarVal(smt_or([smt_not(a), b]), BOOL)
        if op in {"=", "#"}:
            equal = self._value_equality(left, right, expr)
            return ScalarVal(equal if op == "=" else smt_not(equal), BOOL)
        if op in {"<", "<=", ">", ">="}:
            a = self.require_int(left, expr.left, f"left operand of {op}")
            b = self.require_int(right, expr.right, f"right operand of {op}")
            return ScalarVal(f"({op} {a} {b})", BOOL)
        if op in {"IN", "IS"}:
            raise SemanticError(f"operator {op!r} is not supported in the Phase-1 prototype", expr.pos.line, expr.pos.col)
        raise SemanticError(f"unsupported operator {op!r}", expr.pos.line, expr.pos.col)


# ---------------------------------------------------------------------------
# Module-level driver
# ---------------------------------------------------------------------------


def verify_module(
    module: ModuleInfo,
    solver: Optional[SolverBackend] = None,
    timeout_ms: int = 10000,
) -> ModuleReport:
    if solver is None:
        solver = SolverBackend(timeout_ms=timeout_ms)

    reports: list[ProcedureReport] = []

    def verify_one(proc: ProcInfo, *, is_module_body: bool = False) -> None:
        builder = SMTBuilder()
        verifier = ProcedureVerifier(module, proc, builder)
        obligations = verifier.verify()
        results = [solver.check_obligation(builder, obligation) for obligation in obligations]
        reports.append(ProcedureReport(proc.name, proc, results, is_module_body=is_module_body))

    for name in module.proc_order:
        verify_one(module.procs[name])
    if module.module_body.body:
        verify_one(module.module_body, is_module_body=True)
    return ModuleReport(module, reports)


__all__ = [
    "ScalarVal",
    "ArrayVal",
    "RecordVal",
    "State",
    "ProcedureReport",
    "ModuleReport",
    "ProcedureVerifier",
    "verify_module",
]
