"""Heap invariants (Reach/ListLen list segments), global invariants,
Houdini loop-invariant inference in safety mode, and term compaction."""

from __future__ import annotations

import time
import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import SemanticError
from oberon_verifier.smt import REACH_PREAMBLE, SolverBackend, find_z3

ROOT = Path(__file__).resolve().parent.parent


def z3_available() -> bool:
    try:
        return find_z3() is not None
    except Exception:  # pragma: no cover
        return False


def run(source: str, *, safety: bool = False, only=None):
    info = analyze_module(parse_module(source), "<test>")
    return verify_module(info, solver=SolverBackend(timeout_ms=10000), safety=safety, keep_going=True, only=only)


def statuses(report) -> dict[str, list[tuple[str, str]]]:
    out: dict[str, list[tuple[str, str]]] = {}
    for proc in report.procedures:
        out[proc.name] = [(r.obligation.label, r.status) for r in proc.results]
    return out


NEGATIVE = """
MODULE Neg;
  TYPE
    Node* = POINTER TO NodeDesc;
    NodeDesc* = RECORD val*: INTEGER; next: Node END;
  VAR head: Node;
(*@ module invariant: Reach(head, NIL, next) *)

  PROCEDURE SelfLoop*;
    VAR q: Node;
  BEGIN NEW(q); q.next := q; head := q
  END SelfLoop;

  PROCEDURE Cycle*;
  BEGIN IF head # NIL THEN head.next := head END
  END Cycle;

  PROCEDURE CycleTail*;
  BEGIN IF (head # NIL) & (head.next # NIL) THEN head.next.next := head END
  END CycleTail;

  PROCEDURE Garbage*(p: Node);
  BEGIN head := p
  END Garbage;

  PROCEDURE NoInv*(): INTEGER;
    VAR p: Node; n: INTEGER;
  BEGIN n := 0; p := head;
    WHILE p # NIL DO (*@ decreases: ListLen(p, NIL, next)
                        invariant: TRUE *)
      INC(n); p := p.next
    END
    RETURN n
  END NoInv;

  PROCEDURE Unlink*;
  BEGIN IF (head # NIL) & (head.next # NIL) THEN head.next := head.next.next END
  END Unlink;

  PROCEDURE InsertSecond*;
    VAR q: Node;
  BEGIN IF head # NIL THEN NEW(q); q.next := head.next; head.next := q END
  END InsertSecond;
BEGIN head := NIL
END Neg.
"""

RING_BAD = """
MODULE RingBad;
  TYPE
    Piece* = POINTER TO PieceDesc;
    PieceDesc* = RECORD len*: INTEGER; next: Piece END;
  VAR trailer: Piece;
(*@ module invariant: (trailer # NIL) & Reach(trailer.next, trailer, next) *)

  PROCEDURE Cut*;
  BEGIN trailer.next := NIL
  END Cut;

  PROCEDURE Detach*;
    VAR p: Piece;
  BEGIN NEW(p); p.next := p; trailer.next := p
  END Detach;
BEGIN NEW(trailer); trailer.next := trailer
END RingBad.
"""


