"""Symbolic execution and verification-condition generation.

The implementation is a forward, path-sensitive formulation of Hoare logic:
each program point carries symbolic values and path assumptions.  Proof
obligations are produced for assertions, array bounds, positive divisors,
procedure preconditions, procedure postconditions and loop invariants.  The
generated conditions are checked with Z3 through :mod:`oberon_verifier.smt`.
"""

from __future__ import annotations

import itertools
import re
import warnings
from dataclasses import dataclass, field
from typing import Optional, Union

from .errors import Pos, SemanticError
from .oberon_ast import (
    Assert,
    Assign,
    BinOp,
    BoolLit,
    CallExpr,
    CallStmt,
    Case,
    CaseBranch,
    CaseLabel,
    CharLit,
    Contract,
    Expr,
    Field,
    For,
    Ident,
    If,
    Index,
    IntLit,
    LoopAnnotation,
    OldExpr,
    QuantExpr,
    Repeat,
    ResultExpr,
    Return,
    Stmt,
    StrLit,
    UnOp,
    While,
)
from .semantics import (
    ConstValue,
    InvariantInfo,
    ModuleInfo,
    ParamInfo,
    ProcInfo,
    const_eval,
    invariant_info_for,
    is_builtin_function,
    is_builtin_procedure,
    root_ident,
)
from .fol import App as FolApp, BoolConst as FolBoolConst, formula_key
from .proof_engine import HandoffPacket, ProofEngine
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
from .smt_fol import (
    FolConversionError,
    NamedSpecCall,
    canonical_smt_term,
    smt_term_to_fol,
    used_fol_variables,
)
from .spec_fol import spec_function_definitions
from .roles import DEFAULT_ROLE_SOURCE, LoopContract, Role
from .typesys import (
    BOOL,
    CHAR,
    CHAR_MAX,
    INT,
    INT_MAX,
    INT_MIN,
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

MEMORY_VAR = "$memory"
RESULT_VAR = "$result"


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


@dataclass(frozen=True)
class MemVal:
    """The SYSTEM memory, an SMT array ``(Array Int Int)``."""

    term: str

    @property
    def type(self) -> ArrayType:
        return ArrayType(None, INT)


Value = Union[ScalarVal, ArrayVal, RecordVal, MemVal]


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
    # Helper procedures whose logical definition this report relies on.
    helpers_used: set[str] = field(default_factory=set)
    # Safety mode: the symbolic entry values of the procedure's inputs
    # (parameters, then module variables) and the SMT builder, so that a
    # counterexample can be turned into concrete input values.
    inputs: list[tuple[str, Type, "Value", bool]] = field(default_factory=list)
    builder: Optional[SMTBuilder] = None


@dataclass
class ModuleReport:
    module: ModuleInfo
    procedures: list[ProcedureReport]
    # Report-level warnings, e.g. "helper checked only against itself".
    warnings: list[str] = field(default_factory=list)
    # Informational lines, e.g. derived helper definitions.
    notes: list[str] = field(default_factory=list)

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
    def __init__(
        self,
        module: ModuleInfo,
        proc: ProcInfo,
        builder: SMTBuilder,
        *,
        dynamic_param_types: Optional[dict[str, RecordType]] = None,
        safety: bool = False,
        unroll: int = 3,
        bitvec: bool = False,
        assume_terminated_strings: bool = False,
        check_overflow: bool = False,
    ) -> None:
        self.module = module
        self.proc = proc
        self.builder = builder
        # Safety mode (no annotations needed): runtime checks only, 32-bit
        # INTEGER overflow, bounded unrolling + havoc for loops without
        # invariants, inlining of procedure calls.  See verify_module.
        self.safety = safety
        # Contract mode with --check-overflow: INTEGER values are 32-bit
        # (range facts on inputs/havocked values) and +, -, *, unary minus,
        # ABS and LSL must stay within the 32-bit range (obligations).
        # Safety mode always does this (with its own arithmetic model).
        self.check_overflow = check_overflow or safety
        self.unroll = max(0, unroll)
        self.bitvec = bitvec
        self.assume_terminated_strings = assume_terminated_strings
        # Facts about fresh SMT constants that hold everywhere (value ranges
        # of CHAR / 32-bit INTEGER, contents of string literals).  Each entry
        # is (constant name, fact); a fact is added to an obligation only if
        # the obligation mentions the constant.
        self.type_facts: list[tuple[str, str]] = []
        # Inlined callees (safety mode): names, and the call sites in the
        # reported procedure.  Checks inside a callee are reported at the
        # outermost call site, so a procedure without failures is safe for
        # all of its inputs including everything it calls.
        self._inline_stack: list[str] = []
        self._call_sites: list[Pos] = []
        self.root_proc = proc
        self.input_values: list[tuple[str, Type, Value, bool]] = []
        self.dynamic_param_types: dict[str, RecordType] = dynamic_param_types or {}
        self.system_available = "SYSTEM" in module.imports
        self.address_consts: dict[str, str] = {}
        self.obligations: list[Obligation] = []
        self._seq = 0
        self.old_env: dict[str, Value] = {}
        self._for_counter = 0
        self._quantifier_counter = 0
        self._spec_call_stack: list[str] = []
        self.role_source = DEFAULT_ROLE_SOURCE
        # Helper procedures whose logical definition was used while building
        # this procedure's obligations (see verify_module's downgrade rule).
        self.helpers_used: set[str] = set()
        builder.spec_named_terms = {}
        try:
            builder.spec_definitions = spec_function_definitions(self.module)
            builder.spec_named_enabled = True
        except (ValueError, TypeError, KeyError):
            builder.spec_definitions = []
            builder.spec_named_enabled = False

    # -- obligations -------------------------------------------------------
    def add_obligation(
        self,
        kind: str,
        pos: Pos,
        assumptions: list[str],
        goal: str,
        *,
        trap_code: Optional[int] = None,
        role: Optional[str] = None,
        label: Optional[str] = None,
        description: str = "",
    ) -> None:
        if goal == "true":
            return
        origin_pos: Optional[Pos] = None
        label = label or kind
        if self._call_sites:
            origin_pos = pos
            pos = self._call_sites[0]
            label = f"{label} in {self.proc.name} (line {origin_pos.line})"
        self._seq += 1
        facts = self.relevant_facts(assumptions, goal)
        self.obligations.append(
            Obligation(
                label=label,
                kind=kind,
                pos=pos,
                assumptions=facts + list(assumptions),
                goal=goal,
                trap_code=trap_code,
                proc_name=self.root_proc.name,
                description=description,
                seq=self._seq,
                role=role,
                origin_pos=origin_pos,
            )
        )
        if self.safety:
            # A runtime check that fails traps; execution continues only
            # where it holds (assert-then-assume).
            assumptions.append(goal)

    def add_unknown_obligation(
        self,
        kind: str,
        pos: Pos,
        reason: str,
        *,
        label: str,
        description: str = "",
    ) -> None:
        """An obligation that is reported UNKNOWN without asking Z3."""
        origin_pos: Optional[Pos] = None
        if self._call_sites:
            origin_pos = pos
            pos = self._call_sites[0]
            label = f"{label} in {self.proc.name} (line {origin_pos.line})"
        self._seq += 1
        self.obligations.append(
            Obligation(
                label=label,
                kind=kind,
                pos=pos,
                assumptions=[],
                goal="true",
                trap_code=None,
                proc_name=self.root_proc.name,
                description=description,
                seq=self._seq,
                forced_unknown=reason,
                origin_pos=origin_pos,
            )
        )

    _NAME_RE = re.compile(r"[A-Za-z_$][A-Za-z0-9_$.]*")

    def relevant_facts(self, assumptions: list[str], goal: str) -> list[str]:
        if not self.type_facts:
            return []
        tokens: set[str] = set()
        for text in (*assumptions, goal):
            tokens.update(self._NAME_RE.findall(text))
        # Facts may mention further constants (string contents mention only
        # their own array), so one pass is enough.
        return [fact for name, fact in self.type_facts if name in tokens]

    def new_abstraction(self, description: str) -> str:
        """A fresh selector guarding an over-approximation (safety mode)."""
        name = self.builder.declare("abs", "Bool", description)
        self.builder.abstraction_selectors[name] = description
        return name

    @staticmethod
    def int_range(term: str) -> str:
        return f"(and (<= {smt_int(INT_MIN)} {term}) (<= {term} {smt_int(INT_MAX)}))"

    @staticmethod
    def char_range(term: str) -> str:
        return f"(and (<= 0 {term}) (<= {term} {CHAR_MAX}))"

    def scalar_range(self, term: str, typ: PrimType) -> Optional[str]:
        if typ.kind == "char":
            return self.char_range(term)
        if typ.kind == "int" and self.check_overflow:
            return self.int_range(term)
        return None

    def add_scalar_fact(self, name: str, typ: PrimType) -> None:
        fact = self.scalar_range(name, typ)
        if fact is not None:
            self.type_facts.append((name, fact))

    def string_value(self, text: str, pos: Pos) -> "ArrayVal":
        """A string literal as an ARRAY OF CHAR value with a 0X terminator."""
        codes = [ord(ch) for ch in text]
        if any(code > CHAR_MAX for code in codes):
            raise SemanticError("string literal contains a character outside 0X..0FFX", pos.line, pos.col)
        name = self.builder.declare("str", "(Array Int Int)", f"string literal {text!r}")
        for idx, code in enumerate([*codes, 0]):
            self.type_facts.append((name, f"(= (select {name} {idx}) {code})"))
        length = len(codes) + 1
        return ArrayVal(name, smt_int(length), ArrayType(length, CHAR))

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
            self.add_scalar_fact(name, typ)
            return ScalarVal(name, typ)
        if isinstance(typ, ArrayType):
            if length_override is not None:
                length_term = length_override
            elif typ.length is not None:
                length_term = smt_int(typ.length)
            else:
                len_name = self.builder.declare(hint + "_len", "Int", origin + " (length)")
                length_term = len_name
                if self.safety:
                    # OBNC rejects arrays of length 0 ("positive length
                    # expected"); LEN is an INTEGER.
                    self.type_facts.append(
                        (len_name, f"(and (>= {len_name} 1) (<= {len_name} {INT_MAX}))")
                    )
                elif assumptions is not None:
                    assumptions.append(f"(>= {len_name} 0)")
                    if self.check_overflow:
                        # LEN is an INTEGER.
                        assumptions.append(f"(<= {len_name} {INT_MAX})")
            name = self.builder.declare(hint, typ.sort, origin)
            return ArrayVal(name, length_term, typ)
        if isinstance(typ, RecordType):
            fields: dict[str, Value] = {}
            for fld in typ.all_fields():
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
        if MEMORY_VAR in env:
            out[MEMORY_VAR] = env[MEMORY_VAR]
        return out

    # -- type invariants ---------------------------------------------------
    def invariant_for(self, typ: Type) -> Optional[InvariantInfo]:
        if self.safety:
            # Safety mode checks runtime errors only; type invariants are
            # specifications, not runtime checks.
            return None
        return invariant_info_for(self.module, typ)

    def invariant_nodes(self, value: Value) -> list[RecordVal]:
        """All record-valued nodes in *value* that carry a type invariant."""
        result: list[RecordVal] = []
        seen: set[int] = set()

        def walk(v: Value) -> None:
            if isinstance(v, RecordVal):
                if id(v) in seen:
                    return
                seen.add(id(v))
                if self.invariant_for(v.type) is not None:
                    result.append(v)
                for fld in v.type.all_fields():
                    walk(v.fields[fld.name])

        walk(value)
        return result

    def evaluate_invariant(
        self,
        info: InvariantInfo,
        node: RecordVal,
        env: dict[str, Value],
        assumptions: list[str],
    ) -> list[str]:
        invoke_env: dict[str, Value] = {
            name: env[name] for name in self.module.globals if name in env
        }
        invoke_env[info.param_name] = node
        terms: list[str] = []
        for pred in info.predicates:
            value = self.eval_expr(
                pred,
                invoke_env,
                assumptions,
                emit_obligations=False,
                old_env=None,
                result_value=None,
                spec=True,
                consts=info.proc.consts,
            )
            term = self.require_bool(value, pred, f"invariant of {info.record_type.name}")
            terms.append(term)
        return terms

    def assert_invariants_of_nodes(
        self,
        nodes: list[RecordVal],
        env: dict[str, Value],
        assumptions: list[str],
        pos: Pos,
        reason: str,
        *,
        assume: bool = True,
    ) -> list[str]:
        all_terms: list[str] = []
        for node in nodes:
            info = self.invariant_for(node.type)
            if info is None:
                continue
            terms = self.evaluate_invariant(info, node, env, assumptions)
            for term in terms:
                self.add_obligation(
                    "type_invariant",
                    pos,
                    assumptions,
                    term,
                    label=f"type invariant {info.record_type.name}",
                    description=reason,
                )
            all_terms.extend(terms)
        if assume:
            assumptions.extend(all_terms)
        return all_terms

    def assert_invariants_of_value(
        self,
        value: Value,
        env: dict[str, Value],
        assumptions: list[str],
        pos: Pos,
        reason: str,
        *,
        assume: bool = True,
    ) -> list[str]:
        return self.assert_invariants_of_nodes(
            self.invariant_nodes(value), env, assumptions, pos, reason, assume=assume
        )

    def assume_invariants_of_value(
        self,
        value: Value,
        env: dict[str, Value],
        assumptions: list[str],
    ) -> None:
        for node in self.invariant_nodes(value):
            info = self.invariant_for(node.type)
            if info is None:
                continue
            assumptions.extend(self.evaluate_invariant(info, node, env, assumptions))

    def check_own_invariant(
        self,
        info: InvariantInfo,
        node: RecordVal,
        env: dict[str, Value],
        assumptions: list[str],
        pos: Pos,
        reason: str,
        *,
        assume: bool = True,
    ) -> list[str]:
        terms = self.evaluate_invariant(info, node, env, assumptions)
        for term in terms:
            self.add_obligation(
                "type_invariant",
                pos,
                assumptions,
                term,
                label=f"type invariant {info.record_type.name}",
                description=reason,
            )
        if assume:
            assumptions.extend(terms)
        return terms

    @staticmethod
    def _contains_index(expr: Expr) -> bool:
        current: Expr = expr
        while isinstance(current, (Field, Index)):
            if isinstance(current, Index):
                return True
            current = current.base
        return False

    def record_prefix_values(self, target: Expr, state: State) -> list[RecordVal]:
        values: list[RecordVal] = []

        def collect(expr: Expr) -> None:
            if isinstance(expr, Ident):
                value = self.eval_expr(expr, state.env, state.assumptions, emit_obligations=False)
                if isinstance(value, RecordVal):
                    values.append(value)
            elif isinstance(expr, Field):
                collect(expr.base)
                if not self._contains_index(expr.base):
                    value = self.eval_expr(expr, state.env, state.assumptions, emit_obligations=False)
                    if isinstance(value, RecordVal):
                        values.append(value)
            elif isinstance(expr, Index):
                # Arrays of records are not part of the subset, so an array
                # element cannot itself carry an invariant.  Its record parent
                # is collected through the base designator.
                collect(expr.base)

        collect(target)
        return values

    def check_assignment_invariants(self, state: State, target: Expr) -> None:
        nodes: list[RecordVal] = []
        seen: set[int] = set()
        for value in self.record_prefix_values(target, state):
            for node in self.invariant_nodes(value):
                if id(node) not in seen:
                    seen.add(id(node))
                    nodes.append(node)
        if nodes:
            self.assert_invariants_of_nodes(
                nodes,
                state.env,
                state.assumptions,
                target.pos,
                f"after assignment to a field of a value with an invariant",
                assume=True,
            )

    # -- initial state and main entry point --------------------------------
    def initial_env(self) -> tuple[dict[str, Value], list[str]]:
        env: dict[str, Value] = {}
        assumptions: list[str] = []
        for name, info in self.module.globals.items():
            env[name] = self.fresh_value(info.type, f"{self.proc.name}_{name}", f"{self.proc.name}:{name}")
        for param in self.proc.params:
            param_type = self.dynamic_param_types.get(param.name, param.type)
            env[param.name] = self.fresh_value(
                param_type,
                f"{self.proc.name}_{param.name}",
                f"{self.proc.name}:{param.name}",
                assumptions=assumptions,
            )
            self.input_values.append((param.name, param_type, env[param.name], param.by_var))
            if (
                self.safety
                and self.assume_terminated_strings
                and isinstance(param_type, ArrayType)
                and param_type.elem.kind == "char"
            ):
                arr = env[param.name]
                assert isinstance(arr, ArrayVal)
                k = self.fresh_quantifier_name()
                assumptions.append(
                    f"(exists (({k} Int)) (and (<= 0 {k}) (< {k} {arr.length}) "
                    f"(= (select {arr.term} {k}) 0)))"
                )
        for name, info in self.module.globals.items():
            if name in env:
                self.input_values.append((name, info.type, env[name], True))
        for name, info in self.proc.locals.items():
            env[name] = self.fresh_value(info.type, f"{self.proc.name}_{name}", f"{self.proc.name}:{name}")
        env[MEMORY_VAR] = MemVal(
            self.builder.declare(
                f"{self.proc.name}_memory",
                "(Array Int Int)",
                f"{self.proc.name}: SYSTEM memory",
            )
        )
        return env, assumptions

    def globals_with_memory(self, env: dict[str, Value]) -> dict[str, Value]:
        out = {name: env[name] for name in self.module.globals if name in env}
        if MEMORY_VAR in env:
            out[MEMORY_VAR] = env[MEMORY_VAR]
        return out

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

        # Type invariants are assumed at procedure entry for globals and for
        # parameters (both by-value and VAR).  Locals start without an
        # assumed invariant; assigning a complete value will establish it.
        for name in self.module.globals:
            if name in state.env:
                self.assume_invariants_of_value(state.env[name], state.env, state.assumptions)
        for param in self.proc.params:
            if param.name in state.env:
                self.assume_invariants_of_value(state.env[param.name], state.env, state.assumptions)

        states = self.exec_block(self.proc.body, state)
        if self.proc.is_module_body:
            for st in states:
                self.check_postconditions(st, result_value=None, pos=self.proc.pos)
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
                self.check_postconditions(st, result_value=None, pos=self.proc.pos)
        return self.obligations

    def check_postconditions(
        self,
        state: State,
        result_value: Optional[Value],
        *,
        pos: Optional[Pos] = None,
    ) -> None:
        if self.safety:
            # Safety mode reports runtime errors only: postconditions and
            # type invariants are not runtime checks.
            return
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
                role=Role.POSTCONDITION.value,
                label=f"postcondition #{idx}",
                description=f"postcondition #{idx} of {self.proc.name}",
            )
        equivalence = self.proc.contract.helper_equivalence
        if equivalence is not None:
            value = self.eval_expr(
                equivalence,
                post_env,
                state.assumptions,
                emit_obligations=False,
                old_env=self.old_env,
                result_value=result_value,
                spec=True,
            )
            term = self.require_bool(value, equivalence, f"definition of {self.proc.name}")
            self.add_obligation(
                "helper_equivalence",
                equivalence.pos,
                state.assumptions,
                term,
                label="code agrees with explicit definition",
                description=(
                    f"derived definition of helper {self.proc.name} equals its explicit "
                    "(*@ definition: *)"
                ),
            )
        self.check_exit_invariants(state, result_value, pos=pos or self.proc.pos)

    def check_exit_invariants(
        self,
        state: State,
        result_value: Optional[Value],
        *,
        pos: Pos,
    ) -> None:
        # Outgoing discipline: the caller may assume the invariants of every
        # global, VAR parameter and function result.  By-value parameters and
        # local variables are not visible to the caller and are instead checked
        # after each modification.
        for name in self.module.globals:
            if name in state.env:
                self.assert_invariants_of_value(
                    state.env[name],
                    state.env,
                    state.assumptions,
                    pos,
                    f"procedure exit: global {name}",
                    assume=False,
                )
        for param in self.proc.params:
            if param.by_var and param.name in state.env:
                self.assert_invariants_of_value(
                    state.env[param.name],
                    state.env,
                    state.assumptions,
                    pos,
                    f"procedure exit: VAR parameter {param.name}",
                    assume=False,
                )
        if result_value is not None:
            self.assert_invariants_of_value(
                result_value,
                state.env,
                state.assumptions,
                pos,
                f"procedure exit: return value of {self.proc.name}",
                assume=False,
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
            if isinstance(stmt.value, StrLit):
                target_value = self.eval_expr(
                    stmt.target, state.env, state.assumptions, emit_obligations=False
                )
                if isinstance(target_value, ArrayVal):
                    self.exec_string_assignment(stmt, target_value, state)
                    return [state]
            value = self.eval_expr(stmt.value, state.env, state.assumptions, emit_obligations=True)
            self.write_lvalue(state, stmt.target, value)
            self.check_assignment_invariants(state, stmt.target)
            return [state]
        if isinstance(stmt, Assert):
            try:
                role = self.role_source.assert_role(stmt)
            except SemanticError:
                if not self.safety:
                    raise
                # Safety mode executes every ASSERT as a runtime check, also
                # the ones tagged as loop invariants.
                role = Role.CHECK
            value = self.eval_expr(
                stmt.cond,
                state.env,
                state.assumptions,
                emit_obligations=True,
                allow_spec_calls=True,
            )
            term = self.require_bool(value, stmt.cond, "ASSERT condition")
            if stmt.tag is not None:
                label = f"ASSERT ({stmt.tag})"
                description = f"assertion, role {role.value} ({stmt.tag})"
            else:
                label = "ASSERT"
                description = f"assertion, role {role.value}"
            self.add_obligation(
                "assert",
                stmt.pos,
                state.assumptions,
                term,
                role=role.value,
                label=label,
                description=description,
            )
            return [state]
        if isinstance(stmt, If):
            return self.exec_if(stmt, state)
        if isinstance(stmt, While):
            return self.exec_while(stmt, state)
        if isinstance(stmt, Case):
            return self.exec_case(stmt, state)
        if isinstance(stmt, For):
            return self.exec_for(stmt, state)
        if isinstance(stmt, Repeat):
            return self.exec_repeat(stmt, state)
        if isinstance(stmt, CallStmt):
            if isinstance(stmt.callee, Ident) and is_builtin_procedure(stmt.callee.name, self.module.procs):
                return self.exec_builtin_procedure(stmt, state)
            if self.exec_explicit_invariant_call(stmt, state):
                return [state]
            if self.exec_system_statement(stmt, state):
                return [state]
            if self.safety:
                callee = self.resolve_callee(stmt.callee)
                self.inline_call(callee, stmt.args, state.env, state.assumptions, stmt.pos)
                return [state]
            self.exec_call(stmt.callee, stmt.args, state, call_pos=stmt.pos)
            return [state]
        if isinstance(stmt, Return):
            return self.exec_return(stmt, state)
        raise SemanticError("unsupported statement", getattr(stmt, "pos", Pos(0, 0)).line, getattr(stmt, "pos", Pos(0, 0)).col)

    def exec_builtin_procedure(self, stmt: CallStmt, state: State) -> list[State]:
        assert isinstance(stmt.callee, Ident)
        name = stmt.callee.name
        if name not in {"INC", "DEC"}:
            raise SemanticError(f"predeclared procedure {name} is not supported", stmt.pos.line, stmt.pos.col)
        if not 1 <= len(stmt.args) <= 2:
            raise SemanticError(f"{name} expects one or two arguments", stmt.pos.line, stmt.pos.col)
        target = stmt.args[0]
        current = self.eval_expr(target, state.env, state.assumptions, emit_obligations=False)
        self.require_int(current, target, f"first argument of {name}")
        amount = stmt.args[1] if len(stmt.args) == 2 else IntLit(1, stmt.pos)
        # INC(v, n) is v := v + n (the designator is evaluated once, but it
        # has no side effects in this subset).
        value = BinOp("+" if name == "INC" else "-", target, amount, stmt.pos)
        return self.exec_stmt(Assign(target, value, stmt.pos), state)

    def exec_string_assignment(self, stmt: Assign, target: ArrayVal, state: State) -> None:
        """``a := "text"``: copy the characters and the 0X terminator."""
        assert isinstance(stmt.value, StrLit)
        text = stmt.value.value
        if target.type.elem.kind != "char":
            raise SemanticError("a string can only be assigned to an ARRAY OF CHAR", stmt.pos.line, stmt.pos.col)
        if target.type.length is None:
            raise SemanticError(
                "assignment of a string to an open array is not supported", stmt.pos.line, stmt.pos.col
            )
        if len(text) + 1 > target.type.length:
            raise SemanticError(
                f"string too long in assignment: {len(text)} + 1 > {target.type.length}",
                stmt.pos.line,
                stmt.pos.col,
            )
        term = target.term
        for idx, ch in enumerate([*text, "\0"]):
            code = ord(ch)
            if code > CHAR_MAX:
                raise SemanticError("string literal contains a character outside 0X..0FFX", stmt.pos.line, stmt.pos.col)
            term = f"(store {term} {idx} {code})"
        self.write_lvalue(state, stmt.target, ArrayVal(term, target.length, target.type))

    def _case_label_const(
        self,
        expr: Expr,
        expected: str,
    ) -> tuple[int | bool, str]:
        cv = const_eval(expr, self.proc.consts)
        if cv.type.kind != expected:
            raise SemanticError(
                f"CASE label has type {cv.type.name}, expected {expected}",
                expr.pos.line,
                expr.pos.col,
            )
        return cv.value, expected

    def exec_case(self, stmt: Case, state: State) -> list[State]:
        expr_value = self.eval_expr(
            stmt.expr,
            state.env,
            state.assumptions,
            emit_obligations=True,
        )
        if not isinstance(expr_value, ScalarVal):
            raise SemanticError(
                "CASE expression must be a scalar INTEGER or BOOLEAN",
                stmt.expr.pos.line,
                stmt.expr.pos.col,
            )
        kind = expr_value.type.kind
        if kind not in {"int", "char"}:
            raise SemanticError(
                "CASE expression must be an INTEGER or CHAR (Oberon-07/OBNC reject a "
                "BOOLEAN CASE selector; use IF)",
                stmt.expr.pos.line,
                stmt.expr.pos.col,
            )
        term = expr_value.term

        conditions: list[str] = []
        bool_seen: set[bool] = set()
        intervals: list[tuple[int, int]] = []
        for branch in stmt.branches:
            branch_terms: list[str] = []
            for label in branch.labels:
                start, _ = self._case_label_const(label.start, kind)
                if label.end is not None:
                    if kind not in {"int", "char"}:
                        raise SemanticError(
                            "a CASE label range requires an INTEGER selector",
                            label.start.pos.line,
                            label.start.pos.col,
                        )
                    end, _ = self._case_label_const(label.end, kind)
                    a, b = int(start), int(end)
                    if a > b:
                        raise SemanticError(
                            f"empty CASE label range {a}..{b}",
                            label.start.pos.line,
                            label.start.pos.col,
                        )
                    for lo, hi in intervals:
                        if not (b < lo or a > hi):
                            raise SemanticError(
                                "overlapping CASE labels are not allowed",
                                label.start.pos.line,
                                label.start.pos.col,
                            )
                    intervals.append((a, b))
                    branch_terms.append(
                        f"(and (>= {term} {smt_int(a)}) (<= {term} {smt_int(b)}))"
                    )
                else:
                    if kind == "bool":
                        value = bool(start)
                        if value in bool_seen:
                            raise SemanticError(
                                "duplicate CASE label",
                                label.start.pos.line,
                                label.start.pos.col,
                            )
                        bool_seen.add(value)
                        branch_terms.append(
                            f"(= {term} {smt_bool(value)})"
                        )
                    else:
                        value = int(start)
                        for lo, hi in intervals:
                            if lo <= value <= hi:
                                raise SemanticError(
                                    "overlapping CASE labels are not allowed",
                                    label.start.pos.line,
                                    label.start.pos.col,
                                )
                        intervals.append((value, value))
                        branch_terms.append(f"(= {term} {smt_int(value)})")
            if not branch_terms:
                raise SemanticError(
                    "CASE branch has no labels",
                    branch.pos.line,
                    branch.pos.col,
                )
            conditions.append(smt_or(branch_terms))

        if not stmt.has_else:
            self.add_obligation(
                "case_exhaustive",
                stmt.pos,
                state.assumptions,
                smt_or(conditions),
                label="CASE exhaustive",
                description="CASE selector matches at least one branch",
            )

        results: list[State] = []
        previous: list[str] = []
        for branch, condition in zip(stmt.branches, conditions):
            branch_state = state.clone()
            for prev in previous:
                branch_state.assumptions.append(smt_not(prev))
            branch_state.assumptions.append(condition)
            results.extend(self.exec_block(branch.body, branch_state))
            previous.append(condition)

        if stmt.has_else:
            else_state = state.clone()
            for condition in previous:
                else_state.assumptions.append(smt_not(condition))
            results.extend(self.exec_block(stmt.else_body, else_state))
        return results

    def exec_for(self, stmt: For, state: State) -> list[State]:
        control_name = stmt.var.name
        if control_name not in state.env:
            raise SemanticError(
                f"FOR control variable {control_name!r} is not a variable",
                stmt.var.pos.line,
                stmt.var.pos.col,
            )
        control_value = state.env[control_name]
        if not isinstance(control_value, ScalarVal) or control_value.type.kind != "int":
            raise SemanticError(
                "FOR control variable must have type INTEGER",
                stmt.var.pos.line,
                stmt.var.pos.col,
            )
        if control_name in self.modified_vars_in_statements(stmt.body):
            raise SemanticError(
                "the FOR control variable must not be modified inside the loop body",
                stmt.var.pos.line,
                stmt.var.pos.col,
            )
        start_value = self.eval_expr(
            stmt.start,
            state.env,
            state.assumptions,
            emit_obligations=True,
        )
        start_term = self.require_int(start_value, stmt.start, "FOR start value")
        end_value = self.eval_expr(
            stmt.end,
            state.env,
            state.assumptions,
            emit_obligations=True,
        )
        end_term = self.require_int(end_value, stmt.end, "FOR end value")
        if stmt.step is None:
            step = 1
        else:
            step_value = const_eval(stmt.step, self.proc.consts)
            if step_value.type.kind != "int":
                raise SemanticError(
                    "FOR BY step must be an INTEGER constant",
                    stmt.step.pos.line,
                    stmt.step.pos.col,
                )
            step = int(step_value.value)
            if step == 0:
                raise SemanticError(
                    "FOR BY step must not be zero",
                    stmt.step.pos.line,
                    stmt.step.pos.col,
                )

        # Snapshot the bounds once, as in the Oberon FOR semantics.  The
        # synthetic loop uses private, non-source identifiers for the snapshots.
        self._for_counter += 1
        suffix = self._for_counter
        start_name = f"$for_start_{suffix}"
        end_name = f"$for_end_{suffix}"
        state.env[start_name] = ScalarVal(start_term, INT)
        state.env[end_name] = ScalarVal(end_term, INT)
        state.env[control_name] = ScalarVal(start_term, INT)

        control = Ident(control_name, stmt.var.pos)
        start_ref = Ident(start_name, stmt.pos)
        end_ref = Ident(end_name, stmt.pos)
        cond = BinOp(
            "<=" if step > 0 else ">=",
            control,
            end_ref,
            stmt.pos,
        )
        auto_invariant = Assert(
            BinOp(
                ">=" if step > 0 else "<=",
                Ident(control_name, stmt.var.pos),
                start_ref,
                stmt.pos,
            ),
            None,
            stmt.pos,
            tag="loop invariant",
        )
        increment = Assign(
            Ident(control_name, stmt.var.pos),
            BinOp("+", Ident(control_name, stmt.var.pos), IntLit(step, stmt.pos), stmt.pos),
            stmt.pos,
        )
        if self.safety:
            # The range invariant is the only invariant of the abstraction;
            # the body (including its ASSERTs) runs as code.
            synthetic = While(
                cond,
                [*stmt.body, increment],
                stmt.pos,
                loop_annotation=LoopAnnotation(invariants=[auto_invariant.cond]),
            )
            synthetic.is_for_loop = True  # type: ignore[attr-defined]
        else:
            synthetic_body = [auto_invariant, *stmt.body, increment]
            synthetic = While(cond, synthetic_body, stmt.pos)
        exit_states = self.exec_while(synthetic, state)

        # In Oberon-07 the value of a FOR control variable is undefined after
        # the loop; make that explicit by havocking it.
        for out in exit_states:
            if control_name in out.env:
                out.env[control_name] = self.fresh_value(
                    INT,
                    f"{self.proc.name}_{control_name}_for_post",
                    f"{self.proc.name}:{control_name} (after FOR)",
                )
        return exit_states

    def exec_repeat(self, stmt: Repeat, state: State) -> list[State]:
        # REPEAT S UNTIL C is S; WHILE ~C DO S END.  Leading invariant
        # ASSERTs are proof invariants: the first iteration is plain S, and
        # the synthetic WHILE checks the invariants after it and preserves
        # them on later iterations.
        synthetic = While(
            UnOp("~", stmt.cond, stmt.cond.pos),
            stmt.body,
            stmt.pos,
            loop_annotation=stmt.loop_annotation,
        )
        if self.safety:
            first_body = list(stmt.body)
            base_len = len(state.assumptions)
            first_states = self.exec_block(first_body, state)
            if len(first_states) > 1:
                first_states = [self.merge_states(first_states, base_len, "repeat")]
        else:
            first_body = self.split_loop_invariants(synthetic).body
            first_states = self.exec_block(first_body, state)
        results: list[State] = []
        for first in first_states:
            results.extend(self.exec_while(synthetic, first))
        return results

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

    def split_loop_invariants(self, stmt: While) -> LoopContract:
        return self.role_source.loop_contract(stmt.body, stmt.loop_annotation, stmt.pos)

    def exec_while(self, stmt: While, state: State) -> list[State]:
        if self.safety:
            return self.exec_while_safety(stmt, state)
        return self.exec_while_contract(stmt, state, self.split_loop_invariants(stmt))

    def exec_while_safety(self, stmt: While, state: State) -> list[State]:
        """Bounded unrolling, then a sound havoc abstraction (safety mode).

        The first ``self.unroll`` iterations are executed exactly; checks in
        them have exact counterexamples.  The remaining iterations run on a
        havoc abstraction guarded by an abstraction selector, so their
        counterexamples are only candidates (see _solve_obligation).  All
        exits are merged into a single state.
        """
        annotation = stmt.loop_annotation
        is_for = getattr(stmt, "is_for_loop", False)
        invariants: list[Assert] = []
        if is_for and annotation is not None:
            invariants = [Assert(e, None, e.pos, tag="loop invariant") for e in annotation.invariants]
        contract = LoopContract(
            invariants=invariants,
            variant=annotation.variant if annotation is not None else None,
            variant_pos=annotation.variant_pos if annotation is not None else None,
            body=list(stmt.body),
        )
        if not is_for and contract.variant is None:
            self.add_unknown_obligation(
                "termination",
                stmt.pos,
                "no (*@ decreases: V *) hint: termination is not checked",
                label="loop termination",
                description="loop terminates",
            )
        base_len = len(state.assumptions)
        exits: list[State] = []
        current: Optional[State] = state
        for _ in range(self.unroll):
            assert current is not None
            cond_value = self.eval_expr(stmt.cond, current.env, current.assumptions, emit_obligations=True)
            cond = self.require_bool(cond_value, stmt.cond, "loop condition")
            exit_state = current.clone()
            exit_state.assumptions.append(smt_not(cond))
            exits.append(exit_state)
            body_state = current.clone()
            body_state.assumptions.append(cond)
            prefix = len(body_state.assumptions)
            finals = self.exec_block(contract.body, body_state)
            if not finals:
                current = None
                break
            current = self.merge_states(finals, prefix, "iter")
        if current is not None:
            selector = self.new_abstraction(
                f"loop at line {stmt.pos.line} abstracted after {self.unroll} unrolled iteration(s)"
            )
            current.assumptions.append(selector)
            exits.extend(self.exec_while_contract(stmt, current, contract))
        if not exits:
            return []
        return [self.merge_states(exits, base_len, "loopexit")]

    def merge_states(
        self,
        states: list[State],
        base_len: int,
        hint: str,
        keys: Optional[list[str]] = None,
    ) -> State:
        """Join path states into one state with a disjunctive path condition.

        All *states* must share their first *base_len* assumptions.  Values
        that differ between the states are replaced by fresh constants equal
        to the respective value on each path.  The join is exact.
        """
        if len(states) == 1:
            return states[0]
        first = states[0]
        names = keys if keys is not None else [k for k in first.env if all(k in st.env for st in states)]
        env = {k: v for k, v in first.env.items() if k in names}
        differing = [k for k in names if any(st.env[k] != first.env[k] for st in states[1:])]
        fresh: dict[str, Value] = {}
        for k in differing:
            fresh[k] = self.fresh_like(first.env[k], f"{self.proc.name}_{k}_{hint}", f"{self.proc.name}:{k} (join)")
            env[k] = fresh[k]
        dummy = Ident("join", self.proc.pos)
        disjuncts: list[str] = []
        for st in states:
            parts = list(st.assumptions[base_len:])
            for k in differing:
                parts.append(self._value_equality(fresh[k], st.env[k], dummy))
            disjuncts.append(smt_and(parts))
        assumptions = list(first.assumptions[:base_len])
        assumptions.append(smt_or(disjuncts))
        return State(env, assumptions)

    def fresh_like(self, value: Value, hint: str, origin: str) -> Value:
        if isinstance(value, ScalarVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            return ScalarVal(name, value.type)
        if isinstance(value, MemVal):
            return MemVal(self.builder.declare(hint, "(Array Int Int)", origin))
        if isinstance(value, ArrayVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            return ArrayVal(name, value.length, value.type)
        if isinstance(value, RecordVal):
            return RecordVal(
                {
                    fld.name: self.fresh_like(value.fields[fld.name], f"{hint}_{fld.name}", f"{origin}.{fld.name}")
                    for fld in value.type.all_fields()
                },
                value.type,
            )
        raise SemanticError("unsupported value in a join")

    def exec_while_contract(self, stmt: While, state: State, contract: LoopContract) -> list[State]:
        invariants, body_rest = contract.invariants, contract.body

        # (1) Entry: the invariant must hold before the first iteration.
        for inv in invariants:
            value = self.eval_expr(
                inv.cond, state.env, state.assumptions, emit_obligations=False, spec=True,
                old_env=self.old_env if getattr(inv, "ghost", False) else None,
            )
            term = self.require_bool(value, inv.cond, "loop invariant")
            self.add_obligation(
                "loop_entry",
                inv.pos,
                state.assumptions,
                term,
                role=Role.LOOP_INVARIANT.value,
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
        # Type invariants of globals and parameters are maintained across loop
        # iterations.  Local variables are not assumed here: a local may be
        # uninitialized, so its invariant must be established by the program
        # itself (or stated in the loop invariant).
        param_names = set(self.proc.param_names)
        for name in sorted(modified):
            if name in head.env and (name in self.module.globals or name in param_names):
                self.assume_invariants_of_value(head.env[name], head.env, head.assumptions)
        for inv in invariants:
            value = self.eval_expr(
                inv.cond, head.env, head.assumptions, emit_obligations=False, spec=True,
                old_env=self.old_env if getattr(inv, "ghost", False) else None,
            )
            term = self.require_bool(value, inv.cond, "loop invariant")
            head.assumptions.append(term)

        variant_head_term: Optional[str] = None
        if contract.variant is not None:
            value = self.eval_expr(
                contract.variant,
                head.env,
                head.assumptions,
                emit_obligations=False,
                spec=False,
            )
            variant_head_term = self.require_int(value, contract.variant, "loop variant")

        cond_value = self.eval_expr(stmt.cond, head.env, head.assumptions, emit_obligations=True)
        cond = self.require_bool(cond_value, stmt.cond, "WHILE condition")

        exit_state = head.clone()
        exit_state.assumptions.append(smt_not(cond))

        body_state = head.clone()
        body_state.assumptions.append(cond)
        if variant_head_term is not None:
            # (3a) Variant bound: whenever the body is entered, V >= 0.
            self.add_obligation(
                "loop_variant",
                contract.variant_pos or stmt.pos,
                body_state.assumptions,
                f"(>= {variant_head_term} 0)",
                role=Role.LOOP_VARIANT.value,
                label="loop variant non-negative",
                description="loop variant (decreases) is non-negative when the body is entered",
            )
        final_states = self.exec_block(body_rest, body_state)
        # (3) Preservation: after one iteration the invariant must hold again.
        for final in final_states:
            for name in sorted(modified):
                if name in final.env and (name in self.module.globals or name in param_names):
                    self.assert_invariants_of_value(
                        final.env[name],
                        final.env,
                        final.assumptions,
                        stmt.pos,
                        f"loop body preserves the type invariant of {name}",
                        assume=True,
                    )
            for inv in invariants:
                value = self.eval_expr(
                inv.cond, final.env, final.assumptions, emit_obligations=False, spec=True,
                old_env=self.old_env if getattr(inv, "ghost", False) else None,
            )
                term = self.require_bool(value, inv.cond, "loop invariant")
                self.add_obligation(
                    "loop_preservation",
                    inv.pos,
                    final.assumptions,
                    term,
                    role=Role.LOOP_INVARIANT.value,
                    label="loop invariant preservation",
                    description="loop invariant is preserved by one iteration",
                )
            # (3b) Variant: V must strictly decrease on every iteration.
            if variant_head_term is not None:
                assert contract.variant is not None
                value = self.eval_expr(
                    contract.variant,
                    final.env,
                    final.assumptions,
                    emit_obligations=False,
                    spec=False,
                )
                variant_final_term = self.require_int(value, contract.variant, "loop variant")
                self.add_obligation(
                    "loop_variant",
                    contract.variant_pos or stmt.pos,
                    final.assumptions,
                    f"(< {variant_final_term} {variant_head_term})",
                    role=Role.LOOP_VARIANT.value,
                    label="loop variant decreases",
                    description="loop variant strictly decreases on each iteration",
                )

        # (4) Exit: the code following the loop sees the invariant and !condition.
        return [exit_state]

    def havoc_value(self, value: Value, hint: str, origin: str) -> Value:
        if isinstance(value, ScalarVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            self.add_scalar_fact(name, value.type)
            return ScalarVal(name, value.type)
        if isinstance(value, MemVal):
            name = self.builder.declare(hint, "(Array Int Int)", origin)
            return MemVal(name)
        if isinstance(value, ArrayVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            return ArrayVal(name, value.length, value.type)
        if isinstance(value, RecordVal):
            fields: dict[str, Value] = {}
            for fld in value.type.all_fields():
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
                    if (
                        isinstance(stmt.callee, Ident)
                        and is_builtin_procedure(stmt.callee.name, self.module.procs)
                    ):
                        if stmt.args:
                            root = root_ident(stmt.args[0])
                            if root is not None:
                                modified.add(root.name)
                        continue
                    system_name = self.system_callee_name(stmt.callee)
                    if system_name is not None:
                        if system_name in {"PUT", "MOVE", "COPY"}:
                            modified.add(MEMORY_VAR)
                        if system_name == "GET" and len(stmt.args) >= 2:
                            root = root_ident(stmt.args[1])
                            if root is not None:
                                modified.add(root.name)
                        continue
                    if isinstance(stmt.callee, Ident) and stmt.callee.name in self.module.invariant_procs:
                        continue
                    callee = self.resolve_callee(stmt.callee)
                    modified.update(callee.modified_globals)
                    if callee.writes_memory:
                        modified.add(MEMORY_VAR)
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
                elif isinstance(stmt, Case):
                    for branch in stmt.branches:
                        walk(branch.body)
                    walk(stmt.else_body)
                elif isinstance(stmt, For):
                    modified.add(stmt.var.name)
                    walk(stmt.body)
                elif isinstance(stmt, Repeat):
                    walk(stmt.body)

        walk(stmts)
        return modified

    def exec_return(self, stmt: Return, state: State) -> list[State]:
        if self._inline_stack and stmt.value is not None:
            # Inlined function: hand the result back to the caller.
            result_value = self.eval_expr(stmt.value, state.env, state.assumptions, emit_obligations=True)
            assert self.proc.return_type is not None
            self.require_value(self.proc.return_type, result_value, stmt.value, "RETURN value")
            state.env[RESULT_VAR] = result_value
            return [state]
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
        self.check_postconditions(state, result_value=result_value, pos=stmt.pos)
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

    def exec_explicit_invariant_call(self, stmt: CallStmt, state: State) -> bool:
        """``P(x)`` where P is linked to a type by ``(*@ invariant: P *)``.

        The call checks (and afterwards assumes) the invariant of the dynamic
        type of ``x``, i.e. the most specific invariant along its extension
        chain.  Invariant procedures only contain ASSERTs, so the call has no
        other effect.
        """
        callee = stmt.callee
        if self.safety:
            # Safety mode: the invariant procedure is ordinary code (ASSERTs).
            return False
        if not isinstance(callee, Ident) or callee.name not in self.module.invariant_procs:
            return False
        if len(stmt.args) != 1:
            raise SemanticError(
                f"type invariant procedure {callee.name!r} takes exactly one argument",
                stmt.pos.line,
                stmt.pos.col,
            )
        declared = self.module.invariant_procs[callee.name].record_type
        value = self.eval_expr(stmt.args[0], state.env, state.assumptions, emit_obligations=True)
        if not isinstance(value, RecordVal) or not value.type.extends(declared):
            raise SemanticError(
                f"{callee.name!r} expects a variable of type {declared.name} (or an extension)",
                stmt.pos.line,
                stmt.pos.col,
            )
        info = self.invariant_for(value.type)
        assert info is not None
        self.check_own_invariant(
            info,
            value,
            state.env,
            state.assumptions,
            stmt.pos,
            f"explicit call to {callee.name}",
            assume=True,
        )
        return True

    @staticmethod
    def formal_accepts(formal: ParamInfo, value: Value) -> bool:
        actual_type = value_type(value)
        # In Oberon-07 a VAR record parameter may receive an extension of its
        # declared type.  The procedure is verified separately for every
        # possible dynamic type of such a parameter (closed-world dynamic
        # dispatch for type invariants).
        if formal.by_var and isinstance(formal.type, RecordType) and isinstance(actual_type, RecordType):
            return actual_type.extends(formal.type)
        return param_accepts(formal.type, actual_type)

    @staticmethod
    def system_callee_name(callee: Expr) -> Optional[str]:
        if (
            isinstance(callee, Field)
            and isinstance(callee.base, Ident)
            and callee.base.name == "SYSTEM"
        ):
            return callee.name
        return None

    def get_memory(self, env: dict[str, Value], pos: Pos) -> MemVal:
        mem = env.get(MEMORY_VAR)
        if not isinstance(mem, MemVal):
            raise SemanticError(
                "SYSTEM memory is not available in this verification context",
                pos.line,
                pos.col,
            )
        return mem

    def resolve_type_name(self, name: str, pos: Pos) -> Type:
        if name == "INTEGER":
            return INT
        if name == "BOOLEAN":
            return BOOL
        if name in {"ADDRESS", "BYTE"}:
            return INT
        typ = self.proc.types.get(name)
        if typ is None:
            typ = self.module.types.get(name)
        if typ is None:
            raise SemanticError(f"unknown type {name!r}", pos.line, pos.col)
        return typ

    def type_size(self, typ: Type, pos: Pos) -> int:
        if isinstance(typ, PrimType):
            return 1
        if isinstance(typ, ArrayType):
            if typ.length is None:
                raise SemanticError(
                    "SYSTEM.SIZE of an open array is not a constant",
                    pos.line,
                    pos.col,
                )
            return typ.length * self.type_size(typ.elem, pos)
        if isinstance(typ, RecordType):
            return sum(self.type_size(f.type, pos) for f in typ.all_fields())
        raise SemanticError("unsupported type in SYSTEM.SIZE", pos.line, pos.col)

    def address_key(self, expr: Expr, env: dict[str, Value], pos: Pos) -> str:
        if isinstance(expr, Ident):
            if expr.name not in env:
                raise SemanticError(
                    f"SYSTEM.ADR: {expr.name!r} is not a variable",
                    pos.line,
                    pos.col,
                )
            return expr.name
        if isinstance(expr, Field):
            return self.address_key(expr.base, env, pos) + "." + expr.name
        raise SemanticError(
            "SYSTEM.ADR supports only a variable or record-field designator",
            pos.line,
            pos.col,
        )

    def convert_system_value(self, target: Type, value: Value, pos: Pos) -> Value:
        if isinstance(target, PrimType) and target.kind == "int":
            if isinstance(value, ScalarVal) and value.type.kind == "int":
                return value
            if isinstance(value, ScalarVal) and value.type.kind == "bool":
                return ScalarVal(f"(ite {value.term} 1 0)", INT)
            raise SemanticError(
                "SYSTEM.VAL(INTEGER, ...) requires an INTEGER or BOOLEAN argument",
                pos.line,
                pos.col,
            )
        if isinstance(target, PrimType) and target.kind == "bool":
            if isinstance(value, ScalarVal) and value.type.kind == "bool":
                return value
            if isinstance(value, ScalarVal) and value.type.kind == "int":
                return ScalarVal(f"(not (= {value.term} 0))", BOOL)
            raise SemanticError(
                "SYSTEM.VAL(BOOLEAN, ...) requires a BOOLEAN or INTEGER argument",
                pos.line,
                pos.col,
            )
        if self.value_matches(target, value):
            return value
        raise SemanticError(
            f"unsupported SYSTEM.VAL conversion to {describe_type(target)}",
            pos.line,
            pos.col,
        )

    def exec_system_statement(self, stmt: CallStmt, state: State) -> bool:
        name = self.system_callee_name(stmt.callee)
        if name is None:
            return False
        if not self.system_available:
            raise SemanticError("SYSTEM is not imported in this module", stmt.pos.line, stmt.pos.col)
        args = stmt.args

        def int_arg(index: int, what: str) -> str:
            value = self.eval_expr(
                args[index], state.env, state.assumptions, emit_obligations=True
            )
            return self.require_int(value, args[index], what)

        if name == "PUT":
            if len(args) != 2:
                raise SemanticError("SYSTEM.PUT expects two arguments", stmt.pos.line, stmt.pos.col)
            address = int_arg(0, "SYSTEM.PUT address")
            value = int_arg(1, "SYSTEM.PUT value")
            mem = self.get_memory(state.env, stmt.pos)
            state.env[MEMORY_VAR] = MemVal(f"(store {mem.term} {address} {value})")
            return True

        if name in {"MOVE", "COPY"}:  # COPY is the Oberon-07 name; MOVE is the legacy alias
            if len(args) != 3:
                raise SemanticError("SYSTEM.MOVE expects three arguments", stmt.pos.line, stmt.pos.col)
            source = int_arg(0, "SYSTEM.MOVE source")
            destination = int_arg(1, "SYSTEM.MOVE destination")
            length_term = int_arg(2, "SYSTEM.MOVE length")
            length = literal_int(length_term)
            if length is None:
                raise SemanticError(
                    "SYSTEM.MOVE requires a constant length in the Phase-4 prototype",
                    stmt.pos.line,
                    stmt.pos.col,
                )
            if length < 0 or length > 4096:
                raise SemanticError(
                    "SYSTEM.MOVE length must be between 0 and 4096 in the prototype",
                    stmt.pos.line,
                    stmt.pos.col,
                )
            mem = self.get_memory(state.env, stmt.pos)
            old_mem = mem.term

            def offset(base: str, delta: int) -> str:
                return base if delta == 0 else f"(+ {base} {smt_int(delta)})"

            values = [f"(select {old_mem} {offset(source, i)})" for i in range(length)]
            new_mem = old_mem
            for i, value in enumerate(values):
                new_mem = f"(store {new_mem} {offset(destination, i)} {value})"
            state.env[MEMORY_VAR] = MemVal(new_mem)
            return True

        if name == "GET":
            if len(args) == 2:
                address = int_arg(0, "SYSTEM.GET address")
                mem = self.get_memory(state.env, stmt.pos)
                value = ScalarVal(f"(select {mem.term} {address})", INT)
                self.write_lvalue(state, args[1], value)
                self.check_assignment_invariants(state, args[1])
                return True
            if len(args) == 1:
                # A function-style GET used as a statement has no side effect.
                int_arg(0, "SYSTEM.GET address")
                self.get_memory(state.env, stmt.pos)
                return True
            raise SemanticError("SYSTEM.GET expects one or two arguments", stmt.pos.line, stmt.pos.col)

        if name in {"SIZE", "VAL", "ADR"}:
            raise SemanticError(
                f"SYSTEM.{name} must be used in an expression, not as a statement",
                stmt.pos.line,
                stmt.pos.col,
            )
        raise SemanticError(f"unknown SYSTEM procedure {name!r}", stmt.pos.line, stmt.pos.col)

    def eval_system_expr(
        self,
        expr: CallExpr,
        env: dict[str, Value],
        assumptions: list[str],
        *,
        emit_obligations: bool,
        old_env: Optional[dict[str, Value]],
        result_value: Optional[Value],
        spec: bool,
        consts: dict[str, ConstValue],
        in_old: bool,
        allow_spec_calls: Optional[bool] = None,
    ) -> Value:
        name = self.system_callee_name(expr.callee)
        assert name is not None
        if not self.system_available:
            raise SemanticError("SYSTEM is not imported in this module", expr.pos.line, expr.pos.col)
        args = expr.args

        def evaluate(index: int) -> Value:
            return self.eval_expr(
                args[index],
                env,
                assumptions,
                emit_obligations=emit_obligations,
                old_env=old_env,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
                allow_spec_calls=allow_spec_calls,
            )

        if name == "GET":
            if len(args) != 1:
                raise SemanticError(
                    "SYSTEM.GET in an expression expects one address argument",
                    expr.pos.line,
                    expr.pos.col,
                )
            address = self.require_int(evaluate(0), args[0], "SYSTEM.GET address")
            mem = self.get_memory(env, expr.pos)
            return ScalarVal(f"(select {mem.term} {address})", INT)

        if name == "SIZE":
            if len(args) != 1 or not isinstance(args[0], Ident):
                raise SemanticError(
                    "SYSTEM.SIZE expects a type name",
                    expr.pos.line,
                    expr.pos.col,
                )
            typ = self.resolve_type_name(args[0].name, expr.pos)
            return ScalarVal(smt_int(self.type_size(typ, expr.pos)), INT)

        if name == "VAL":
            if len(args) != 2 or not isinstance(args[0], Ident):
                raise SemanticError(
                    "SYSTEM.VAL expects a type name and an expression",
                    expr.pos.line,
                    expr.pos.col,
                )
            target = self.resolve_type_name(args[0].name, expr.pos)
            value = evaluate(1)
            return self.convert_system_value(target, value, expr.pos)

        if name == "ADR":
            if len(args) != 1:
                raise SemanticError("SYSTEM.ADR expects one argument", expr.pos.line, expr.pos.col)
            arg = args[0]
            if isinstance(arg, Index):
                raise SemanticError(
                    "SYSTEM.ADR of an array element is not supported in the prototype",
                    expr.pos.line,
                    expr.pos.col,
                )
            key = self.address_key(arg, env, expr.pos)
            if isinstance(arg, Field):
                # Validate the field designator (and its base) without
                # inventing any proof obligations.
                self.eval_expr(
                    arg,
                    env,
                    assumptions,
                    emit_obligations=False,
                    old_env=old_env,
                    result_value=result_value,
                    spec=spec,
                    consts=consts,
                    in_old=in_old,
                )
            if key not in self.address_consts:
                addr = self.builder.declare(
                    "addr_" + key,
                    "Int",
                    f"SYSTEM.ADR({key})",
                )
                self.address_consts[key] = addr
                assumptions.append(f"(>= {addr} 0)")
                for other in self.address_consts.values():
                    if other != addr:
                        assumptions.append(f"(not (= {addr} {other}))")
            return ScalarVal(self.address_consts[key], INT)

        raise SemanticError(
            f"SYSTEM.{name} cannot be used in an expression",
            expr.pos.line,
            expr.pos.col,
        )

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
            value = self.eval_arg(arg, formal.type, state.env, state.assumptions)
            if not self.formal_accepts(formal, value):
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

        # Before the call, every argument must satisfy its type invariant.
        for formal, value in zip(callee.params, actual_values):
            self.assert_invariants_of_value(
                value,
                state.env,
                state.assumptions,
                call_pos,
                f"argument for {formal.name!r} of call to {callee.name}",
                assume=True,
            )

        # Snapshot the pre-call state for old(...) and for by-value formals.
        # SYSTEM memory is global-like mutable state and participates in old.
        pre_globals = self.globals_with_memory(state.env)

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
        if callee.writes_memory:
            mem = self.get_memory(state.env, call_pos)
            state.env[MEMORY_VAR] = self.havoc_value(
                mem,
                f"{self.proc.name}_memory_post_{callee.name}",
                f"{self.proc.name}: SYSTEM memory (after {callee.name})",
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

        post_globals = self.globals_with_memory(state.env)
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

        # The type invariants of globals and VAR arguments are guaranteed by
        # the callee's exit discipline and may therefore be assumed by the
        # caller.
        for name in sorted(havoc_globals):
            if name in state.env:
                self.assume_invariants_of_value(state.env[name], state.env, state.assumptions)
        for idx, (formal, arg) in enumerate(zip(callee.params, args)):
            if not formal.by_var:
                continue
            chain = actual_chains[idx]
            assert chain is not None
            root, path = chain
            post_value = self.eval_expr(arg, state.env, state.assumptions, emit_obligations=False)
            self.assume_invariants_of_value(post_value, state.env, state.assumptions)
            if path and root not in self.module.globals and root in state.env:
                # The call may have modified a component of a local (or
                # by-value parameter) record.  The callee guarantees only the
                # formal argument, so invariants of enclosing objects must be
                # proved again by the caller.
                self.assert_invariants_of_value(
                    state.env[root],
                    state.env,
                    state.assumptions,
                    call_pos,
                    f"after call to {callee.name}: enclosing object of VAR argument {formal.name!r}",
                    assume=True,
                )
        if result_value is not None:
            self.assume_invariants_of_value(result_value, state.env, state.assumptions)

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
        allow_spec_calls: Optional[bool] = None,
    ) -> Value:
        consts = self.proc.consts if consts is None else consts
        allow_spec = spec if allow_spec_calls is None else allow_spec_calls
        if isinstance(expr, IntLit):
            return ScalarVal(smt_int(expr.value), INT)
        if isinstance(expr, BoolLit):
            return ScalarVal(smt_bool(expr.value), BOOL)
        if isinstance(expr, CharLit):
            return ScalarVal(str(expr.value), CHAR)
        if isinstance(expr, StrLit):
            if len(expr.value) == 1 and ord(expr.value) <= CHAR_MAX:
                # A one-character string is a CHAR constant.
                return ScalarVal(str(ord(expr.value)), CHAR)
            return self.string_value(expr.value, expr.pos)
        if isinstance(expr, Ident):
            if expr.name in env:
                return env[expr.name]
            if expr.name in consts:
                cv = consts[expr.name]
                return ScalarVal(smt_int(int(cv.value)) if cv.type.kind != "bool" else smt_bool(bool(cv.value)), cv.type)
            raise SemanticError(f"undefined variable {expr.name!r}", expr.pos.line, expr.pos.col)
        if isinstance(expr, QuantExpr):
            if (
                not expr.vars
                or len(expr.vars) != len(set(expr.vars))
            ):
                raise SemanticError(
                    "quantifier bound variables must be distinct and non-empty",
                    expr.pos.line,
                    expr.pos.col,
                )
            if expr.kind not in {"forall", "exists"}:
                raise SemanticError(
                    f"unknown quantifier {expr.kind!r}",
                    expr.pos.line,
                    expr.pos.col,
                )
            qnames = [self.fresh_quantifier_name() for _ in expr.vars]
            env2 = dict(env)
            old_env2 = dict(old_env) if old_env is not None else None
            for var, qname in zip(expr.vars, qnames):
                if var in self.module.spec_functions:
                    raise SemanticError(
                        f"quantifier variable {var!r} collides with a specification function",
                        expr.pos.line,
                        expr.pos.col,
                    )
                value = ScalarVal(qname, INT)
                env2[var] = value
                if old_env2 is not None:
                    old_env2[var] = value
            domain_value = self.eval_expr(
                expr.domain,
                env2,
                assumptions,
                emit_obligations=False,
                old_env=old_env2,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
                allow_spec_calls=allow_spec,
            )
            domain_term = self.require_bool(
                domain_value,
                expr.domain,
                "quantifier domain",
            )
            body_value = self.eval_expr(
                expr.body,
                env2,
                assumptions,
                emit_obligations=False,
                old_env=old_env2,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
                allow_spec_calls=allow_spec,
            )
            body_term = self.require_bool(
                body_value,
                expr.body,
                "quantifier body",
            )
            if expr.kind == "forall":
                term = f"(=> {domain_term} {body_term})"
            else:
                term = f"(and {domain_term} {body_term})"
            for qname in reversed(qnames):
                term = f"({expr.kind} (({qname} Int)) {term})"
            return ScalarVal(term, BOOL)
        if isinstance(expr, ResultExpr):
            if result_value is None and "result" in env and not in_old:
                # ASSERT conditions are parsed like annotations, where
                # 'result' is reserved; in code it may name a variable.
                return env["result"]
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
                allow_spec_calls=allow_spec,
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
                allow_spec_calls=allow_spec,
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
                allow_spec_calls=allow_spec,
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
                allow_spec_calls=allow_spec,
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
            term = f"(select {base.term} {index_term})"
            if not spec:
                fact = self.scalar_range(term, base.type.elem)
                if fact is not None:
                    assumptions.append(fact)
            return ScalarVal(term, base.type.elem)
        if isinstance(expr, CallExpr):
            if self.system_callee_name(expr.callee) is not None:
                return self.eval_system_expr(
                    expr,
                    env,
                    assumptions,
                    emit_obligations=emit_obligations,
                    old_env=old_env,
                    result_value=result_value,
                    spec=spec,
                    consts=consts,
                    in_old=in_old,
                    allow_spec_calls=allow_spec,
                )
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
                    allow_spec_calls=allow_spec,
                )
                if not isinstance(arg, ArrayVal):
                    raise SemanticError("LEN requires an array argument", expr.args[0].pos.line, expr.args[0].pos.col)
                return ScalarVal(arg.length, INT)
            if isinstance(expr.callee, Ident) and is_builtin_function(expr.callee.name, self.module.procs):
                args = [
                    self.eval_expr(
                        arg,
                        env,
                        assumptions,
                        emit_obligations=emit_obligations,
                        old_env=old_env,
                        result_value=result_value,
                        spec=spec,
                        consts=consts,
                        in_old=in_old,
                        allow_spec_calls=allow_spec,
                    )
                    for arg in expr.args
                ]
                return self.eval_builtin(expr, args, assumptions, emit_obligations)
            if (
                isinstance(expr.callee, Ident)
                and expr.callee.name in self.module.spec_functions
                and (allow_spec or expr.callee.name in self.module.helper_procs)
            ):
                return self.eval_spec_function(
                    expr,
                    env,
                    assumptions,
                    emit_obligations=emit_obligations,
                    old_env=old_env,
                    result_value=result_value,
                    spec=spec,
                    consts=consts,
                    in_old=in_old,
                    allow_spec_calls=allow_spec,
                )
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
                allow_spec_calls=allow_spec,
            )
            if expr.op == "-":
                term = self.require_int(operand, expr.operand, "unary '-'")
                result = f"(- {term})"
                if self.check_overflow and emit_obligations:
                    self.add_overflow_obligation(result, expr.pos, "negation", assumptions)
                return ScalarVal(result, INT)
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
                allow_spec_calls=allow_spec,
            )
            if expr.op in {"&", "OR"} and emit_obligations and not spec:
                # Oberon evaluates & and OR with short-circuit: the right
                # operand (and its checks) only runs when the left one does
                # not decide the result.
                guard_term = self.require_bool(left, expr.left, f"left operand of {expr.op}")
                guard = guard_term if expr.op == "&" else smt_not(guard_term)
                sub = list(assumptions)
                sub.append(guard)
                start = len(sub)
                right = self.eval_expr(
                    expr.right,
                    env,
                    sub,
                    emit_obligations=emit_obligations,
                    old_env=old_env,
                    result_value=result_value,
                    spec=spec,
                    consts=consts,
                    in_old=in_old,
                    allow_spec_calls=allow_spec,
                )
                extra = sub[start:]
                if extra:
                    assumptions.append(f"(=> {guard} {smt_and(extra)})")
                return self.eval_binop(expr, left, right, assumptions, emit_obligations)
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
                allow_spec_calls=allow_spec,
            )
            return self.eval_binop(expr, left, right, assumptions, emit_obligations)
        raise SemanticError("unsupported expression", expr.pos.line, expr.pos.col)

    def fresh_quantifier_name(self) -> str:
        while True:
            self._quantifier_counter += 1
            name = f"q_{self._quantifier_counter}"
            if name not in self.builder.declarations:
                return name

    def eval_spec_function(
        self,
        expr: CallExpr,
        env: dict[str, Value],
        assumptions: list[str],
        *,
        emit_obligations: bool,
        old_env: Optional[dict[str, Value]],
        result_value: Optional[Value],
        spec: bool,
        consts: dict[str, ConstValue],
        in_old: bool,
        allow_spec_calls: bool,
    ) -> Value:
        if not isinstance(expr.callee, Ident):
            raise SemanticError(
                "specification helper calls must use a module-level name",
                expr.pos.line,
                expr.pos.col,
            )
        function = self.module.spec_functions.get(expr.callee.name)
        if function is None:
            raise SemanticError(
                f"undefined specification function {expr.callee.name!r}",
                expr.pos.line,
                expr.pos.col,
            )
        if len(expr.args) != len(function.params):
            raise SemanticError(
                f"specification function {function.name!r} expects "
                f"{len(function.params)} argument(s), got {len(expr.args)}",
                expr.pos.line,
                expr.pos.col,
            )
        if function.name in self._spec_call_stack:
            raise SemanticError(
                f"recursive specification function {function.name!r} is not supported",
                expr.pos.line,
                expr.pos.col,
            )
        if function.kind == "helper":
            self.helpers_used.add(function.name)
        actual_values: list[Value] = []
        for formal, arg in zip(function.params, expr.args):
            value = self.eval_expr(
                arg,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                old_env=old_env,
                result_value=result_value,
                spec=spec,
                consts=consts,
                in_old=in_old,
                allow_spec_calls=allow_spec_calls,
            )
            if not self.value_matches(formal.type, value):
                raise SemanticError(
                    f"argument for {formal.name!r} of specification function "
                    f"{function.name!r}: expected {describe_type(formal.type)}, "
                    f"got {describe_type(value_type(value))}",
                    arg.pos.line,
                    arg.pos.col,
                )
            actual_values.append(value)
        body_env = {
            formal.name: value
            for formal, value in zip(function.params, actual_values)
        }
        if function.body is None:
            return self.eval_derived_loop(function, body_env, actual_values, expr)
        self._spec_call_stack.append(function.name)
        try:
            result = self.eval_expr(
                function.body,
                body_env,
                assumptions,
                emit_obligations=False,
                old_env=None,
                result_value=None,
                spec=True,
                consts=self.module.constants,
                in_old=False,
                allow_spec_calls=True,
            )
        finally:
            self._spec_call_stack.pop()
        if not self.value_matches(function.return_type, result):
            raise SemanticError(
                f"specification function {function.name!r} returned "
                f"{describe_type(value_type(result))}, expected "
                f"{describe_type(function.return_type)}",
                expr.pos.line,
                expr.pos.col,
            )
        if getattr(self.builder, "spec_named_enabled", False):
            self._record_named_spec_call(function, actual_values, result)
        return result

    def eval_derived_loop(
        self,
        function,
        body_env: dict[str, Value],
        actual_values: list[Value],
        expr: CallExpr,
    ) -> Value:
        """Call of a helper whose derived definition is recursive (one WHILE)."""
        loop = function.derived_loop
        if loop is None:
            raise SemanticError(
                f"helper {function.name!r} has no definition",
                expr.pos.line,
                expr.pos.col,
            )
        fname = f"h_{function.name}_loop"
        ret_sort = function.return_type.sort
        if fname not in self.builder.fun_definitions:
            formals: list[tuple[str, str]] = []
            env: dict[str, Value] = {}
            loop_params = set(loop.loop_params)
            for param in function.params:
                if param.name not in loop_params:
                    continue
                sym = f"h_{function.name}_p_{param.name}"
                if isinstance(param.type, ArrayType):
                    formals.append((sym, param.type.sort))
                    formals.append((sym + "_len", "Int"))
                    env[param.name] = ArrayVal(sym, sym + "_len", param.type)
                else:
                    formals.append((sym, param.type.sort))
                    env[param.name] = ScalarVal(sym, param.type)
            for var, typ in loop.loop_vars:
                sym = f"h_{function.name}_v_{var}"
                formals.append((sym, typ.sort))
                env[var] = ScalarVal(sym, typ)
            # Reserve the name first so that nested evaluation does not recurse.
            self.builder.fun_definitions[fname] = (formals, ret_sort, "")
            scratch: list[str] = []

            def term(e: Expr) -> str:
                value = self.eval_expr(
                    e,
                    env,
                    scratch,
                    emit_obligations=False,
                    spec=True,
                    consts=self.module.constants,
                    allow_spec_calls=True,
                )
                if not isinstance(value, ScalarVal):
                    raise SemanticError(
                        f"derived definition of {function.name!r} must be scalar",
                        e.pos.line,
                        e.pos.col,
                    )
                return value.term

            cond = term(loop.cond)
            updates = [term(u) for u in loop.updates]
            result = term(loop.result)
            param_args = [name for name, _ in formals[: len(formals) - len(loop.loop_vars)]]
            rec_call = f"({fname} {' '.join(param_args + updates)})"
            body = f"(ite {cond} {rec_call} {result})"
            self.builder.fun_definitions[fname] = (formals, ret_sort, body)

        args: list[str] = []
        loop_params = set(loop.loop_params)
        for formal, value in zip(function.params, actual_values):
            if formal.name not in loop_params:
                continue
            if isinstance(value, ArrayVal):
                args.extend([value.term, value.length])
            else:
                args.append(value.term)  # type: ignore[union-attr]
        scratch_outer: list[str] = []
        for init in loop.init:
            value = self.eval_expr(
                init,
                body_env,
                scratch_outer,
                emit_obligations=False,
                spec=True,
                consts=self.module.constants,
                allow_spec_calls=True,
            )
            args.append(value.term)  # type: ignore[union-attr]
        return ScalarVal(f"({fname} {' '.join(args)})", function.return_type)

    def _record_named_spec_call(
        self,
        function,
        actual_values: list[Value],
        result: Value,
    ) -> None:
        """Remember the named helper call behind an inlined SMT term.

        The direct Z3 path continues to use the inlined term.  Proof handoff
        can replace that exact subterm by ``AllLess(a, lo, key)`` and send the
        formal helper definitions separately.
        """
        try:
            result_key = canonical_smt_term(result.term)
            if not result_key.startswith("("):
                return
            arg_terms = tuple(value.term for value in actual_values)
            if result_key in {canonical_smt_term(term) for term in arg_terms}:
                return
            if not isinstance(function.return_type, PrimType):
                return
            ret_sort = "Bool" if function.return_type.kind == "bool" else "Int"
            array_lengths = tuple(
                value.length if isinstance(value, ArrayVal) else None
                for value in actual_values
            )
            named = NamedSpecCall(
                function.name,
                arg_terms,
                array_lengths,
                ret_sort,
            )
        except (FolConversionError, ValueError, TypeError):
            return
        named_terms = self.builder.spec_named_terms
        existing = named_terms.get(result_key)
        if existing is None or existing == named:
            named_terms[result_key] = named
        else:
            # The same inlined term came from two different calls.  Keeping
            # either one would be a guess; fall back to the expanded form.
            named_terms.pop(result_key, None)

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
        if self.safety:
            result = self.inline_call(callee, expr.args, env, assumptions, expr.pos)
            assert result is not None
            return result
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
        if callee.writes_memory:
            raise SemanticError(
                f"function {callee.name!r} may modify SYSTEM memory and cannot be called in an expression",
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
            value = self.eval_arg(
                arg,
                formal.type,
                env,
                assumptions,
                emit_obligations=emit_obligations,
                consts=consts,
            )
            if not self.formal_accepts(formal, value):
                raise SemanticError(
                    f"argument for {formal.name!r} of {callee.name!r}: expected {describe_type(formal.type)}, "
                    f"got {describe_type(value_type(value))}",
                    arg.pos.line,
                    arg.pos.col,
                )
            actual_values.append(value)

        for formal, value in zip(callee.params, actual_values):
            self.assert_invariants_of_value(
                value,
                env,
                assumptions,
                expr.pos,
                f"argument for {formal.name!r} of function call to {callee.name}",
                assume=True,
            )

        pre_globals = self.globals_with_memory(env)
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
        self.assume_invariants_of_value(result, env, assumptions)
        return result

    # -- safety-mode arithmetic, builtins and inlining -----------------------
    def add_overflow_obligation(self, term: str, pos: Pos, what: str, assumptions: list[str]) -> None:
        if literal_int(term) is not None and INT_MIN <= int(literal_int(term) or 0) <= INT_MAX:
            return
        self.add_obligation(
            "overflow",
            pos,
            assumptions,
            self.int_range(term),
            label="integer overflow",
            description=f"{what} stays within the 32-bit INTEGER range of OBNC",
        )

    def safety_arith(
        self,
        expr: BinOp,
        op: str,
        a: str,
        b: str,
        assumptions: list[str],
        emit_obligations: bool,
    ) -> ScalarVal:
        """32-bit INTEGER arithmetic as compiled by OBNC (safety mode).

        +, -, * must not overflow.  DIV/MOD trap (SIGFPE) on a zero divisor
        and on MIN DIV -1.  For a positive divisor OBNC's OBNC_DIV/OBNC_MOD
        agree with the floor semantics of SMT div/mod; a negative divisor is
        not modelled exactly (the result is abstracted).
        """
        a_lit, b_lit = literal_int(a), literal_int(b)
        if op in {"+", "-", "*"}:
            term = f"({op} {a} {b})"
            if a_lit is not None and b_lit is not None:
                value = {"+": a_lit + b_lit, "-": a_lit - b_lit, "*": a_lit * b_lit}[op]
                if INT_MIN <= value <= INT_MAX:
                    return ScalarVal(smt_int(value), INT)
            if emit_obligations:
                self.add_overflow_obligation(term, expr.pos, f"{op}", assumptions)
            return ScalarVal(term, INT)
        smt_op = op.lower()
        if b_lit is not None and b_lit > 0:
            return ScalarVal(f"({smt_op} {a} {b})", INT)
        if emit_obligations:
            if b_lit is None or b_lit == 0:
                self.add_obligation(
                    "division",
                    expr.pos,
                    assumptions,
                    f"(not (= {b} 0))",
                    label="division by zero",
                    description=f"{op} by zero traps (SIGFPE in OBNC)",
                )
            if op == "DIV":
                self.add_obligation(
                    "overflow",
                    expr.pos,
                    assumptions,
                    f"(not (and (= {a} {smt_int(INT_MIN)}) (= {b} (- 1))))",
                    label="integer overflow",
                    description="MIN(INTEGER) DIV -1 overflows",
                )
        if b_lit is not None and b_lit > 0:
            return ScalarVal(f"({smt_op} {a} {b})", INT)
        # Negative divisors: OBNC's C formula is not modelled; abstract it.
        other = self.builder.declare(f"{self.proc.name}_{smt_op}_negdiv", "Int", f"{op} with a negative divisor")
        self.add_scalar_fact(other, INT)
        selector = self.new_abstraction(f"{op} with a negative divisor at line {expr.pos.line}")
        assumptions.append(f"(or (> {b} 0) {selector})")
        return ScalarVal(f"(ite (> {b} 0) ({smt_op} {a} {b}) {other})", INT)

    @staticmethod
    def wrap32(term: str) -> str:
        return f"(- (mod (+ {term} 2147483648) 4294967296) 2147483648)"

    def eval_builtin(
        self,
        expr: CallExpr,
        args: list[Value],
        assumptions: list[str],
        emit_obligations: bool,
    ) -> Value:
        assert isinstance(expr.callee, Ident)
        name = expr.callee.name
        pos = expr.pos
        arity = {"ABS": 1, "ODD": 1, "ORD": 1, "CHR": 1, "LSL": 2, "ASR": 2, "ROR": 2}[name]
        if len(args) != arity:
            raise SemanticError(f"{name} expects {arity} argument(s), got {len(args)}", pos.line, pos.col)
        if name == "ORD":
            value = args[0]
            if isinstance(value, ScalarVal) and value.type.kind == "char":
                return ScalarVal(value.term, INT)
            if isinstance(value, ScalarVal) and value.type.kind == "bool":
                return ScalarVal(f"(ite {value.term} 1 0)", INT)
            raise SemanticError("ORD expects a CHAR or BOOLEAN argument", pos.line, pos.col)
        first = self.require_int(args[0], expr.args[0], f"argument of {name}")
        if name == "CHR":
            if emit_obligations:
                lit = literal_int(first)
                if lit is None or not 0 <= lit <= CHAR_MAX:
                    self.add_obligation(
                        "chr_range",
                        pos,
                        assumptions,
                        self.char_range(first),
                        label="CHR range",
                        description=f"CHR argument in 0..{CHAR_MAX}",
                    )
            return ScalarVal(first, CHAR)
        if name == "ODD":
            return ScalarVal(f"(= (mod {first} 2) 1)", BOOL)
        if name == "ABS":
            if self.check_overflow and emit_obligations:
                self.add_obligation(
                    "overflow",
                    pos,
                    assumptions,
                    f"(not (= {first} {smt_int(INT_MIN)}))",
                    label="integer overflow",
                    description="ABS(MIN(INTEGER)) overflows",
                )
            return ScalarVal(f"(ite (< {first} 0) (- {first}) {first})", INT)
        # LSL / ASR / ROR
        if self.bitvec:
            raise SemanticError(f"{name} is not supported in --bitvec mode", pos.line, pos.col)
        shift = self.require_int(args[1], expr.args[1], f"shift count of {name}")
        shift_lit = literal_int(shift)
        if emit_obligations and (shift_lit is None or not 0 <= shift_lit <= 31):
            self.add_obligation(
                "shift",
                pos,
                assumptions,
                f"(and (<= 0 {shift}) (<= {shift} 31))",
                label="shift count",
                description=f"{name} shift count in 0..31",
            )

        def one(k: int) -> str:
            if name == "ASR":
                return first if k == 0 else f"(div {first} {2 ** k})"
            if name == "LSL":
                if k == 0:
                    return first
                product = f"(* {first} {2 ** k})"
                if self.safety:
                    return self.wrap32(product)
                if self.check_overflow and emit_obligations:
                    self.add_overflow_obligation(product, pos, "LSL", assumptions)
                return product
            # ROR on the 32-bit two's complement representation.
            if k == 0:
                return first
            unsigned = f"(mod {first} 4294967296)"
            rotated = f"(+ (div {unsigned} {2 ** k}) (* (mod {unsigned} {2 ** k}) {2 ** (32 - k)}))"
            return self.wrap32(rotated)

        if shift_lit is not None and 0 <= shift_lit <= 31:
            return ScalarVal(one(shift_lit), INT)
        term = one(31)
        for k in range(30, -1, -1):
            term = f"(ite (= {shift} {k}) {one(k)} {term})"
        return ScalarVal(term, INT)

    def eval_arg(
        self,
        arg: Expr,
        formal_type: Type,
        env: dict[str, Value],
        assumptions: list[str],
        *,
        emit_obligations: bool = True,
        consts: Optional[dict[str, ConstValue]] = None,
    ) -> Value:
        """Evaluate an actual parameter; a string literal passed to an array
        formal is an ARRAY OF CHAR value (LEN = length + 1)."""
        if isinstance(arg, StrLit) and isinstance(formal_type, ArrayType):
            return self.string_value(arg.value, arg.pos)
        return self.eval_expr(arg, env, assumptions, emit_obligations=emit_obligations, spec=False, consts=consts)

    MAX_INLINE_DEPTH = 8

    def inline_call(
        self,
        callee: ProcInfo,
        args: list[Expr],
        env: dict[str, Value],
        assumptions: list[str],
        call_pos: Pos,
    ) -> Optional[Value]:
        """Safety mode: execute the callee's body in place of the call.

        The callee's checks are reported at the outermost call site (and
        assumed afterwards, like every safety check); its paths are joined
        exactly.  Recursion and deep
        nesting fall back to a havoc abstraction.  Returns the result value
        of a function procedure.  *env* and *assumptions* are updated in
        place (VAR arguments, module variables, path facts).
        """
        if callee.is_module_body:
            raise SemanticError("cannot call the module body", call_pos.line, call_pos.col)
        if len(args) != len(callee.params):
            raise SemanticError(
                f"procedure {callee.name!r} expects {len(callee.params)} argument(s), got {len(args)}",
                call_pos.line,
                call_pos.col,
            )
        actual_values: list[Value] = []
        chains: list[Optional[tuple[str, list[str]]]] = []
        for formal, arg in zip(callee.params, args):
            value = self.eval_arg(arg, formal.type, env, assumptions)
            if not self.formal_accepts(formal, value):
                raise SemanticError(
                    f"argument for {formal.name!r} of {callee.name!r}: expected {describe_type(formal.type)}, "
                    f"got {describe_type(value_type(value))}",
                    arg.pos.line,
                    arg.pos.col,
                )
            actual_values.append(value)
            chains.append(self._var_actual_chain(arg) if formal.by_var else None)
        var_actuals = [(i, c) for i, c in enumerate(chains) if c is not None]
        for i in range(len(var_actuals)):
            for j in range(i + 1, len(var_actuals)):
                ca, cb = var_actuals[i][1], var_actuals[j][1]
                assert ca is not None and cb is not None
                if self._chains_alias(ca[0], ca[1], cb[0], cb[1]):
                    raise SemanticError(
                        "aliasing VAR arguments are not supported in the prototype",
                        args[var_actuals[j][0]].pos.line,
                        args[var_actuals[j][0]].pos.col,
                    )
        wrapper = State(env, assumptions)

        if callee.name in self._inline_stack or len(self._inline_stack) >= self.MAX_INLINE_DEPTH:
            return self.abstract_call(callee, args, actual_values, wrapper, call_pos)

        child_env: dict[str, Value] = {name: env[name] for name in self.module.globals if name in env}
        if MEMORY_VAR in env:
            child_env[MEMORY_VAR] = env[MEMORY_VAR]
        for formal, value in zip(callee.params, actual_values):
            child_env[formal.name] = value
        base = list(assumptions)
        saved_proc = self.proc
        self.proc = callee
        self._inline_stack.append(callee.name)
        self._call_sites.append(call_pos)
        try:
            for name, info in callee.locals.items():
                child_env[name] = self.fresh_value(info.type, f"{callee.name}_{name}", f"{callee.name}:{name} (inlined)")
            state = State(child_env, list(base))
            # Annotated preconditions of the callee are checked at the call.
            for idx, req in enumerate(callee.contract.requires, 1):
                value = self.eval_expr(
                    req, child_env, state.assumptions, emit_obligations=False, spec=True, consts=callee.consts
                )
                term = self.require_bool(value, req, f"precondition #{idx} of {callee.name}")
                self.proc = saved_proc
                self._call_sites.pop()
                try:
                    self.add_obligation(
                        "precondition",
                        call_pos,
                        state.assumptions,
                        term,
                        label=f"precondition #{idx} of {callee.name}",
                        description=f"call of {callee.name}: requires clause #{idx}",
                    )
                finally:
                    self.proc = callee
                    self._call_sites.append(call_pos)
            finals = self.exec_block(callee.body, state)
        finally:
            self.proc = saved_proc
            self._inline_stack.pop()
            self._call_sites.pop()

        result: Optional[Value] = None
        if not finals:
            # Every path through the callee traps.
            assumptions.append("false")
            if callee.return_type is not None:
                result = self.fresh_value(callee.return_type, f"{self.proc.name}_{callee.name}_dead", "unreachable result")
            return result
        keys = [k for k in child_env if k in self.module.globals or k == MEMORY_VAR]
        keys += [f.name for f in callee.params if f.by_var]
        if callee.return_type is not None:
            keys.append(RESULT_VAR)
        merged = self.merge_states(finals, len(base), f"ret_{callee.name}", keys=keys)
        assumptions.extend(merged.assumptions[len(base):])
        for name in self.module.globals:
            if name in merged.env and name in env:
                env[name] = merged.env[name]
        if MEMORY_VAR in merged.env and MEMORY_VAR in env:
            env[MEMORY_VAR] = merged.env[MEMORY_VAR]
        for formal, arg in zip(callee.params, args):
            if formal.by_var:
                self.write_lvalue(wrapper, arg, merged.env[formal.name], allow_open_array=True)
        if callee.return_type is not None:
            result = merged.env[RESULT_VAR]
        return result

    def abstract_call(
        self,
        callee: ProcInfo,
        args: list[Expr],
        actual_values: list[Value],
        state: State,
        call_pos: Pos,
    ) -> Optional[Value]:
        """A call that is not inlined: havoc everything it may change."""
        selector = self.new_abstraction(
            f"call of {callee.name} at line {call_pos.line} not inlined (recursion or depth limit)"
        )
        state.assumptions.append(selector)
        for name in sorted(callee.modified_globals):
            info = self.module.globals.get(name)
            if info is not None:
                state.env[name] = self.fresh_value(info.type, f"{self.proc.name}_{name}_post_{callee.name}", f"{name} (after {callee.name})")
        if callee.writes_memory and MEMORY_VAR in state.env:
            state.env[MEMORY_VAR] = self.fresh_like(state.env[MEMORY_VAR], f"{self.proc.name}_memory_post_{callee.name}", "memory")
        for formal, arg, value in zip(callee.params, args, actual_values):
            if formal.by_var:
                length = value.length if isinstance(value, ArrayVal) else None
                fresh = self.fresh_value(
                    value_type(value),
                    f"{self.proc.name}_{formal.name}_post_{callee.name}",
                    f"{formal.name} (after {callee.name})",
                    length_override=length,
                )
                self.write_lvalue(state, arg, fresh, allow_open_array=True)
        if callee.return_type is not None:
            return self.fresh_value(callee.return_type, f"{self.proc.name}_{callee.name}_result", f"result of {callee.name}")
        return None

    def _value_equality(self, a: Value, b: Value, expr: Expr) -> str:
        if isinstance(a, MemVal) and isinstance(b, MemVal):
            return f"(= {a.term} {b.term})"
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
            for fld in a.type.all_fields():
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
        if op in {"+", "-", "*", "DIV", "MOD"} and self.safety:
            a = self.require_int(left, expr.left, f"left operand of {op}")
            b = self.require_int(right, expr.right, f"right operand of {op}")
            return self.safety_arith(expr, op, a, b, assumptions, emit_obligations)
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
            term = f"({op} {a} {b})"
            if self.check_overflow and emit_obligations:
                self.add_overflow_obligation(term, expr.pos, op, assumptions)
            return ScalarVal(term, INT)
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
            if (
                isinstance(left, ScalarVal)
                and isinstance(right, ScalarVal)
                and left.type.kind == "char"
                and right.type.kind == "char"
            ):
                return ScalarVal(f"({op} {left.term} {right.term})", BOOL)
            a = self.require_int(left, expr.left, f"left operand of {op}")
            b = self.require_int(right, expr.right, f"right operand of {op}")
            return ScalarVal(f"({op} {a} {b})", BOOL)
        if op in {"IN", "IS"}:
            raise SemanticError(f"operator {op!r} is not supported in the Phase-1 prototype", expr.pos.line, expr.pos.col)
        raise SemanticError(f"unsupported operator {op!r}", expr.pos.line, expr.pos.col)


# ---------------------------------------------------------------------------
# Module-level driver
# ---------------------------------------------------------------------------


def collect_record_types(module: ModuleInfo) -> list[RecordType]:
    seen: dict[int, RecordType] = {}

    def add(typ: Type) -> None:
        if isinstance(typ, RecordType):
            if id(typ) in seen:
                return
            seen[id(typ)] = typ
            if typ.base is not None:
                add(typ.base)
            for fld in typ.fields:
                add(fld.type)
        elif isinstance(typ, ArrayType):
            add(typ.elem)

    for typ in module.types.values():
        add(typ)
    for info in module.globals.values():
        add(info.type)
    for proc in module.procs.values():
        for param in proc.params:
            add(param.type)
        if proc.return_type is not None:
            add(proc.return_type)
        for info in proc.locals.values():
            add(info.type)
        for typ in proc.types.values():
            add(typ)
    for typ in module.module_body.types.values():
        add(typ)
    return list(seen.values())


def procedure_variants(
    module: ModuleInfo,
    proc: ProcInfo,
    record_types: list[RecordType],
) -> list[tuple[str, dict[str, RecordType]]]:
    """Closed-world dynamic-type variants for VAR record parameters."""
    dynamic_params: list[tuple[ParamInfo, list[RecordType]]] = []
    for param in proc.params:
        if param.by_var and isinstance(param.type, RecordType):
            extensions = [t for t in record_types if t.extends(param.type)]
            extensions.sort(key=lambda t: (t.name, id(t)))
            if len(extensions) > 1:
                dynamic_params.append((param, extensions))
    if not dynamic_params:
        return [(proc.name, {})]

    variants: list[tuple[str, dict[str, RecordType]]] = []
    for combination in itertools.product(*[exts for _, exts in dynamic_params]):
        dynamic: dict[str, RecordType] = {}
        suffix: list[str] = []
        for (param, _), choice in zip(dynamic_params, combination):
            dynamic[param.name] = choice
            if choice is not param.type:
                suffix.append(f"{param.name}: {choice.name}")
        name = proc.name if not suffix else f"{proc.name} [{', '.join(suffix)}]"
        variants.append((name, dynamic))
    return variants


_QUANTIFIER_RE = re.compile(r"\((?:forall|exists)\b")


def _obligation_has_quantifier(obligation: Obligation) -> bool:
    if _QUANTIFIER_RE.search(obligation.goal):
        return True
    return any(_QUANTIFIER_RE.search(assumption) for assumption in obligation.assumptions)


def _fol_conjuncts(formula):
    if isinstance(formula, FolApp) and formula.name == "and":
        if not formula.args:
            yield FolBoolConst(True)
            return
        for arg in formula.args:
            yield from _fol_conjuncts(arg)
        return
    yield formula


def _packet_for_obligation_result(
    obligation: Obligation,
    builder: SMTBuilder,
) -> tuple[Optional[HandoffPacket], Optional[str]]:
    declarations = builder.declarations
    named_terms = getattr(builder, "spec_named_terms", None) or None
    definitions = getattr(builder, "spec_definitions", [])
    converted: list = []
    assumptions: dict = {}
    constraints: list = []
    counter = 0
    try:
        for assumption in obligation.assumptions:
            if assumption == "true":
                continue
            formula = smt_term_to_fol(
                assumption,
                declarations,
                named_terms=named_terms,
                constraints=constraints,
            )
            for conjunct in _fol_conjuncts(formula):
                counter += 1
                assumptions[f"h_{counter}"] = conjunct
                converted.append(conjunct)
        goal = smt_term_to_fol(
            obligation.goal,
            declarations,
            named_terms=named_terms,
            constraints=constraints,
        )
    except FolConversionError as exc:
        return None, f"FOL bridge rejected the obligation: {exc}"
    converted.append(goal)

    # Helper definitions use LEN on their formal array parameters.  Connect
    # those Len terms to the concrete array lengths known to the verifier.
    existing = {formula_key(formula) for formula in assumptions.values()}
    for constraint in constraints:
        key = formula_key(constraint)
        if key in existing:
            continue
        existing.add(key)
        counter += 1
        name = f"len_constraint_{counter}"
        while name in assumptions:
            counter += 1
            name = f"len_constraint_{counter}"
        assumptions[name] = constraint
        converted.append(constraint)

    try:
        variables = used_fol_variables(converted)
    except FolConversionError as exc:
        return None, f"FOL bridge could not collect variables: {exc}"
    packet = HandoffPacket(
        goal=goal,
        definitions=definitions,
        variables=variables,
        assumptions=assumptions,
    )
    try:
        packet.validate()
    except (ValueError, TypeError) as exc:
        return None, f"FOL packet validation failed: {exc}"
    return packet, None


def _packet_for_obligation(
    obligation: Obligation,
    builder: SMTBuilder,
) -> Optional[HandoffPacket]:
    packet, _ = _packet_for_obligation_result(obligation, builder)
    return packet

def _agent_hint(proof_engine: ProofEngine) -> str:
    if getattr(proof_engine, "agent", None) is None:
        return (
            "; built-in heuristic agent; use --agent-cmd for an external agent"
        )
    return ""


def _unknown_proof_result(
    obligation: Obligation,
    direct: ObligationResult,
    outcome,
    proof_engine: ProofEngine,
) -> ObligationResult:
    detail = outcome.message or "no proof"
    if outcome.attempts:
        marker = "agent attempted, no proof"
        text = detail if marker in detail else f"{marker}: {detail}"
    else:
        text = f"proof engine attempted, no proof: {detail}"
    reason = f"proof engine: {text}{_agent_hint(proof_engine)}"
    if direct.reason:
        reason = f"{direct.reason}; {reason}"
    return ObligationResult(
        obligation,
        "unknown",
        [],
        reason=reason,
        output=direct.output,
    )


def _unknown_bridge_result(
    obligation: Obligation,
    direct: ObligationResult,
    bridge_error: str,
) -> ObligationResult:
    warnings.warn(
        f"proof fallback unavailable: {bridge_error}",
        RuntimeWarning,
        stacklevel=2,
    )
    reason = f"proof fallback unavailable: {bridge_error}"
    if direct.reason:
        reason = f"{direct.reason}; {reason}"
    return ObligationResult(
        obligation,
        "unknown",
        [],
        reason=reason,
        output=direct.output,
    )


def _solve_obligation(
    solver: SolverBackend,
    proof_engine: Optional[ProofEngine],
    builder: SMTBuilder,
    obligation: Obligation,
) -> ObligationResult:
    if obligation.forced_unknown is not None:
        return ObligationResult(obligation, "unknown", [], reason=obligation.forced_unknown)
    if builder.abstraction_selectors:
        return _solve_with_abstractions(solver, builder, obligation)
    if (
        proof_engine is not None
        and _obligation_has_quantifier(obligation)
    ):
        packet, bridge_error = _packet_for_obligation_result(
            obligation, builder
        )
        if packet is not None:
            outcome, engine_error = _run_proof_engine(proof_engine, packet)
            if outcome is not None and outcome.status == "proved":
                return ObligationResult(
                    obligation,
                    "proved",
                    [],
                    reason=f"proof engine: {outcome.method}",
                    output=outcome.message,
                )
            # Fall back to the direct Z3 query for counterexamples or a proof
            # that the agent did not find.
            direct = solver.check_obligation(builder, obligation)
            if direct.status in {"proved", "failed"}:
                return direct
            if outcome is not None:
                return _unknown_proof_result(
                    obligation, direct, outcome, proof_engine
                )
            return _unknown_engine_error_result(obligation, direct, engine_error)
        direct = solver.check_obligation(builder, obligation)
        if direct.status != "unknown" or proof_engine is None:
            return direct
        if bridge_error is not None:
            return _unknown_bridge_result(obligation, direct, bridge_error)
        return direct
    direct = solver.check_obligation(builder, obligation)
    if direct.status != "unknown" or proof_engine is None:
        return direct
    # A quantifier-free Z3 "unknown" is also offered to the proof engine.
    # This is the automation hook for externally supplied agents.
    packet, bridge_error = _packet_for_obligation_result(
        obligation, builder
    )
    if packet is None:
        if bridge_error is not None:
            return _unknown_bridge_result(obligation, direct, bridge_error)
        return direct
    outcome, engine_error = _run_proof_engine(proof_engine, packet)
    if outcome is not None and outcome.status == "proved":
        return ObligationResult(
            obligation,
            "proved",
            [],
            reason=f"proof engine (UNKNOWN fallback): {outcome.method}",
            output=outcome.message,
        )
    if outcome is not None:
        return _unknown_proof_result(
            obligation, direct, outcome, proof_engine
        )
    return _unknown_engine_error_result(obligation, direct, engine_error)


def used_abstractions(builder: SMTBuilder, obligation: Obligation) -> list[str]:
    text = smt_and([a for a in obligation.assumptions if a != "true"]) + " " + obligation.goal
    return [
        name
        for name in builder.abstraction_selectors
        if re.search(rf"(?<![A-Za-z0-9_]){re.escape(name)}(?![A-Za-z0-9_])", text)
    ]


def exact_assumptions(builder: SMTBuilder, obligation: Obligation) -> list[str]:
    """The obligation's assumptions with every abstraction switched off."""
    return list(obligation.assumptions) + [
        smt_not(name) for name in used_abstractions(builder, obligation)
    ]


def _solve_with_abstractions(
    solver: SolverBackend,
    builder: SMTBuilder,
    obligation: Obligation,
) -> ObligationResult:
    """Safety mode: separate exact counterexamples from abstraction artefacts.

    ``unsat`` proves the check (the abstractions over-approximate).  On
    ``sat`` the query is repeated with every abstraction selector false; only
    a model of that query is an exact counterexample (FAILED).  Otherwise the
    result is UNKNOWN and keeps the candidate model for confirmation.
    """
    direct = solver.check_obligation(builder, obligation)
    if direct.status != "failed":
        return direct
    selectors = used_abstractions(builder, obligation)
    if not selectors:
        return direct
    exact = solver.check(builder, exact_assumptions(builder, obligation), obligation.goal)
    if exact.status == "failed":
        return ObligationResult(obligation, "failed", exact.model, reason=None, output=exact.output)
    descriptions = sorted({builder.abstraction_selectors[name] for name in selectors})
    reason = (
        "counterexample found only through an over-approximation ("
        + "; ".join(descriptions)
        + "); it may be spurious"
    )
    if exact.status == "unknown":
        reason += f"; exact re-check: {exact.reason or 'unknown'}"
    result = ObligationResult(obligation, "unknown", direct.model, reason=reason, output=direct.output)
    result.candidate = True  # type: ignore[attr-defined]
    return result


def _run_proof_engine(proof_engine: ProofEngine, packet: HandoffPacket):
    """Run the proof engine; an internal crash becomes a reported error.

    A crash never proves anything, but it must not be silent either: the
    obligation stays UNKNOWN and the exception text goes into its reason.
    """
    try:
        return proof_engine.prove(packet), None
    except Exception as exc:  # reported, not swallowed
        return None, f"{type(exc).__name__}: {exc}"


def _unknown_engine_error_result(
    obligation: Obligation,
    direct: ObligationResult,
    engine_error: Optional[str],
) -> ObligationResult:
    if engine_error is None or direct.status != "unknown":
        return direct
    warnings.warn(
        f"proof engine crashed: {engine_error}",
        RuntimeWarning,
        stacklevel=2,
    )
    reason = f"proof engine crashed: {engine_error}"
    if direct.reason:
        reason = f"{direct.reason}; {reason}"
    return ObligationResult(
        obligation,
        "unknown",
        [],
        reason=reason,
        output=direct.output,
    )


def verify_invariant_strengthening(
    module: ModuleInfo,
    solver: SolverBackend,
    proof_engine: Optional[ProofEngine] = None,
) -> list[ProcedureReport]:
    """Check that an extension's invariant procedure implies the base type's one."""
    reports: list[ProcedureReport] = []
    for derived, derived_info in module.type_invariants.items():
        base_info: Optional[InvariantInfo] = None
        current = derived.base
        while current is not None:
            found = module.type_invariants.get(current)
            if found is not None:
                base_info = found
                break
            current = current.base
        if base_info is None:
            continue

        builder = SMTBuilder()
        name = f"{derived.name} invariant strengthening ({derived_info.proc_name})"
        synthetic = ProcInfo(
            name=name,
            params=[],
            return_type=None,
            consts=module.constants,
            types=module.types,
            locals={},
            body=[],
            contract=Contract(),
            pos=derived_info.pos,
        )
        verifier = ProcedureVerifier(module, synthetic, builder)
        env: dict[str, Value] = {}
        assumptions: list[str] = []
        for gname, ginfo in module.globals.items():
            env[gname] = verifier.fresh_value(
                ginfo.type,
                f"{derived.name}_inv_{gname}",
                f"{derived.name} invariant: global {gname}",
            )
        for gname in module.globals:
            verifier.assume_invariants_of_value(env[gname], env, assumptions)

        value = verifier.fresh_value(
            derived,
            f"{derived.name}_inv_value",
            f"{derived.name} invariant value",
        )
        for term in verifier.evaluate_invariant(derived_info, value, env, assumptions):
            assumptions.append(term)
        for term in verifier.evaluate_invariant(base_info, value, env, assumptions):
            verifier.add_obligation(
                "invariant_strengthening",
                derived_info.pos,
                assumptions,
                term,
                label=f"{derived.name} invariant implies {base_info.record_type.name} invariant",
                description=f"type {derived.name} strengthens {base_info.record_type.name}",
            )
        results = [
            _solve_obligation(solver, proof_engine, builder, obligation)
            for obligation in verifier.obligations
        ]
        reports.append(
            ProcedureReport(name, synthetic, results, helpers_used=set(verifier.helpers_used))
        )
    return reports


def verify_module(
    module: ModuleInfo,
    solver: Optional[SolverBackend] = None,
    timeout_ms: int = 10000,
    agent=None,
    agent_timeout_ms: int = 60000,
    *,
    safety: bool = False,
    unroll: int = 3,
    assume_terminated_strings: bool = False,
    check_overflow: bool = False,
) -> ModuleReport:
    """Verify every procedure of *module*.

    With ``safety=True`` (no annotations needed) only runtime errors are
    checked: array bounds, 32-bit INTEGER overflow, division by zero, CHR
    range, shift counts, CASE without a matching label, ASSERT, annotated
    preconditions at call sites, and loop termination (UNKNOWN unless a
    ``decreases`` hint exists).  Parameters are unconstrained (annotated
    ``requires`` are still assumed).  Calls are inlined; loops are unrolled
    ``unroll`` times and then abstracted.  The proof pipeline is not used.
    """
    if solver is None:
        solver = SolverBackend(timeout_ms=timeout_ms)
    bitvec = getattr(solver, "bitvec_width", None) is not None
    if safety and bitvec:
        raise SemanticError("--safety models 32-bit INTEGER itself; do not combine it with --bitvec")
    if check_overflow and bitvec:
        raise SemanticError("--check-overflow works on mathematical integers; do not combine it with --bitvec")

    proof_engine: Optional[ProofEngine] = None
    if not bitvec and not safety:
        proof_engine = ProofEngine(
            agent=agent,
            timeout_ms=getattr(solver, "timeout_ms", timeout_ms),
            z3_path=getattr(solver, "z3_path", None),
            agent_timeout_s=agent_timeout_ms / 1000.0,
        )

    reports: list[ProcedureReport] = []

    def verify_one(
        proc: ProcInfo,
        report_name: str,
        dynamic_types: dict[str, RecordType],
        *,
        is_module_body: bool = False,
    ) -> None:
        builder = SMTBuilder()
        verifier = ProcedureVerifier(
            module,
            proc,
            builder,
            dynamic_param_types=dynamic_types,
            safety=safety,
            unroll=unroll,
            bitvec=bitvec,
            assume_terminated_strings=assume_terminated_strings,
            check_overflow=check_overflow,
        )
        obligations = verifier.verify()
        results = [
            _solve_obligation(solver, proof_engine, builder, obligation)
            for obligation in obligations
        ]
        reports.append(
            ProcedureReport(
                report_name,
                proc,
                results,
                is_module_body=is_module_body,
                helpers_used=set(verifier.helpers_used),
                inputs=list(verifier.input_values),
                builder=builder,
            )
        )

    record_types = collect_record_types(module)
    for name in module.proc_order:
        proc = module.procs[name]
        for variant_name, dynamic_types in procedure_variants(module, proc, record_types):
            verify_one(proc, variant_name, dynamic_types)
    if module.module_body.body:
        verify_one(module.module_body, module.module_body.name, {}, is_module_body=True)
    if not safety:
        reports.extend(
            verify_invariant_strengthening(module, solver, proof_engine)
        )
    report = ModuleReport(module, reports)
    _apply_helper_dependencies(report)
    return report


def _apply_helper_dependencies(report: ModuleReport) -> None:
    """Uses of a helper count as proved only if the helper itself is verified.

    A helper is verified when every obligation of its own procedure is
    proved: bounds, loop variant (termination) and, with an explicit
    ``definition:``, the equivalence of code and explicit definition.  Proved
    obligations of any procedure that relied on an unverified helper are
    downgraded to ``unknown``.  The dependency is tracked per procedure
    (conservatively: every obligation of a procedure that used the helper).
    """
    module = report.module
    helpers = module.helper_procs
    for name in sorted(helpers):
        function = module.spec_functions[name]
        if function.explicit:
            report.notes.append(
                f"helper {name}: explicit definition is checked against the code; "
                f"derived definition: {function.derived_text}"
            )
        else:
            report.warnings.append(
                f"helper {name} checked only against itself (no explicit "
                f"(*@ definition: *)); derived definition: {function.derived_text}"
            )
    if not helpers:
        return

    def own_reports(name: str) -> list[ProcedureReport]:
        return [r for r in report.procedures if r.proc.name == name and not r.is_module_body]

    bad: set[str] = {
        name
        for name in helpers
        if any(res.status != "proved" for r in own_reports(name) for res in r.results)
    }
    changed = True
    while changed:
        changed = False
        for proc_report in report.procedures:
            deps = sorted(proc_report.helpers_used & bad)
            if not deps:
                continue
            reason = (
                "relies on helper(s) " + ", ".join(deps) + " whose code is not fully "
                "verified (equivalence with the explicit definition, bounds or "
                "termination not proved)"
            )
            for idx, res in enumerate(proc_report.results):
                if res.status == "proved":
                    proc_report.results[idx] = ObligationResult(
                        res.obligation, "unknown", [], reason=reason, output=res.output
                    )
            name = proc_report.proc.name
            if name in helpers and name not in bad:
                bad.add(name)
                changed = True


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
