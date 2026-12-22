"""SMT-LIB encoding helpers and the Z3 backend."""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import threading
from dataclasses import dataclass
from pathlib import Path
from typing import Optional

from .errors import Pos, SolverError


# ---------------------------------------------------------------------------
# SMT terms and declarations
# ---------------------------------------------------------------------------


def smt_int(value: int) -> str:
    return str(value) if value >= 0 else f"(- {abs(value)})"


def smt_bool(value: bool) -> str:
    return "true" if value else "false"


def smt_and(terms: list[str]) -> str:
    if not terms:
        return "true"
    if len(terms) == 1:
        return terms[0]
    return f"(and {' '.join(terms)})"


def smt_or(terms: list[str]) -> str:
    if not terms:
        return "false"
    if len(terms) == 1:
        return terms[0]
    return f"(or {' '.join(terms)})"


def _parse_single_sexpr(text: str):
    nodes = _parse_sexprs(text)
    if len(nodes) != 1:
        raise ValueError(f"expected one S-expression, got {len(nodes)} in {text!r}")
    return nodes[0]


def _bv_sort(width: int) -> str:
    return f"(_ BitVec {width})"


def _translate_sort_node(node, width: int) -> str:
    if node == "Int":
        return _bv_sort(width)
    if node == "Bool":
        return "Bool"
    if node == _bv_sort(width) or (isinstance(node, str) and node.startswith("(_ BitVec")):
        return node
    if isinstance(node, list) and node and node[0] == "Array" and len(node) == 3:
        return (
            f"(Array {_translate_sort_node(node[1], width)} "
            f"{_translate_sort_node(node[2], width)})"
        )
    raise ValueError(f"cannot translate sort {node!r} to bitvectors")


def translate_bv_sort(sort_text: str, width: int) -> str:
    return _translate_sort_node(_parse_single_sexpr(sort_text), width)


def _bv_literal(value: int, width: int) -> str:
    return f"(_ bv{value % (1 << width)} {width})"


def _signed_int_term(bv: str, width: int) -> str:
    zero = _bv_literal(0, width)
    return (
        f"(ite (bvslt {bv} {zero}) "
        f"(- (bv2int {bv}) {1 << width}) (bv2int {bv}))"
    )


def _fold_binary(op: str, args: list[str]) -> str:
    if not args:
        raise ValueError(f"{op} needs at least one argument")
    if len(args) == 1:
        return args[0]
    result = f"({op} {args[0]} {args[1]})"
    for arg in args[2:]:
        result = f"({op} {result} {arg})"
    return result


def _translate_term_node(node, width: int) -> str:
    if isinstance(node, str):
        if re.fullmatch(r"-?\d+", node):
            return _bv_literal(int(node), width)
        return node
    if not isinstance(node, list) or not node:
        raise ValueError(f"cannot translate term node {node!r}")
    op = node[0]
    if op in {"forall", "exists"}:
        if len(node) != 3 or not isinstance(node[1], list):
            raise ValueError(f"{op} expects binders and a body")
        binders = []
        for binder in node[1]:
            if not isinstance(binder, list) or len(binder) != 2:
                raise ValueError(f"unsupported {op} binder {binder!r}")
            name, sort = binder
            binders.append(f"({name} {translate_bv_sort(sort, width)})")
        body = _translate_term_node(node[2], width)
        return f"({op} ({' '.join(binders)}) {body})"
    args = [_translate_term_node(arg, width) for arg in node[1:]]
    if op == "+":
        return _fold_binary("bvadd", args)
    if op == "*":
        return _fold_binary("bvmul", args)
    if op == "-":
        if len(args) == 1:
            return f"(bvneg {args[0]})"
        return _fold_binary("bvsub", args)
    if op in {"div", "mod"}:
        if len(args) != 2:
            raise ValueError(f"{op} expects two arguments")
        left = _signed_int_term(args[0], width)
        right = _signed_int_term(args[1], width)
        int_op = "div" if op == "div" else "mod"
        return f"((_ int2bv {width}) ({int_op} {left} {right}))"
    if op in {"<", "<=", ">", ">="}:
        bv_op = {"<": "bvslt", "<=": "bvsle", ">": "bvsgt", ">=": "bvsge"}[op]
        if len(args) != 2:
            raise ValueError(f"{op} expects two arguments")
        return f"({bv_op} {args[0]} {args[1]})"
    if op in {"and", "or", "not", "=>", "=", "select", "store", "ite"}:
        return f"({op} {' '.join(args)})"
    # Unknown functions are left untouched; the verifier currently generates
    # no user-defined SMT functions.
    return f"({op} {' '.join(args)})"


def translate_bv_term(term_text: str, width: int) -> str:
    return _translate_term_node(_parse_single_sexpr(term_text), width)


_WORD_RUN = re.compile(r"[A-Za-z0-9_]+")
_NON_WORD = re.compile(r"[^A-Za-z0-9_]")
_UNDERSCORES = re.compile(r"_+")
_WORD_ONLY = re.compile(r"[A-Za-z0-9_]+\Z")


def word_tokens(text: str) -> frozenset:
    """The maximal runs of word characters in *text*."""
    return frozenset(_WORD_RUN.findall(text))


def occurs_as_word(name: str, text: str, tokens: frozenset) -> bool:
    """``name`` occurs in *text* not adjacent to another word character."""
    if _WORD_ONLY.match(name):
        return name in tokens
    return re.search(rf"(?<![A-Za-z0-9_]){re.escape(name)}(?![A-Za-z0-9_])", text) is not None