@unittest.skipUnless(z3_available(), "Z3 is not installed")
class ReachTests(unittest.TestCase):
    def test_examples_prove_completely(self) -> None:
        for name in ("list_reach.obn", "piece_ring.obn"):
            source = (ROOT / "examples" / name).read_text()
            report = run(source)
            bad = [
                (p, label, st) for p, items in statuses(report).items() for label, st in items if st != "proved"
            ]
            self.assertEqual(bad, [], name)

    def test_broken_lists_are_not_proved(self) -> None:
        report = statuses(run(NEGATIVE))
        for proc in ("SelfLoop", "Cycle", "CycleTail", "Garbage"):
            inv = [st for label, st in report[proc] if label.startswith("module invariant")]
            self.assertTrue(any(st != "proved" for st in inv), (proc, report[proc]))
        variant = [st for label, st in report["NoInv"] if label.startswith("loop variant")]
        self.assertTrue(variant and all(st != "proved" for st in variant), report["NoInv"])
        # Updates that keep the list acyclic are proved (frame rules).
        for proc in ("Unlink", "InsertSecond"):
            self.assertTrue(all(st == "proved" for _l, st in report[proc]), (proc, report[proc]))

    def test_broken_ring_is_not_proved(self) -> None:
        report = statuses(run(RING_BAD))
        for proc in ("Cut", "Detach"):
            inv = [st for label, st in report[proc] if label.startswith("module invariant")]
            self.assertTrue(inv and all(st != "proved" for st in inv), (proc, report[proc]))

    def test_axioms_are_not_contradictory_on_a_small_list(self) -> None:
        # A concrete 2-node list satisfies all axioms; Z3 must not find the
        # axioms plus these facts unsatisfiable.
        import subprocess

        z3, lib = find_z3()
        script = "\n".join(REACH_PREAMBLE) + (
            "\n(declare-const m (Array Int Int))(assert (closed_ll m 5))(assert (reach_ll m 1 0))"
            "(assert (= (select m 1) 2))(assert (= (select m 2) 0))(assert (= (llen_ll m 1 0) 2))"
            "(set-option :timeout 5000)(check-sat)\n"
        )
        env = None
        if lib:
            import os

            env = dict(os.environ, LD_LIBRARY_PATH=lib)
        out = subprocess.run([z3, "-in"], input=script, capture_output=True, text=True, env=env).stdout
        self.assertNotIn("unsat", out)

    def test_reach_needs_a_pointer_field(self) -> None:
        src = """
MODULE R;
  TYPE N = POINTER TO D; D = RECORD v: INTEGER; next: N END;
  VAR h: N;
(*@ module invariant: Reach(h, NIL, v) *)
  PROCEDURE P*; BEGIN END P;
END R.
"""
        report = run(src)
        self.assertTrue(report.skipped or any(r.status != "proved" for p in report.procedures for r in p.results))


GLOBAL = """
MODULE G;
  CONST Max = 10;
  TYPE Obj = POINTER TO ObjDesc; ObjDesc = RECORD key: INTEGER END;
  VAR n: INTEGER; tab: ARRAY Max OF Obj;
(*@ global invariant: (0 <= n) & (n <= Max) & (FORALL i: (0 <= i) & (i < n) -> (tab[i] # NIL)) *)

  PROCEDURE Add(k: INTEGER);
    VAR o: Obj;
  BEGIN
    IF n < Max THEN NEW(o); o.key := k; tab[n] := o; INC(n) END
  END Add;

  PROCEDURE Find(k: INTEGER): INTEGER;
    VAR i: INTEGER;
  BEGIN i := 0;
    WHILE (i < n) & (tab[i].key # k) DO INC(i) END
    RETURN i
  END Find;

  PROCEDURE Rec(d: INTEGER): INTEGER;
    VAR r: INTEGER;
  BEGIN r := 0;
    IF d > 0 THEN r := Rec(d - 1); r := Rec(d - 1) END;
    IF n > 0 THEN r := tab[n - 1].key END
    RETURN r
  END Rec;

  PROCEDURE Break;
  BEGIN n := Max + 1
  END Break;
BEGIN Add(1)
END G.
"""


@unittest.skipUnless(z3_available(), "Z3 is not installed")
class GlobalInvariantTests(unittest.TestCase):
    def test_global_invariant_in_safety_mode(self) -> None:
        report = statuses(run(GLOBAL, safety=True))
        # Array accesses and NIL dereferences are proved from the invariant,
        # also after the recursive call that is not inlined (Rec).
        for proc in ("Add", "Find", "Rec"):
            for label, st in report[proc]:
                if "termination" in label:
                    continue
                self.assertEqual(st, "proved", (proc, label))
        # Find's loop terminates: the ranking function n - i is guessed.
        self.assertIn(("loop variant non-negative (inferred decreases n - i)", "proved"), report["Find"])
        broken = [st for label, st in report["Break"] if label.startswith("global invariant")]
        self.assertEqual(broken, ["failed"])
        body = [st for label, st in report["<module>"] if label.startswith("global invariant")]
        self.assertTrue(body and all(st == "proved" for st in body), report["<module>"])

    def test_houdini_can_be_switched_off(self) -> None:
        import oberon_verifier.verifier as V

        saved = V.HOUDINI
        V.HOUDINI = False
        try:
            report = statuses(run(GLOBAL, safety=True, only={"Find"}))
        finally:
            V.HOUDINI = saved
        self.assertTrue(any(label == "loop termination" and st == "unknown" for label, st in report["Find"]))


