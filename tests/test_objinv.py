"""Object (heap) invariants, annotation-layer contracts for third-party
procedures, inferred return facts, and the bounded counterexample search
for reachability queries (sixth round)."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import SemanticError
from oberon_verifier.parser import load_annotation_layer
from oberon_verifier.smt import SolverBackend, bounded_reach_formulas, find_z3

ROOT = Path(__file__).resolve().parent.parent


def z3_available() -> bool:
    try:
        return find_z3() is not None
    except Exception:  # pragma: no cover
        return False


def run(source: str, *, safety: bool = False, layer: str | None = None, only=None):
    module = parse_module(source)
    if layer is not None:
        with tempfile.TemporaryDirectory() as tmp:
            Path(tmp, f"{module.name}.ann").write_text(layer, encoding="utf-8")
            module.annotations.extend(load_annotation_layer(tmp, module.name))
    info = analyze_module(module, "<test>", asserts_make_helpers=not safety)
    return verify_module(info, solver=SolverBackend(timeout_ms=10000), safety=safety, only=only)


def by_label(report) -> dict[str, list[tuple[str, str]]]:
    out: dict[str, list[tuple[str, str]]] = {}
    for proc in report.procedures:
        out.setdefault(proc.name, []).extend((r.obligation.label, r.status) for r in proc.results)
    return out


def objinv(items: list[tuple[str, str]]) -> set[str]:
    return {st for label, st in items if label.startswith("object invariant")}


TEXT = (ROOT / "examples" / "text_objects.obn").read_text()

# Broken twins of examples/text_objects.obn.
BROKEN = TEXT.replace(
    "  PROCEDURE Inc(c: Counter);",
    """  PROCEDURE Cut*(T: Text);
  BEGIN IF (T # NIL) & (T.trailer # NIL) THEN T.trailer.next := NIL END
  END Cut;

  PROCEDURE OpenOpen*(T: Text);
    VAR Q: Piece;
  BEGIN IF T # NIL THEN NEW(Q); Q.len := 0; T.trailer := Q END
  END OpenOpen;

  PROCEDURE Detach*(T: Text);
    VAR q: Piece;
  BEGIN IF (T # NIL) & (T.trailer # NIL) THEN NEW(q); q.next := q; T.trailer.next := q END
  END Detach;

  PROCEDURE Leak*(): Text;
    VAR T: Text; Q: Piece;
  BEGIN NEW(T); NEW(Q); T.trailer := Q
    RETURN T
  END Leak;

  PROCEDURE DecBad(c: Counter);
  BEGIN IF c # NIL THEN DEC(c.n) END
  END DecBad;

  PROCEDURE DownBad*;
  BEGIN DecBad(count)
  END DownBad;

  PROCEDURE Inc(c: Counter);""",
)


@unittest.skipUnless(z3_available(), "Z3 is not installed")
class ObjectInvariantTests(unittest.TestCase):
    def test_example_proves(self) -> None:
        for safety in (False, True):
            report = by_label(run(TEXT, safety=safety))
            bad = [(p, l, s) for p, items in report.items() for l, s in items if s != "proved"]
            self.assertEqual(bad, [], safety)
            # Every procedure checks the invariants at exit.
            self.assertTrue(objinv(report["Count"]))

    def test_broken_twins_are_not_proved(self) -> None:
        report = by_label(run(BROKEN))
        for proc in ("Cut", "OpenOpen", "Detach", "Leak", "DecBad"):
            self.assertTrue(objinv(report[proc]) - {"proved"}, (proc, report[proc]))
        # NEW: a new object's invariant must hold at exit (Leak), and the
        # untouched procedures still prove.
        self.assertEqual(objinv(report["Open"]), {"proved"})

    def test_fresh_object_must_satisfy_exported_invariant(self) -> None:
        unguarded = TEXT.replace(
            "(*@ object invariant Text: (self.trailer # NIL) -> Reach(self.trailer.next, self.trailer, next) *)",
            "(*@ object invariant Text: self.trailer # NIL *)",
        )
        report = by_label(run(unguarded))
        fresh = [s for l, s in report["<module>"] if "(new object)" in l]
        self.assertEqual(fresh, ["failed"])

    def test_invariant_may_not_read_exported_fields(self) -> None:
        src = """
MODULE E;
  TYPE T* = POINTER TO D; D* = RECORD n*: INTEGER END;
  (*@ object invariant T: self.n >= 0 *)
  PROCEDURE P*(t: T); BEGIN END P;
END E.
"""
        with self.assertRaises(SemanticError):
            run(src)
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(
                "MODULE E; TYPE R = RECORD n: INTEGER END; (*@ object invariant R: TRUE *) END E."))

    def test_layer_object_invariant_and_abstracted_calls(self) -> None:
        # The invariant in a layer; a call that is not inlined (recursion)
        # re-establishes it, so the walk after the call is still safe.
        src = """
MODULE L;
  TYPE
    P = POINTER TO PD; PD = RECORD next: P END;
    T* = POINTER TO TD; TD* = RECORD t: P END;
  PROCEDURE Rec(x: T; k: INTEGER);
  BEGIN IF k > 0 THEN Rec(x, k - 1) END
  END Rec;
  PROCEDURE First*(x: T): P;
    VAR p: P;
  BEGIN p := NIL;
    IF (x # NIL) & (x.t # NIL) THEN Rec(x, 100); p := x.t.next.next END
    RETURN p
  END First;
END L.
"""
        layer = "(*@ object invariant T: (self.t # NIL) -> Reach(self.t.next, self.t, next) *)\n"
        without = by_label(run(src, safety=True, only={"First"}))
        self.assertTrue([s for l, s in without["First"] if l.startswith("NIL") and s != "proved"])
        report = by_label(run(src, safety=True, layer=layer, only={"First"}))
        bad = [(l, s) for l, s in report["First"] if s != "proved"]
        self.assertEqual(bad, [])


LAYER_SRC = """
MODULE C;
  TYPE N* = POINTER TO ND; ND* = RECORD v*: INTEGER; next*: N END;
  VAR a: ARRAY 10 OF INTEGER;

  PROCEDURE Get(i: INTEGER): INTEGER;
  BEGIN RETURN a[i]
  END Get;

  PROCEDURE Use*(): INTEGER;
  BEGIN RETURN Get(3)
  END Use;

  PROCEDURE UseBad*(): INTEGER;
  BEGIN RETURN Get(12)
  END UseBad;

  PROCEDURE Make(k: INTEGER): N;
    VAR n: N;
  BEGIN IF k > 0 THEN n := Make(k - 1) ELSE NEW(n) END
    RETURN n
  END Make;

  PROCEDURE Size(k: INTEGER): INTEGER;
    VAR r: INTEGER;
  BEGIN IF k > 0 THEN r := Size(k - 1) + 0 ELSE r := 5 END
    RETURN r
  END Size;

  PROCEDURE Pick*(k: INTEGER): INTEGER;
  BEGIN RETURN a[Size(k)]
  END Pick;
END C.
"""


@unittest.skipUnless(z3_available(), "Z3 is not installed")
class LayerContractTests(unittest.TestCase):
    def test_requires_from_layer(self) -> None:
        layer = "(*@ procedure Get\n      requires: (0 <= i) & (i < 10) *)\n"
        before = by_label(run(LAYER_SRC, safety=True, only={"Get"}))
        self.assertIn("failed", {s for _l, s in before["Get"]})
        after = by_label(run(LAYER_SRC, safety=True, layer=layer, only={"Get", "Use", "UseBad"}))
        self.assertEqual({s for _l, s in after["Get"]}, {"proved"})
        self.assertEqual({s for l, s in after["Use"] if l.startswith("precondition")}, {"proved"})
        self.assertEqual({s for l, s in after["UseBad"] if l.startswith("precondition")}, {"failed"})

    def test_ensures_from_layer_checked_and_used(self) -> None:
        good = "(*@ procedure Size\n      ensures: (0 <= result) & (result < 10) *)\n"
        report = by_label(run(LAYER_SRC, safety=True, layer=good, only={"Size", "Pick"}))
        self.assertEqual({s for l, s in report["Size"] if l.startswith("postcondition")}, {"proved"})
        self.assertEqual({s for l, s in report["Pick"] if l.startswith("array bounds")}, {"proved"})
        plain = by_label(run(LAYER_SRC, safety=True, only={"Pick"}))
        self.assertTrue({s for l, s in plain["Pick"] if l.startswith("array bounds")} - {"proved"})
        # A wrong postcondition fails at the callee's exit.
        bad = "(*@ procedure Size\n      ensures: result = 4 *)\n"
        report = by_label(run(LAYER_SRC, safety=True, layer=bad, only={"Size"}))
        self.assertIn("failed", {s for l, s in report["Size"] if l.startswith("postcondition")})

    def test_unknown_procedure_in_layer(self) -> None:
        with self.assertRaises(SemanticError):
            run(LAYER_SRC, layer="(*@ procedure Nope\n      requires: TRUE *)\n")


RET_SRC = """
MODULE Ret;
  TYPE N* = POINTER TO ND; ND* = RECORD v*: INTEGER END;
  PROCEDURE Rec(k: INTEGER): N;
    VAR n: N;
  BEGIN IF k <= 0 THEN NEW(n) ELSE n := Rec(k - 1) END
    RETURN n
  END Rec;
  PROCEDURE Maybe(k: INTEGER): N;
    VAR n: N;
  BEGIN n := NIL; IF k <= 0 THEN NEW(n) ELSE n := Maybe(k - 1) END
    RETURN n
  END Maybe;
  PROCEDURE Maybe2(k: INTEGER): N;
    VAR n: N;
  BEGIN IF k > 5 THEN n := NIL ELSIF k <= 0 THEN NEW(n) ELSE n := Maybe2(k - 1) END
    RETURN n
  END Maybe2;
  PROCEDURE UseRec*(k: INTEGER): INTEGER;
  BEGIN RETURN Rec(k).v
  END UseRec;
  PROCEDURE UseMaybe*(k: INTEGER): INTEGER;
  BEGIN RETURN Maybe2(k).v
  END UseMaybe;
END Ret.
"""


@unittest.skipUnless(z3_available(), "Z3 is not installed")
class ReturnFactTests(unittest.TestCase):
    def test_non_nil_result_inferred_only_when_proved(self) -> None:
        report = by_label(run(RET_SRC, safety=True, only={"UseRec", "UseMaybe"}))
        self.assertEqual({s for l, s in report["UseRec"] if l.startswith("NIL")}, {"proved"})
        self.assertTrue({s for l, s in report["UseMaybe"] if l.startswith("NIL")} - {"proved"})


SCOPE = """
MODULE Scope;
  TYPE
    Object* = POINTER TO ObjDesc;
    ObjDesc* = RECORD lev*: INTEGER; next, dsc: Object END;
  VAR topScope*: Object;
(*@ global invariant: Reach(topScope, NIL, dsc) *)

  PROCEDURE CloseScope*;
  BEGIN topScope := topScope.dsc
  END CloseScope;

  PROCEDURE CloseSafe*;
  BEGIN IF topScope # NIL THEN topScope := topScope.dsc END
  END CloseSafe;

  PROCEDURE OpenScope*;
    VAR s: Object;
  BEGIN NEW(s); s.dsc := topScope; s.next := NIL; topScope := s
  END OpenScope;
BEGIN topScope := NIL; OpenScope
END Scope.
"""


@unittest.skipUnless(z3_available(), "Z3 is not installed")
class BoundedReachTests(unittest.TestCase):
    def test_real_counterexample_is_fail_not_unknown(self) -> None:
        report = by_label(run(SCOPE, safety=True))
        self.assertEqual({s for l, s in report["CloseScope"] if l.startswith("NIL")}, {"failed"})
        self.assertEqual({s for _l, s in report["CloseSafe"]}, {"proved"})
        self.assertEqual({s for _l, s in report["OpenScope"]}, {"proved"})

    def test_rewrite_is_polarity_aware(self) -> None:
        a = ["(reach_ll m x 0)", "(not (reach_ll m y 0))"]
        out = bounded_reach_formulas(a, "(=> (reach_ll m z 0) (> x 0))", 2)
        self.assertIsNotNone(out)
        assumptions, goal = out
        self.assertEqual(assumptions[0], "(reach_lo2 m x 0)")
        self.assertEqual(assumptions[1], "(not (reach_hi2 m y 0))")
        # The goal is negated in the query: its antecedent is asserted.
        self.assertEqual(goal, "(=> (reach_lo2 m z 0) (> x 0))")
        # Mixed polarity, llen_ll and let are not rewritten.
        self.assertIsNone(bounded_reach_formulas(["(= b (reach_ll m x 0))"], "true", 2))
        self.assertIsNone(bounded_reach_formulas(["(> (llen_ll m x 0) 1)"], "true", 2))


if __name__ == "__main__":
    unittest.main()