# Heap reachability (list segments) over a pointer-field map m: (Array Int Int)
# with NIL = 0.  reach_ll(m, x, y): y is reached from x by following m, every
# node before y being non-NIL (x = y included); llen_ll(m, x, y): the least
# number of steps (meaningful when reach_ll holds); closed_ll(m, b): every
# address 0 < z < b has m[z] in [0, b) (the objects below b only point to
# objects below b or to NIL).  Each axiom is a true statement about these
# definitions (justified in TCB.md); triggers keep the unfolding
# bounded by the field reads present in the query.
REACH_FUNCTIONS = ("reach_ll", "llen_ll", "closed_ll")
_A = "(Array Int Int)"
REACH_PREAMBLE = [
    f"(declare-fun reach_ll ({_A} Int Int) Bool)",
    f"(declare-fun llen_ll ({_A} Int Int) Int)",
    f"(declare-fun closed_ll ({_A} Int) Bool)",
    # Reflexivity.
    f"(assert (forall ((m {_A}) (x Int)) (! (and (reach_ll m x x) (= (llen_ll m x x) 0)) "
    ":pattern ((reach_ll m x x)) :pattern ((llen_ll m x x)))))",
    # Lengths are non-negative; a segment to a non-NIL end starts non-NIL.
    f"(assert (forall ((m {_A}) (x Int) (y Int)) (! (=> (reach_ll m x y) (and (>= (llen_ll m x y) 0) "
    "(=> (not (= y 0)) (not (= x 0))))) "
    ":pattern ((reach_ll m x y)) :pattern ((llen_ll m x y)))))",
    # One-step unfolding (both directions) and the length equation.
    f"(assert (forall ((m {_A}) (x Int) (y Int)) (! (and "
    "(= (reach_ll m x y) (or (= x y) (and (not (= x 0)) (reach_ll m (select m x) y)))) "
    "(=> (reach_ll m x y) (and (>= (llen_ll m x y) 0) "
    "(=> (not (= x y)) (= (llen_ll m x y) (+ 1 (llen_ll m (select m x) y))))))) "
    ":pattern ((reach_ll m x y) (select m x)) :pattern ((llen_ll m x y) (select m x)))))",
    # Closedness: below b, fields stay below b (or NIL) ...
    f"(assert (forall ((m {_A}) (b Int) (z Int)) (! (=> (and (closed_ll m b) (< 0 z) (< z b)) "
    "(and (<= 0 (select m z)) (< (select m z) b))) :pattern ((closed_ll m b) (select m z)))))",
    # ... hence so does everything reachable (induction on the path).
    f"(assert (forall ((m {_A}) (b Int) (x Int) (y Int)) (! (=> (and (closed_ll m b) (reach_ll m x y) "
    "(<= 0 x) (< x b)) (and (<= 0 y) (< y b))) :pattern ((closed_ll m b) (reach_ll m x y)))))",
    # A store outside [1, b) or of a value in [0, b) keeps closedness.
    f"(assert (forall ((m {_A}) (b Int) (a Int) (v Int)) (! (=> (and (closed_ll m b) "
    "(or (>= a b) (<= a 0) (and (<= 0 v) (< v b)))) (closed_ll (store m a v) b)) "
    ":pattern ((closed_ll m b) (store m a v)))))",
    # Frame: a store at an address that is not on the segment x..y (y
    # excluded) keeps the segment and its length.
    f"(assert (forall ((m {_A}) (a Int) (v Int) (x Int) (y Int)) (! (=> (and (reach_ll m x y) "
    "(not (and (reach_ll m x a) (< (llen_ll m x a) (llen_ll m x y))))) "
    "(and (reach_ll (store m a v) x y) (= (llen_ll (store m a v) x y) (llen_ll m x y)))) "
    ":pattern ((reach_ll (store m a v) x y)) :pattern ((llen_ll (store m a v) x y)))))",
    # Frame for fresh objects: segments of a closed map starting below b do
    # not contain an address >= b.  (Also triggered forwards, from a segment
    # of m and a store into m.)
    f"(assert (forall ((m {_A}) (a Int) (v Int) (x Int) (y Int) (b Int)) (! (=> (and (reach_ll m x y) "
    "(closed_ll m b) (<= 0 x) (< x b) (>= a b)) "
    "(and (reach_ll (store m a v) x y) (= (llen_ll (store m a v) x y) (llen_ll m x y)))) "
    ":pattern ((reach_ll (store m a v) x y) (closed_ll m b)) "
    ":pattern ((reach_ll m x y) (store m a v) (closed_ll m b)))))",
    # Segments compose: if v reaches x before y, then the way from v to y
    # passes through x (the nodes of a segment before its end are distinct).
    f"(assert (forall ((m {_A}) (v Int) (x Int) (y Int)) (! (=> (and (reach_ll m v x) (reach_ll m x y)) "
    "(and (reach_ll m v y) (=> (< (llen_ll m v x) (llen_ll m v y)) "
    "(= (llen_ll m v y) (+ (llen_ll m v x) (llen_ll m x y)))))) "
    ":pattern ((reach_ll m v x) (reach_ll m x y)))))",
]


# Attribute of the quantified object-invariant assumptions (verifier.py):
# SolverBackend.check solves without them first.
OBJINV_QID = ":qid objinv"


def instantiated_objinv_script(script: str, limit: int = 400) -> Optional[str]:
    """A weakening of *script* without the quantified object invariants
    (``:qid objinv``): each ``forall o. G(o) => P(o)`` is replaced by its
    instances ``G(u) => P(u)`` for the ground index terms u of heap/tag map
    reads and writes in the rest of the query, and for the pointer
    neighbours ``m[u]`` of those terms (m a map whose read at o is itself
    used as an index in P).  A negated universal goal ``not (forall x. B)``
    is skolemized first (an equivalent query), so its witness is one of the
    terms.  Instances of a true universal statement are true, so ``unsat``
    of the result proves the original query; ``sat`` means nothing.  The
    result has no quantifiers from these assumptions (no matching loops).
    None if there is nothing to instantiate."""
    nodes = _parse_sexprs(script)
    skolems: list[str] = []
    rewritten: list = []
    for n in nodes:
        if (isinstance(n, list) and n[:1] == ["assert"] and len(n) == 2 and isinstance(n[1], list)
                and n[1][:1] == ["not"] and isinstance(n[1][1], list) and n[1][1][:1] == ["forall"]):
            q = n[1][1]
            body = q[2]
            if isinstance(body, list) and body[:1] == ["!"]:
                body = body[1]
            for b in q[1]:
                name = f"sk_{len(skolems)}"
                skolems.append(f"(declare-const {name} {_sexpr_to_str(b[1])})")
                body = _subst(body, b[0], name)
            n = ["assert", ["not", body]]
        rewritten.append(n)
    text = "\n".join(_sexpr_to_str(n) for n in rewritten)
    parsed = _objinv_parts(text)
    if parsed is None:
        return None
    nodes, quants, others, universe = parsed
    terms = dict(universe)
    for q in quants:
        v = q[1][0][0]
        inner: dict[str, object] = {}

        def nested(node) -> None:
            if isinstance(node, str):
                return
            if len(node) == 3 and node[0] == "select" and isinstance(node[2], list) \
                    and len(node[2]) == 3 and node[2][0] == "select" and node[2][2] == v:
                inner.setdefault(_sexpr_to_str(node[2][1]), node[2][1])
            for x in node:
                nested(x)

        nested(q[2][1])
        for arr in inner.values():
            for u in list(universe.values()):
                t = ["select", arr, u]
                terms.setdefault(_sexpr_to_str(t), t)
    if not terms or len(terms) > limit:
        return None
    defs: list[str] = []
    names: list[str] = []
    for i, t in enumerate(terms.values()):
        names.append(f"iu_{i}")
        defs.append(f"(define-fun iu_{i} () Int {_sexpr_to_str(t)})")
    funcs: dict[int, str] = {}
    for k, q in enumerate(quants):
        v = q[1][0][0]
        defs.append(f"(define-fun objinv_{k} (({v} Int)) Bool {_sexpr_to_str(q[2][1])})")
        funcs[id(q)] = f"objinv_{k}"
    out: list[str] = []
    placed = False
    for n in nodes:
        if isinstance(n, list) and n[:1] == ["assert"] and len(n) == 2:
            if not placed:
                out.extend(defs)
                placed = True
            new: list = []
            for p in _conjuncts(n[1]):
                hit = next((f for qq, f in ((qq, funcs[id(qq)]) for qq in quants) if qq is p or qq == p), None)
                if hit is not None:
                    new.extend([hit, u] for u in names)
                else:
                    new.append(p)
            n = ["assert", ["and"] + new]
        elif isinstance(n, list) and n[:1] == ["declare-const"] and skolems:
            out.extend(skolems)
            skolems = []
        out.append(_sexpr_to_str(n))
    return "\n".join(out) + "\n"


def _subst(node, v, t):
    if isinstance(node, str):
        return t if node == v else node
    return [_subst(x, v, t) for x in node]


def _conjuncts(f) -> list:
    if isinstance(f, list) and f[:1] == ["and"]:
        return [q for x in f[1:] for q in _conjuncts(x)]
    return [f]


def _is_objinv(p) -> bool:
    return (isinstance(p, list) and len(p) == 3 and p[0] == "forall" and isinstance(p[2], list)
            and p[2][:1] == ["!"] and ":qid" in p[2] and p[2][p[2].index(":qid") + 1] == "objinv"
            and isinstance(p[2][1], list) and len(p[2][1]) == 3 and p[2][1][0] == "=>" and len(p[1]) == 1)


