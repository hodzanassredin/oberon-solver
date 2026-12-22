"""Symbolic execution and verification-condition generation.

The implementation is a forward, path-sensitive formulation of Hoare logic:
each program point carries symbolic values and path assumptions.  Proof
obligations are produced for assertions, array bounds, positive divisors,
procedure preconditions, procedure postconditions and loop invariants.  The
generated conditions are checked with Z3 through :mod:`oberon_verifier.smt`.
"""

from __future__ import annotations

import os
import time
import itertools
import re
import warnings
from dataclasses import dataclass, field
from typing import Optional, Union

from .errors import ParseError, Pos, SemanticError
from .parser import Parser
from .printer import expr_to_source
from typing import Iterator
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
    Deref,
    NilLit,
    RealLit,
    SetLit,
    TypeGuard,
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
    designator_on_heap,
    resolve_proc_name,
    variable_type,
    designator_type,
)
from .fol import App as FolApp, BoolConst as FolBoolConst, formula_key
from .proof_engine import HandoffPacket, ProofEngine
from .smt import (
    occurs_as_word,
    word_tokens,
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
    NIL_TYPE,
    REAL,
    SET,
    SET_BITS,
    ArrayType,
    PointerType,
    PrimType,
    ProcType,
    RecordType,
    Type,
    elem_compatible,
    proc_signature_matches,
    pointer_accepts,
    UnsupportedType,
    describe_type,
    param_accepts,
    is_recordish,
    record_columns,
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
    # The dynamic type of a record variable is its static type, except for a
    # VAR parameter (verified once per closed-world dynamic type, so its
    # value carries that type) and a heap object ``p^``, whose dynamic type
    # may be an extension of ``type``.  ``inexact`` marks the latter: a type
    # test or guard on such a value is rejected.
    inexact: bool = False


@dataclass(frozen=True)
class RecArrayVal:
    """An array whose (innermost) element is a record, stored column-wise:
    one value per record field ``f``, of type ``ARRAY n OF F`` (an
    :class:`ArrayVal`, or a :class:`RecArrayVal` when F is record-ish).
    Element ``k`` is the record whose field ``f`` is element ``k`` of
    column ``f`` (see :func:`typesys.record_columns`)."""

    fields: dict[str, "Value"]
    length: str
    type: ArrayType


@dataclass(frozen=True)
class MemVal:
    """The SYSTEM memory, an SMT array ``(Array Int Int)``."""

    term: str

    @property
    def type(self) -> ArrayType:
        return ArrayType(None, INT)


@dataclass(frozen=True)
class HeapVal:
    """One field map of the pointer heap: address -> field value, or the
    dynamic-type map ``$tag`` (address -> type id)."""

    term: str
    sort: str

    @property
    def type(self) -> ArrayType:
        return ArrayType(None, INT)


Value = Union[ScalarVal, ArrayVal, RecordVal, RecArrayVal, MemVal, HeapVal]
ARRAY_VALUES = (ArrayVal, RecArrayVal)

@dataclass
class ObjInvAll(Expr):
    """All object invariants of the module, for every object of the current
    heap (a Houdini loop-invariant candidate in safety mode)."""

    pos: Pos
    index: Optional[int] = None  # one invariant (0-based), or all


@dataclass
class FrozenExpr(Expr):
    """An already evaluated sub-expression (index or pointer of a VAR
    actual): the location of a VAR argument is fixed at the call."""

    value: "Value"
    pos: Pos


HEAP_PREFIX = "$heap:"
TAG_VAR = "$tag"


def value_type(value: Value) -> Type:
    return value.type


@dataclass
class State:
    env: dict[str, Value]
    assumptions: list[str]

    def clone(self) -> "State":
        copy = list(self.assumptions)
        note_list_copy(self.assumptions, copy, len(copy))
        return State(dict(self.env), copy)


# id(list copy) -> (id(original list), length of the shared prefix).  Used
# only to speed up ProcedureVerifier.relevant_facts (every use is checked).
_LIST_PARENTS: dict[int, tuple[int, int]] = {}


def note_list_copy(original: list, copy: list, prefix: int) -> None:
    _LIST_PARENTS[id(copy)] = (id(original), prefix)


# ---------------------------------------------------------------------------
# Heap layout
# ---------------------------------------------------------------------------


@dataclass
class HeapLayout:
    """Field maps of the pointer heap.

    Every field declared in a record type that is (a base of) a pointer
    target has one SMT array per scalar/array leaf: ``address -> value``.
    A field of record type is split into its leaves (``f.g``).  Objects of
    different types live at different addresses, so a field map is keyed by
    the record type that *declares* the field (extensions share it).
    """

    records: list[RecordType]
    type_ids: dict[int, int]
    # key -> (leaf type, SMT sort of the map)
    maps: dict[str, tuple[object, str]]
    # (id(declaring record), path) -> key
    keys: dict[tuple[int, str], str]
    # keys of fields declared in imported record types
    imported_keys: set[str]
    has_heap: bool = False


def _all_types_of(module: ModuleInfo):
    for typ in module.types.values():
        yield typ
    for info in module.globals.values():
        yield info.type
    for info in module.imported_vars.values():
        yield info.type
    for proc in module.procs.values():
        for param in proc.params:
            yield param.type
        if proc.return_type is not None:
            yield proc.return_type
        for info in proc.locals.values():
            yield info.type
        for typ in proc.types.values():
            yield typ


def heap_layout(module: ModuleInfo) -> HeapLayout:
    cached = getattr(module, "_heap_layout", None)
    if cached is not None:
        return cached
    records: dict[int, RecordType] = {}
    heap_records: dict[int, RecordType] = {}
    seen: set[int] = set()

    def walk(typ, on_heap: bool) -> None:
        if typ is None:
            return
        key = (id(typ), on_heap)
        if key in seen:
            return
        seen.add(key)
        if isinstance(typ, PointerType):
            walk(typ.target, True)
        elif isinstance(typ, ArrayType):
            walk(typ.elem, on_heap)
        elif isinstance(typ, RecordType):
            records[id(typ)] = typ
            if on_heap:
                heap_records[id(typ)] = typ
            if typ.base is not None:
                walk(typ.base, on_heap)
            for fld in typ.fields:
                walk(fld.type, False)

    for typ in _all_types_of(module):
        walk(typ, False)
    changed = True
    while changed:
        changed = False
        for rec in list(records.values()):
            if id(rec) not in heap_records and rec.base is not None:
                base: Optional[RecordType] = rec.base
                while base is not None:
                    if id(base) in heap_records:
                        heap_records[id(rec)] = rec
                        changed = True
                        break
                    base = base.base
    ordered = sorted(records.values(), key=lambda r: (r.name, id(r)))
    type_ids = {id(r): k + 1 for k, r in enumerate(ordered)}
    maps: dict[str, tuple[object, str]] = {}
    keys: dict[tuple[int, str], str] = {}
    imported_keys: set[str] = set()

    def leaves(prefix: str, typ):
        if isinstance(typ, RecordType):
            for fld in typ.all_fields():
                yield from leaves(f"{prefix}.{fld.name}", fld.type)
        elif isinstance(typ, ArrayType) and is_recordish(typ):
            for name, ctype in record_columns(typ):
                yield from leaves(f"{prefix}.{name}", ctype)
        else:
            yield prefix, typ

    for rec in sorted(heap_records.values(), key=lambda r: (r.name, id(r))):
        for fld in rec.fields:
            for path, leaf in leaves(fld.name, fld.type):
                key = f"{HEAP_PREFIX}{rec.name}#{type_ids[id(rec)]}.{path}"
                maps[key] = (leaf, f"(Array Int {leaf.sort})")
                keys[(id(rec), path)] = key
                if id(rec) in module.imported_records:
                    imported_keys.add(key)
    layout = HeapLayout(ordered, type_ids, maps, keys, imported_keys, bool(heap_records))
    module._heap_layout = layout  # type: ignore[attr-defined]
    return layout


def declaring_record(rec: RecordType, name: str) -> Optional[RecordType]:
    current: Optional[RecordType] = rec
    while current is not None:
        for fld in current.fields:
            if fld.name == name:
                return current
        current = current.base
    return None


# ---------------------------------------------------------------------------
# Small SMT helpers
# ---------------------------------------------------------------------------


_STMT_COUNTS: dict[int, tuple[list, int]] = {}


def statement_count(body: list[Stmt]) -> int:
    """Number of statements in *body*, nested ones included (cached)."""
    key = id(body)
    hit = _STMT_COUNTS.get(key)
    if hit is not None and hit[0] is body:
        return hit[1]
    total = 0
    for stmt in body:
        total += 1
        if isinstance(stmt, If):
            total += sum(statement_count(b) for _, b in stmt.branches) + statement_count(stmt.else_body)
        elif isinstance(stmt, Case):
            total += sum(statement_count(b.body) for b in stmt.branches) + statement_count(stmt.else_body)
        elif isinstance(stmt, (While, Repeat, For)):
            total += statement_count(stmt.body)
    _STMT_COUNTS[key] = (body, total)
    return total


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
    # Heap at entry (for drivers): field map constants, the dynamic-type
    # map and the layout.
    heap_entry: dict[str, str] = field(default_factory=dict)
    tag_entry: str = ""
    layout: Optional["HeapLayout"] = None


@dataclass
class ModuleReport:
    module: ModuleInfo
    procedures: list[ProcedureReport]
    # Report-level warnings, e.g. "helper checked only against itself".
    warnings: list[str] = field(default_factory=list)
    # Informational lines, e.g. derived helper definitions.
    notes: list[str] = field(default_factory=list)
    # Procedures that could not be analysed (unsupported constructs):
    # (name, reason).
    skipped: list[tuple[str, str]] = field(default_factory=list)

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
        self._inline_spent = 0
        self._call_sites: list[Pos] = []
        self.root_proc = proc
        self.input_values: list[tuple[str, Type, Value, bool]] = []
        self.dynamic_param_types: dict[str, RecordType] = dynamic_param_types or {}
        self._fact_token_cache: dict[str, frozenset] = {}
        self._fact_names: set[str] = set()
        self._facts_by_name: dict[str, tuple[int, list[str]]] = {}
        self._facts_indexed = 0
        # id(assumption list) -> (list, scanned length, fact names found,
        # their facts)
        self._fact_memo: dict[int, tuple] = {}
        _LIST_PARENTS.clear()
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
        # Pointer heap (see HeapLayout): field maps live in the environment
        # under "$heap:..." keys, the dynamic types under "$tag".  Objects
        # that exist at procedure entry have addresses below heap_top; NEW
        # allocates heap_top + k (k counts allocations), so new objects never
        # alias existing ones.
        self.layout = heap_layout(module)
        self._ext_arrays: dict[int, str] = {}
        self._heap_entry: dict[str, str] = {}
        self._tag_entry = "0"
        self.alloc_count = 0
        # The object invariant being evaluated (restricts its field reads).
        self._objinv_reading = None
        self.heap_top = "0"
        if self.layout.has_heap:
            self.heap_top = builder.declare(f"{proc.name}_heap_top", "Int", "first address allocated by this procedure")
            self.type_facts.append((self.heap_top, f"(> {self.heap_top} 0)"))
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
        """Type facts (ranges of declared constants) about the names that
        occur in *assumptions* or *goal*.

        Path-assumption lists only grow by appending, and one list is shared
        by every obligation on its path, so the scan is incremental: per list
        object we keep how much of it was scanned and the fact names found
        in it.  This relies on facts being recorded when their constant is
        declared (every ``type_facts.append`` follows its ``declare``), so a
        text never mentions a constant whose facts are added later; a late
        fact for a known name clears the memo.  Should a list be changed in
        place, the memo can only add facts, which are true."""
        if not self.type_facts:
            return []
        names = self._fact_names
        by_name = self._facts_by_name
        for k in range(self._facts_indexed, len(self.type_facts)):
            name, fact = self.type_facts[k]
            if name not in names:
                names.add(name)
                by_name[name] = (k, [])
            elif k > 0 and self.type_facts[k - 1][0] != name:
                # A late fact for a known name (facts normally come in one
                # batch at declaration): memoised fact lists may lack it.
                self._fact_memo.clear()
            by_name[name][1].append(fact)
        self._facts_indexed = len(self.type_facts)
        cache = self._fact_token_cache

        def toks_of(text: str) -> tuple:
            # Distinct names in order of first occurrence (a deterministic
            # order for the facts, independent of string hashing).
            toks = cache.get(text)
            if toks is None:
                toks = tuple(dict.fromkeys(self._NAME_RE.findall(text)))
                cache[text] = toks
            return toks

        memo = self._fact_memo.get(id(assumptions))
        if memo is not None and memo[0] is assumptions and memo[1] <= len(assumptions):
            _, scanned, found, facts = memo
        else:
            scanned, found, facts = 0, set(), []
            # A cloned or joined path list starts with a prefix of the list
            # it was copied from: start from that list's memo.
            current, limit = id(assumptions), len(assumptions)
            for _ in range(64):
                parent = _LIST_PARENTS.get(current)
                if parent is None:
                    break
                current, limit = parent[0], min(limit, parent[1])
                other = self._fact_memo.get(current)
                if other is not None and other[1] <= limit and other[0][: other[1]] == assumptions[: other[1]]:
                    scanned, found, facts = other[1], set(other[2]), list(other[3])
                    break
        for text in assumptions[scanned:]:
            for t in toks_of(text):
                if t in names and t not in found:
                    found.add(t)
                    facts.extend(by_name[t][1])
        if len(self._fact_memo) > 4096:
            self._fact_memo.clear()
        self._fact_memo[id(assumptions)] = (assumptions, len(assumptions), found, facts)
        result = list(facts)
        for t in toks_of(goal):
            if t in names and t not in found:
                result.extend(by_name[t][1])
        return result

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

    # -- pointer heap -------------------------------------------------------
    def heap_keys(self) -> list[str]:
        return list(self.layout.maps) + ([TAG_VAR] if self.layout.has_heap else [])

    def ext_array(self, rec: RecordType) -> str:
        """``(Array Int Bool)``: which type ids are (extensions of) *rec*.
        Ids of unknown types (extensions declared in client modules) are
        unconstrained."""
        name = self._ext_arrays.get(id(rec))
        if name is not None:
            return name
        name = self.builder.declare(f"ext_{rec.name}", "(Array Int Bool)", f"type test: extension of {rec.name}")
        self._ext_arrays[id(rec)] = name
        for other in self.layout.records:
            tid = self.layout.type_ids[id(other)]
            self.type_facts.append(
                (name, f"(= (select {name} {tid}) {smt_bool(other.extends(rec))})")
            )
        return name

    def type_test_term(self, ptr: str, rec: RecordType, env: dict[str, Value]) -> str:
        tag = env.get(TAG_VAR)
        tag_term = tag.term if isinstance(tag, HeapVal) else self._tag_entry
        return f"(and (not (= {ptr} 0)) (select {self.ext_array(rec)} (select {tag_term} {ptr})))"

    def pointer_facts(self, term: str, ptype: PointerType, env: dict[str, Value], *, entry: bool = False) -> list[str]:
        """Invariants of every reachable state for a pointer value: NIL or an
        object whose dynamic type extends the static base type; an entry value
        is an object allocated before the procedure started (address < top)."""
        facts = [f"(>= {term} 0)"]
        if entry:
            facts.append(f"(< {term} {self.heap_top})")
        if ptype.target is not None and self.layout.has_heap and id(ptype.target) in self.layout.type_ids:
            tag = env.get(TAG_VAR)
            tag_term = tag.term if isinstance(tag, HeapVal) else self._tag_entry
            facts.append(
                f"(=> (not (= {term} 0)) (select {self.ext_array(ptype.target)} (select {tag_term} {term})))"
            )
        return facts

    def heap_map(self, env: dict[str, Value], key: str) -> HeapVal:
        value = env.get(key)
        if not isinstance(value, HeapVal):
            raise SemanticError(f"internal: heap field map {key} missing")
        return value

    def heap_key(self, rec: RecordType, path: str, pos: Pos) -> tuple[str, RecordType]:
        first = path.split(".", 1)[0]
        decl = declaring_record(rec, first)
        if decl is None:
            raise SemanticError(f"record {rec.name} has no field {first!r}", pos.line, pos.col)
        return decl, self.layout.keys.get((id(decl), path))  # type: ignore[return-value]

    def eval_reach(self, expr: CallExpr, env: dict[str, Value], assumptions: list[str], kw: dict) -> Value:
        """``Reach(x, y, f)`` / ``ListLen(x, y, f)``: list segment from x to y
        along the pointer field f (see smt.REACH_PREAMBLE).  Ghost functions
        for annotations; they read the current heap map of f."""
        name = expr.callee.name  # type: ignore[union-attr]
        pos = expr.pos
        if self.bitvec:
            raise SemanticError(f"{name} is not supported with --bitvec", pos.line, pos.col)
        if len(expr.args) != 3 or not isinstance(expr.args[2], Ident):
            raise SemanticError(f"{name} expects (x, y, field): two pointers and a pointer field name",
                                pos.line, pos.col)
        x = self.eval_expr(expr.args[0], env, assumptions, emit_obligations=False, **kw)
        y = self.eval_expr(expr.args[1], env, assumptions, emit_obligations=False, **kw)
        ptype = None
        for v in (x, y):
            if not isinstance(v, ScalarVal) or not (isinstance(v.type, PointerType) or v.type is NIL_TYPE):
                raise SemanticError(f"{name}: the first two arguments must be pointers", pos.line, pos.col)
            if isinstance(v.type, PointerType) and ptype is None:
                ptype = v.type
        if ptype is None or ptype.target is None:
            raise SemanticError(f"{name}: the pointer type of the list is unknown (both arguments NIL?)",
                                pos.line, pos.col)
        fname = expr.args[2].name
        decl, key = self.heap_key(ptype.target, fname, pos)
        fld = next((f.type for f in decl.all_fields() if f.name == fname), None)
        if not isinstance(fld, PointerType) or key is None:
            raise SemanticError(f"{name}: {fname!r} is not a pointer field of {ptype.target.name}",
                                pos.line, pos.col)
        hmap = self.heap_map(env, key)
        m, xt, yt = hmap.term, x.term, y.term
        if name == "Reach":
            # One ground unfolding at the use site (an instance of the
            # unfolding axiom): it puts the field read m[x] into the query, so
            # that the triggered axioms can take the next step.
            term = f"(reach_ll {m} {xt} {yt})"
            assumptions.append(
                f"(= {term} (or (= {xt} {yt}) (and (not (= {xt} 0)) (reach_ll {m} (select {m} {xt}) {yt}))))"
            )
            return ScalarVal(term, BOOL)
        term = f"(llen_ll {m} {xt} {yt})"
        assumptions.append(
            f"(=> (and (reach_ll {m} {xt} {yt}) (not (= {xt} {yt}))) "
            f"(= {term} (+ 1 (llen_ll {m} (select {m} {xt}) {yt}))))"
        )
        return ScalarVal(term, INT)

    def nil_check(self, ptr: str, pos: Pos, assumptions: list[str], emit: bool) -> None:
        if emit:
            self.add_obligation(
                "nil",
                pos,
                assumptions,
                f"(not (= {ptr} 0))",
                label="NIL dereference",
                description="pointer is not NIL when dereferenced",
            )

    def heap_load_path(self, env: dict[str, Value], decl: RecordType, path: str, typ, addr: str,
                       assumptions: list[str]) -> Value:
        if isinstance(typ, RecordType):
            fields = {
                fld.name: self.heap_load_path(env, decl, f"{path}.{fld.name}", fld.type, addr, assumptions)
                for fld in typ.all_fields()
            }
            return RecordVal(fields, typ)
        if isinstance(typ, ArrayType) and is_recordish(typ):
            self.reject_invariant_elements(typ)
            assert typ.length is not None
            cols = {
                name: self.heap_load_path(env, decl, f"{path}.{name}", ctype, addr, assumptions)
                for name, ctype in record_columns(typ)
            }
            return RecArrayVal(cols, smt_int(typ.length), typ)
        key = self.layout.keys.get((id(decl), path))
        if key is None:
            raise SemanticError(f"internal: no heap map for {decl.name}.{path}")
        hmap = self.heap_map(env, key)
        term = f"(select {hmap.term} {addr})"
        if isinstance(typ, ArrayType):
            assert typ.length is not None
            return ArrayVal(term, smt_int(typ.length), typ)
        if isinstance(typ, PointerType):
            entry = self._heap_entry.get(key)
            if entry is not None:
                assumptions.append(f"(and (>= (select {entry} {addr}) 0) (< (select {entry} {addr}) {self.heap_top}))")
            assumptions.extend(self.pointer_facts(term, typ, env))
        else:
            fact = self.scalar_range(term, typ)
            if fact is not None:
                assumptions.append(fact)
        return ScalarVal(term, typ)

    def heap_load_field(self, env: dict[str, Value], rec: RecordType, name: str, addr: str,
                        assumptions: list[str], pos: Pos) -> Value:
        decl = declaring_record(rec, name)
        if decl is None:
            raise SemanticError(f"record {rec.name} has no field {name!r}", pos.line, pos.col)
        fld = decl.field(name)
        assert fld is not None
        return self.heap_load_path(env, decl, name, fld.type, addr, assumptions)

    def heap_load_record(self, env: dict[str, Value], rec: RecordType, addr: str,
                         assumptions: list[str], pos: Pos) -> RecordVal:
        fields = {
            fld.name: self.heap_load_field(env, rec, fld.name, addr, assumptions, pos)
            for fld in rec.all_fields()
        }
        return RecordVal(fields, rec, inexact=True)

    def heap_store_path(self, env: dict[str, Value], decl: RecordType, path: str, typ, addr: str, value: Value) -> None:
        if isinstance(typ, RecordType):
            if not isinstance(value, RecordVal):
                raise SemanticError("internal: record value expected for a heap store")
            for fld in typ.all_fields():
                self.heap_store_path(env, decl, f"{path}.{fld.name}", fld.type, addr, value.fields[fld.name])
            return
        if isinstance(typ, ArrayType) and is_recordish(typ):
            if not isinstance(value, RecArrayVal):
                raise SemanticError("internal: array-of-records value expected for a heap store")
            for name, ctype in record_columns(typ):
                self.heap_store_path(env, decl, f"{path}.{name}", ctype, addr, value.fields[name])
            return
        key = self.layout.keys.get((id(decl), path))
        if key is None:
            raise SemanticError(f"internal: no heap map for {decl.name}.{path}")
        hmap = self.heap_map(env, key)
        term = value.term  # type: ignore[union-attr]
        env[key] = HeapVal(f"(store {hmap.term} {addr} {term})", hmap.sort)

    def heap_store_field(self, env: dict[str, Value], rec: RecordType, name: str, addr: str, value: Value,
                         pos: Pos) -> None:
        decl = declaring_record(rec, name)
        if decl is None:
            raise SemanticError(f"record {rec.name} has no field {name!r}", pos.line, pos.col)
        fld = decl.field(name)
        assert fld is not None
        self.heap_store_path(env, decl, name, fld.type, addr, value)

    def eval_pointer_base(self, expr: Expr, env, assumptions, emit: bool, **kw) -> tuple[str, PointerType]:
        """Evaluate a pointer-valued designator for a dereference (NIL check)."""
        value = self.eval_expr(expr, env, assumptions, emit_obligations=emit, **kw)
        if not isinstance(value, ScalarVal) or not isinstance(value.type, PointerType):
            raise SemanticError("dereference of a non-pointer value", expr.pos.line, expr.pos.col)
        if value.type.target is None:
            raise SemanticError("dereference of NIL or of a pointer with an unknown base type", expr.pos.line, expr.pos.col)
        if emit:
            self.nil_check(value.term, expr.pos, assumptions, True)
        return value.term, value.type

    def _ghost_claims(self, env: dict[str, Value], assumptions: list[str], decl: RecordType, name: str, a: str, v: str) -> None:
        """Automatic updates of ownership ghost fields after ``a.name := v``
        (see semantics.GhostOwner): link claim and root claim.  Ghost state
        never influences the program, so these updates cannot make a
        verdict about the program unsound; they decide only what the
        object invariants over the ghost field say."""
        for g in self.module.ghost_owners:
            key = self.layout.keys.get((id(g.record), g.field))
            if key is None or key not in env:
                continue
            m = self.heap_map(env, key).term
            if decl is g.record and name in g.links:
                new = (f"(store {m} {v} (ite (and (not (= {v} 0)) (= (select {m} {v}) 0) "
                       f"(not (= (select {m} {a}) 0))) (select {m} {a}) (select {m} {v})))")
                env[key] = HeapVal(new, env[key].sort)  # type: ignore[union-attr]
            elif g.owner.target is not None and decl is declaring_record(g.owner.target, name) and name in g.roots:
                m1 = f"(store {m} {v} (ite (and (not (= {v} 0)) (= (select {m} {v}) 0)) {a} (select {m} {v})))"
                name1 = self.builder.declare(f"{self.proc.name}_own", env[key].sort, "ownership after a root claim")  # type: ignore[union-attr]
                cur = name1
                facts = [f"(= {name1} {m1})"]
                for link in g.links:
                    lkey = self.layout.keys.get((id(g.record), link))
                    if lkey is None or lkey not in env:
                        continue
                    w = f"(select {self.heap_map(env, lkey).term} {v})"
                    nxt = self.builder.declare(f"{self.proc.name}_own", env[key].sort, "ownership after a root claim")  # type: ignore[union-attr]
                    facts.append(
                        f"(= {nxt} (store {cur} {w} (ite (and (not (= {w} 0)) (= (select {cur} {w}) 0) "
                        f"(= (select {cur} {v}) {a})) {a} (select {cur} {w}))))"
                    )
                    cur = nxt
                assumptions.extend(facts)
                env[key] = HeapVal(cur, env[key].sort)  # type: ignore[union-attr]

    def havoc_heap(self, env: dict[str, Value], hint: str, *, imported_only: bool = False) -> None:
        for key in self.layout.maps:
            if imported_only and key not in self.layout.imported_keys:
                continue
            if key in env:
                old = env[key]
                assert isinstance(old, HeapVal)
                env[key] = HeapVal(self.builder.declare(f"{hint}_heap", old.sort, f"heap {key} ({hint})"), old.sort)
        if not imported_only and TAG_VAR in env:
            # Tags of existing objects never change; new objects get tags.
            old = env[TAG_VAR]
            assert isinstance(old, HeapVal)
            env[TAG_VAR] = HeapVal(self.builder.declare(f"{hint}_tag", old.sort, f"dynamic types ({hint})"), old.sort)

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
        if isinstance(typ, (PointerType, ProcType)):
            name = self.builder.declare(hint, "Int", origin)
            self.type_facts.append((name, f"(>= {name} 0)"))
            return ScalarVal(name, typ)  # type: ignore[arg-type]
        if isinstance(typ, UnsupportedType):
            # Placeholder of an unsupported record field: never read (field
            # selection raises), only copied along with its record.
            name = self.builder.declare(hint, "Int", origin)
            return ScalarVal(name, typ)  # type: ignore[arg-type]
        if isinstance(typ, ArrayType) and is_recordish(typ) and typ.length is not None and length_override is None:
            length_override = smt_int(typ.length)
        if isinstance(typ, ArrayType) and is_recordish(typ) and length_override is not None:
            self.reject_invariant_elements(typ)
            cols = {
                name: self.fresh_value(ctype, f"{hint}_{name}", f"{origin}[].{name}",
                                       assumptions=assumptions, length_override=length_override)
                for name, ctype in record_columns(typ)
            }
            return RecArrayVal(cols, length_override, typ)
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
            if is_recordish(typ):
                # Open array of records: one shared length for all columns.
                return self.fresh_value(typ, hint, origin, assumptions=assumptions, length_override=length_term)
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

    def reject_invariant_elements(self, typ: ArrayType) -> None:
        """Type invariants are checked on record values reachable from the
        variables (``invariant_nodes``); array elements are not walked, so an
        array of records whose element type carries an invariant would let
        a callee assume an invariant nobody checked.  Reject it."""
        t = typ
        while isinstance(t, ArrayType):
            t = t.elem
        current = t
        while isinstance(current, RecordType):
            if self.invariant_for(current) is not None:
                raise SemanticError(f"arrays of records with a type invariant ({current.name}) are not supported")
            current = current.base
        for fld in t.all_fields():  # type: ignore[union-attr]
            if isinstance(fld.type, RecordType) and self.invariant_for(fld.type) is not None:
                raise SemanticError(f"arrays of records with a type invariant ({fld.type.name}) are not supported")
            if isinstance(fld.type, ArrayType) and is_recordish(fld.type):
                self.reject_invariant_elements(fld.type)

    # -- arrays of records: element access -----------------------------------
    def project_element(self, arr: Value, index_term: str, env: dict[str, Value],
                        assumptions: list[str], *, spec: bool = False) -> Value:
        """Element *index_term* of an array value (no bounds check)."""
        if isinstance(arr, RecArrayVal):
            elem = arr.type.elem
            cols = {name: self.project_element(col, index_term, env, assumptions, spec=spec)
                    for name, col in arr.fields.items()}
            if isinstance(elem, RecordType):
                return RecordVal(cols, elem)
            assert isinstance(elem, ArrayType) and elem.length is not None
            return RecArrayVal(cols, smt_int(elem.length), elem)
        assert isinstance(arr, ArrayVal)
        term = f"(select {arr.term} {index_term})"
        elem = arr.type.elem
        if isinstance(elem, ArrayType):
            assert elem.length is not None
            return ArrayVal(term, smt_int(elem.length), elem)
        if not spec and not isinstance(elem, UnsupportedType):
            if isinstance(elem, PointerType):
                assumptions.extend(self.pointer_facts(term, elem, env))
            else:
                fact = self.scalar_range(term, elem)
                if fact is not None:
                    assumptions.append(fact)
        return ScalarVal(term, elem)

    def update_element(self, arr: Value, index_term: str, value: Value) -> Value:
        """*arr* with element *index_term* replaced by *value*."""
        if isinstance(arr, RecArrayVal):
            if not isinstance(value, (RecordVal, RecArrayVal)):
                raise SemanticError("internal: record element expected")
            cols = {name: self.update_element(col, index_term, value.fields[name])
                    for name, col in arr.fields.items()}
            return RecArrayVal(cols, arr.length, arr.type)
        assert isinstance(arr, ArrayVal)
        new_term = value.term  # type: ignore[union-attr]
        if new_term == f"(select {arr.term} {index_term})":
            return arr  # unchanged column (a field write through a[i].f)
        return ArrayVal(f"(store {arr.term} {index_term} {new_term})", arr.length, arr.type)

    def contract_env(self, env: dict[str, Value]) -> dict[str, Value]:
        out: dict[str, Value] = {}
        for name in self.shared_names():
            if name in env:
                out[name] = env[name]
        for param in self.proc.params:
            if param.name in env:
                out[param.name] = env[param.name]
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
            if isinstance(info.type, UnsupportedType):
                continue  # any use is reported (see eval_expr)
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
        for name, info in self.module.imported_vars.items():
            env[name] = self.fresh_value(info.type, f"{self.proc.name}_{name}", f"{self.proc.name}:{name}")
        for name, info in self.proc.outer.items():
            env[name] = self.fresh_value(info.type, f"{self.proc.name}_{name}", f"{self.proc.name}:{name} (enclosing)")
        for key, (_leaf, sort) in self.layout.maps.items():
            name = self.builder.declare(f"{self.proc.name}_{key}", sort, f"{self.proc.name}: heap {key[len(HEAP_PREFIX):]}")
            self._heap_entry[key] = name
            env[key] = HeapVal(name, sort)
            if isinstance(_leaf, PointerType):
                # Entry objects (addresses below heap_top) point to entry
                # objects or NIL (see heap_load_path): the map is closed
                # below heap_top.  Used only by queries with Reach/ListLen.
                self.builder.reach_facts.append(f"(closed_ll {name} {self.heap_top})")
        if self.layout.has_heap:
            self._tag_entry = self.builder.declare(f"{self.proc.name}_tag", "(Array Int Int)", f"{self.proc.name}: dynamic types")
            env[TAG_VAR] = HeapVal(self._tag_entry, "(Array Int Int)")
        # Entry pointer values: NIL or existing objects of a suitable type.
        for name in list(self.module.globals) + list(self.module.imported_vars) + list(self.proc.outer) + [
            p.name for p in self.proc.params
        ]:
            for term, ptype in self.pointer_leaves(env.get(name)):
                assumptions.extend(self.pointer_facts(term, ptype, env, entry=True))
        if self.proc.is_module_body and self.module.global_invariants:
            # A global invariant must already hold at the first call in the
            # module body.  Module variables start zeroed (OBNC: C statics;
            # Project Oberon: the loader clears the variable area); this is
            # assumed only for modules with a global invariant (TCB.md).
            for name in self.module.globals:
                if name in env:
                    assumptions.extend(self.zero_facts(env[name]))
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

    @staticmethod
    def _zero_of_sort(sort: str) -> Optional[str]:
        sort = sort.strip()
        if sort == "Int":
            return "0"
        if sort == "Bool":
            return "false"
        if sort.startswith("(Array Int ") and sort.endswith(")"):
            inner = ProcedureVerifier._zero_of_sort(sort[len("(Array Int "):-1])
            if inner is None:
                return None
            return f"((as const {sort}) {inner})"
        return None

    def zero_facts(self, value) -> list[str]:
        """Facts saying that *value* is all zero (0, FALSE, NIL, empty)."""
        if isinstance(value, ScalarVal):
            zero = self._zero_of_sort(value.type.sort)
            return [f"(= {value.term} {zero})"] if zero is not None else []
        if isinstance(value, ArrayVal):
            zero = self._zero_of_sort(value.type.sort)
            return [f"(= {value.term} {zero})"] if zero is not None else []
        if isinstance(value, (RecordVal, RecArrayVal)):
            out: list[str] = []
            for sub in value.fields.values():
                out.extend(self.zero_facts(sub))
            return out
        return []

    def pointer_leaves(self, value) -> list[tuple[str, PointerType]]:
        out: list[tuple[str, PointerType]] = []
        if isinstance(value, ScalarVal) and isinstance(value.type, PointerType):
            out.append((value.term, value.type))
        elif isinstance(value, RecordVal):
            for fld in value.type.all_fields():
                out.extend(self.pointer_leaves(value.fields[fld.name]))
        return out

    def shared_names(self, proc: Optional[ProcInfo] = None) -> list[str]:
        """State shared between a procedure and its callees: module
        variables, imported variables, variables of enclosing procedures,
        SYSTEM memory and the heap."""
        proc = proc or self.proc
        names = list(self.module.globals) + list(self.module.imported_vars) + list(proc.outer)
        names.append(MEMORY_VAR)
        names.extend(self.heap_keys())
        return names

    def globals_with_memory(self, env: dict[str, Value]) -> dict[str, Value]:
        return {name: env[name] for name in self.shared_names() if name in env}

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

        # Module invariant: an entry point (exported or escaping procedure)
        # may assume it.  Sound under the documented assumptions: no
        # reentrancy (an entry point is not called back while another one is
        # running with the invariant broken) and no writes to module
        # variables from other modules (Oberon-07 exports variables
        # read-only).  Every entry point re-establishes it on exit, the
        # module body establishes it, and calls inside the module check it.
        if self.proc.entry_point:
            self.assume_module_invariant(state)
        # A global invariant holds at entry of every procedure: each call
        # site in the module checks it (see check_global_invariant).
        if not self.proc.is_module_body:
            self.assume_global_invariant(state)
        elif self.module.object_invariants:
            # No object of this module's types exists before its body runs:
            # the quantified assumption is vacuously true there.
            self.check_fresh_object_invariants(State(dict(state.env), []))
            self.assume_object_invariants(state)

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
        if self.proc.entry_point or self.proc.is_module_body:
            what = "module body" if self.proc.is_module_body else f"exit of {self.proc.name}"
            self.check_module_invariant(state, pos or self.proc.pos, what)
        self.check_global_invariant(
            state, pos or self.proc.pos,
            "module body" if self.proc.is_module_body else f"exit of {self.proc.name}",
        )
        if self.safety:
            # Safety mode reports runtime errors only: postconditions and
            # type invariants are not runtime checks.  (The module invariant
            # is checked above also in safety mode: entry points assume it.)
            # Exception: summary postconditions (annotation layer, inferred
            # return facts) are assumed after calls that are not inlined, so
            # they are checked here.
            ensures = [(idx, ens) for idx, ens in enumerate(self.proc.contract.ensures, 1)
                       if any(ens is e for e in self.proc.contract.summary_ensures)]
            if not ensures:
                return
        else:
            ensures = list(enumerate(self.proc.contract.ensures, 1))
        post_env = self.contract_env(state.env)
        for idx, ens in ensures:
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
        if self.safety:
            return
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

    # -- module invariant ---------------------------------------------------
    def module_invariant_terms(self, env: dict[str, Value], assumptions: list[str]) -> list[str]:
        inv_env = {name: env[name] for name in self.shared_names() if name in env}
        terms: list[str] = []
        for inv in self.module.module_invariants:
            value = self.eval_expr(
                inv, inv_env, assumptions, emit_obligations=False, spec=True, consts=self.module.constants
            )
            terms.append(self.require_bool(value, inv, "module invariant"))
        return terms

    def assume_module_invariant(self, state: State) -> None:
        if self.module.module_invariants:
            state.assumptions.extend(self.module_invariant_terms(state.env, state.assumptions))

    def global_invariant_terms(self, env: dict[str, Value], assumptions: list[str]) -> list[str]:
        inv_env = {name: env[name] for name in self.shared_names() if name in env}
        terms: list[str] = []
        for inv in self.module.global_invariants:
            value = self.eval_expr(
                inv, inv_env, assumptions, emit_obligations=False, spec=True, consts=self.module.constants
            )
            terms.append(self.require_bool(value, inv, "global invariant"))
        return terms

    def assume_global_invariant(self, state: State) -> None:
        if self.module.global_invariants:
            state.assumptions.extend(self.global_invariant_terms(state.env, state.assumptions))
        self.assume_object_invariants(state)

    # -- object invariants ----------------------------------------------------
    # ``(*@ object invariant T: P(self) *)``: P holds for every allocated
    # object of pointer type T (dynamic type extending T's record) at entry
    # and exit of every procedure of the module and at every call of one
    # (the global-invariant discipline, TCB.md).  Assumed as
    #   forall o. o > 0 & tag[o] extends T  ->  P(o)
    # and checked for an arbitrary object c (a fresh constant):
    #   c > 0 & tag'[c] extends T  ->  P'(c)
    # over the current heap, so objects allocated here (NEW stores their
    # tag) and objects whose fields were written are both covered.
    def _object_guard(self, oi, addr: str, env: dict[str, Value]) -> str:
        tag = env.get(TAG_VAR)
        if not isinstance(tag, HeapVal) or oi.ptype.target is None:
            raise SemanticError(f"object invariant of {oi.type_name}: no heap model", oi.pos.line, oi.pos.col)
        typed = f"(select {self.ext_array(oi.ptype.target)} (select {tag.term} {addr}))"
        for g in self.module.ghost_owners:
            # Owned objects are covered too (an owner is set only on objects
            # stored in fields of the owned type); assumption and check use
            # the same set, so the discipline is unchanged.
            key = self.layout.keys.get((id(g.record), g.field))
            if oi.ptype.target is g.record and key is not None and key in env:
                typed = f"(or {typed} (not (= (select {self.heap_map(env, key).term} {addr}) 0)))"
        return f"(and (> {addr} 0) {typed})"

    def object_invariant_term(self, oi, addr: str, env: dict[str, Value], assumptions: list[str]) -> str:
        inv_env = {name: env[name] for name in self.shared_names() if name in env}
        if TAG_VAR in env:
            inv_env[TAG_VAR] = env[TAG_VAR]
        inv_env["self"] = ScalarVal(addr, oi.ptype)  # type: ignore[arg-type]
        saved = self._objinv_reading
        self._objinv_reading = oi
        try:
            value = self.eval_expr(
                oi.expr, inv_env, assumptions, emit_obligations=False, spec=True, consts=self.module.constants
            )
        finally:
            self._objinv_reading = saved
        return self.require_bool(value, oi.expr, f"object invariant of {oi.type_name}")

    def _object_invariants_apply(self) -> bool:
        if not self.module.object_invariants:
            return False
        return self.proc.name not in object_invariant_irrelevant(self.module)

    def assume_object_invariants(self, state: State) -> None:
        if not self._object_invariants_apply():
            return
        state.assumptions.extend(self.object_invariant_assumptions(state.env))

    def object_invariant_assumptions(self, env: dict[str, Value]) -> list[str]:
        """``forall o. guard(o) => P(o)`` per object invariant, over *env*."""
        out: list[str] = []
        state = State(env, [])
        for oi in self.module.object_invariants:
            bound = self.fresh_quantifier_name()
            before = set(self.builder.declarations)
            scratch = list(state.assumptions)
            term = self.object_invariant_term(oi, bound, state.env, scratch)
            # Type-extension tables (ext_array) are global constants.
            if set(self.builder.declarations) - before - set(self._ext_arrays.values()):
                # A fresh constant would stand for a term over the bound
                # object: the quantified assumption would be wrong.
                raise SemanticError(
                    f"object invariant of {oi.type_name} is too complex to quantify "
                    "(it needs auxiliary constants)", oi.pos.line, oi.pos.col,
                )
            tag = state.env[TAG_VAR].term  # type: ignore[union-attr]
            # Trigger: a field read of the object in the invariant (its
            # first one), else the tag read.  Triggers affect only which
            # instances Z3 tries, never what is valid.
            # A read of the ghost owner map is not used as the trigger: the
            # invariant reads the owner of neighbours, which would make a
            # matching loop (o, next(o), next(next(o)), ...).
            avoid = {
                self.heap_map(state.env, k).term
                for g in self.module.ghost_owners
                for k in [self.layout.keys.get((id(g.record), g.field))]
                if k is not None and k in state.env
            }
            pattern = (_field_read_pattern(term, bound, avoid) or _field_read_pattern(term, bound)
                       or f"(select {tag} {bound})")
            out.append(
                f"(forall (({bound} Int)) (! (=> {self._object_guard(oi, bound, state.env)} {term}) "
                f":pattern ({pattern}) :qid objinv))"
            )
        return out

    def check_object_invariants(self, state: State, pos: Pos, what: str) -> None:
        if not self._object_invariants_apply():
            return
        for idx, oi in enumerate(self.module.object_invariants, 1):
            c = self.builder.declare(f"{self.proc.name}_obj_{oi.type_name}", "Int", f"an object of type {oi.type_name}")
            assumptions = list(state.assumptions)
            note_list_copy(state.assumptions, assumptions, len(assumptions))
            term = self.object_invariant_term(oi, c, state.env, assumptions)
            self.add_obligation(
                "module_invariant",
                pos,
                assumptions,
                f"(=> {self._object_guard(oi, c, state.env)} {term})",
                role=Role.MODULE_INVARIANT.value,
                label=f"object invariant #{idx} of {oi.type_name} ({what})",
                description=f"object invariant #{idx} of {oi.type_name} at {what} (line {oi.pos.line})",
            )

    def _check_objinv_field(self, rec: RecordType, expr: Field) -> None:
        """An object invariant may read only non-exported fields of this
        module's records: no other module can write them."""
        decl = declaring_record(rec, expr.name)
        if decl is None or (id(decl), expr.name) not in self.module.private_fields:
            oi = self._objinv_reading
            raise SemanticError(
                f"object invariant of {oi.type_name} reads field {expr.name!r}, which is exported or "
                "declared in another module (other modules could write it)",
                expr.pos.line, expr.pos.col,
            )

    def check_fresh_object_invariants(self, state: State) -> None:
        """A zeroed object (pointer fields NIL, other fields unknown) must
        satisfy the invariant: clients may allocate objects of exported
        types with NEW and pass them in before our module initialises them."""
        for idx, oi in enumerate(self.module.object_invariants, 1):
            if not oi.client_allocatable:
                continue
            rec = oi.ptype.target
            assert rec is not None
            c = self.builder.declare(f"fresh_obj_{oi.type_name}", "Int", f"a new object of type {oi.type_name}")
            env = dict(state.env)
            tag = env.get(TAG_VAR)
            if isinstance(tag, HeapVal):
                env[TAG_VAR] = HeapVal(f"(store {tag.term} {c} {self.layout.type_ids[id(rec)]})", tag.sort)
            for fld in rec.all_fields():
                decl = declaring_record(rec, fld.name)
                assert decl is not None
                self._nil_pointer_leaves(env, decl, fld.name, fld.type, c)
            assumptions = [f"(> {c} 0)"]
            term = self.object_invariant_term(oi, c, env, assumptions)
            self.add_obligation(
                "module_invariant",
                oi.pos,
                assumptions,
                term,
                role=Role.MODULE_INVARIANT.value,
                label=f"object invariant #{idx} of {oi.type_name} (new object)",
                description=f"object invariant #{idx} of {oi.type_name} holds for a newly allocated object",
            )

    def check_global_invariant(self, state: State, pos: Pos, what: str) -> None:
        """``(*@ global invariant: P *)`` must hold here: at the exit of every
        procedure, at the end of the module body and before every call of a
        procedure of this module that assumes it on entry."""
        self.check_object_invariants(state, pos, what)
        if not self.module.global_invariants:
            return
        for idx, (inv, term) in enumerate(
            zip(self.module.global_invariants, self.global_invariant_terms(state.env, state.assumptions)), 1
        ):
            self.add_obligation(
                "module_invariant",
                pos,
                state.assumptions,
                term,
                role=Role.MODULE_INVARIANT.value,
                label=f"global invariant #{idx} ({what})",
                description=f"global invariant #{idx} at {what} (line {inv.pos.line})",
            )

    def check_module_invariant(self, state: State, pos: Pos, what: str) -> None:
        if not self.module.module_invariants:
            return
        for idx, (inv, term) in enumerate(
            zip(self.module.module_invariants, self.module_invariant_terms(state.env, state.assumptions)), 1
        ):
            self.add_obligation(
                "module_invariant",
                pos,
                state.assumptions,
                term,
                role=Role.MODULE_INVARIANT.value,
                label=f"module invariant #{idx} ({what})",
                description=f"module invariant #{idx} at {what} (line {inv.pos.line})",
            )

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
            string_const = self.as_string_literal(stmt.value, state.env)
            if string_const is None and isinstance(stmt.value, Ident):
                tt = designator_type(self.module, self.proc, stmt.target)
                if isinstance(tt, ArrayType) and getattr(tt.elem, "kind", "") == "char":
                    string_const = self.as_string_literal(stmt.value, state.env, char_ok=True)
            if string_const is not None:
                stmt = Assign(stmt.target, string_const, stmt.pos)
            if isinstance(stmt.value, StrLit):
                target_value = self.eval_expr(
                    stmt.target, state.env, state.assumptions, emit_obligations=False
                )
                if isinstance(target_value, ArrayVal):
                    self.exec_string_assignment(stmt, target_value, state)
                    return [state]
            value = self.eval_expr(stmt.value, state.env, state.assumptions, emit_obligations=True)
            if isinstance(value, ArrayVal) and value.type.length is None:
                value = self.open_array_assignment(stmt, value, state)
            if isinstance(value, ScalarVal) and (isinstance(value.type, ProcType) or value.type is NIL_TYPE):
                target_type = designator_type(self.module, self.proc, stmt.target)
                if target_type is None:
                    target_type = value_type(
                        self.eval_expr(stmt.target, state.env, state.assumptions, emit_obligations=False)
                    )
                if isinstance(target_type, ProcType):
                    self.check_proc_flow(target_type, value, stmt.value)
                    # Stored values carry the static type (its contract).
                    value = ScalarVal(value.term, target_type)  # type: ignore[arg-type]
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
            ptype = self.callee_proc_type(stmt.callee, state.env)
            if ptype is not None:
                self.exec_indirect_call(stmt.callee, ptype, stmt.args, state.env, state.assumptions, stmt.pos)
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
        if name in {"INCL", "EXCL"}:
            if len(stmt.args) != 2:
                raise SemanticError(f"{name} expects two arguments", stmt.pos.line, stmt.pos.col)
            current = self.eval_expr(stmt.args[0], state.env, state.assumptions, emit_obligations=False)
            if not (isinstance(current, ScalarVal) and current.type.kind == "set"):
                raise SemanticError(f"first argument of {name} must be a SET variable", stmt.pos.line, stmt.pos.col)
            # INCL(v, x) is v := v + {x}; EXCL(v, x) is v := v - {x}.
            value = BinOp("+" if name == "INCL" else "-", stmt.args[0], SetLit([(stmt.args[1], None)], stmt.pos), stmt.pos)
            return self.exec_stmt(Assign(stmt.args[0], value, stmt.pos), state)
        if name == "NEW":
            if len(stmt.args) != 1:
                raise SemanticError("NEW expects one argument", stmt.pos.line, stmt.pos.col)
            current = self.eval_expr(stmt.args[0], state.env, state.assumptions, emit_obligations=False)
            if not (isinstance(current, ScalarVal) and isinstance(current.type, PointerType) and current.type.target is not None):
                raise SemanticError("NEW needs a pointer variable", stmt.pos.line, stmt.pos.col)
            self.exec_new(stmt.args[0], current.type, state, stmt.pos)
            return [state]
        if name in {"PACK", "UNPK"}:
            if len(stmt.args) != 2:
                raise SemanticError(f"{name} expects two arguments", stmt.pos.line, stmt.pos.col)
            # REAL is not interpreted: the REAL argument becomes unknown, the
            # exponent of UNPK too (OBNC: frexp, cannot trap).
            self.write_lvalue(state, stmt.args[0], self.opaque_real(f"{name} result"))
            second = self.eval_expr(stmt.args[1], state.env, state.assumptions, emit_obligations=True)
            if name == "UNPK":
                self.write_lvalue(state, stmt.args[1], self.fresh_value(INT, f"{self.proc.name}_unpk", "UNPK exponent"))
            else:
                self.require_int(second, stmt.args[1], "exponent of PACK")
            return [state]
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

    def exec_new(self, target: Expr, ptype: PointerType, state: State, pos: Pos) -> None:
        """NEW(p): a fresh object of p's base type at heap_top + k.

        Pointer fields of the new object are NIL (OBNC allocates zeroed
        memory and the collector relies on it); other fields are unknown."""
        rec = ptype.target
        assert rec is not None
        addr = f"(+ {self.heap_top} {self.alloc_count})"
        self.alloc_count += 1
        tag = state.env.get(TAG_VAR)
        if isinstance(tag, HeapVal):
            state.env[TAG_VAR] = HeapVal(f"(store {tag.term} {addr} {self.layout.type_ids[id(rec)]})", tag.sort)
        for fld in rec.all_fields():
            decl = declaring_record(rec, fld.name)
            assert decl is not None
            self._nil_pointer_leaves(state.env, decl, fld.name, fld.type, addr)
        self.write_lvalue(state, target, ScalarVal(addr, ptype))  # type: ignore[arg-type]

    def _nil_pointer_leaves(self, env, decl: RecordType, path: str, typ, addr: str) -> None:
        if isinstance(typ, RecordType):
            for fld in typ.all_fields():
                self._nil_pointer_leaves(env, decl, f"{path}.{fld.name}", fld.type, addr)
            return
        if isinstance(typ, ArrayType) and is_recordish(typ):
            for name, ctype in record_columns(typ):
                self._nil_pointer_leaves(env, decl, f"{path}.{name}", ctype, addr)
            return
        key = self.layout.keys.get((id(decl), path))
        if key is None:
            return
        hmap = self.heap_map(env, key)
        if isinstance(typ, PointerType):
            env[key] = HeapVal(f"(store {hmap.term} {addr} 0)", hmap.sort)
        elif isinstance(typ, ArrayType) and isinstance(typ.elem, PointerType):
            env[key] = HeapVal(f"(store {hmap.term} {addr} ((as const (Array Int Int)) 0))", hmap.sort)
        else:
            # Unknown contents: a fresh value, not the entry map's.
            fresh = self.builder.declare(f"{self.proc.name}_new", hmap.sort.split(" ", 2)[2][:-1], f"field {path} of a new object")
            if isinstance(typ, PrimType):
                self.add_scalar_fact(fresh, typ)
            env[key] = HeapVal(f"(store {hmap.term} {addr} {fresh})", hmap.sort)

    def as_string_literal(self, expr: Expr, env: dict[str, Value], char_ok: bool = False) -> Optional[StrLit]:
        """A string constant (CONST s = "text") used as a value."""
        if isinstance(expr, Ident) and expr.name not in env:
            cv = self.proc.consts.get(expr.name)
            if cv is not None and cv.type.kind == "string":
                return StrLit(str(cv.value), expr.pos)
            if cv is not None and cv.type.kind == "char" and char_ok:
                # A one-character string constant assigned to an array.
                return StrLit(chr(int(cv.value)), expr.pos)
        return None

    def open_array_assignment(self, stmt: Assign, value: "ArrayVal", state: State) -> Value:
        """``a := b`` with b an open array (Oberon-07, OBNC): LEN(b) must not
        exceed LEN(a) (a trap otherwise); a[0..LEN(b)-1] becomes b, the rest
        of a is unchanged."""
        target = self.eval_expr(stmt.target, state.env, state.assumptions, emit_obligations=False)
        if not isinstance(target, ArrayVal) or target.type.length is None:
            return value
        if not elem_compatible(target.type.elem, value.type.elem):
            return value
        self.add_obligation(
            "array_copy",
            stmt.pos,
            state.assumptions,
            f"(<= {value.length} {target.length})",
            label="source array fits into destination",
            description="assignment of an open array: LEN(source) <= LEN(destination)",
        )
        state.assumptions.append(f"(<= {value.length} {target.length})")
        name = self.builder.declare(f"{self.proc.name}_copy", target.type.sort, "array after open-array assignment")
        k = self.fresh_quantifier_name()
        state.assumptions.append(
            f"(forall (({k} Int)) (= (select {name} {k}) "
            f"(ite (and (<= 0 {k}) (< {k} {value.length})) (select {value.term} {k}) (select {target.term} {k}))))"
        )
        return ArrayVal(name, target.length, target.type)

    def exec_string_assignment(self, stmt: Assign, target: ArrayVal, state: State) -> None:
        """``a := "text"``: copy the characters and the 0X terminator."""
        assert isinstance(stmt.value, StrLit)
        text = stmt.value.value
        if target.type.elem.kind != "char":
            raise SemanticError("a string can only be assigned to an ARRAY OF CHAR", stmt.pos.line, stmt.pos.col)
        if target.type.length is None:
            # Open array (VAR ARRAY OF CHAR): the string and its 0X must fit.
            self.add_obligation(
                "array_copy",
                stmt.pos,
                state.assumptions,
                f"(<= {len(text) + 1} {target.length})",
                label="string fits into array",
                description=f"assignment of a {len(text)}-character string to an open ARRAY OF CHAR",
            )
            state.assumptions.append(f"(<= {len(text) + 1} {target.length})")
        elif len(text) + 1 > target.type.length:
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
        self.write_lvalue(state, stmt.target, ArrayVal(term, target.length, target.type),
                          allow_open_array=target.type.length is None)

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
        return self.join_branches(results, len(state.assumptions), "case")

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
        return self.join_branches(results, len(state.assumptions), "if")

    def join_branches(self, results: list[State], base_len: int, hint: str) -> list[State]:
        """Safety mode: join the paths leaving an IF or CASE into one state
        (exact, see merge_states), so that sequential conditionals do not
        multiply paths.  Contract mode keeps paths separate (its proofs and
        the proof handoff work per path)."""
        if not self.safety or len(results) < 2:
            return results
        keys = set(results[0].env)
        if any(set(st.env) != keys for st in results[1:]):
            return results
        if any(len(st.assumptions) < base_len for st in results):
            return results
        return [self.merge_states(results, base_len, hint)]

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
        need_variant = not is_for and contract.variant is None
        houdini = (
            self.houdini
            and self.houdini_solver is not None
            and time.monotonic() - self._houdini_start < self.HOUDINI_SECONDS
        )
        if need_variant and not houdini:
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
            if houdini:
                contract = self.houdini_contract(stmt, current, contract, need_variant)
                if need_variant and contract.variant is None:
                    self.add_unknown_obligation(
                        "termination",
                        stmt.pos,
                        "no (*@ decreases: V *) hint, and no ranking function guessed from the loop "
                        "condition was proved: termination is not checked",
                        label="loop termination",
                        description="loop terminates",
                    )
            exits.extend(self.exec_while_contract(stmt, current, contract))
        if not exits:
            return []
        return [self.merge_states(exits, base_len, "loopexit")]

    def _mark_variant_candidate(self, contract: LoopContract, count: int) -> None:
        key = getattr(contract, "candidate_key", None)
        if key is not None and len(self.obligations) > count:
            ob = self.obligations[-1]
            ob.candidate_key = key  # type: ignore[attr-defined]
            ob.candidate_keep = True  # type: ignore[attr-defined]
            ob.label += " (inferred decreases " + key[3] + ")"

    MAX_HOUDINI_STEPS = 6
    # Inference stops (later loops get no candidates) after this much time
    # per analysed procedure.
    HOUDINI_SECONDS = float(os.environ.get("OBERON_VERIFIER_HOUDINI_SECONDS", "25") or "25")
    HOUDINI_QUERY_MS = 2000
    HOUDINI_DEPTH = 2
    _houdini_depth = 0
    _houdini_start = 0.0

    def _proved_all(self, queries: list[tuple[list[str], str]]) -> list[bool]:
        """Which of the (assumptions, goal) queries are valid?  Z3 queries
        during symbolic execution, solved in parallel when possible; used
        only to choose Houdini candidates."""
        solver = self.houdini_solver
        builder = self.builder

        def one(q: tuple[list[str], str]) -> bool:
            try:
                quick = getattr(solver, "quick_valid", None)
                if quick is not None:
                    timeout = min(self.HOUDINI_QUERY_MS, getattr(solver, "timeout_ms", 0) or self.HOUDINI_QUERY_MS)
                    return quick(builder, q[0], q[1], timeout)
                return solver.check(builder, q[0], q[1]).status == "proved"
            except Exception:  # a solver error only loses a candidate
                return False

        jobs = solver_jobs()
        if len(queries) > 1 and jobs > 1 and getattr(solver, "incremental", False):
            return solver.parallel_map(one, queries, jobs)
        return [one(q) for q in queries]

    def _entry_holds(self, state: State, cands: list[Assert]) -> list[Assert]:
        queries: list[tuple[list[str], str]] = []
        kept: list[Assert] = []
        for c in cands:
            assumptions = list(state.assumptions)
            try:
                value = self.eval_expr(c.cond, state.env, assumptions, emit_obligations=False, spec=True)
                term = self.require_bool(value, c.cond, "candidate")
            except SemanticError:
                continue
            queries.append((self.relevant_facts(assumptions, term) + assumptions, term))
            kept.append(c)
        return [c for c, ok in zip(kept, self._proved_all(queries)) if ok]

    def houdini_contract(self, stmt: While, state: State, contract: LoopContract,
                         need_variant: bool) -> LoopContract:
        """Add inferred invariants (and a guessed ranking function) to the
        contract of a loop abstraction (safety mode).

        Candidates (loop_candidates) that do not hold on entry are dropped;
        then the abstract iteration is executed on trial and every candidate
        that it does not preserve is dropped, until the rest is inductive
        (Houdini).  Trial obligations are discarded; the final contract
        emits the candidate obligations again (kind ``candidate_*``), and
        verify_module analyses the procedure once more without inference if
        any of them is not proved.  A ranking function guessed from the loop
        condition is kept only when its two obligations are proved."""
        memo = self.__dict__.setdefault("_houdini_memo", {})
        where = (stmt.pos.line, stmt.pos.col)
        cands = self.loop_candidates(stmt, state, contract.body)
        variants = self.variant_candidates(stmt, state) if need_variant else []
        if where in memo:
            # The same source loop again (an inlined callee): start from the
            # result of last time; it is checked again here.
            keys, variant_key = memo[where]
            cands = [c for c in cands if c.candidate_key in keys]  # type: ignore[attr-defined]
            variants = [v for v in variants if v[1] == variant_key]
        cands = self._entry_holds(state, cands)
        base = list(contract.invariants)

        def make(variant) -> LoopContract:
            out = LoopContract(
                invariants=base + cands,
                variant=variant[0] if variant else contract.variant,
                variant_pos=stmt.pos if variant else contract.variant_pos,
                body=contract.body,
            )
            if variant:
                out.candidate_key = variant[1]  # type: ignore[attr-defined]
            return out

        for _ in range(self.MAX_HOUDINI_STEPS):
            if not cands and not variants:
                break
            trial = make(variants[0] if variants else None)
            mark = len(self.obligations)
            saved = (self._inline_spent, self.alloc_count, self.houdini)
            # Nested loops of a trial iteration infer their own invariants
            # only up to HOUDINI_DEPTH levels; deeper ones get none.  Either
            # way the final run can only have more facts (nested loops infer
            # at least as much there), so what is proved here stays provable.
            self._houdini_depth += 1
            self.houdini = self._houdini_depth < self.HOUDINI_DEPTH
            try:
                self.exec_while_contract(stmt, state.clone(), trial)
            finally:
                trial_obs = self.obligations[mark:]
                del self.obligations[mark:]
                self._inline_spent, self.alloc_count, self.houdini = saved
                self._houdini_depth -= 1
            bad_inv: set = set()
            bad_variant = False
            checked = [
                ob for ob in trial_obs
                if getattr(ob, "candidate_key", None) is not None and ob.kind != "candidate_entry"
            ]
            verdicts = self._proved_all([(ob.assumptions, ob.goal) for ob in checked])
            for ob, ok in zip(checked, verdicts):
                if ok:
                    continue
                if getattr(ob, "candidate_keep", False):
                    bad_variant = True
                else:
                    bad_inv.add(ob.candidate_key)  # type: ignore[attr-defined]
            if bad_inv:
                cands = [c for c in cands if c.candidate_key not in bad_inv]  # type: ignore[attr-defined]
                continue
            if bad_variant and variants:
                variants.pop(0)
                continue
            break
        else:
            cands, variants = [], []
        memo[where] = (
            {c.candidate_key for c in cands},  # type: ignore[attr-defined]
            variants[0][1] if variants else None,
        )
        # The remaining candidates hold on entry (checked above) and the
        # trial proved them preserved.  The final iteration differs from the
        # trial only by more assumptions (nested loops infer their own
        # invariants), so the proofs carry over: no obligations again.
        proved: list[Assert] = []
        for c in cands:
            a = Assert(c.cond, None, c.pos, tag="loop invariant")
            a.candidate_key = c.candidate_key  # type: ignore[attr-defined]
            a.houdini_proved = True  # type: ignore[attr-defined]
            proved.append(a)
        cands = proved
        return make(variants[0] if variants else None)

    def variant_candidates(self, stmt: While, state: State) -> list[tuple[Expr, tuple]]:
        """A ranking function guessed from the loop condition (as in --pure),
        for a loop without ``decreases`` in safety mode.  Its obligations
        are Houdini candidates: if one is not proved the guess is dropped and
        termination is UNKNOWN as before; if all are proved they are
        reported (termination PROVED)."""
        from .pure import ranking_candidates

        written = self.modified_vars_in_statements(stmt.body)
        try:
            texts = ranking_candidates(stmt.cond, written=written)
        except TypeError:  # a side the printer does not handle (NIL, ...)
            texts = []
        out: list[tuple[Expr, tuple]] = []
        if not self.bitvec:
            for v, f, end in self._pointer_walks(stmt):
                expr = CallExpr(Ident("ListLen", stmt.pos), [Ident(v, stmt.pos), end, Ident(f, stmt.pos)], stmt.pos)
                out.append((expr, (stmt.pos.line, stmt.pos.col, "variant", f"ListLen({v}, {expr_key(end)}, {f})")))
        for text in texts[:3]:
            key = (stmt.pos.line, stmt.pos.col, "variant", text)
            try:
                expr = Parser.parse_spec_expression(text, stmt.pos.line)
                value = self.eval_expr(expr, state.env, list(state.assumptions), emit_obligations=False)
            except (SemanticError, ParseError):
                continue
            if isinstance(value, ScalarVal) and getattr(value.type, "kind", None) == "int":
                out.append((expr, key))
        return out

    def loop_candidates(self, stmt: While, state: State, body: list[Stmt]) -> list[Assert]:
        """Candidate invariants for a loop abstracted in safety mode (see
        houdini_contract): ``v # NIL`` for modified local pointers, ``v >= 0``
        for modified local INTEGERs, ``Reach(v, e, f)`` for a list walk
        ``v := v.f`` (e is NIL or the other side of ``v # e`` in the loop
        condition), and the module's global invariants (when no local name
        shadows a global)."""
        modified = self.modified_vars_in_statements(body)
        local_names = set(self.proc.locals) | set(self.proc.param_names)
        out: list[Assert] = []

        def add(expr: Expr, key: tuple) -> None:
            full = (stmt.pos.line, stmt.pos.col) + key
            a = Assert(expr, None, stmt.pos, tag="loop invariant")
            a.candidate_key = full  # type: ignore[attr-defined]
            out.append(a)

        for name in sorted(modified):
            if name not in local_names:
                continue
            value = state.env.get(name)
            if not isinstance(value, ScalarVal):
                continue
            if isinstance(value.type, PointerType):
                add(BinOp("#", Ident(name, stmt.pos), NilLit(stmt.pos), stmt.pos), ("nonnil", name))
            elif getattr(value.type, "kind", None) == "int":
                add(BinOp(">=", Ident(name, stmt.pos), IntLit(0, stmt.pos), stmt.pos), ("nonneg", name))
        for name in sorted(modified):
            # Ownership ghost fields: ``v.owner # NIL`` and ``v.owner = X``
            # for an unmodified local/parameter X of the owner type.
            value = state.env.get(name)
            if name not in local_names or not isinstance(value, ScalarVal) or not isinstance(value.type, PointerType):
                continue
            for g in self.module.ghost_owners:
                if value.type.target is None or not value.type.target.extends(g.record):
                    continue
                own = Field(Ident(name, stmt.pos), g.field, stmt.pos)
                nonnil = BinOp("#", Ident(name, stmt.pos), NilLit(stmt.pos), stmt.pos)
                add(BinOp("&", nonnil, BinOp("#", own, NilLit(stmt.pos), stmt.pos), stmt.pos), ("owned", name, g.field))
                for x in sorted(local_names - modified):
                    xv = state.env.get(x)
                    if isinstance(xv, ScalarVal) and isinstance(xv.type, PointerType) and xv.type.target is g.owner.target:
                        add(BinOp("&", nonnil, BinOp("=", own, Ident(x, stmt.pos), stmt.pos), stmt.pos),
                            ("owner", name, g.field, x))
        if self.module.object_invariants and self._object_invariants_apply() and not self.bitvec and any(
            k in modified for k in self.heap_keys()
        ):
            # The loop writes the heap: its havoc loses the object
            # invariants assumed at entry; propose them again.
            for idx in range(len(self.module.object_invariants)):
                add(ObjInvAll(stmt.pos, idx), ("objinv", idx))
        if not self.bitvec:
            for v, f, end in self._pointer_walks(stmt):
                reach = CallExpr(Ident("Reach", stmt.pos), [Ident(v, stmt.pos), end, Ident(f, stmt.pos)], stmt.pos)
                add(reach, ("reach", v, f, expr_key(end)))
        if self.module.global_invariants:
            shadow = (local_names | set(self.proc.outer) | set(self.proc.consts)) & (
                set(self.module.globals) | set(self.module.constants)
            )
            shadow -= {k for k in self.proc.consts if self.proc.consts.get(k) is self.module.constants.get(k)}
            touches = bool(modified & set(self.module.globals)) or any(k in modified for k in self.heap_keys())
            if not shadow and touches:
                for idx, inv in enumerate(self.module.global_invariants):
                    add(inv, ("global", idx))
        return out

    def _pointer_walks(self, stmt: While) -> list[tuple[str, str, Expr]]:
        """``(v, f, end)`` for each list walk ``v := v.f`` in the loop body,
        where v is a local pointer; *end* is NIL and every X of a conjunct
        ``v # X`` of the loop condition."""
        if "Reach" in self.module.procs:
            return []
        local_names = set(self.proc.locals) | set(self.proc.param_names)
        walks: list[tuple[str, str]] = []
        for st in iter_statements(stmt.body):
            if (
                isinstance(st, Assign)
                and isinstance(st.target, Ident)
                and st.target.name in local_names
                and isinstance(st.value, Field)
            ):
                base = st.value.base
                if isinstance(base, Deref):
                    base = base.base
                if isinstance(base, Ident) and base.name == st.target.name:
                    walks.append((st.target.name, st.value.name))
        out: list[tuple[str, str, Expr]] = []
        conjuncts: list[Expr] = []
        todo = [stmt.cond]
        while todo:
            e = todo.pop()
            if isinstance(e, BinOp) and e.op == "&":
                todo += [e.left, e.right]
            else:
                conjuncts.append(e)
        for v, f in dict.fromkeys(walks):
            ends: list[Expr] = [NilLit(stmt.pos)]
            for c in conjuncts:
                if isinstance(c, BinOp) and c.op == "#":
                    if isinstance(c.left, Ident) and c.left.name == v and not isinstance(c.right, NilLit):
                        ends.append(c.right)
                    elif isinstance(c.right, Ident) and c.right.name == v and not isinstance(c.left, NilLit):
                        ends.append(c.left)
            ends += self._object_invariant_ends(f, local_names)
            for end in ends:
                out.append((v, f, end))
        return out

    def _object_invariant_ends(self, f: str, local_names: set[str]) -> list[Expr]:
        """Ends E[self := x] of ``Reach(_, E, f)`` in object invariants, for
        parameters and locals x of the invariant's pointer type (a walk over
        a text's pieces ends at T.trailer)."""
        import copy

        from .scopes import rename_expr

        out: list[Expr] = []
        for oi in self.module.object_invariants:
            reaches: list[Expr] = []
            todo: list = [oi.expr]
            while todo:
                e = todo.pop()
                if isinstance(e, CallExpr) and isinstance(e.callee, Ident) and e.callee.name == "Reach":
                    if len(e.args) == 3 and isinstance(e.args[2], Ident) and e.args[2].name == f:
                        reaches.append(e.args[1])
                for attr in ("left", "right", "operand", "base", "args", "body"):
                    sub = getattr(e, attr, None)
                    if isinstance(sub, list):
                        todo.extend(x for x in sub if hasattr(x, "pos"))
                    elif sub is not None and hasattr(sub, "pos"):
                        todo.append(sub)
            if not reaches:
                continue
            for name in sorted(local_names):
                info = self.proc.locals.get(name)
                typ = info.type if info is not None else next(
                    (p.type for p in self.proc.params if p.name == name), None
                )
                if isinstance(typ, PointerType) and typ.target is oi.ptype.target:
                    for end in reaches:
                        e2 = copy.deepcopy(end)
                        rename_expr(e2, {"self": name})
                        out.append(e2)
        return out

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
        note_list_copy(first.assumptions, assumptions, base_len)
        assumptions.append(smt_or(disjuncts))
        return State(env, assumptions)

    def fresh_like(self, value: Value, hint: str, origin: str) -> Value:
        if isinstance(value, HeapVal):
            return HeapVal(self.builder.declare(hint, value.sort, origin), value.sort)
        if isinstance(value, ScalarVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            return ScalarVal(name, value.type)
        if isinstance(value, MemVal):
            return MemVal(self.builder.declare(hint, "(Array Int Int)", origin))
        if isinstance(value, ArrayVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            return ArrayVal(name, value.length, value.type)
        if isinstance(value, RecArrayVal):
            return RecArrayVal(
                {k: self.fresh_like(v, f"{hint}_{k}", f"{origin}[].{k}") for k, v in value.fields.items()},
                value.length,
                value.type,
            )
        if isinstance(value, RecordVal):
            return RecordVal(
                {
                    fld.name: self.fresh_like(value.fields[fld.name], f"{hint}_{fld.name}", f"{origin}.{fld.name}")
                    for fld in value.type.all_fields()
                },
                value.type,
                value.inexact,
            )
        raise SemanticError("unsupported value in a join")

    def exec_while_contract(self, stmt: While, state: State, contract: LoopContract) -> list[State]:
        invariants, body_rest = contract.invariants, contract.body
        # --pure: no inferred ranking function was proved (reported once per
        # loop, not once per path reaching it).
        reported = self.__dict__.setdefault("_pure_termination", set())
        if (
            contract.variant is None
            and stmt.loop_annotation is not None
            and getattr(stmt.loop_annotation, "pure_no_variant", False)
            and (stmt.pos.line, stmt.pos.col) not in reported
        ):
            reported.add((stmt.pos.line, stmt.pos.col))
            self.add_unknown_obligation(
                "termination",
                stmt.pos,
                "--pure: no ranking function found (tried simple candidates from the loop condition)",
                label="loop termination",
                description="loop terminates",
            )

        # (1) Entry: the invariant must hold before the first iteration.
        for inv in invariants:
            if getattr(inv, "houdini_proved", False):
                continue  # inferred and already proved (houdini_contract)
            value = self.eval_expr(
                inv.cond, state.env, state.assumptions, emit_obligations=False, spec=True,
                old_env=self.old_env if getattr(inv, "ghost", False) else None,
            )
            term = self.require_bool(value, inv.cond, "loop invariant")
            key = getattr(inv, "candidate_key", None)
            count = len(self.obligations)
            self.add_obligation(
                "loop_entry" if key is None else "candidate_entry",
                inv.pos,
                state.assumptions,
                term,
                role=Role.LOOP_INVARIANT.value,
                label="loop invariant entry" if key is None else f"inferred loop invariant entry {key}",
                description="loop invariant holds before entering the loop",
            )
            if key is not None and len(self.obligations) > count:
                self.obligations[-1].candidate_key = key  # type: ignore[attr-defined]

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
            count = len(self.obligations)
            self.add_obligation(
                "loop_variant",
                contract.variant_pos or stmt.pos,
                body_state.assumptions,
                f"(>= {variant_head_term} 0)",
                role=Role.LOOP_VARIANT.value,
                label="loop variant non-negative",
                description="loop variant (decreases) is non-negative when the body is entered",
            )
            self._mark_variant_candidate(contract, count)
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
                if getattr(inv, "houdini_proved", False):
                    continue
                value = self.eval_expr(
                inv.cond, final.env, final.assumptions, emit_obligations=False, spec=True,
                old_env=self.old_env if getattr(inv, "ghost", False) else None,
            )
                term = self.require_bool(value, inv.cond, "loop invariant")
                key = getattr(inv, "candidate_key", None)
                count = len(self.obligations)
                self.add_obligation(
                    "loop_preservation" if key is None else "candidate_preservation",
                    inv.pos,
                    final.assumptions,
                    term,
                    role=Role.LOOP_INVARIANT.value,
                    label="loop invariant preservation" if key is None else f"inferred loop invariant preservation {key}",
                    description="loop invariant is preserved by one iteration",
                )
                if key is not None and len(self.obligations) > count:
                    self.obligations[-1].candidate_key = key  # type: ignore[attr-defined]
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
                count = len(self.obligations)
                self.add_obligation(
                    "loop_variant",
                    contract.variant_pos or stmt.pos,
                    final.assumptions,
                    f"(< {variant_final_term} {variant_head_term})",
                    role=Role.LOOP_VARIANT.value,
                    label="loop variant decreases",
                    description="loop variant strictly decreases on each iteration",
                )
                self._mark_variant_candidate(contract, count)

        # (4) Exit: the code following the loop sees the invariant and !condition.
        return [exit_state]

    def havoc_value(self, value: Value, hint: str, origin: str) -> Value:
        if isinstance(value, HeapVal):
            return HeapVal(self.builder.declare(hint, value.sort, origin), value.sort)
        if isinstance(value, ScalarVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            if isinstance(value.type, (PointerType, ProcType)):
                self.type_facts.append((name, f"(>= {name} 0)"))
            else:
                self.add_scalar_fact(name, value.type)
            return ScalarVal(name, value.type)
        if isinstance(value, MemVal):
            name = self.builder.declare(hint, "(Array Int Int)", origin)
            return MemVal(name)
        if isinstance(value, ArrayVal):
            name = self.builder.declare(hint, value.type.sort, origin)
            return ArrayVal(name, value.length, value.type)
        if isinstance(value, RecArrayVal):
            return RecArrayVal(
                {k: self.havoc_value(v, f"{hint}_{k}", f"{origin}[].{k}") for k, v in value.fields.items()},
                value.length,
                value.type,
            )
        if isinstance(value, RecordVal):
            fields: dict[str, Value] = {}
            for fld in value.type.all_fields():
                fields[fld.name] = self.havoc_value(
                    value.fields[fld.name],
                    f"{hint}_{fld.name}",
                    f"{origin}.{fld.name}",
                )
            return RecordVal(fields, value.type, value.inexact)
        raise SemanticError("unsupported value in loop havoc")

    def modified_vars_in_statements(self, stmts: list[Stmt]) -> set[str]:
        """Variables (and heap maps) that executing *stmts* may change."""
        modified: set[str] = set()
        heap = self.heap_keys()

        def write(target: Expr) -> None:
            if designator_on_heap(self.module, self.proc, target):
                modified.update(heap)
                return
            root = root_ident(target)
            if root is not None:
                modified.add(root.name)

        def indirect(callee_expr: Expr, args: list[Expr]) -> bool:
            """A call through a procedure variable or field: the effects
            assumed by exec_indirect_call."""
            if isinstance(callee_expr, Ident) and callee_expr.name in self.module.procs:
                return False
            if self.system_callee_name(callee_expr) is not None:
                return False
            if isinstance(callee_expr, Field) and isinstance(callee_expr.base, Ident) and \
                    f"{callee_expr.base.name}.{callee_expr.name}" in self.module.procs:
                return False
            ptype = designator_type(self.module, self.proc, callee_expr)
            if not isinstance(ptype, ProcType):
                return False
            globals_, _heap, memory = self._escaping_effects()
            modified.update(globals_)
            modified.update(self.module.imported_vars)
            modified.update(heap)
            if memory:
                modified.add(MEMORY_VAR)
            for formal, arg in zip(ptype.params, args):
                if formal.by_var:
                    write(arg)
            return True

        def walk(body: list[Stmt]) -> None:
            for stmt in body:
                if isinstance(stmt, Assign):
                    write(stmt.target)
                elif isinstance(stmt, CallStmt):
                    if (
                        isinstance(stmt.callee, Ident)
                        and is_builtin_procedure(stmt.callee.name, self.module.procs)
                    ):
                        name = stmt.callee.name
                        for target in (stmt.args[:2] if name == "UNPK" else stmt.args[:1]):
                            write(target)
                        if name == "NEW":
                            modified.update(heap)
                        continue
                    system_name = self.system_callee_name(stmt.callee)
                    if system_name is not None:
                        if system_name in {"PUT", "MOVE", "COPY"}:
                            modified.add(MEMORY_VAR)
                        if system_name == "GET" and len(stmt.args) >= 2:
                            write(stmt.args[1])
                        continue
                    if isinstance(stmt.callee, Ident) and stmt.callee.name in self.module.invariant_procs:
                        continue
                    if indirect(stmt.callee, stmt.args):
                        continue
                    callee = self.resolve_callee(stmt.callee)
                    if callee.is_imported:
                        modified.update(self.module.imported_vars)
                        modified.update(heap)
                        if callee.opaque:
                            for arg in stmt.args:
                                if root_ident(arg) is not None:
                                    write(arg)
                            continue
                    modified.update(callee.modified_globals)
                    if callee.writes_memory:
                        modified.add(MEMORY_VAR)
                    if callee.writes_heap:
                        modified.update(heap)
                    for formal, arg in zip(callee.params, stmt.args):
                        if formal.by_var:
                            write(arg)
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
                # Function calls in expressions of the loop.
            for stmt in body:
                pass

        walk(stmts)
        # Function procedures called in expressions may have effects too.
        from .scopes import visit_stmt_exprs

        def on_expr(node) -> None:
            if isinstance(node, CallExpr) and not (isinstance(node.callee, Ident) and node.callee.name in self.module.procs):
                indirect(node.callee, node.args)
                return
            if isinstance(node, CallExpr) and isinstance(node.callee, Ident):
                callee = self.module.procs.get(node.callee.name)
                if callee is None:
                    return
                if callee.is_imported:
                    modified.update(self.module.imported_vars)
                    modified.update(heap)
                modified.update(callee.modified_globals)
                if callee.writes_memory:
                    modified.add(MEMORY_VAR)
                if callee.writes_heap:
                    modified.update(heap)
                for formal, arg in zip(callee.params, node.args):
                    if formal.by_var:
                        write(arg)

        visit_stmt_exprs(stmts, on_expr)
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
        if isinstance(expected, ProcType):
            return isinstance(value, ScalarVal) and (
                value.type is NIL_TYPE
                or (isinstance(value.type, ProcType) and proc_signature_matches(expected, value.type))
            )
        if isinstance(expected, PointerType):
            return (
                isinstance(value, ScalarVal)
                and isinstance(value.type, PointerType)
                and pointer_accepts(expected, value.type)
            )
        if isinstance(expected, PrimType):
            return (
                isinstance(value, ScalarVal)
                and not isinstance(value.type, PointerType)
                and value.type.kind == expected.kind
            )
        if isinstance(expected, ArrayType):
            if not isinstance(value, ARRAY_VALUES):
                return False
            if not elem_compatible(expected.elem, value.type.elem):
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

    # Terms longer than this are named after a write (see _compact_after_write).
    COMPACT_TERM_CHARS = 600

    def write_lvalue(self, state: State, target: Expr, value: Value, *, allow_open_array: bool = False) -> None:
        self._write_lvalue_impl(state, target, value, allow_open_array=allow_open_array)
        self._compact_after_write(state, target)

    def _compact_after_write(self, state: State, target: Expr) -> None:
        """Name large state terms after a write.

        A write into a component of a heap object or array rebuilds the
        container term around the old one, e.g. ``(store H p (store (select H
        p) i v))``: the old term occurs twice, so a sequence of such writes
        doubles the term each time (Stars ``Restore``: 24 writes to
        ``F.s[k].f``).  A long term is replaced by a fresh constant ``c``
        with the path assumption ``(= c term)``.  This is an exact
        abbreviation (``c`` is defined by the equation), so no behaviour is
        lost; it only keeps later terms linear in the number of writes."""
        keys: list[str] = []
        root = root_ident(target)
        if root is not None and root.name in state.env:
            keys.append(root.name)
        keys.extend(k for k in self.layout.maps if k in state.env)
        for key in keys:
            value = state.env[key]
            named = self._name_large(value, state.assumptions, f"{self.proc.name}_{key}_w")
            if named is not value:
                state.env[key] = named

    def _name_large(self, value: Value, assumptions: list[str], hint: str) -> Value:
        limit = self.COMPACT_TERM_CHARS
        if isinstance(value, HeapVal):
            if len(value.term) <= limit:
                return value
            name = self.builder.declare(hint, value.sort, "abbreviation of a heap map")
            assumptions.append(f"(= {name} {value.term})")
            return HeapVal(name, value.sort)
        if isinstance(value, ArrayVal):
            if len(value.term) <= limit:
                return value
            name = self.builder.declare(hint, value.type.sort, "abbreviation of an array")
            assumptions.append(f"(= {name} {value.term})")
            return ArrayVal(name, value.length, value.type)
        if isinstance(value, RecordVal):
            fields = {k: self._name_large(v, assumptions, f"{hint}_{k}") for k, v in value.fields.items()}
            if all(fields[k] is value.fields[k] for k in fields):
                return value
            return RecordVal(fields, value.type, value.inexact)
        if isinstance(value, RecArrayVal):
            fields = {k: self._name_large(v, assumptions, f"{hint}_{k}") for k, v in value.fields.items()}
            if all(fields[k] is value.fields[k] for k in fields):
                return value
            return RecArrayVal(fields, value.length, value.type)
        return value

    def _write_lvalue_impl(self, state: State, target: Expr, value: Value, *, allow_open_array: bool = False) -> None:
        if isinstance(target, Ident):
            name = target.name
            if name not in state.env:
                raise SemanticError(f"cannot assign to {name!r}: not a variable", target.pos.line, target.pos.col)
            current = state.env[name]
            expected = value_type(current)
            if (
                isinstance(current, ARRAY_VALUES)
                and current.type.length is None
                and isinstance(value, ARRAY_VALUES)
                and not allow_open_array
            ):
                raise SemanticError(
                    "assignment to a whole open array is not supported in the Phase-1 prototype",
                    target.pos.line,
                    target.pos.col,
                )
            self.require_value(expected, value, target, f"assignment to {name}")
            if isinstance(expected, PointerType) and isinstance(value, ScalarVal):
                value = ScalarVal(value.term, expected)  # keep the static type (NIL, extensions)
            if isinstance(current, RecordVal) and isinstance(value, RecordVal) and value.inexact != current.inexact:
                # Whether the dynamic type is known belongs to the variable.
                value = RecordVal(value.fields, value.type, current.inexact)
            state.env[name] = value
            return
        if isinstance(target, (Deref, TypeGuard)) or (
            isinstance(target, CallExpr) and len(target.args) == 1 and isinstance(target.args[0], Ident)
            and self.is_guard_call(target, state.env)
        ):
            if isinstance(target, Deref):
                addr, ptype = self.eval_pointer_base(target.base, state.env, state.assumptions, True)
                if not isinstance(value, RecordVal) or not value.type is ptype.target:
                    raise SemanticError("assignment to p^ needs a record of the same type", target.pos.line, target.pos.col)
                ghosts = {(id(g.record), g.field) for g in self.module.ghost_owners}
                for fld in ptype.target.all_fields():  # type: ignore[union-attr]
                    if (id(declaring_record(ptype.target, fld.name)), fld.name) in ghosts:
                        continue  # a ghost field is not copied by p^ := r
                    self.heap_store_field(state.env, ptype.target, fld.name, addr, value.fields[fld.name], target.pos)  # type: ignore[arg-type]
                return
            guard_base = target.base if isinstance(target, TypeGuard) else target.callee
            guard_name = target.type_name if isinstance(target, TypeGuard) else target.args[0].name  # type: ignore[union-attr]
            gtarget = self.proc.types.get(guard_name) or self.module.types.get(guard_name)
            if isinstance(gtarget, RecordType) and isinstance(value, RecordVal):
                # r(T).f := x on a VAR record parameter: the guard is checked
                # (eval_type_guard), the record keeps its dynamic type.
                base_rec = self.eval_expr(guard_base, state.env, state.assumptions, emit_obligations=False)
                dyn = self.record_dynamic_type(base_rec, gtarget, target.pos)
                if not dyn.extends(gtarget):
                    # The guard traps on this path (checked where the
                    # guarded designator was evaluated); nothing is written.
                    self.add_obligation("type_guard", target.pos, state.assumptions, "false", label="type guard",
                                        description=f"dynamic type {dyn.name} of the VAR parameter extends {gtarget.name}")
                    return
                self.write_lvalue(state, guard_base, value, allow_open_array=allow_open_array)
                return
            raise SemanticError("assignment to a type-guarded designator is not supported", target.pos.line, target.pos.col)
        if isinstance(target, Field):
            base_val = self.eval_expr(target.base, state.env, state.assumptions, emit_obligations=True)
            if isinstance(base_val, ScalarVal) and isinstance(base_val.type, PointerType):
                rec = base_val.type.target
                if rec is None:
                    raise SemanticError("field selection on NIL", target.pos.line, target.pos.col)
                self.nil_check(base_val.term, target.base.pos, state.assumptions, True)
                decl = declaring_record(rec, target.name)
                if decl is None:
                    raise SemanticError(f"record {rec.name} has no field {target.name!r}", target.pos.line, target.pos.col)
                fld = decl.field(target.name)
                assert fld is not None
                self.require_value(fld.type, value, target, f"assignment to field {target.name}")
                self.heap_store_field(state.env, rec, target.name, base_val.term, value, target.pos)
                if self.module.ghost_owners and isinstance(value, ScalarVal):
                    self._ghost_claims(state.env, state.assumptions, decl, target.name, base_val.term, value.term)
                return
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
            if isinstance(fld.type, PointerType) and isinstance(value, ScalarVal):
                value = ScalarVal(value.term, fld.type)  # keep the static type
            new_fields = dict(base_val.fields)
            new_fields[target.name] = value
            self.write_lvalue(
                state,
                target.base,
                RecordVal(new_fields, base_val.type, base_val.inexact),
                allow_open_array=allow_open_array,
            )
            return
        if isinstance(target, Index):
            arr_val = self.eval_expr(target.base, state.env, state.assumptions, emit_obligations=True)
            if not isinstance(arr_val, ARRAY_VALUES):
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
            if isinstance(value, ScalarVal) and isinstance(arr_val.type.elem, PointerType):
                value = ScalarVal(value.term, arr_val.type.elem)
            new_arr = self.update_element(arr_val, idx_term, value)
            self.write_lvalue(state, target.base, new_arr, allow_open_array=True)
            return
        raise SemanticError("invalid assignment target", target.pos.line, target.pos.col)

    # -- calls -------------------------------------------------------------
    def _var_actual_chain(self, expr: Expr) -> tuple[str, list[str]]:
        """Root variable and selector path of a VAR actual; "[]" stands for
        any array element.  A location inside a heap object has root "$heap"
        (any two heap locations may alias)."""
        if designator_on_heap(self.module, self.proc, expr):
            return "$heap", []
        chain: list[str] = []
        current = expr
        while isinstance(current, (Field, Index, TypeGuard)):
            if isinstance(current, Index):
                chain.append("[]")
            elif isinstance(current, Field):
                chain.append(current.name)
            current = current.base
        if not isinstance(current, Ident):
            raise SemanticError("a VAR argument must be a variable designator", expr.pos.line, expr.pos.col)
        chain.reverse()
        return current.name, chain

    def freeze_designator(self, expr: Expr, env: dict[str, Value], assumptions: list[str]) -> Expr:
        """Fix the location of a VAR actual: indices and pointers on its path
        are evaluated once, before the call."""
        if isinstance(expr, Ident) or isinstance(expr, FrozenExpr):
            return expr
        if isinstance(expr, Field):
            base = self.freeze_designator(expr.base, env, assumptions)
            value = self.eval_expr(base, env, assumptions, emit_obligations=False)
            if isinstance(value, ScalarVal) and isinstance(value.type, PointerType):
                base = FrozenExpr(value, expr.base.pos)
            return Field(base, expr.name, expr.pos)
        if isinstance(expr, Index):
            base = self.freeze_designator(expr.base, env, assumptions)
            idx = self.eval_expr(expr.index, env, assumptions, emit_obligations=False)
            return Index(base, FrozenExpr(idx, expr.index.pos), expr.pos)
        if isinstance(expr, Deref):
            value = self.eval_expr(expr.base, env, assumptions, emit_obligations=False)
            return Deref(FrozenExpr(value, expr.base.pos), expr.pos)
        if isinstance(expr, TypeGuard):
            return TypeGuard(self.freeze_designator(expr.base, env, assumptions), expr.type_name, expr.pos)
        return expr

    @staticmethod
    def _chains_alias(root_a: str, chain_a: list[str], root_b: str, chain_b: list[str]) -> bool:
        if root_a != root_b:
            return False
        for a, b in zip(chain_a, chain_b):
            if a != b and a != "[]" and b != "[]":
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
        if name in {"ADDRESS", "BYTE", "LONGINT"}:
            return INT
        if name in {"REAL", "LONGREAL"}:
            return REAL
        if name == "SET":
            return SET
        if name == "CHAR":
            return CHAR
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
        real_in = isinstance(value, ScalarVal) and getattr(value.type, "kind", "") == "real"
        if isinstance(target, PrimType) and target.kind == "real":
            if isinstance(value, ScalarVal) and value.type.kind in {"real", "int", "set"}:
                # A reinterpretation of the bits: not interpreted.
                return self.opaque_real("SYSTEM.VAL(REAL, ...)")
            raise SemanticError("SYSTEM.VAL(REAL, ...) requires a scalar argument", pos.line, pos.col)
        if real_in and isinstance(target, PrimType) and target.kind in {"int", "set"}:
            # The bit pattern of a REAL: an arbitrary value of the target
            # type, tied to the REAL abstraction (UNKNOWN, never FAIL).
            name = self.builder.declare(f"{self.proc.name}_realbits", target.sort, "SYSTEM.VAL of a REAL")
            self._tie_to_real_abstraction(name)
            if target.kind == "int" and self.check_overflow:
                self.type_facts.append((name, self.int_range(name)))
            return ScalarVal(name, target)
        if isinstance(target, PrimType) and target.kind == "set":
            if isinstance(value, ScalarVal) and value.type.kind == "set":
                return value
            if isinstance(value, ScalarVal) and value.type.kind in {"int", "char"}:
                return ScalarVal(f"((_ int2bv {SET_BITS}) {value.term})", SET)
        if isinstance(target, PrimType) and target.kind == "int":
            if isinstance(value, ScalarVal) and value.type.kind == "int":
                return value
            if isinstance(value, ScalarVal) and value.type.kind == "set":
                return ScalarVal(self.set_to_int(value.term), INT)
            if isinstance(value, ScalarVal) and value.type.kind == "char":
                return ScalarVal(value.term, INT)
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
            return resolve_proc_name(self.module, callee.name, callee.pos)
        raise SemanticError(
            "method calls and imported procedure calls are not supported in the Phase-1 prototype",
            callee.pos.line,
            callee.pos.col,
        )

    def exec_imported_call(
        self,
        callee: ProcInfo,
        args: list[Expr],
        env: dict[str, Value],
        assumptions: list[str],
        call_pos: Pos,
    ) -> Optional[Value]:
        """Call of a procedure of an imported module (no body available).

        A stub contract is checked (requires) and assumed (ensures).  Without
        a contract the call is an abstraction: an abstraction selector guards
        the rest of the path, so checks that depend on it are at most UNKNOWN.
        The call may change its VAR arguments, every variable of imported
        modules and every heap field declared in an imported module (an
        imported module cannot name the record types of this module)."""
        state = State(env, assumptions)
        if callee.opaque:
            selector = self.new_abstraction(
                f"call of {callee.name} at line {call_pos.line} (no stub: signature and effects unknown)"
            )
            for arg in args:
                if isinstance(arg, StrLit):
                    continue
                value = self.eval_expr(arg, env, assumptions, emit_obligations=True)
                root = root_ident(arg)
                if root is None or root.name not in env or root.name in self.module.imported_vars:
                    continue
                # Every variable argument may be a VAR parameter.
                fresh = self.havoc_value(value, f"{self.proc.name}_post_{callee.name}", f"{root.name} (after {callee.name})")
                self.write_lvalue(state, arg, fresh, allow_open_array=True)
            assumptions.append(selector)
            self._havoc_imported_state(env, callee)
            return None
        if len(args) != len(callee.params):
            raise SemanticError(
                f"procedure {callee.name!r} expects {len(callee.params)} argument(s), got {len(args)}",
                call_pos.line,
                call_pos.col,
            )
        actual_values: list[Value] = []
        for formal, arg in zip(callee.params, args):
            value = self.eval_arg(arg, formal.type, env, assumptions)
            if not self.formal_accepts(formal, value):
                raise SemanticError(
                    f"argument for {formal.name!r} of {callee.name!r}: expected {describe_type(formal.type)}, "
                    f"got {describe_type(value_type(value))}",
                    arg.pos.line,
                    arg.pos.col,
                )
            if formal.by_var and root_ident(arg) is None:
                raise SemanticError("a VAR argument must be a variable designator", arg.pos.line, arg.pos.col)
            actual_values.append(value)
        args = [
            self.freeze_designator(arg, env, assumptions) if formal.by_var else arg
            for formal, arg in zip(callee.params, args)
        ]
        pre_env: dict[str, Value] = dict(self.globals_with_memory(env))
        for formal, value in zip(callee.params, actual_values):
            pre_env[formal.name] = value
        for idx, req in enumerate(callee.contract.requires, 1):
            value = self.eval_expr(req, pre_env, assumptions, emit_obligations=False, spec=True, consts=callee.consts)
            term = self.require_bool(value, req, f"precondition #{idx} of {callee.name}")
            self.add_obligation(
                "precondition",
                call_pos,
                assumptions,
                term,
                label=f"precondition #{idx} of {callee.name}",
                description=f"call of imported {callee.name}: requires clause #{idx}",
            )
        has_contract = bool(callee.contract.requires or callee.contract.ensures)
        if not has_contract:
            assumptions.append(
                self.new_abstraction(f"call of {callee.name} at line {call_pos.line} (stub without contract)")
            )
        self._havoc_imported_state(env, callee)
        post_env: dict[str, Value] = {}
        for formal, arg, value in zip(callee.params, args, actual_values):
            if not formal.by_var:
                post_env[formal.name] = value
                continue
            length = value.length if isinstance(value, ARRAY_VALUES) else None
            fresh = self.fresh_value(
                value_type(value),
                f"{self.proc.name}_{formal.name}_post_{callee.name}",
                f"{formal.name} (after {callee.name})",
                length_override=length,
            )
            for term, ptype in self.pointer_leaves(fresh):
                assumptions.extend(self.pointer_facts(term, ptype, env))
            self.write_lvalue(state, arg, fresh, allow_open_array=True)
            post_env[formal.name] = fresh
        result: Optional[Value] = None
        if callee.return_type is not None:
            result = self.fresh_value(
                callee.return_type, f"{self.proc.name}_{callee.name}_result", f"result of {callee.name}"
            )
            for term, ptype in self.pointer_leaves(result):
                assumptions.extend(self.pointer_facts(term, ptype, env))
        if callee.contract.ensures:
            full_post = dict(self.globals_with_memory(env))
            full_post.update(post_env)
            for ens in callee.contract.ensures:
                value = self.eval_expr(
                    ens, full_post, assumptions, emit_obligations=False, old_env=pre_env,
                    result_value=result, spec=True, consts=callee.consts,
                )
                assumptions.append(self.require_bool(value, ens, f"ensures of {callee.name}"))
        return result

    # -- procedure values ----------------------------------------------------
    def proc_value(self, name: str, pos: Pos) -> ScalarVal:
        """The procedure *name* used as a value (assigned or passed)."""
        callee = self.module.procs[name]
        if callee.parent is not None:
            raise SemanticError(
                f"local procedure {callee.source_name or name} cannot be used as a value (Oberon-07)",
                pos.line,
                pos.col,
            )
        if callee.is_module_body or name in self.module.invariant_procs:
            raise SemanticError(f"{name} cannot be used as a value", pos.line, pos.col)
        ids = getattr(self.module, "_proc_value_ids", None)
        if ids is None:
            ids = {n: k + 1 for k, n in enumerate(sorted(self.module.procs))}
            sigs: dict[str, ProcType] = {}
            self.module._proc_value_ids = ids  # type: ignore[attr-defined]
            self.module._proc_value_sigs = sigs  # type: ignore[attr-defined]
        sigs = self.module._proc_value_sigs  # type: ignore[attr-defined]
        if name not in sigs:
            sigs[name] = ProcType(f"PROCEDURE {name}", callee.params, callee.return_type, None, proc=callee)
        return ScalarVal(str(ids[name]), sigs[name])  # type: ignore[arg-type]

    def callee_proc_type(self, callee: Expr, env: dict[str, Value]) -> Optional[ProcType]:
        """The procedure type of a call through a procedure variable, or None
        for an ordinary call of a declared procedure."""
        if isinstance(callee, Ident):
            if callee.name not in env:
                return None
            # The static type of the variable (its contract), never the
            # signature of the procedure value it currently holds.
            static = variable_type(self.module, self.proc, callee.name)
            return static if isinstance(static, ProcType) else None
        if isinstance(callee, Field) and isinstance(callee.base, Ident) and callee.base.name == "SYSTEM":
            return None
        if not isinstance(callee, (Field, Index, Deref, TypeGuard)):
            return None
        typ = designator_type(self.module, self.proc, callee)
        return typ if isinstance(typ, ProcType) else None

    def _escaping_effects(self) -> tuple[set[str], bool, bool]:
        """Module variables, heap and SYSTEM memory that a procedure called
        through a procedure variable may change: the union over every
        procedure of this module used as a value.  Procedures of other
        modules cannot write our variables (Oberon-07 exports are
        read-only), only the heap and their own state."""
        globals_: set[str] = set()
        heap = True  # imported procedures may be stored too
        memory = False
        for p in self.module.procs.values():
            if p.escapes:
                globals_ |= {g for g in p.modified_globals if g in self.module.globals}
                memory = memory or p.writes_memory
        return globals_, heap, memory

    def check_proc_flow(self, target: ProcType, value: Value, expr: Expr) -> None:
        """A procedure value flows into a variable/parameter of type *target*:
        its contract must refine the contract of *target*."""
        if not isinstance(value, ScalarVal):
            raise SemanticError(f"expected a procedure of type {target}", expr.pos.line, expr.pos.col)
        src = value.type
        if src is NIL_TYPE:
            return
        if not isinstance(src, ProcType) or not proc_signature_matches(target, src):
            raise SemanticError(
                f"procedure of type {describe_type(src)} is not compatible with {describe_type(target)} "
                "(formal parameters and result must match)",
                expr.pos.line,
                expr.pos.col,
            )
        if src is target:
            return
        src_contract = src.proc.contract if src.proc is not None else src.contract
        if src.proc is None and src_contract is target.contract:
            return
        key = (id(target), id(src.proc) if src.proc is not None else id(src))
        done = getattr(self, "_refinements_done", None)
        if done is None:
            done = self._refinements_done = set()
        if key in done:
            return
        done.add(key)
        self.emit_refinement(target, src, expr.pos)

    def emit_refinement(self, target: ProcType, src: ProcType, pos: Pos) -> None:
        tgt_req = list(target.contract.requires) if target.contract is not None else []
        tgt_ens = list(target.contract.ensures) if target.contract is not None else []
        proc = src.proc
        if proc is not None:
            src_req, src_ens, src_consts = list(proc.contract.requires), list(proc.contract.ensures), proc.consts
            src_name = proc.name
        else:
            src_req = list(src.contract.requires) if src.contract is not None else []
            src_ens = list(src.contract.ensures) if src.contract is not None else []
            src_consts, src_name = src.consts or self.module.constants, f"type {src.name}"
        if not src_req and not tgt_ens:
            return
        tconsts = target.consts or self.module.constants
        tag = f"{self.proc.name}_ref{len(getattr(self, '_refinements_done', ()))}"
        assumptions: list[str] = []
        pre_vals: list[Value] = []
        for k, prm in enumerate(target.params):
            pre_vals.append(
                self.fresh_value(prm.type, f"{tag}_{prm.name}", f"{prm.name} (refinement check)", assumptions=assumptions)
            )
        world: dict[str, Value] = {}
        if proc is not None:
            for gname, info in self.module.globals.items():
                if isinstance(info.type, UnsupportedType):
                    continue
                world[gname] = self.fresh_value(info.type, f"{tag}_{gname}", f"{gname} (refinement check)")
        tgt_env = {prm.name: v for prm, v in zip(target.params, pre_vals)}
        src_params = proc.params if proc is not None else src.params
        src_env = dict(world)
        src_env.update({prm.name: v for prm, v in zip(src_params, pre_vals)})
        for req in tgt_req:
            val = self.eval_expr(req, tgt_env, assumptions, emit_obligations=False, spec=True, consts=tconsts)
            assumptions.append(self.require_bool(val, req, f"requires of {target.name}"))
        if proc is not None and proc.entry_point and self.module.module_invariants:
            for inv in self.module.module_invariants:
                val = self.eval_expr(inv, world, assumptions, emit_obligations=False, spec=True,
                                     consts=self.module.constants)
                assumptions.append(self.require_bool(val, inv, "module invariant"))
        for idx, req in enumerate(src_req, 1):
            val = self.eval_expr(req, src_env, assumptions, emit_obligations=False, spec=True, consts=src_consts)
            term = self.require_bool(val, req, f"requires of {src_name}")
            self.add_obligation(
                "proc_refinement",
                pos,
                assumptions,
                term,
                label=f"precondition #{idx} of {src_name} follows from the contract of {target.name}",
                description=f"{src_name} assigned to a procedure of type {target.name}: requires #{idx}",
            )
            assumptions = assumptions + [term]
        if not tgt_ens:
            return
        post_src = dict(world)
        post_tgt: dict[str, Value] = {}
        if proc is not None:
            for gname in proc.modified_globals:
                if gname in post_src:
                    post_src[gname] = self.havoc_value(post_src[gname], f"{tag}_{gname}_post", f"{gname} (after {src_name})")
        for prm_t, prm_s, v in zip(target.params, src_params, pre_vals):
            if prm_t.by_var:
                length = v.length if isinstance(v, ARRAY_VALUES) else None
                post = self.fresh_value(value_type(v), f"{tag}_{prm_t.name}_post", f"{prm_t.name} (after call)",
                                        length_override=length)
            else:
                post = v
            post_tgt[prm_t.name] = post
            post_src[prm_s.name] = post
        result = None
        if target.return_type is not None:
            result = self.fresh_value(target.return_type, f"{tag}_result", "result (refinement check)")
        for ens in src_ens:
            val = self.eval_expr(ens, post_src, assumptions, emit_obligations=False, old_env=src_env,
                                 result_value=result, spec=True, consts=src_consts)
            assumptions.append(self.require_bool(val, ens, f"ensures of {src_name}"))
        for idx, ens in enumerate(tgt_ens, 1):
            val = self.eval_expr(ens, post_tgt, assumptions, emit_obligations=False, old_env=tgt_env,
                                 result_value=result, spec=True, consts=tconsts)
            term = self.require_bool(val, ens, f"ensures of {target.name}")
            self.add_obligation(
                "proc_refinement",
                pos,
                assumptions,
                term,
                label=f"postcondition #{idx} of {target.name} follows from the contract of {src_name}",
                description=f"{src_name} assigned to a procedure of type {target.name}: ensures #{idx}",
            )

    def exec_indirect_call(
        self,
        callee_expr: Expr,
        ptype: ProcType,
        args: list[Expr],
        env: dict[str, Value],
        assumptions: list[str],
        call_pos: Pos,
    ) -> Optional[Value]:
        """Call through a procedure variable: the contract of its type.

        The target is NIL (a trap) or a procedure whose contract refines the
        type's contract (checked where the value was stored).  It may be any
        procedure of this module used as a value, or one of another module;
        the module invariant must hold before the call and holds after it
        (every such procedure is an entry point).  Effects: VAR arguments,
        the module variables written by procedures used as values, the heap
        and imported variables."""
        state = State(env, assumptions)
        pv = self.eval_expr(callee_expr, env, assumptions, emit_obligations=True)
        assert isinstance(pv, ScalarVal)
        self.add_obligation(
            "nil",
            call_pos,
            assumptions,
            f"(not (= {pv.term} 0))",
            label="procedure variable is not NIL",
            description="call through a NIL procedure variable",
        )
        assumptions.append(f"(not (= {pv.term} 0))")
        if len(args) != len(ptype.params):
            raise SemanticError(
                f"procedure of type {ptype.name} expects {len(ptype.params)} argument(s), got {len(args)}",
                call_pos.line,
                call_pos.col,
            )
        actual_values: list[Value] = []
        for formal, arg in zip(ptype.params, args):
            value = self.eval_arg(arg, formal.type, env, assumptions)
            if not self.formal_accepts(formal, value):
                raise SemanticError(
                    f"argument for {formal.name!r} of a {ptype.name}: expected {describe_type(formal.type)}, "
                    f"got {describe_type(value_type(value))}",
                    arg.pos.line,
                    arg.pos.col,
                )
            if formal.by_var and root_ident(arg) is None:
                raise SemanticError("a VAR argument must be a variable designator", arg.pos.line, arg.pos.col)
            actual_values.append(value)
        args = [
            self.freeze_designator(arg, env, assumptions) if formal.by_var else arg
            for formal, arg in zip(ptype.params, args)
        ]
        for formal, value in zip(ptype.params, actual_values):
            self.assert_invariants_of_value(
                value, env, assumptions, call_pos, f"argument for {formal.name!r} of a {ptype.name}", assume=True
            )
        self.check_module_invariant(state, call_pos, f"call through a {ptype.name}")
        self.check_global_invariant(state, call_pos, f"call through a {ptype.name}")
        consts = ptype.consts or self.module.constants
        pre_env: dict[str, Value] = {f.name: v for f, v in zip(ptype.params, actual_values)}
        requires = list(ptype.contract.requires) if ptype.contract is not None else []
        ensures = list(ptype.contract.ensures) if ptype.contract is not None else []
        for idx, req in enumerate(requires, 1):
            value = self.eval_expr(req, pre_env, assumptions, emit_obligations=False, spec=True, consts=consts)
            term = self.require_bool(value, req, f"precondition #{idx} of {ptype.name}")
            self.add_obligation(
                "precondition",
                call_pos,
                assumptions,
                term,
                label=f"precondition #{idx} of {ptype.name}",
                description=f"call through a {ptype.name}: requires clause #{idx}",
            )
        modified, heap, memory = self._escaping_effects()
        for name in sorted(modified):
            if name in env:
                env[name] = self.havoc_value(env[name], f"{self.proc.name}_{name}_post_ind", f"{name} (after indirect call)")
        for name in self.module.imported_vars:
            if name in env:
                env[name] = self.havoc_value(env[name], f"{self.proc.name}_{name}_post_ind", f"{name} (after indirect call)")
        if heap:
            self.havoc_heap(env, f"{self.proc.name}_post_ind")
        if memory and MEMORY_VAR in env:
            env[MEMORY_VAR] = self.havoc_value(env[MEMORY_VAR], f"{self.proc.name}_memory_post_ind", "memory")
        for gname in sorted(modified):
            if gname in env:
                for term, pt in self.pointer_leaves(env[gname]):
                    assumptions.extend(self.pointer_facts(term, pt, env))
        post_env: dict[str, Value] = {}
        for formal, arg, value in zip(ptype.params, args, actual_values):
            if not formal.by_var:
                post_env[formal.name] = value
                continue
            length = value.length if isinstance(value, ARRAY_VALUES) else None
            fresh = self.fresh_value(
                value_type(value),
                f"{self.proc.name}_{formal.name}_post_ind",
                f"{formal.name} (after indirect call)",
                length_override=length,
            )
            for term, pt in self.pointer_leaves(fresh):
                assumptions.extend(self.pointer_facts(term, pt, env))
            self.write_lvalue(state, arg, fresh, allow_open_array=True)
            post_env[formal.name] = fresh
        result: Optional[Value] = None
        if ptype.return_type is not None:
            result = self.fresh_value(ptype.return_type, f"{self.proc.name}_ind_result", "result of indirect call")
            for term, pt in self.pointer_leaves(result):
                assumptions.extend(self.pointer_facts(term, pt, env))
        for ens in ensures:
            value = self.eval_expr(ens, post_env, assumptions, emit_obligations=False, old_env=pre_env,
                                   result_value=result, spec=True, consts=consts)
            assumptions.append(self.require_bool(value, ens, f"ensures of {ptype.name}"))
        self.assume_module_invariant(state)
        self.assume_global_invariant(state)
        for name in sorted(modified):
            if name in env:
                self.assume_invariants_of_value(env[name], env, assumptions)
        if result is not None:
            self.assume_invariants_of_value(result, env, assumptions)
        return result

    def _havoc_imported_state(self, env: dict[str, Value], callee: ProcInfo) -> None:
        for name in self.module.imported_vars:
            if name in env:
                env[name] = self.havoc_value(env[name], f"{self.proc.name}_{name}_post", f"{name} (after {callee.name})")
        self.havoc_heap(env, f"{self.proc.name}_post_{callee.name}", imported_only=True)

    def exec_call(self, callee_expr: Expr, args: list[Expr], state: State, *, call_pos: Pos) -> None:
        callee = self.resolve_callee(callee_expr)
        if callee.is_imported:
            self.exec_imported_call(callee, args, state.env, state.assumptions, call_pos)
            return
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
        args = [
            self.freeze_designator(arg, state.env, state.assumptions) if formal.by_var else arg
            for formal, arg in zip(callee.params, args)
        ]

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

        # A call of an entry point inside the module: the callee assumes the
        # module invariant, so it must hold here; it holds again afterwards.
        if callee.entry_point:
            self.check_module_invariant(state, call_pos, f"call of {callee.name}")
        self.check_global_invariant(state, call_pos, f"call of {callee.name}")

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
                if name in state.env and name not in self.proc.locals and name not in self.proc.param_names:
                    state.env[name] = self.havoc_value(
                        state.env[name],
                        f"{self.proc.name}_{name}_post_{callee.name}",
                        f"{self.proc.name}:{name} (after {callee.name})",
                    )
                elif name in state.env and name in callee.outer:
                    state.env[name] = self.havoc_value(
                        state.env[name],
                        f"{self.proc.name}_{name}_post_{callee.name}",
                        f"{self.proc.name}:{name} (after {callee.name})",
                    )
                continue
            state.env[name] = self.fresh_value(
                info.type,
                f"{self.proc.name}_{name}_post_{callee.name}",
                f"{self.proc.name}:{name} (after {callee.name})",
            )
        if callee.writes_heap:
            self.havoc_heap(state.env, f"{self.proc.name}_post_{callee.name}")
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
                if isinstance(actual_values[idx], ARRAY_VALUES):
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

        if callee.entry_point:
            self.assume_module_invariant(state)
        self.assume_global_invariant(state)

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
        if isinstance(expr, FrozenExpr):
            return expr.value
        if isinstance(expr, ObjInvAll):
            terms = self.object_invariant_assumptions(env)
            if expr.index is not None:
                terms = terms[expr.index:expr.index + 1]
            return ScalarVal(smt_and(terms) if terms else "true", BOOL)
        if isinstance(expr, IntLit):
            return ScalarVal(smt_int(expr.value), INT)
        if isinstance(expr, BoolLit):
            return ScalarVal(smt_bool(expr.value), BOOL)
        if isinstance(expr, CharLit):
            return ScalarVal(str(expr.value), CHAR)
        if isinstance(expr, NilLit):
            return ScalarVal("0", NIL_TYPE)  # type: ignore[arg-type]
        if isinstance(expr, RealLit):
            return self.opaque_real(f"REAL literal {expr.text}")
        if isinstance(expr, SetLit):
            return self.eval_set_literal(
                expr, env, assumptions, emit_obligations=emit_obligations, old_env=old_env,
                result_value=result_value, spec=spec, consts=consts, in_old=in_old, allow_spec_calls=allow_spec,
            )
        if isinstance(expr, (Deref, TypeGuard)):
            kw = dict(old_env=old_env, result_value=result_value, spec=spec, consts=consts, in_old=in_old,
                      allow_spec_calls=allow_spec)
            if isinstance(expr, TypeGuard):
                return self.eval_type_guard(expr.base, expr.type_name, expr.pos, env, assumptions,
                                            emit_obligations, kw)
            addr, ptype = self.eval_pointer_base(expr.base, env, assumptions, emit_obligations, **kw)
            return self.heap_load_record(env, ptype.target, addr, assumptions, expr.pos)  # type: ignore[arg-type]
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
                if cv.type.kind == "string":
                    return self.string_value(str(cv.value), expr.pos)
                if cv.type.kind == "set":
                    return ScalarVal(f"(_ bv{int(cv.value)} {SET_BITS})", cv.type)
                if cv.type.kind == "real":
                    return self.opaque_real(f"REAL constant {expr.name}")
                return ScalarVal(smt_int(int(cv.value)) if cv.type.kind != "bool" else smt_bool(bool(cv.value)), cv.type)
            if expr.name in self.module.procs and expr.name not in self.module.spec_functions:
                return self.proc_value(expr.name, expr.pos)
            info = self.module.globals.get(expr.name)
            if info is not None and isinstance(info.type, UnsupportedType):
                raise SemanticError(
                    f"module variable {expr.name} has an unsupported type: {info.type.reason}",
                    expr.pos.line,
                    expr.pos.col,
                )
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
            if isinstance(base, ScalarVal) and isinstance(base.type, PointerType):
                if base.type.target is None:
                    raise SemanticError("field selection on NIL", expr.pos.line, expr.pos.col)
                if emit_obligations:
                    self.nil_check(base.term, expr.base.pos, assumptions, True)
                if self._objinv_reading is not None:
                    self._check_objinv_field(base.type.target, expr)
                return self.heap_load_field(env, base.type.target, expr.name, base.term, assumptions, expr.pos)
            if not isinstance(base, RecordVal):
                raise SemanticError("field selection on a non-record value", expr.pos.line, expr.pos.col)
            if self._objinv_reading is not None:
                self._check_objinv_field(base.type, expr)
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
            if not isinstance(base, ARRAY_VALUES):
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
            return self.project_element(base, index_term, env, assumptions, spec=spec)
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
            if (
                isinstance(expr.callee, (Ident, Field, Index, Deref, TypeGuard))
                and len(expr.args) == 1
                and isinstance(expr.args[0], Ident)
                and self.is_guard_call(expr, env)
            ):
                kw = dict(old_env=old_env, result_value=result_value, spec=spec, consts=consts, in_old=in_old,
                          allow_spec_calls=allow_spec)
                return self.eval_type_guard(expr.callee, expr.args[0].name, expr.pos, env, assumptions,
                                            emit_obligations, kw)
            if (
                isinstance(expr.callee, Ident)
                and expr.callee.name in REACH_PREDICATES
                and expr.callee.name not in self.module.procs
            ):
                kw = dict(old_env=old_env, result_value=result_value, spec=spec, consts=consts, in_old=in_old,
                          allow_spec_calls=allow_spec)
                return self.eval_reach(expr, env, assumptions, kw)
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
                if not isinstance(arg, ARRAY_VALUES):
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
            ptype = None if spec else self.callee_proc_type(expr.callee, env)
            if ptype is not None:
                if not emit_obligations:
                    raise SemanticError("a call through a procedure variable cannot be evaluated here",
                                        expr.pos.line, expr.pos.col)
                if ptype.return_type is None:
                    raise SemanticError("a proper procedure cannot be called in an expression",
                                        expr.pos.line, expr.pos.col)
                result = self.exec_indirect_call(expr.callee, ptype, expr.args, env, assumptions, expr.pos)
                assert result is not None
                return result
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
            if expr.op == "-" and isinstance(operand, ScalarVal) and operand.type.kind == "set":
                return ScalarVal(f"(bvnot {operand.term})", SET)
            if expr.op == "-" and isinstance(operand, ScalarVal) and operand.type.kind == "real":
                return self.opaque_real("REAL negation")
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
        if isinstance(expr, BinOp) and expr.op == "IS":
            left = self.eval_expr(
                expr.left, env, assumptions, emit_obligations=emit_obligations, old_env=old_env,
                result_value=result_value, spec=spec, consts=consts, in_old=in_old, allow_spec_calls=allow_spec,
            )
            if not isinstance(expr.right, Ident):
                raise SemanticError("IS needs a type name", expr.pos.line, expr.pos.col)
            target = self.proc.types.get(expr.right.name) or self.module.types.get(expr.right.name)
            if isinstance(left, RecordVal) or isinstance(target, RecordType):
                dyn = self.record_dynamic_type(left, target, expr.pos)
                return ScalarVal("true" if dyn.extends(target) else "false", BOOL)  # type: ignore[arg-type]
            if not (isinstance(left, ScalarVal) and isinstance(left.type, PointerType)
                    and isinstance(target, PointerType) and target.target is not None):
                raise SemanticError("IS needs a pointer and a pointer type", expr.pos.line, expr.pos.col)
            # OBNC: NIL IS T is FALSE.
            return ScalarVal(self.type_test_term(left.term, target.target, env), BOOL)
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
                note_list_copy(assumptions, sub, len(sub))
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

    # -- SET, REAL, type tests ----------------------------------------------
    @staticmethod
    def set_to_int(term: str) -> str:
        """ORD(s): the 32 bits of s as a two's complement INTEGER."""
        return f"(- (bv2int {term}) (ite (bvslt {term} (_ bv0 {SET_BITS})) 4294967296 0))"

    def opaque_real(self, origin: str) -> ScalarVal:
        """REAL arithmetic is not interpreted: every REAL value computed by
        the program is a fresh, unconstrained value."""
        name = self.builder.declare(f"{self.proc.name}_real", "Real", origin)
        self._tie_to_real_abstraction(name)
        return ScalarVal(name, REAL)

    def opaque_bool(self, origin: str) -> ScalarVal:
        name = self.builder.declare(f"{self.proc.name}_rcmp", "Bool", origin)
        self._tie_to_real_abstraction(name)
        return ScalarVal(name, BOOL)

    def _tie_to_real_abstraction(self, name: str) -> None:
        # A counterexample that depends on an uninterpreted REAL value may be
        # spurious: whenever the value occurs in a query, so does the fact
        # "selector", hence no counterexample exists with all abstraction
        # selectors false and such a check is UNKNOWN, never FAILED.
        sel = getattr(self, "_real_selector", None)
        if sel is None:
            sel = self.new_abstraction("REAL arithmetic is not interpreted")
            self._real_selector = sel
        self.type_facts.append((name, sel))

    def set_element(self, value: Value, expr: Expr, assumptions: list[str], emit: bool, what: str) -> str:
        term = self.require_int(value, expr, what)
        lit = literal_int(term)
        if emit and (lit is None or not 0 <= lit < SET_BITS):
            self.add_obligation(
                "set_range",
                expr.pos,
                assumptions,
                f"(and (<= 0 {term}) (< {term} {SET_BITS}))",
                label="set element range",
                description=f"set element in 0..{SET_BITS - 1}",
            )
        return term

    @staticmethod
    def bv_of(term: str) -> str:
        lit = literal_int(term)
        if lit is not None and 0 <= lit < 2 ** SET_BITS:
            return f"(_ bv{lit} {SET_BITS})"
        return f"((_ int2bv {SET_BITS}) {term})"

    def eval_set_literal(self, expr: SetLit, env, assumptions, *, emit_obligations: bool, **kw) -> ScalarVal:
        parts: list[str] = []
        const_mask = 0
        ones = f"(_ bv{2 ** SET_BITS - 1} {SET_BITS})"
        for first, last in expr.elements:
            a_val = self.eval_expr(first, env, assumptions, emit_obligations=emit_obligations, **kw)
            a = self.set_element(a_val, first, assumptions, emit_obligations, "set element")
            if last is None:
                lit = literal_int(a)
                if lit is not None and 0 <= lit < SET_BITS:
                    const_mask |= 1 << lit
                else:
                    parts.append(f"(bvshl (_ bv1 {SET_BITS}) {self.bv_of(a)})")
                continue
            b_val = self.eval_expr(last, env, assumptions, emit_obligations=emit_obligations, **kw)
            b = self.set_element(b_val, last, assumptions, emit_obligations, "set element")
            la, lb = literal_int(a), literal_int(b)
            if la is not None and lb is not None and 0 <= la < SET_BITS and 0 <= lb < SET_BITS:
                for k in range(la, lb + 1):
                    const_mask |= 1 << k
            else:
                parts.append(
                    f"(bvand (bvshl {ones} {self.bv_of(a)}) "
                    f"(bvlshr {ones} {self.bv_of(f'(- {SET_BITS - 1} {b})')}))"
                )
        term = f"(_ bv{const_mask} {SET_BITS})"
        for part in parts:
            term = f"(bvor {term} {part})" if term != f"(_ bv0 {SET_BITS})" else part
        return ScalarVal(term, SET)

    def is_guard_call(self, expr: CallExpr, env: dict[str, Value]) -> bool:
        """``v(T)`` with v a variable designator and T a type: a type guard."""
        root = root_ident(expr.callee)
        if root is None:
            return False
        if isinstance(expr.callee, Ident) and expr.callee.name in self.module.procs:
            return False
        if root.name not in env:
            return False
        arg = expr.args[0]
        return isinstance(arg, Ident) and arg.name in self.proc.types and arg.name not in env

    def eval_type_guard(self, base_expr: Expr, type_name: str, pos: Pos, env, assumptions, emit: bool, kw) -> Value:
        target = self.proc.types.get(type_name) or self.module.types.get(type_name)
        if target is None:
            raise SemanticError(f"unknown type {type_name!r} in type guard", pos.line, pos.col)
        value = self.eval_expr(base_expr, env, assumptions, emit_obligations=emit, **kw)
        if isinstance(value, RecordVal) or isinstance(target, RecordType):
            dyn = self.record_dynamic_type(value, target, pos)
            if emit and not dyn.extends(target):  # type: ignore[arg-type]
                self.add_obligation(
                    "type_guard",
                    pos,
                    assumptions,
                    "false",
                    label="type guard",
                    description=f"dynamic type {dyn.name} of the VAR parameter extends {target.name}",
                )
            if not dyn.extends(target):  # type: ignore[arg-type]
                # Unreachable unless the guard traps: any value will do.
                return self.fresh_value(target, f"{self.proc.name}_guard", f"failed guard {target.name}")  # type: ignore[arg-type]
            return value
        if not (isinstance(value, ScalarVal) and isinstance(value.type, PointerType) and isinstance(target, PointerType)):
            raise SemanticError("type guard needs a pointer variable and a pointer type", pos.line, pos.col)
        static = value.type.target
        if target.target is None:
            raise SemanticError("type guard with an unresolved pointer type", pos.line, pos.col)
        if emit and not (static is not None and static.extends(target.target)):
            self.add_obligation(
                "type_guard",
                pos,
                assumptions,
                self.type_test_term(value.term, target.target, env),
                label="type guard",
                description=f"dynamic type of the pointer extends {target.target.name} (and it is not NIL)",
            )
        return ScalarVal(value.term, target)  # type: ignore[arg-type]

    def record_dynamic_type(self, value: Value, target, pos: Pos) -> RecordType:
        """Dynamic type of a record value for ``r IS T`` / ``r(T)``.

        Record variables hold exactly their static type; a VAR record
        parameter is verified once per closed-world dynamic type, and its
        value carries that type.  The closed world covers the record types
        of this module (and the types it names), so the test target must be
        one of them: a run-time type not named here behaves, for every test
        that names a type of this module, like its nearest ancestor that is.
        Heap objects (``p^``) are rejected: their value carries the static
        type only."""
        if not isinstance(value, RecordVal) or not isinstance(target, RecordType):
            raise SemanticError("a record type test needs a record variable and a record type", pos.line, pos.col)
        if value.inexact:
            raise SemanticError(
                "type tests and guards on a dereferenced record (p^ passed as a VAR parameter) are not supported",
                pos.line,
                pos.col,
            )
        known = getattr(self.module, "_record_type_ids", None)
        if known is None:
            known = {id(t) for t in collect_record_types(self.module)}
            self.module._record_type_ids = known  # type: ignore[attr-defined]
        if id(target) not in known or id(value.type) not in known:
            raise SemanticError(
                f"record type test with {target.name}: type not in this module's closed world", pos.line, pos.col
            )
        return value.type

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
                value.length if isinstance(value, ARRAY_VALUES) else None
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
            resolve_proc_name(self.module, expr.callee.name, expr.pos)  # explains skipped callees
            raise SemanticError(f"undefined function {expr.callee.name!r}", expr.pos.line, expr.pos.col)
        if callee.return_type is None:
            raise SemanticError(
                f"procedure {callee.name!r} does not return a value and cannot be used in an expression",
                expr.pos.line,
                expr.pos.col,
            )
        if callee.is_imported:
            if not emit_obligations:
                raise SemanticError(
                    f"imported function {callee.name} cannot be evaluated here", expr.pos.line, expr.pos.col
                )
            result = self.exec_imported_call(callee, expr.args, env, assumptions, expr.pos)
            assert result is not None
            return result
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
        self.check_global_invariant(State(env, assumptions), expr.pos, f"call of {callee.name}")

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
        arity = {"ABS": 1, "ODD": 1, "ORD": 1, "CHR": 1, "LSL": 2, "ASR": 2, "ROR": 2, "FLOOR": 1, "FLT": 1}[name]
        if len(args) != arity:
            raise SemanticError(f"{name} expects {arity} argument(s), got {len(args)}", pos.line, pos.col)
        if name == "FLT":
            self.require_int(args[0], expr.args[0], "argument of FLT")
            return self.opaque_real("FLT result")
        if name == "FLOOR":
            if not (isinstance(args[0], ScalarVal) and args[0].type.kind == "real"):
                raise SemanticError("FLOOR expects a REAL argument", pos.line, pos.col)
            return self.fresh_value(INT, f"{self.proc.name}_floor", "FLOOR result")
        if name == "ABS" and isinstance(args[0], ScalarVal) and args[0].type.kind == "real":
            return self.opaque_real("ABS of a REAL")
        if name == "ORD" and isinstance(args[0], ScalarVal) and args[0].type.kind == "set":
            return ScalarVal(self.set_to_int(args[0].term), INT)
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
        if isinstance(formal_type, ArrayType):
            lit = self.as_string_literal(arg, env, char_ok=getattr(formal_type.elem, "kind", "") == "char")
            if lit is not None:
                arg = lit
        if isinstance(arg, StrLit) and isinstance(formal_type, ArrayType):
            return self.string_value(arg.value, arg.pos)
        value = self.eval_expr(arg, env, assumptions, emit_obligations=emit_obligations, spec=False, consts=consts)
        if isinstance(formal_type, ProcType) and emit_obligations:
            self.check_proc_flow(formal_type, value, arg)
            if isinstance(value, ScalarVal):
                value = ScalarVal(value.term, formal_type)  # type: ignore[arg-type]
        return value

    MAX_INLINE_DEPTH = 8
    # Houdini loop-invariant inference (safety mode), see loop_candidates.
    houdini = False
    houdini_solver = None
    # Inlining budget (safety mode), in statements of inlined callee bodies
    # per analysed procedure.  A call that would exceed it is abstracted
    # (abstract_call: a sound havoc of everything the callee may change,
    # guarded by an abstraction selector, so dependent checks become
    # UNKNOWN rather than FAIL, and PROVED stays sound).  Large callees are
    # abstracted below the outermost level as well.  Without the budget,
    # recursive-descent parsers (ORP/OJP) inline thousands of statements.
    INLINE_BUDGET = 1000
    MAX_INLINED_CALLEE_SIZE = 300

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
        if callee.is_imported:
            return self.exec_imported_call(callee, args, env, assumptions, call_pos)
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
        args = [
            self.freeze_designator(arg, env, assumptions) if formal.by_var else arg
            for formal, arg in zip(callee.params, args)
        ]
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
        size = statement_count(callee.body)
        # A nested procedure is checked only where it is inlined (safety
        # mode does not verify it on its own), so the budget never
        # abstracts one: its checks would be lost.
        nested = callee.parent is not None
        if nested:
            size = 0
        if self._inline_stack and size > self.MAX_INLINED_CALLEE_SIZE:
            return self.abstract_call(
                callee, args, actual_values, wrapper, call_pos,
                why=f"callee too large to inline ({size} statements)",
            )
        if self._inline_spent + size > self.INLINE_BUDGET:
            return self.abstract_call(
                callee, args, actual_values, wrapper, call_pos,
                why=f"inlining budget of {self.INLINE_BUDGET} statements exhausted",
            )
        self._inline_spent += size

        shared = [name for name in self.shared_names(callee) if name in env]
        missing = [name for name in callee.outer if name not in env]
        if missing:
            raise SemanticError(
                f"internal: variables {missing} of enclosing procedures are not available at this call",
                call_pos.line,
                call_pos.col,
            )
        child_env: dict[str, Value] = {name: env[name] for name in shared}
        for formal, value in zip(callee.params, actual_values):
            if isinstance(formal.type, PointerType) and isinstance(value, ScalarVal):
                # The parameter has the formal's static type (NIL or an
                # extension may be passed).
                value = ScalarVal(value.term, formal.type)
            if (
                isinstance(formal.type, ArrayType)
                and formal.type.length is None
                and isinstance(value, ARRAY_VALUES)
                and value.type.length is not None
            ):
                # Inside the callee the parameter is an open array (LEN is
                # the actual's length): assignments from it are open-array
                # copies.  The actual's type is restored on write-back.
                open_type = ArrayType(None, value.type.elem)
                if isinstance(value, ArrayVal):
                    value = ArrayVal(value.term, value.length, open_type)
                else:
                    value = RecArrayVal(value.fields, value.length, open_type)
            child_env[formal.name] = value
        base = list(assumptions)
        saved_proc = self.proc
        self.proc = callee
        self._inline_stack.append(callee.name)
        self._call_sites.append(call_pos)
        try:
            for name, info in callee.locals.items():
                child_env[name] = self.fresh_value(info.type, f"{callee.name}_{name}", f"{callee.name}:{name} (inlined)")
            child_assumptions = list(base)
            note_list_copy(assumptions, child_assumptions, len(base))
            state = State(child_env, child_assumptions)
            if callee.parent is None and self.module.has_summary_invariants:
                # The callee, verified on its own, assumes the global
                # invariant on entry.
                self.proc = saved_proc
                self._call_sites.pop()
                try:
                    self.check_global_invariant(state, call_pos, f"call of {callee.name}")
                finally:
                    self.proc = callee
                    self._call_sites.append(call_pos)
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
        keys = list(shared)
        keys += [f.name for f in callee.params if f.by_var]
        if callee.return_type is not None:
            keys.append(RESULT_VAR)
        merged = self.merge_states(finals, len(base), f"ret_{callee.name}", keys=keys)
        assumptions.extend(merged.assumptions[len(base):])
        for name in shared:
            if name in merged.env:
                env[name] = merged.env[name]
        for formal, arg, actual in zip(callee.params, args, actual_values):
            if formal.by_var:
                post = merged.env[formal.name]
                if isinstance(post, ArrayVal) and isinstance(actual, ArrayVal) and post.type != actual.type:
                    post = ArrayVal(post.term, post.length, actual.type)
                elif isinstance(post, RecArrayVal) and isinstance(actual, RecArrayVal) and post.type != actual.type:
                    post = RecArrayVal(post.fields, post.length, actual.type)
                self.write_lvalue(wrapper, arg, post, allow_open_array=True)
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
        why: str = "recursion or depth limit",
    ) -> Optional[Value]:
        """A call that is not inlined: havoc everything it may change.

        Annotated preconditions of the callee are still checked here (the
        callee's own run assumes them)."""
        if callee.contract.requires:
            child_env: dict[str, Value] = {
                name: state.env[name] for name in self.shared_names(callee) if name in state.env
            }
            for formal, value in zip(callee.params, actual_values):
                child_env[formal.name] = value
            saved_proc = self.proc
            self.proc = callee
            try:
                terms = []
                for idx, req in enumerate(callee.contract.requires, 1):
                    value = self.eval_expr(
                        req, child_env, state.assumptions, emit_obligations=False, spec=True, consts=callee.consts
                    )
                    terms.append((idx, self.require_bool(value, req, f"precondition #{idx} of {callee.name}")))
            finally:
                self.proc = saved_proc
            for idx, term in terms:
                self.add_obligation(
                    "precondition",
                    call_pos,
                    state.assumptions,
                    term,
                    label=f"precondition #{idx} of {callee.name}",
                    description=f"call of {callee.name}: requires clause #{idx}",
                )
        # A top-level callee is verified on its own: it assumes the global
        # invariant on entry and re-establishes it on exit (nested procedures
        # are checked only where they are inlined, so they give nothing).
        summarised = callee.parent is None and self.module.has_summary_invariants
        if summarised:
            self.check_global_invariant(state, call_pos, f"call of {callee.name}")
        pre_shared: dict[str, Value] = {
            name: state.env[name] for name in self.shared_names(callee) if name in state.env
        }
        selector = self.new_abstraction(
            f"call of {callee.name} at line {call_pos.line} not inlined ({why})"
        )
        state.assumptions.append(selector)
        for name in sorted(callee.modified_globals):
            if name in state.env:
                state.env[name] = self.havoc_value(state.env[name], f"{self.proc.name}_{name}_post_{callee.name}", f"{name} (after {callee.name})")
        if callee.writes_heap:
            self.havoc_heap(state.env, f"{self.proc.name}_post_{callee.name}")
        if callee.writes_memory and MEMORY_VAR in state.env:
            state.env[MEMORY_VAR] = self.fresh_like(state.env[MEMORY_VAR], f"{self.proc.name}_memory_post_{callee.name}", "memory")
        for formal, arg, value in zip(callee.params, args, actual_values):
            if formal.by_var:
                length = value.length if isinstance(value, ARRAY_VALUES) else None
                fresh = self.fresh_value(
                    value_type(value),
                    f"{self.proc.name}_{formal.name}_post_{callee.name}",
                    f"{formal.name} (after {callee.name})",
                    length_override=length,
                )
                self.write_lvalue(state, arg, fresh, allow_open_array=True)
        if summarised:
            self.assume_global_invariant(state)
        result: Optional[Value] = None
        if callee.return_type is not None:
            result = self.fresh_value(callee.return_type, f"{self.proc.name}_{callee.name}_result", f"result of {callee.name}")
        summary = list(callee.contract.summary_ensures) + list(callee.contract.inferred_ensures)
        if summary and callee.parent is None:
            # Summary postconditions (annotation layer, inferred return
            # facts) are checked at the exit of the callee's own run.
            old_env = {name: pre_shared[name] for name in pre_shared}
            post_env: dict[str, Value] = {
                name: state.env[name] for name in self.shared_names(callee) if name in state.env
            }
            for formal, arg, value in zip(callee.params, args, actual_values):
                old_env[formal.name] = value
                post_env[formal.name] = (
                    self.eval_expr(arg, state.env, state.assumptions, emit_obligations=False)
                    if formal.by_var else value
                )
            saved_proc = self.proc
            self.proc = callee
            try:
                for ens in summary:
                    value = self.eval_expr(
                        ens, post_env, state.assumptions, emit_obligations=False,
                        old_env=old_env, result_value=result, spec=True, consts=callee.consts,
                    )
                    state.assumptions.append(self.require_bool(value, ens, f"postcondition of {callee.name}"))
            finally:
                self.proc = saved_proc
        return result

    def _value_equality(self, a: Value, b: Value, expr: Expr) -> str:
        if isinstance(a, (MemVal, HeapVal)) and isinstance(b, (MemVal, HeapVal)):
            return f"(= {a.term} {b.term})"
        if (
            isinstance(a, ScalarVal)
            and isinstance(b, ScalarVal)
            and (isinstance(a.type, ProcType) or isinstance(b.type, ProcType))
        ):
            ok = all(isinstance(v.type, ProcType) or v.type is NIL_TYPE for v in (a, b))
            if not ok:
                raise SemanticError("a procedure value can only be compared with a procedure or NIL",
                                    expr.pos.line, expr.pos.col)
            return f"(= {a.term} {b.term})"
        if (
            isinstance(a, ScalarVal)
            and isinstance(b, ScalarVal)
            and isinstance(a.type, PointerType)
            and isinstance(b.type, PointerType)
        ):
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
        if isinstance(a, RecArrayVal) and isinstance(b, RecArrayVal):
            parts = [f"(= {a.length} {b.length})"]
            for k in a.fields:
                parts.append(self._value_equality(a.fields[k], b.fields[k], expr))
            return smt_and(parts)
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
        lk = left.type.kind if isinstance(left, ScalarVal) else None
        rk = right.type.kind if isinstance(right, ScalarVal) else None
        if lk == "set" and rk == "set" and op in {"+", "-", "*", "/"}:
            a, b = left.term, right.term  # type: ignore[union-attr]
            term = {
                "+": f"(bvor {a} {b})",
                "-": f"(bvand {a} (bvnot {b}))",
                "*": f"(bvand {a} {b})",
                "/": f"(bvxor {a} {b})",
            }[op]
            return ScalarVal(term, SET)
        if lk == "real" and rk == "real":
            if op in {"+", "-", "*", "/"}:
                return self.opaque_real(f"REAL {op} at line {expr.pos.line}")
            if op in {"=", "#", "<", "<=", ">", ">="}:
                return self.opaque_bool(f"REAL comparison at line {expr.pos.line}")
        if op == "IN":
            if rk != "set":
                raise SemanticError("right operand of IN must be a SET", expr.pos.line, expr.pos.col)
            k = self.set_element(left, expr.left, assumptions, emit_obligations, "left operand of IN")
            return ScalarVal(
                f"(= ((_ extract 0 0) (bvlshr {right.term} {self.bv_of(k)})) #b1)",  # type: ignore[union-attr]
                BOOL,
            )
        if op == "/":
            raise SemanticError("'/' is defined for REAL and SET only (use DIV for INTEGER)", expr.pos.line, expr.pos.col)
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


def solver_jobs() -> int:
    """Parallel Z3 queries (OBERON_VERIFIER_JOBS, default: up to 8)."""
    import os

    raw = os.environ.get("OBERON_VERIFIER_JOBS", "")
    if raw.isdigit() and int(raw) > 0:
        return int(raw)
    return max(1, min(8, os.cpu_count() or 1))


def _solve_all(
    solver: SolverBackend,
    proof_engine: Optional[ProofEngine],
    builder: SMTBuilder,
    obligations: list[Obligation],
) -> list[ObligationResult]:
    """Solve *obligations* in order.  Without a proof engine (safety mode,
    --bitvec) the Z3 queries are independent and read the builder only, so
    they run on several threads, each with its own Z3 session; the results
    are the same as sequential solving (same queries, same order)."""
    jobs = solver_jobs()
    if (
        proof_engine is not None
        or jobs <= 1
        or len(obligations) < 8
        or not getattr(solver, "incremental", False)
    ):
        return [_solve_obligation(solver, proof_engine, builder, ob) for ob in obligations]
    return solver.parallel_map(lambda ob: _solve_obligation(solver, None, builder, ob), obligations, jobs)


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
    tokens = word_tokens(text)
    return [name for name in builder.abstraction_selectors if occurs_as_word(name, text, tokens)]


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
    keep_going: bool = False,
    only: Optional[set[str]] = None,
) -> ModuleReport:
    """Verify every procedure of *module*.

    *only*: verify just these procedures ("<module>" names the module body).

    With *keep_going*, a procedure that uses an unsupported construct is
    listed in ``ModuleReport.skipped`` instead of aborting the module.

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
        # Safety mode infers loop invariants and ranking functions for the
        # loop abstractions (houdini_contract); OBERON_VERIFIER_HOUDINI=0
        # switches it off.
        verifier.houdini = safety and HOUDINI
        verifier.houdini_solver = solver
        verifier._houdini_start = time.monotonic()
        try:
            obligations = verifier.verify()
        except SemanticError as exc:
            if not keep_going:
                raise
            where = f" (line {exc.line})" if exc.line else ""
            skipped.append((report_name, exc.message + where))
            return
        results = _solve_all(solver, proof_engine, builder, obligations)
        reports.append(
            ProcedureReport(
                report_name,
                proc,
                results,
                is_module_body=is_module_body,
                helpers_used=set(verifier.helpers_used),
                inputs=list(verifier.input_values),
                builder=builder,
                heap_entry=dict(verifier._heap_entry),
                tag_entry=verifier._tag_entry,
                layout=verifier.layout,
            )
        )

    skipped: list[tuple[str, str]] = [(name, msg) for name, msg in module.unsupported.items()]
    record_types = collect_record_types(module)
    if safety and RETURN_FACTS:
        infer_return_facts(module, solver, unroll=unroll)
    for name in module.proc_order:
        if only is not None and name not in only:
            continue
        proc = module.procs[name]
        if safety and proc.parent is not None:
            # Nested procedures cannot be called from outside; safety mode
            # checks them where they are called (inlined into the enclosing
            # procedure), with the enclosing procedure's state.
            continue
        for variant_name, dynamic_types in procedure_variants(module, proc, record_types):
            verify_one(proc, variant_name, dynamic_types)
    if (module.module_body.body or module.object_invariants) and (only is None or module.module_body.name in only):
        verify_one(module.module_body, module.module_body.name, {}, is_module_body=True)
    if not safety and only is None:
        reports.extend(
            verify_invariant_strengthening(module, solver, proof_engine)
        )
    report = ModuleReport(module, reports, skipped=skipped)
    _apply_helper_dependencies(report)
    return report


def iter_statements(stmts: list) -> "Iterator[Stmt]":
    """All statements of *stmts*, nested ones included."""
    for st in stmts:
        yield st
        for attr in ("body", "else_body"):
            sub = getattr(st, attr, None)
            if isinstance(sub, list):
                yield from iter_statements(sub)
        for attr in ("branches",):
            for br in getattr(st, attr, None) or []:
                sub = br[1] if isinstance(br, tuple) else getattr(br, "body", None)
                if isinstance(sub, list):
                    yield from iter_statements(sub)


def expr_key(expr: Expr) -> str:
    """A printable key for a candidate's end expression."""
    try:
        return expr_to_source(expr)
    except TypeError:
        return "NIL" if isinstance(expr, NilLit) else repr(expr)


def _field_read_pattern(term: str, bound: str, avoid: frozenset | set = frozenset()) -> Optional[str]:
    """The first ``(select M bound)`` in *term* whose map M does not
    mention *bound* (a trigger for a quantifier over *bound*)."""
    from .smt import _parse_sexprs, _sexpr_to_str

    def mentions(node) -> bool:
        return node == bound if isinstance(node, str) else any(mentions(n) for n in node)

    def walk(node) -> Optional[str]:
        if isinstance(node, str):
            return None
        if (len(node) == 3 and node[0] == "select" and node[2] == bound and not mentions(node[1])
                and _sexpr_to_str(node[1]) not in avoid):
            return _sexpr_to_str(node)
        for sub in node:
            found = walk(sub)
            if found:
                return found
        return None

    nodes = _parse_sexprs(term)
    return walk(nodes[0]) if nodes else None


def _ast_walk(node, seen=None):
    """Every AST node (dataclass instance) reachable from *node*."""
    import dataclasses

    if seen is None:
        seen = set()
    stack = [node]
    while stack:
        n = stack.pop()
        if isinstance(n, (list, tuple)):
            stack.extend(n)
            continue
        if not dataclasses.is_dataclass(n) or isinstance(n, type) or id(n) in seen:
            continue
        seen.add(id(n))
        yield n
        for f in dataclasses.fields(n):
            stack.append(getattr(n, f.name, None))


def object_invariant_irrelevant(module: ModuleInfo) -> set[str]:
    """Procedures that can neither read nor change what the object
    invariants depend on: neither they nor anything they may call (calls of
    module procedures, transitively) select a field named in an invariant,
    assign through ``p^``, execute NEW, call through a procedure variable,
    or assign a module variable named in an invariant.  For them the
    invariant is useless on entry and trivially preserved (its heap maps,
    the tag map and its variables are unchanged; imported procedures cannot
    write our fields), so assumption and check are both skipped.  Cached."""
    cached = getattr(module, "_objinv_irrelevant", None)
    if cached is not None:
        return cached
    names: set[str] = set()
    for oi in module.object_invariants:
        for n in _ast_walk(oi.expr):
            if isinstance(n, Field):
                names.add(n.name)
            elif isinstance(n, Ident):
                names.add(n.name)
    for g in module.ghost_owners:
        if g.field in names:
            # The ghost field changes when a link or root field is written.
            names.update(g.links)
            names.update(g.roots)
    direct: dict[str, bool] = {}
    calls: dict[str, set[str]] = {}
    for pname, proc in list(module.procs.items()) + [("<module>", module.module_body)]:
        if proc is None or proc.is_imported:
            continue
        hit = False
        out: set[str] = set()
        for n in _ast_walk(proc.body):
            if isinstance(n, Field) and n.name in names:
                hit = True
            elif isinstance(n, Assign) and (
                isinstance(n.target, Deref) or (isinstance(n.target, Ident) and n.target.name in names)
            ):
                hit = True
            elif isinstance(n, (CallStmt, CallExpr)):
                callee = n.callee if hasattr(n, "callee") else None
                if isinstance(callee, Ident):
                    if callee.name == "NEW":
                        hit = True
                    elif callee.name in module.procs:
                        out.add(callee.name)
                    elif callee.name in proc.locals or callee.name in module.globals or any(
                        p.name == callee.name for p in proc.params
                    ):
                        hit = True  # call through a procedure variable
                elif callee is not None and not (
                    isinstance(callee, Field) and isinstance(callee.base, Ident)
                    and (callee.base.name in module.imports or callee.base.name == "SYSTEM")
                ):
                    hit = True  # call through a field or element
        direct[pname] = hit
        calls[pname] = out
    relevant = {p for p, h in direct.items() if h}
    changed = True
    while changed:
        changed = False
        for p, cs in calls.items():
            if p not in relevant and cs & relevant:
                relevant.add(p)
                changed = True
    result = {p for p in direct if p not in relevant}
    module._objinv_irrelevant = result  # type: ignore[attr-defined]
    return result


# Inferred return facts for calls that are not inlined (safety mode).
RETURN_FACTS = os.environ.get("OBERON_VERIFIER_RETURN_FACTS", "1") != "0"
RETURN_FACT_MAX_SIZE = 300


def infer_return_facts(module: ModuleInfo, solver: SolverBackend, *, unroll: int = 3) -> None:
    """Safety mode: ``result # NIL`` for top-level functions returning a
    pointer, when every RETURN provably yields a non-NIL value.

    The candidate is checked by a separate safety run of the function (same
    entry assumptions as its own run: requires, module/global invariants;
    no loop-invariant inference) and kept only if every postcondition
    obligation is ``unsat``.  A kept fact is assumed after calls of the
    function that are not inlined (abstract_call), like a summary
    postcondition from an annotation layer; the result is conditional on the
    same entry assumptions as the function's other checks.  Done once per
    module (cached on *module*)."""
    if getattr(module, "_return_facts_done", False):
        return
    module._return_facts_done = True  # type: ignore[attr-defined]
    for name in module.proc_order:
        proc = module.procs.get(name)
        if (
            proc is None
            or proc.parent is not None
            or not isinstance(proc.return_type, PointerType)
            or statement_count(proc.body) > RETURN_FACT_MAX_SIZE
        ):
            continue
        cand = Parser.parse_spec_expression("result # NIL", proc.pos.line)
        saved = proc.contract
        trial = Contract(
            requires=list(saved.requires),
            ensures=list(saved.ensures) + [cand],
            helper_equivalence=saved.helper_equivalence,
            summary_ensures=list(saved.summary_ensures) + [cand],
        )
        proc.contract = trial
        ok = False
        try:
            builder = SMTBuilder()
            verifier = ProcedureVerifier(module, proc, builder, safety=True, unroll=unroll)
            verifier.houdini = False
            obligations = [
                ob for ob in verifier.verify()
                if ob.kind == "postcondition" and ob.description.endswith(f"of {proc.name}")
                and ob.label == f"postcondition #{len(trial.ensures)}"
            ]
            ok = bool(obligations) and all(
                ob.forced_unknown is None and solver.check(builder, ob.assumptions, ob.goal).status == "proved"
                for ob in obligations
            )
        except SemanticError:
            ok = False
        finally:
            proc.contract = saved
        if ok:
            proc.contract = Contract(
                requires=list(saved.requires),
                ensures=list(saved.ensures),
                helper_equivalence=saved.helper_equivalence,
                summary_ensures=list(saved.summary_ensures),
                inferred_ensures=list(saved.inferred_ensures) + [cand],
            )


# Ghost list-segment functions usable in annotations (see eval_reach).
REACH_PREDICATES = ("Reach", "ListLen")

# Loop-invariant inference in safety mode (see houdini_contract).
HOUDINI = os.environ.get("OBERON_VERIFIER_HOUDINI", "1") != "0"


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
    "RecArrayVal",
    "RecordVal",
    "State",
    "ProcedureReport",
    "ModuleReport",
    "ProcedureVerifier",
    "verify_module",
]
