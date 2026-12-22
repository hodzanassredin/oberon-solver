"""Ownership ghost fields for object invariants (seventh round):
examples/owned_ring.obn proves, broken twins do not."""

from __future__ import annotations

import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module
from oberon_verifier.errors import SemanticError

from test_objinv import by_label, objinv, run, z3_available

ROOT = Path(__file__).resolve().parent.parent
RING = (ROOT / "examples" / "owned_ring.obn").read_text()
ANCHOR = "  (* Length of the cached piece. *)"

BROKEN = RING.replace(ANCHOR, """  (* Splits without the back link of the successor. *)
  PROCEDURE SplitNoPrev*(T: Text);
    VAR p, q: Piece;
  BEGIN
    IF (T # NIL) & (T.trailer # NIL) THEN
      p := T.pce; NEW(q); q.len := 0; q.next := p.next; p.next := q; q.prev := p
    END
  END SplitNoPrev;

  (* Links a piece of another text into the ring of T. *)
  PROCEDURE Steal*(T, U: Text);
  BEGIN
    IF (T # NIL) & (T.trailer # NIL) & (U # NIL) & (U.trailer # NIL) & (T # U) THEN
      T.trailer.next := U.pce
    END
  END Steal;

  (* Two texts share one trailer. *)
  PROCEDURE Share*(T, U: Text);
  BEGIN
    IF (T # NIL) & (T.trailer # NIL) & (U # NIL) & (T # U) THEN U.trailer := T.trailer; U.pce := T.pce END
  END Share;

  (* Unlinks the piece after the trailer: it keeps its owner (there is no
     ownership release), so its invariant fails. *)
  PROCEDURE Unlink*(T: Text);
    VAR p: Piece;
  BEGIN
    IF (T # NIL) & (T.trailer # NIL) THEN
      p := T.trailer.next;
      IF p # T.trailer THEN T.trailer.next := p.next; p.next.prev := T.trailer; T.pce := T.trailer END
    END
  END Unlink;

""" + ANCHOR)

# A copy of a piece (p^ := q^) does not copy the ghost owner: the copy is
# unowned, so its stale links break nothing.
COPY = RING.replace(ANCHOR, """  PROCEDURE Copy*(T: Text): INTEGER;
    VAR q: Piece; n: INTEGER;
  BEGIN n := 0;
    IF (T # NIL) & (T.trailer # NIL) THEN NEW(q); q^ := T.pce^; n := q.len END
    RETURN n
  END Copy;

""" + ANCHOR)