def _objinv_parts(script: str):
    """(nodes, objinv quantifiers, other conjuncts, ground heap index
    terms) of *script*, or None without objinv quantifiers."""
    if OBJINV_QID not in script:
        return None
    nodes = _parse_sexprs(script)
    quants: list = []
    others: list = []
    for n in nodes:
        if isinstance(n, list) and n[:1] == ["assert"] and len(n) == 2:
            for p in _conjuncts(n[1]):
                (quants if _is_objinv(p) else others).append(p)
    if not quants:
        return None

    def mentions(node, names) -> bool:
        return node in names if isinstance(node, str) else any(mentions(x, names) for x in node)

    universe: dict[str, object] = {}

    def collect(node, bound: frozenset) -> None:
        if isinstance(node, str):
            return
        if node[:1] in (["forall"], ["exists"], ["lambda"]) and len(node) >= 2 and isinstance(node[1], list):
            bound = bound | {b[0] for b in node[1] if isinstance(b, list) and b}
        if len(node) in (3, 4) and node[0] in ("select", "store"):
            arr = _sexpr_to_str(node[1])
            if ("_heap_" in arr or "_tag" in arr) and not mentions(node[2], bound):
                universe.setdefault(_sexpr_to_str(node[2]), node[2])
        for x in node:
            collect(x, bound)

    for o in others:
        collect(o, frozenset())
    return nodes, quants, others, universe


def finite_universe_script(script: str) -> Optional[str]:
    """A strengthening of *script* for finding models of queries with
    quantified object invariants ``forall o. G(o) => P(o)`` (``:qid
    objinv``), which Z3 rarely satisfies by itself.

    U is the set of ground index terms of heap/tag map reads and writes in
    the rest of the query.  Each invariant is replaced by its instances
    ``G(u) => P(u)`` for u in U together with ``forall o. o not in U =>
    not G(o)`` ("no other object is constrained"); as a hint, the leaf map
    constants that G reads are fixed to 0 outside U (``not ext[0]`` for the
    type tables).  Every model of the result satisfies the original
    invariant (objects in U by the instances, all others because G is
    false for them), so ``sat`` is a genuine model of *script*; ``unsat``
    means nothing.  None if there is nothing to rewrite."""
    parsed = _objinv_parts(script)
    if parsed is None:
        return None
    nodes, quants, others, universe = parsed
    if not universe or len(universe) > 400:
        return None
    arrays = {
        n[1] for n in nodes
        if isinstance(n, list) and len(n) == 3 and n[0] == "declare-const"
        and isinstance(n[2], list) and n[2][:1] == ["Array"] and n[2][2:] == ["Int"]
    }
    defs = {o[1]: o[2] for o in others if isinstance(o, list) and len(o) == 3 and o[0] == "=" and isinstance(o[1], str) and o[1] in arrays}
    leaves: set[str] = set()
    exts: set[str] = set()
    for q in quants:
        todo = [q[2][1][1]]
        seen: set[str] = set()
        while todo:
            x = todo.pop()
            if isinstance(x, list):
                todo.extend(x)
                continue
            if x in seen:
                continue
            seen.add(x)
            if x.startswith("v_ext_"):
                exts.add(x)
            elif x in defs:
                todo.append(defs[x])
            elif x in arrays:
                leaves.add(x)
    names = [f"fu_u_{j}" for j in range(len(universe))]
    head: list[str] = [f"(define-fun {nm} () Int {_sexpr_to_str(u)})" for nm, u in zip(names, universe.values())]
    funcs: dict[int, tuple[str, str]] = {}
    for k, q in enumerate(quants):
        v = q[1][0][0]
        head.append(f"(define-fun fu_g_{k} (({v} Int)) Bool {_sexpr_to_str(q[2][1][1])})")
        head.append(f"(define-fun fu_p_{k} (({v} Int)) Bool {_sexpr_to_str(q[2][1][2])})")
        funcs[k] = (f"fu_g_{k}", f"fu_p_{k}")
    extra: list[str] = []
    for i, leaf in enumerate(sorted(leaves)):
        t = "((as const (Array Int Int)) 0)"
        for j, nm in enumerate(names):
            extra.append(f"(declare-const fu_{i}_{j} Int)")
            t = f"(store {t} {nm} fu_{i}_{j})"
        extra.append(f"(assert (= {leaf} {t}))")
    extra.extend(f"(assert (not (select {e} 0)))" for e in sorted(exts))
    out: list[str] = []
    placed = False
    for n in nodes:
        if isinstance(n, list) and n[:1] == ["check-sat"]:
            out.extend(extra)
        if isinstance(n, list) and n[:1] == ["assert"] and len(n) == 2:
            if not placed:
                out.extend(head)
                placed = True
            new: list = []
            for p in _conjuncts(n[1]):
                k = next((i for i, qq in enumerate(quants) if qq is p), None)
                if k is None:
                    new.append(p)
                    continue
                g, b = funcs[k]
                v = p[1][0][0]
                new.append(["forall", p[1], ["=>", ["and"] + [["not", ["=", v, nm]] for nm in names] + [[g, v]], "false"]])
                new.extend(["=>", [g, nm], [b, nm]] for nm in names)
            n = ["assert", ["and"] + new]
        out.append(_sexpr_to_str(n))
    return "\n".join(out) + "\n"


def uses_reach(text: str) -> bool:
    return "reach_ll" in text or "llen_ll" in text


# ---------------------------------------------------------------------------
# Counterexample search for reachability queries (bounded, polarity-aware).
#
# The quantified REACH_PREAMBLE often makes Z3 answer ``unknown`` on queries
# that do have counterexamples.  ``bounded_reach_formulas`` rewrites the
# query into a quantifier-free (in reach) *strengthening* F' of the query F:
# every occurrence of ``reach_ll`` that the query asserts positively is
# replaced by the K-step unfolding ``reach_lo`` (true only when y is met
# within K steps through non-NIL nodes, so it implies the real reach), every
# negative occurrence by ``reach_hi`` (false only when the walk hits NIL
# within K steps without meeting y, so it is implied by the real reach), and
# ``closed_ll`` by its exact definition.  Then every model of F' is a model
# of F with reach_ll/closed_ll read as the real predicates (which satisfy the
# preamble axioms), so ``sat`` of F' is a genuine counterexample.  ``unsat``
# of F' means nothing and is never used.  Occurrences of mixed polarity,
# ``llen_ll`` and ``let`` make the rewrite inapplicable (None).
# ---------------------------------------------------------------------------


class _NoBound(Exception):
    pass


def _bounded_preamble(k: int) -> list[str]:
    lines = [
        f"(define-fun reach_lo0 ((m {_A}) (x Int) (y Int)) Bool (= x y))",
        f"(define-fun reach_hi0 ((m {_A}) (x Int) (y Int)) Bool (or (= x y) (not (= x 0))))",
    ]
    for i in range(1, k + 1):
        for kind in ("lo", "hi"):
            lines.append(
                f"(define-fun reach_{kind}{i} ((m {_A}) (x Int) (y Int)) Bool "
                f"(or (= x y) (and (not (= x 0)) (reach_{kind}{i - 1} m (select m x) y))))"
            )
    lines.append(
        f"(define-fun closed_ll ((m {_A}) (b Int)) Bool (forall ((z Int)) "
        "(=> (and (< 0 z) (< z b)) (and (<= 0 (select m z)) (< (select m z) b)))))"
    )
    return lines