INFER_OK = """
MODULE H;
  TYPE N = POINTER TO D; D = RECORD next: N; v: INTEGER END;
  VAR root: N;
  PROCEDURE Last*(): INTEGER;
    VAR x: N; r: INTEGER;
  BEGIN
    r := 0; x := root;
    IF x # NIL THEN
      WHILE x.next # NIL DO x := x.next END;
      r := x.v
    END
    RETURN r
  END Last;
END H.
"""

BAD_CANDIDATE = """
MODULE B;
  TYPE N = POINTER TO D; D = RECORD next: N; v: INTEGER END;
  VAR root: N;
  PROCEDURE Walk*(): INTEGER;
    VAR x: N; r: INTEGER;
  BEGIN
    r := 0; x := root;
    WHILE (x # NIL) & (r < 100) DO INC(r); x := x.next END;
    RETURN x.v + r
  END Walk;
END B.
"""


@unittest.skipUnless(z3_available(), "Z3 is not installed")
class HoudiniTests(unittest.TestCase):
    def test_non_nil_loop_invariant_is_inferred(self) -> None:
        report = statuses(run(INFER_OK, safety=True))
        nil = [st for label, st in report["Last"] if label == "NIL dereference"]
        self.assertTrue(nil and all(st == "proved" for st in nil), report["Last"])

    def test_wrong_candidate_is_dropped(self) -> None:
        # x may be NIL after the loop: x # NIL is not an invariant, and the
        # dereference after the loop must not be proved.
        report = statuses(run(BAD_CANDIDATE, safety=True))
        after = [st for label, st in report["Walk"] if label == "NIL dereference"]
        self.assertIn("failed", after)


STARS = """
MODULE S;
  CONST N = 6;
  TYPE F = POINTER TO FD; P = RECORD x, y, dx, dy: INTEGER END;
    FD = RECORD s: ARRAY N OF P END;
  PROCEDURE R*(f: F; x0, y0: INTEGER);
  BEGIN
    f.s[0].x := x0; f.s[0].y := y0; f.s[0].dx := 2; f.s[0].dy := 4;
    f.s[1].x := x0; f.s[1].y := y0; f.s[1].dx := 3; f.s[1].dy := 9;
    f.s[2].x := x0; f.s[2].y := y0; f.s[2].dx := -5; f.s[2].dy := -2;
    f.s[3].x := x0; f.s[3].y := y0; f.s[3].dx := -10; f.s[3].dy := 8;
    f.s[4].x := x0; f.s[4].y := y0; f.s[4].dx := -7; f.s[4].dy := -4;
    f.s[5].x := x0; f.s[5].y := y0; f.s[5].dx := 8; f.s[5].dy := -10;
    ASSERT(f.s[5].dy = -10); ASSERT(f.s[0].x = x0)
  END R;
END S.
"""


@unittest.skipUnless(z3_available(), "Z3 is not installed")
class CompactionTests(unittest.TestCase):
    def test_repeated_heap_element_writes_stay_linear(self) -> None:
        # Stars.Restore: each write rebuilds the heap map around the old one
        # twice; without naming large terms the term doubles per write.
        start = time.monotonic()
        report = statuses(run(STARS, safety=True))
        self.assertLess(time.monotonic() - start, 20)
        asserts = [st for label, st in report["R"] if "ASSERT" in label or "assert" in label]
        self.assertTrue(asserts and all(st == "proved" for st in asserts), report["R"])


class SyntaxTests(unittest.TestCase):
    def test_reach_arity_checked(self) -> None:
        src = """
MODULE R;
  TYPE N = POINTER TO D; D = RECORD next: N END;
  VAR h: N;
(*@ module invariant: Reach(h, NIL) *)
END R.
"""
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(src), "<test>")


if __name__ == "__main__":
    unittest.main()