@unittest.skipUnless(z3_available(), "Z3 is not installed")
class OwnershipTests(unittest.TestCase):
    def test_example_proves(self) -> None:
        for safety in (False, True):
            report = by_label(run(RING, safety=safety))
            bad = [(p, l, s) for p, items in report.items() for l, s in items if s != "proved"]
            self.assertEqual(bad, [], safety)
            self.assertTrue(objinv(report["Split"]))

    def test_broken_twins_are_not_proved(self) -> None:
        report = by_label(run(BROKEN, only={"SplitNoPrev", "Steal", "Share", "Unlink", "Open"}))
        for proc in ("SplitNoPrev", "Steal", "Share", "Unlink"):
            self.assertTrue(objinv(report[proc]) - {"proved"}, (proc, report[proc]))
        self.assertEqual(objinv(report["Open"]), {"proved"})

    def test_overflow_counterexample_under_invariants(self) -> None:
        # The quantified invariants are in the query; the counterexample of
        # the weaker query is confirmed by the finite-universe strengthening.
        src = RING.replace(ANCHOR, """  PROCEDURE Shrink*(T: Text; off: INTEGER);
  BEGIN
    IF (T # NIL) & (T.trailer # NIL) THEN T.pce.prev.len := T.pce.prev.len - off END
  END Shrink;

""" + ANCHOR)
        report = by_label(run(src, safety=True, only={"Shrink"}))
        self.assertIn("failed", {s for l, s in report["Shrink"] if "overflow" in l})
        self.assertEqual({s for l, s in report["Shrink"] if l.startswith("NIL")}, {"proved"})

    def test_finite_universe_script(self) -> None:
        from oberon_verifier.smt import finite_universe_script, run_smt2

        script = """(set-logic ALL)
(declare-const v_own (Array Int Int))
(declare-const v_heap_next (Array Int Int))
(declare-const v_tag (Array Int Int))
(declare-const v_ext_P (Array Int Bool))
(declare-const p Int)
(assert (and (> p 0) (not (= (select v_own p) 0))
  (forall ((q Int)) (! (=> (and (> q 0) (or (select v_ext_P (select v_tag q)) (not (= (select v_own q) 0))))
     (=> (not (= (select v_own q) 0)) (and (not (= (select v_heap_next q) 0))
        (= (select v_own (select v_heap_next q)) (select v_own q)))))
     :pattern ((select v_heap_next q)) :qid objinv))))
(assert (= (select v_heap_next p) p))
(check-sat)
"""
        strong = finite_universe_script(script)
        self.assertIsNotNone(strong)
        self.assertNotIn("objinv", strong)
        out, _ = run_smt2(strong, timeout_ms=5000)
        self.assertEqual(out.strip().splitlines()[0], "sat")
        # A query whose invariant is violated by every candidate stays unsat.
        bad = script.replace("(assert (= (select v_heap_next p) p))", "(assert (= (select v_heap_next p) 0))")
        out, _ = run_smt2(finite_universe_script(bad), timeout_ms=5000)
        self.assertEqual(out.strip().splitlines()[0], "unsat")

    def test_instantiated_objinv_script(self) -> None:
        from oberon_verifier.smt import instantiated_objinv_script, run_smt2

        script = """(set-logic ALL)
(declare-const v_own (Array Int Int))
(declare-const v_heap_next (Array Int Int))
(declare-const p Int)
(assert (and (> p 0) (not (= (select v_own p) 0))
  (forall ((q Int)) (! (=> (> q 0) (=> (not (= (select v_own q) 0))
        (and (> (select v_heap_next q) 0) (= (select v_own (select v_heap_next q)) (select v_own q)))))
     :pattern ((select v_heap_next q)) :qid objinv))))
(assert (not (forall ((x Int)) (=> (= x (select v_heap_next p)) (not (= (select v_own (select v_heap_next x)) 0))))))
(check-sat)
"""
        inst = instantiated_objinv_script(script)
        self.assertIsNotNone(inst)
        self.assertNotIn("objinv", inst.replace("objinv_", ""))
        self.assertNotIn("(forall", inst)
        # Two steps along next from an owned piece: proved by instances at
        # the skolem witness and its neighbour.
        out, _ = run_smt2(inst, timeout_ms=5000)
        self.assertEqual(out.strip().splitlines()[0], "unsat")

    def test_record_copy_leaves_owner(self) -> None:
        report = by_label(run(COPY, only={"Copy"}))
        self.assertEqual({s for _l, s in report["Copy"]}, {"proved"})

    def test_backward_walk_needs_ownership(self) -> None:
        # Without the ghost field (and its invariants) the prev walk of
        # Move is not proved NIL-free.
        start = RING.index("    (*@ ghost field")
        end = RING.index("  (* An empty ring")
        plain = RING[:start] + RING[end:]
        report = by_label(run(plain, safety=True, only={"Move"}))
        self.assertTrue([s for l, s in report["Move"] if l.startswith("NIL") and s != "proved"])

    def test_code_may_not_name_the_ghost_field(self) -> None:
        src = RING.replace("n := T.pce.prev.next.len", "n := T.pce.prev.next.len; IF T.pce.owner = T THEN n := 0 END")
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(src))
        clash = RING.replace("RECORD len: INTEGER; prev, next: Piece END", "RECORD len: INTEGER; owner: INTEGER; prev, next: Piece END")
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(clash))
        badlink = RING.replace("links: next, prev", "links: next, len")
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(badlink))


if __name__ == "__main__":
    unittest.main()