def _contains_reach(node) -> bool:
    if isinstance(node, str):
        return node in ("reach_ll", "llen_ll")
    return any(_contains_reach(n) for n in node)


def _bound_rewrite(node, pol: int, k: int):
    """Rewrite with polarity *pol* (+1 asserted, -1 negated, 0 both)."""
    if isinstance(node, str) or not node:
        if node in ("reach_ll", "llen_ll"):
            raise _NoBound()
        return node
    if _is_unfolding_instance(node) or _is_llen_unfolding_instance(node):
        # A valid formula (an axiom instance) is equivalent to true for the
        # real predicates, wherever it occurs.
        return "true"
    head = node[0]
    if head == "reach_ll":
        if pol == 0 or len(node) != 4 or any(_contains_reach(a) for a in node[1:]):
            raise _NoBound()
        return [f"reach_{'lo' if pol > 0 else 'hi'}{k}"] + node[1:]
    if head in ("llen_ll", "let"):
        if _contains_reach(node):
            raise _NoBound()
        return node
    if not _contains_reach(node):
        return node
    if head in ("and", "or"):
        return [head] + [_bound_rewrite(a, pol, k) for a in node[1:]]
    if head == "not" and len(node) == 2:
        return ["not", _bound_rewrite(node[1], -pol, k)]
    if head == "=>" and len(node) == 3:
        return ["=>", _bound_rewrite(node[1], -pol, k), _bound_rewrite(node[2], pol, k)]
    if head == "ite" and len(node) == 4:
        return ["ite", _bound_rewrite(node[1], 0, k), _bound_rewrite(node[2], pol, k), _bound_rewrite(node[3], pol, k)]
    if head in ("forall", "exists") and len(node) == 3:
        return [head, node[1], _bound_rewrite(node[2], pol, k)]
    if head == "!":
        return _bound_rewrite(node[1], pol, k)
    raise _NoBound()


def _is_unfolding_instance(node) -> bool:
    """``(= (reach_ll m x y) (or (= x y) (and (not (= x 0)) (reach_ll m
    (select m x) y))))``: an instance of the (valid) one-step unfolding axiom
    of REACH_PREAMBLE.  Such an assumption holds for the real predicate, so
    the strengthening may drop it."""
    if not (isinstance(node, list) and len(node) == 3 and node[0] == "="):
        return False
    lhs, rhs = node[1], node[2]
    if not (isinstance(lhs, list) and len(lhs) == 4 and lhs[0] == "reach_ll"):
        return False
    _, m, x, y = lhs
    expected = ["or", ["=", x, y], ["and", ["not", ["=", x, "0"]], ["reach_ll", m, ["select", m, x], y]]]
    return rhs == expected


def _is_llen_unfolding_instance(node) -> bool:
    """``(=> (and (reach_ll m x y) (not (= x y))) (= (llen_ll m x y) (+ 1
    (llen_ll m (select m x) y))))``: an instance of the length equation."""
    if not (isinstance(node, list) and len(node) == 3 and node[0] == "=>"):
        return False
    ante, cons = node[1], node[2]
    if not (isinstance(ante, list) and len(ante) == 3 and ante[0] == "and"):
        return False
    r = ante[1]
    if not (isinstance(r, list) and len(r) == 4 and r[0] == "reach_ll"):
        return False
    _, m, x, y = r
    return ante[2] == ["not", ["=", x, y]] and cons == [
        "=", ["llen_ll", m, x, y], ["+", "1", ["llen_ll", m, ["select", m, x], y]]
    ]


def bounded_reach_formulas(assumptions: list[str], goal: str, k: int) -> Optional[tuple[list[str], str]]:
    """The strengthened query (assumptions, goal) or None; see above."""
    try:
        parsed = [_parse_single_sexpr(a) for a in assumptions]
        new_assumptions = [
            _sexpr_to_str(_bound_rewrite(a, 1, k)) for a in parsed
        ]
        new_goal = _sexpr_to_str(_bound_rewrite(_parse_single_sexpr(goal), -1, k))
    except (_NoBound, ValueError):
        return None
    return new_assumptions, new_goal


class SMTBuilder:
    """Tracks SMT declarations and their mapping back to source variables."""

    def __init__(self) -> None:
        self.declarations: dict[str, str] = {}
        self.origins: dict[str, str] = {}
        self._counter = 0
        # Recursive function definitions derived from helper code:
        # name -> (formals [(name, sort)], result sort, body).
        self.fun_definitions: dict[str, tuple[list[tuple[str, str]], str, str]] = {}
        # Safety mode: Boolean selector constants that guard over-approximating
        # abstractions (loop havoc after unrolling, calls that are not
        # inlined, ...).  A counterexample is *exact* only if it still exists
        # with every selector false.  name -> description.
        self.abstraction_selectors: dict[str, str] = {}
        # Facts about the reachability functions (closedness of the entry
        # heap maps); added to a query only when it uses reach_ll/llen_ll.
        self.reach_facts: list[str] = []

    def used_functions(self, text: str) -> list[str]:
        """Helper functions referenced by *text*, dependencies first."""
        ordered: list[str] = []
        seen: set[str] = set()

        def visit(chunk: str) -> None:
            tokens = word_tokens(chunk)
            for name in self.fun_definitions:
                if name in seen:
                    continue
                if occurs_as_word(name, chunk, tokens):
                    seen.add(name)
                    visit(self.fun_definitions[name][2])
                    ordered.append(name)

        visit(text)
        return ordered

    @staticmethod
    def _sanitize(hint: str) -> str:
        text = _NON_WORD.sub("_", hint)
        text = _UNDERSCORES.sub("_", text).strip("_")
        if not text:
            text = "v"
        # Always use a private prefix so user identifiers cannot collide with
        # SMT-LIB reserved words or built-in function names (and, or, select,
        # store, div, mod, ...).
        return "v_" + text

    def declare(self, hint: str, sort: str, origin: str = "") -> str:
        base = self._sanitize(hint)
        name = base
        while name in self.declarations:
            self._counter += 1
            name = f"{base}_{self._counter}"
        self.declarations[name] = sort
        self.origins[name] = origin or hint
        return name

    def used_names(self, text: str) -> list[str]:
        # One tokenisation of the query instead of one regex scan per
        # declaration (quadratic on large module bodies).  Declared names
        # are sanitised to word characters, so "occurs as a whole word" is
        # exactly "is one of the maximal word-character runs".
        tokens = word_tokens(text)
        return sorted(name for name in self.declarations if occurs_as_word(name, text, tokens))

    def build_query(
        self,
        assumptions: list[str],
        goal: str,
        timeout_ms: Optional[int] = None,
        bitvec_width: Optional[int] = None,
    ) -> str:
        combined = [a for a in assumptions if a != "true"]
        all_text = smt_and(combined) + " " + goal
        reach = uses_reach(all_text)
        if reach and self.reach_facts:
            combined = combined + list(self.reach_facts)
            all_text = smt_and(combined) + " " + goal
        used = self.used_names(all_text)

        lines = ["(set-logic ALL)", "(set-option :produce-models true)"]
        if timeout_ms is not None and timeout_ms > 0:
            lines.append(f"(set-option :timeout {timeout_ms})")
        for name in used:
            sort = self.declarations[name]
            if bitvec_width is not None:
                sort = translate_bv_sort(sort, bitvec_width)
            lines.append(f"(declare-const {name} {sort})")
        if reach:
            if bitvec_width is not None:
                raise ValueError("reachability predicates are not supported with --bitvec")
            lines.extend(REACH_PREAMBLE)
        for fname in self.used_functions(all_text):
            formals, ret_sort, body = self.fun_definitions[fname]
            if bitvec_width is not None:
                formals = [(n, translate_bv_sort(srt, bitvec_width)) for n, srt in formals]
                ret_sort = translate_bv_sort(ret_sort, bitvec_width)
                body = translate_bv_term(body, bitvec_width)
            params = " ".join(f"({n} {srt})" for n, srt in formals)
            lines.append(f"(define-fun-rec {fname} ({params}) {ret_sort} {body})")
        translated_assumptions = combined
        translated_goal = goal
        if bitvec_width is not None:
            translated_assumptions = [
                translate_bv_term(term, bitvec_width) for term in combined
            ]
            translated_goal = translate_bv_term(goal, bitvec_width)
        if translated_assumptions:
            if len(translated_assumptions) == 1:
                lines.append(f"(assert {translated_assumptions[0]})")
            else:
                lines.append(f"(assert (and {' '.join(translated_assumptions)}))")
        lines.append(f"(assert (not {translated_goal}))")
        lines.append("(check-sat)")
        return "\n".join(lines) + "\n"

    def build_bounded_reach_query(
        self,
        assumptions: list[str],
        goal: str,
        k: int,
        timeout_ms: Optional[int] = None,
    ) -> Optional[str]:
        """Counterexample search for a query with reach_ll (see
        bounded_reach_formulas): ``sat`` is a genuine counterexample of
        :meth:`build_query`; any other answer means nothing."""
        combined = [a for a in assumptions if a != "true"]
        if not uses_reach(smt_and(combined) + " " + goal):
            return None
        combined = combined + list(self.reach_facts)
        rewritten = bounded_reach_formulas(combined, goal, k)
        if rewritten is None:
            return None
        combined, goal = rewritten
        all_text = smt_and(combined) + " " + goal
        lines = ["(set-logic ALL)", "(set-option :produce-models true)"]
        if timeout_ms is not None and timeout_ms > 0:
            lines.append(f"(set-option :timeout {timeout_ms})")
        for name in self.used_names(all_text):
            lines.append(f"(declare-const {name} {self.declarations[name]})")
        lines.extend(_bounded_preamble(k))
        for fname in self.used_functions(all_text):
            formals, ret_sort, body = self.fun_definitions[fname]
            params = " ".join(f"({n} {srt})" for n, srt in formals)
            lines.append(f"(define-fun-rec {fname} ({params}) {ret_sort} {body})")
        if combined:
            lines.append(f"(assert (and {' '.join(combined)}))" if len(combined) > 1 else f"(assert {combined[0]})")
        lines.append(f"(assert (not {goal}))")
        lines.append("(check-sat)")
        return "\n".join(lines) + "\n"

    def build_pinned_query(self, assumptions: list[str], goal: str, model_text: str,
                           timeout_ms: Optional[int] = None) -> str:
        """:meth:`build_query` with the declared constants fixed to their
        values in *model_text* (a model of a weaker query; auxiliary model
        functions are copied).  ``sat`` means that model extends to a model
        of the full query: a genuine counterexample."""
        pins: list[str] = []
        aux: dict[str, list] = {}
        consts: list[tuple[str, object]] = []
        for node in _find_define_funs(_parse_sexprs(model_text)):
            if len(node) < 5:
                continue
            name = _sexpr_to_str(node[1])
            if node[2] == [] and name in self.declarations and not self.declarations[name].startswith("(Array"):
                # Scalars only: the heap maps of a model of the weaker query
                # rarely satisfy the dropped invariants; they stay free.
                consts.append((name, node[4]))
            elif node[2] != [] and name not in self.declarations:
                aux[name] = node

        def inline(value):
            # (_ as-array k!N) -> (lambda ((x!0 Int)) body of k!N)
            if isinstance(value, list):
                if len(value) == 3 and value[0] == "_" and value[1] == "as-array" and value[2] in aux:
                    fn = aux[value[2]]
                    return ["lambda", fn[2], inline(fn[4])]
                return [inline(v) for v in value]
            if isinstance(value, str) and value in aux:
                raise ValueError("model function used as a value")
            return value

        try:
            for name, value in consts:
                pins.append(f"(= {name} {_sexpr_to_str(inline(value))})")
        except (ValueError, RecursionError):
            pins = []
        script = None
        if uses_reach(smt_and(list(assumptions)) + " " + goal):
            # The reachability axioms are quantified: check the candidate
            # against the bounded strengthening (sat is still genuine).
            script = self.build_bounded_reach_query(
                list(assumptions) + pins, goal, SolverBackend.BOUNDED_REACH_DEPTHS[-1], timeout_ms
            )
        if script is None:
            script = self.build_query(list(assumptions) + pins, goal, timeout_ms)
        return script

    def build_unfold_once_query(
        self,
        assumptions: list[str],
        goal: str,
        timeout_ms: Optional[int] = None,
    ) -> Optional[str]:
        """The query with every helper function made uninterpreted, plus one
        unfolding of its definition for each application in the query.

        This is an abstraction of :meth:`build_query`: each added equation is
        an instance of the definition, and an uninterpreted function admits
        more models than the defined one.  So ``unsat`` here implies ``unsat``
        of the full query; any other answer means nothing.  It helps Z3 when
        the recursive definitions (``define-fun-rec``) make it lose itself in
        unfolding (the common "fuel 1" situation: an invariant that needs
        exactly one step of a fold).  Returns ``None`` when it does not apply
        (no helper functions, or binders whose variables could occur in an
        application).
        """
        combined = [a for a in assumptions if a != "true"]
        all_text = smt_and(combined) + " " + goal
        funcs = self.used_functions(all_text)
        if not funcs or uses_reach(all_text):
            return None
        if re.search(r"\((forall|exists|let|lambda)\b", all_text):
            return None
        apps: list[str] = []
        seen: set[str] = set()
        for fname in funcs:
            pattern = re.compile(rf"\({re.escape(fname)}(?![A-Za-z0-9_$])")
            for match in pattern.finditer(all_text):
                depth = 0
                end = match.start()
                for k in range(match.start(), len(all_text)):
                    ch = all_text[k]
                    if ch == "(":
                        depth += 1
                    elif ch == ")":
                        depth -= 1
                        if depth == 0:
                            end = k + 1
                            break
                app = all_text[match.start():end]
                if app not in seen:
                    seen.add(app)
                    apps.append(app)
        used = self.used_names(all_text)
        lines = ["(set-logic ALL)", "(set-option :produce-models true)"]
        if timeout_ms is not None and timeout_ms > 0:
            lines.append(f"(set-option :timeout {timeout_ms})")
        for name in used:
            lines.append(f"(declare-const {name} {self.declarations[name]})")
        for fname in funcs:
            formals, ret_sort, _body = self.fun_definitions[fname]
            sorts = " ".join(srt for _n, srt in formals)
            lines.append(f"(declare-fun {fname} ({sorts}) {ret_sort})")
        for app in apps:
            node = _parse_single_sexpr(app)
            if not isinstance(node, list) or not node:
                return None
            fname = node[0]
            formals, _ret, body = self.fun_definitions[fname]
            args = _split_top_level(app)
            if len(args) != len(formals):
                return None
            binds = " ".join(f"({n} {a})" for (n, _srt), a in zip(formals, args))
            lines.append(f"(assert (= {app} (let ({binds}) {body})))")
        if combined:
            lines.append(f"(assert (and {' '.join(combined)}))" if len(combined) > 1 else f"(assert {combined[0]})")
        lines.append(f"(assert (not {goal}))")
        lines.append("(check-sat)")
        return "\n".join(lines) + "\n"


def _split_top_level(app: str) -> list[str]:
    """Argument texts of an application ``(f a1 a2 ...)``."""
    inner = app.strip()[1:-1]
    parts: list[str] = []
    depth = 0
    cur = ""
    for ch in inner:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        if ch.isspace() and depth == 0:
            if cur:
                parts.append(cur)
                cur = ""
            continue
        cur += ch
    if cur:
        parts.append(cur)
    return parts[1:]


# ---------------------------------------------------------------------------
# Obligations and results
# ---------------------------------------------------------------------------


@dataclass
class Obligation:
    label: str
    kind: str
    pos: Pos
    assumptions: list[str]
    goal: str
    trap_code: Optional[int]
    proc_name: str
    description: str
    seq: int
    # Abstract contract role (see roles.Role), when the obligation has one.
    role: Optional[str] = None
    # When set, the obligation is not sent to Z3: its result is UNKNOWN with
    # this reason (e.g. termination of a loop without a decreases hint).
    forced_unknown: Optional[str] = None
    # Safety mode, check inside an inlined callee: ``pos`` is the call site in
    # the reported procedure, ``origin_pos`` the check in the callee.
    origin_pos: Optional[Pos] = None


@dataclass
class ModelBinding:
    name: str
    sort: str
    value: str
    origin: str = ""


@dataclass
class QueryResult:
    status: str  # "proved", "failed", "unknown"
    model: list[ModelBinding]
    reason: Optional[str] = None
    output: str = ""


@dataclass
class ObligationResult:
    obligation: Obligation
    status: str  # "proved", "failed", "unknown"
    model: list[ModelBinding]
    reason: Optional[str] = None
    output: str = ""


# ---------------------------------------------------------------------------
# Z3 backend
# ---------------------------------------------------------------------------


def find_z3(explicit: Optional[str] = None) -> tuple[str, Optional[str]]:
    """Return (z3 executable, library directory to add to LD_LIBRARY_PATH)."""
    repo_root = Path(__file__).resolve().parent.parent
    candidates: list[Path] = []
    if explicit:
        candidates.append(Path(explicit))
    env_z3 = os.environ.get("Z3")
    if env_z3:
        candidates.append(Path(env_z3))
    which = shutil.which("z3")
    if which:
        candidates.append(Path(which))
    candidates.append(repo_root / "vendor" / "z3-root" / "usr" / "bin" / "z3")

    for path in candidates:
        if path.exists() and os.access(path, os.X_OK):
            lib_dir: Optional[str] = None
            maybe = path.parent.parent / "lib" / "x86_64-linux-gnu"
            if maybe.is_dir():
                lib_dir = str(maybe)
            return str(path), lib_dir
    raise SolverError(
        "Z3 executable not found. Install Z3 (e.g. apt install z3), "
        "set the Z3 environment variable, or run scripts/fetch_z3.sh."
    )


def run_smt2(
    script: str,
    *,
    z3_path: Optional[str] = None,
    timeout_ms: int = 10000,
) -> tuple[str, str]:
    """Run an arbitrary SMT-LIB script and return (stdout, stderr)."""
    path, lib_dir = find_z3(z3_path)
    env = os.environ.copy()
    if lib_dir:
        existing = env.get("LD_LIBRARY_PATH", "")
        env["LD_LIBRARY_PATH"] = lib_dir + (":" + existing if existing else "")
    try:
        proc = subprocess.run(
            [path, "-in"],
            input=script,
            capture_output=True,
            text=True,
            env=env,
            timeout=max(10.0, timeout_ms / 1000.0 + 10.0),
        )
    except FileNotFoundError as exc:
        raise SolverError(f"cannot execute Z3 at {path!r}: {exc}") from exc
    except subprocess.TimeoutExpired as exc:
        return "unknown", _timeout_output(exc)
    return proc.stdout, proc.stderr


def _as_text(data) -> str:
    """Normalise captured subprocess output to ``str``.

    ``TimeoutExpired.stdout``/``stderr`` may be ``bytes`` (or ``None``) even
    when the process was started with ``text=True``."""
    if data is None:
        return ""
    if isinstance(data, (bytes, bytearray)):
        return bytes(data).decode("utf-8", errors="replace")
    return str(data)


def _timeout_output(exc: subprocess.TimeoutExpired) -> str:
    return _as_text(exc.stdout) + _as_text(exc.stderr)


def z3_python_version() -> str:
    """Return the installed z3-solver Python package version, if any.

    The verifier itself uses the Z3 binary.  Recording the Python package
    version as well makes accidental divergence visible in cache metadata.
    """
    try:
        from importlib.metadata import version

        return version("z3-solver")
    except Exception:
        return "not installed"


_Z3_VERSION_CACHE: dict[tuple[str, str], str] = {}


def z3_version(z3_path: Optional[str] = None) -> str:
    """Return a human-readable version string for the configured Z3."""
    path, lib_dir = find_z3(z3_path)
    key = (path, lib_dir or "")
    cached = _Z3_VERSION_CACHE.get(key)
    if cached is not None:
        return cached
    env = os.environ.copy()
    if lib_dir:
        existing = env.get("LD_LIBRARY_PATH", "")
        env["LD_LIBRARY_PATH"] = lib_dir + (":" + existing if existing else "")
    try:
        proc = subprocess.run(
            [path, "--version"],
            capture_output=True,
            text=True,
            env=env,
            timeout=10,
        )
        text = (proc.stdout or proc.stderr).strip().splitlines()
        version = text[0].strip() if text else "unknown"
    except (OSError, subprocess.SubprocessError):
        version = "unknown"
    _Z3_VERSION_CACHE[key] = version
    return version


def _parse_sexprs(text: str) -> list:
    tokens = re.findall(r"\(|\)|[^\s()]+", text)
    stack: list[list] = [[]]
    for tok in tokens:
        if tok == "(":
            stack.append([])
        elif tok == ")":
            if len(stack) == 1:
                continue
            node = stack.pop()
            stack[-1].append(node)
        else:
            stack[-1].append(tok)
    return stack[0]


def _sexpr_to_str(node) -> str:
    if isinstance(node, str):
        return node
    return "(" + " ".join(_sexpr_to_str(x) for x in node) + ")"


def _find_define_funs(nodes) -> list[list]:
    found: list[list] = []
    if not isinstance(nodes, list):
        return found
    if nodes and nodes[0] == "define-fun":
        found.append(nodes)
        return found
    for child in nodes:
        if isinstance(child, list):
            found.extend(_find_define_funs(child))
    return found


def parse_model(text: str, origins: Optional[dict[str, str]] = None) -> list[ModelBinding]:
    origins = origins or {}
    bindings: list[ModelBinding] = []
    for node in _find_define_funs(_parse_sexprs(text)):
        if len(node) < 5:
            continue
        name = _sexpr_to_str(node[1])
        sort = _sexpr_to_str(node[3])
        value = _sexpr_to_str(node[4])
        bindings.append(ModelBinding(name, sort, value, origins.get(name, "")))
    bindings.sort(key=lambda b: (b.origin or b.name, b.name))
    return bindings


class Z3Session:
    """One long-lived ``z3 -in`` process for many queries.

    Every query starts with ``(reset)``, which drops all declarations,
    assertions and options, so a query sees exactly what a fresh process
    would.  Output is read up to an ``(echo ...)`` sentinel.  After a
    ``check-sat`` the solver state stays available, so ``(get-model)`` or
    ``(get-info :reason-unknown)`` can follow without solving again
    (:meth:`more`).  A query that exceeds its deadline kills the process
    (the next query starts a new one) and yields ``unknown``.
    """

    SENTINEL = "@@oberon-verifier-end@@"

    def __init__(self, argv: list[str], env: dict[str, str]) -> None:
        self.argv = argv
        self.env = env
        self.proc: Optional[subprocess.Popen] = None
        self._buf = b""

    def _start(self) -> subprocess.Popen:
        if self.proc is None or self.proc.poll() is not None:
            self.proc = subprocess.Popen(
                self.argv,
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                env=self.env,
            )
            self._buf = b""
        return self.proc

    def close(self) -> None:
        if self.proc is not None:
            try:
                self.proc.kill()
                self.proc.wait(timeout=5)
            except Exception:  # pragma: no cover - best effort
                pass
            for pipe in (self.proc.stdin, self.proc.stdout):
                try:
                    if pipe is not None:
                        pipe.close()
                except Exception:  # pragma: no cover
                    pass
            self.proc = None

    def __del__(self) -> None:  # pragma: no cover - interpreter shutdown
        try:
            self.close()
        except Exception:
            pass

    def _exchange(self, commands: str, deadline_s: float) -> Optional[str]:
        import select
        import time

        proc = self._start()
        assert proc.stdin is not None and proc.stdout is not None
        try:
            proc.stdin.write((commands + f'\n(echo "{self.SENTINEL}")\n').encode())
            proc.stdin.flush()
        except (BrokenPipeError, OSError):
            self.close()
            return None
        fd = proc.stdout.fileno()
        end = time.monotonic() + deadline_s
        marker = self.SENTINEL.encode()
        while marker not in self._buf:
            left = end - time.monotonic()
            if left <= 0:
                self.close()
                return None
            ready, _, _ = select.select([fd], [], [], left)
            if not ready:
                continue
            chunk = os.read(fd, 65536)
            if not chunk:
                self.close()
                return None
            self._buf += chunk
        idx = self._buf.index(marker)
        out = self._buf[:idx]
        rest = self._buf[idx + len(marker):]
        self._buf = rest.lstrip(b"\r\n")
        return out.decode(errors="replace")

    def query(self, script: str, deadline_s: float) -> Optional[str]:
        return self._exchange("(reset)\n" + script, deadline_s)

    def more(self, commands: str, deadline_s: float) -> Optional[str]:
        return self._exchange(commands, deadline_s)


class SolverBackend:
    def __init__(
        self,
        z3_path: Optional[str] = None,
        timeout_ms: int = 10000,
        bitvec_width: Optional[int] = None,
        incremental: Optional[bool] = None,
    ) -> None:
        self.z3_path, self.lib_dir = find_z3(z3_path)
        self._local = threading.local()
        self.timeout_ms = timeout_ms
        if bitvec_width is not None and bitvec_width <= 0:
            raise SolverError("bitvec width must be positive")
        self.bitvec_width = bitvec_width
        # One Z3 process for all queries (see Z3Session); set
        # OBERON_VERIFIER_Z3_PROCESS=1 for a fresh process per query.
        if incremental is None:
            incremental = os.environ.get("OBERON_VERIFIER_Z3_PROCESS", "") != "1"
        self.incremental = incremental
        # One session per thread (obligations may be solved in parallel).
        self._local = threading.local()
        self._all_sessions: list[Z3Session] = []
        self._lock = threading.Lock()

    # The time limit is per thread when temporarily lowered (obligations are
    # solved in parallel over one backend): see _limited.
    @property
    def timeout_ms(self) -> int:
        override = getattr(self._local, "timeout_override", None)
        return self._timeout_ms if override is None else override

    @timeout_ms.setter
    def timeout_ms(self, value: int) -> None:
        self._timeout_ms = value

    def _limited(self, limit_ms: int):
        import contextlib

        @contextlib.contextmanager
        def ctx():
            saved = getattr(self._local, "timeout_override", None)
            current = self.timeout_ms
            self._local.timeout_override = min(current, limit_ms) if current else limit_ms
            try:
                yield
            finally:
                self._local.timeout_override = saved

        return ctx()

    @property
    def _session(self) -> Optional[Z3Session]:
        if not self.incremental:
            return None
        session = getattr(self._local, "session", None)
        if session is None:
            session = Z3Session([self.z3_path, "-in"], self._env())
            self._local.session = session
            with self._lock:
                self._all_sessions.append(session)
        return session

    def parallel_map(self, fn, items: list, jobs: int) -> list:
        """``[fn(x) for x in items]`` on a pool of *jobs* worker threads
        kept by this backend (each worker keeps its own Z3 session)."""
        pool = getattr(self, "_pool", None)
        if pool is None or getattr(self, "_pool_jobs", 0) != jobs:
            from concurrent.futures import ThreadPoolExecutor

            if pool is not None:
                pool.shutdown(wait=True)
            pool = ThreadPoolExecutor(max_workers=jobs, thread_name_prefix="z3")
            self._pool, self._pool_jobs = pool, jobs
        return list(pool.map(fn, items))

    def close(self) -> None:
        pool = getattr(self, "_pool", None)
        if pool is not None:
            pool.shutdown(wait=True)
            self._pool = None
        with self._lock:
            for session in self._all_sessions:
                session.close()
            self._all_sessions.clear()
        self._local = threading.local()

    def _env(self) -> dict[str, str]:
        env = os.environ.copy()
        if self.lib_dir:
            existing = env.get("LD_LIBRARY_PATH", "")
            env["LD_LIBRARY_PATH"] = self.lib_dir + (":" + existing if existing else "")
        return env

    def _deadline(self) -> float:
        return max(10.0, self.timeout_ms / 1000.0 + 10.0)

    def _run(self, script: str) -> tuple[str, str]:
        if self._session is not None:
            out = self._session.query(script, self._deadline())
            return ("unknown", "") if out is None else (out, "")
        env = self._env()
        try:
            proc = subprocess.run(
                [self.z3_path, "-in"],
                input=script,
                capture_output=True,
                text=True,
                env=env,
                timeout=max(10.0, self.timeout_ms / 1000.0 + 10.0),
            )
        except FileNotFoundError as exc:
            raise SolverError(f"cannot execute Z3 at {self.z3_path!r}: {exc}") from exc
        except subprocess.TimeoutExpired as exc:
            return "unknown", _timeout_output(exc)
        return proc.stdout, proc.stderr

    def quick_valid(self, builder: SMTBuilder, assumptions: list[str], goal: str, timeout_ms: int) -> bool:
        """``unsat`` of the negated goal within *timeout_ms* (no model, no
        fallbacks): a cheap validity test used to choose inferred loop
        invariants.  ``False`` means "not shown", never "invalid"."""
        script = builder.build_query(assumptions, goal, timeout_ms, bitvec_width=self.bitvec_width)
        stdout, _stderr = self._run(script)
        return bool(stdout.strip()) and stdout.strip().splitlines()[0].strip() == "unsat"

    def check(self, builder: SMTBuilder, assumptions: list[str], goal: str) -> QueryResult:
        heavy = [a for a in assumptions if OBJINV_QID in a]
        if heavy and self.bitvec_width is None:
            # Quantified object-invariant assumptions make Z3 slow and often
            # ``unknown``.  Solve without them first: ``unsat`` of the weaker
            # query is a proof; a model of it is a counterexample if the full
            # query is satisfiable with the same constant values.
            light = [a for a in assumptions if OBJINV_QID not in a]
            with self._limited(self.LIGHT_TIMEOUT_MS):
                first = self._check_plain(builder, light, goal)
            if first.status == "proved":
                return first
            # Ground instances of the invariants (no matching loops): unsat
            # is a proof.
            inst = instantiated_objinv_script(
                builder.build_query(assumptions, goal, min(self.timeout_ms or self.INST_TIMEOUT_MS, self.INST_TIMEOUT_MS),
                                    bitvec_width=self.bitvec_width)
            )
            if inst is not None:
                stdout, _ = self._run(inst)
                if stdout.strip().splitlines()[:1] == ["unsat"]:
                    return QueryResult("proved", [], output=stdout)
            if first.status == "failed" and first.output:
                pinned = builder.build_pinned_query(
                    assumptions, goal, first.output, min(self.timeout_ms, 3000) if self.timeout_ms else 3000
                )
                stdout, _ = self._run(pinned)
                # Z3 skips an erroneous command and goes on: only a clean
                # "sat" counts.
                if stdout.strip().splitlines()[:1] == ["sat"] and "(error" not in stdout:
                    return first
                # Finite-universe strengthening of the pinned query: its
                # models are models of the full query (finite_universe_script).
                strong = finite_universe_script(pinned)
                if strong is not None:
                    stdout, _ = self._run(strong)
                    if stdout.strip().splitlines()[:1] == ["sat"] and "(error" not in stdout:
                        return first
            if first.status == "failed":
                # The model of the weaker query does not extend: look for
                # another one, in the finite-universe strengthening of the
                # full query (its models are models of the full query).
                full = builder.build_query(assumptions, goal, min(self.timeout_ms, 3000) if self.timeout_ms else 3000,
                                           bitvec_width=self.bitvec_width)
                strong = finite_universe_script(full)
                if strong is not None:
                    stdout, _ = self._run(strong + "(get-model)\n")
                    if stdout.strip().splitlines()[:1] == ["sat"] and "(error" not in stdout:
                        return QueryResult("failed", parse_model(stdout, builder.origins),
                                           reason="finite-universe model", output=stdout)
            if inst is not None:
                # The ground instances did not prove it: the quantified
                # query rarely does better, so it gets a short limit.
                with self._limited(self.AFTER_INST_TIMEOUT_MS):
                    return self._check_plain(builder, assumptions, goal)
        return self._check_plain(builder, assumptions, goal)

    def _check_plain(self, builder: SMTBuilder, assumptions: list[str], goal: str) -> QueryResult:
        if self.bitvec_width is None:
            unfold = builder.build_unfold_once_query(
                assumptions, goal, min(self.timeout_ms, 2000) if self.timeout_ms else 2000
            )
            if unfold is not None:
                stdout, _stderr = self._run(unfold)
                status = stdout.strip().splitlines()[0].strip() if stdout.strip() else ""
                if status == "unsat":
                    return QueryResult("proved", [], output=stdout)
        base = builder.build_query(
            assumptions,
            goal,
            self.timeout_ms,
            bitvec_width=self.bitvec_width,
        )
        stdout, stderr = self._run(base)
        session_live = self._session is not None and self._session.proc is not None
        status = stdout.strip().splitlines()[0].strip() if stdout.strip() else ""
        if status not in {"sat", "unsat", "unknown"}:
            raise SolverError(f"unexpected Z3 response: {stdout!r} {stderr!r}")

        if status == "unsat":
            return QueryResult("proved", [], output=stdout)
        if status == "sat" and session_live:
            # Same session, solver state kept: no second solve.
            more = self._session.more("(get-model)", self._deadline())  # type: ignore[union-attr]
            if more is not None:
                model_stdout = stdout + more
                return QueryResult("failed", parse_model(model_stdout, builder.origins), output=model_stdout)
        if status == "unknown" and self.bitvec_width is None and uses_reach(base):
            reason_out = ""
            if session_live:
                reason_out = self._session.more("(get-info :reason-unknown)", self._deadline()) or ""  # type: ignore[union-attr]
            found = self._bounded_reach_counterexample(builder, assumptions, goal)
            if found is not None:
                return found
            return self._unknown_result(stdout + reason_out, "")
        if status == "unknown" and session_live:
            more = self._session.more("(get-info :reason-unknown)", self._deadline())  # type: ignore[union-attr]
            if more is not None:
                return self._unknown_result(stdout + more, "")
        if status == "sat":
            model_stdout, model_stderr = self._run(base + "(get-model)\n")
            return QueryResult(
                "failed",
                parse_model(model_stdout, builder.origins),
                output=model_stdout + model_stderr,
            )
        reason_stdout, reason_stderr = self._run(base + "(get-info :reason-unknown)\n")
        return self._unknown_result(reason_stdout, reason_stderr)

    BOUNDED_REACH_DEPTHS = (6,)
    LIGHT_TIMEOUT_MS = 10000
    # Object invariants: the query with ground instances, and the quantified
    # query after it (see check).
    INST_TIMEOUT_MS = 5000
    AFTER_INST_TIMEOUT_MS = 3000
    # Re-establishing an object invariant is often not provable without
    # ownership (UNKNOWN anyway): a shorter limit for these obligations.
    OBJINV_TIMEOUT_MS = 4000

    def _bounded_reach_counterexample(
        self, builder: SMTBuilder, assumptions: list[str], goal: str
    ) -> Optional[QueryResult]:
        """After ``unknown`` on a reachability query: search for a genuine
        counterexample with the bounded strengthening (see
        bounded_reach_formulas).  Only ``sat`` is used."""
        for k in self.BOUNDED_REACH_DEPTHS:
            script = builder.build_bounded_reach_query(
                assumptions, goal, k, min(self.timeout_ms, 2000) if self.timeout_ms else 2000
            )
            if script is None:
                return None
            stdout, _ = self._run(script + "(get-model)\n")
            lines = stdout.strip().splitlines()
            if lines and lines[0].strip() == "sat" and "(error" not in stdout:
                return QueryResult(
                    "failed", parse_model(stdout, builder.origins),
                    reason=f"bounded reachability (depth {k})", output=stdout,
                )
        return None

    @staticmethod
    def _unknown_result(reason_stdout: str, reason_stderr: str) -> QueryResult:
        reason = None
        match = re.search(r":reason-unknown\s+\"?([^\s)\"]+)\"?", reason_stdout)
        if match:
            reason = match.group(1)
        if not reason:
            first = (reason_stdout + reason_stderr).strip().splitlines()
            reason = "unknown"
            if first:
                reason = first[0]
        return QueryResult("unknown", [], reason=reason, output=reason_stdout + reason_stderr)

    def check_obligation(self, builder: SMTBuilder, obligation: Obligation) -> ObligationResult:
        if obligation.label.startswith("object invariant"):
            with self._limited(self.OBJINV_TIMEOUT_MS):
                result = self.check(builder, obligation.assumptions, obligation.goal)
        else:
            result = self.check(builder, obligation.assumptions, obligation.goal)
        return ObligationResult(
            obligation,
            result.status,
            result.model,
            reason=result.reason,
            output=result.output,
        )


__all__ = [
    "smt_int",
    "smt_bool",
    "smt_and",
    "smt_or",
    "SMTBuilder",
    "translate_bv_sort",
    "translate_bv_term",
    "Obligation",
    "ModelBinding",
    "QueryResult",
    "ObligationResult",
    "SolverBackend",
    "find_z3",
    "run_smt2",
    "z3_version",
    "z3_python_version",
    "parse_model",
]
