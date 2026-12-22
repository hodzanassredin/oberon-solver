"""--pure: contracts read from executable Oberon-07 code only (no (*@ *))."""

from __future__ import annotations

import unittest
from pathlib import Path

from oberon_verifier.errors import SemanticError, SolverError
from oberon_verifier.parser import parse_module
from oberon_verifier.pure import purify, ranking_candidates, verify_pure
from oberon_verifier.smt import find_z3

ROOT = Path(__file__).resolve().parent.parent
PURE = ROOT / "examples" / "pure"


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


def counts(report) -> dict[str, int]:
    return report.result_count()


def labels(report, status: str) -> list[str]:
    return [r.obligation.label for p in report.procedures for r in p.results if r.status == status]


class PureConventions(unittest.TestCase):
    def test_annotations_rejected(self) -> None:
        src = "MODULE M;\nPROCEDURE P*(x: INTEGER);\n(*@ requires: x > 0 *)\nBEGIN END P;\nEND M.\n"
        with self.assertRaises(SemanticError):
            verify_pure(src)

    def test_roles_from_position(self) -> None:
        src = """MODULE M;
VAR g: INTEGER;
PROCEDURE F*(x: INTEGER; VAR y: INTEGER): INTEGER;
VAR r, y0, t: INTEGER;
BEGIN
  ASSERT(x >= 0);
  y0 := y;
  t := 2 * x;
  r := x + 1;
  y := y + 1;
  ASSERT(r > x);
  ASSERT(y = y0 + 1);
  ASSERT(t = 2 * x)
  RETURN r
END F;
END M.
"""
        info = purify(parse_module(src))
        roles = [(c.role, c.text) for c in info.clauses]
        self.assertIn(("requires", "(x >= 0)"), roles)
        self.assertIn(("ensures", "(result > x)"), roles)
        self.assertIn(("ensures", "(y = (old (y) + 1))"), roles)
        # t is a plain local (assigned after the entry prefix): stays a check.
        self.assertIn("check", [r for r, _ in roles])

    def test_snapshot_written_again_is_not_old(self) -> None:
        src = """MODULE M;
PROCEDURE P*(VAR y: INTEGER);
VAR y0: INTEGER;
BEGIN
  y0 := y;
  y := y + 1;
  y0 := y0 + 1;
  ASSERT(y = y0)
END P;
END M.
"""
        info = purify(parse_module(src))
        self.assertEqual([c.role for c in info.clauses], ["check"])

    def test_invariant_by_name(self) -> None:
        src = """MODULE M;
TYPE T* = RECORD n*: INTEGER END;
PROCEDURE TInv*(VAR t: T);
BEGIN ASSERT(t.n >= 0) END TInv;
END M.
"""
        info = purify(parse_module(src))
        self.assertEqual(info.invariant_links, [("T", "TInv")])

    def test_ranking_candidates(self) -> None:
        from oberon_verifier.parser import Parser

        cond = Parser.parse_spec_expression("(0 <= i) & (i < LEN(a))", 1)
        self.assertEqual(ranking_candidates(cond, written={"i"}), ["LEN(a) - i", "i - 0 + 1"])
        cond = Parser.parse_spec_expression("lo <= hi", 1)
        self.assertEqual(ranking_candidates(cond, written={"lo"}), ["hi - lo + 1"])
        self.assertEqual(ranking_candidates(cond, written={"x"}), [])


@unittest.skipUnless(z3_available(), "Z3 is not available")
class PureVerify(unittest.TestCase):
    def test_examples_prove(self) -> None:
        overflow = {"adler32.obn", "first_zero.obn", "huffman.obn"}
        for name in ["loop.obn", "function.obn", "calls.obn", "globals.obn", "arrays.obn",
                     "ring_invariant.obn", "bounded_buffer.obn", *sorted(overflow)]:
            with self.subTest(name=name):
                src = (PURE / name).read_text(encoding="utf-8")
                report, info = verify_pure(src, name, verify_kwargs={"check_overflow": name in overflow})
                c = counts(report)
                self.assertEqual((c["failed"], c["unknown"]), (0, 0), labels(report, "failed") + labels(report, "unknown"))
                self.assertTrue(all(loop.chosen for loop in info.loops), name)

    def test_wrong_postcondition_fails(self) -> None:
        src = """MODULE M;
PROCEDURE Inc*(VAR x: INTEGER);
VAR x0: INTEGER;
BEGIN
  x0 := x;
  x := x + 2;
  ASSERT(x = x0 + 1)
END Inc;
END M.
"""
        report, _ = verify_pure(src)
        self.assertIn("postcondition #1", labels(report, "failed"))

    def test_caller_uses_derived_precondition(self) -> None:
        src = """MODULE M;
PROCEDURE P*(x: INTEGER);
BEGIN
  ASSERT(x > 0)
END P;
PROCEDURE Q*;
BEGIN
  P(0)
END Q;
END M.
"""
        report, _ = verify_pure(src)
        self.assertIn("precondition #1 of P", labels(report, "failed"))

    def test_no_ranking_function_is_unknown(self) -> None:
        src = """MODULE M;
PROCEDURE P*(n: INTEGER);
VAR i, k: INTEGER;
BEGIN
  i := 0; k := 0;
  WHILE k = 0 DO
    ASSERT(TRUE);
    i := i + 1;
    IF i > n THEN k := 1 END
  END
END P;
END M.
"""
        report, info = verify_pure(src)
        self.assertEqual(info.loops[0].chosen, None)
        self.assertIn("loop termination", labels(report, "unknown"))
        self.assertEqual(counts(report)["failed"], 0)

    def test_wrong_candidate_is_skipped(self) -> None:
        src = """MODULE M;
PROCEDURE P*(n, m: INTEGER);
VAR i: INTEGER;
BEGIN
  i := n;
  WHILE (i > 0) & (i < m) DO
    ASSERT(TRUE);
    i := i - 1
  END
END P;
END M.
"""
        report, info = verify_pure(src)
        self.assertEqual(info.loops[0].chosen, "i - 0")
        self.assertEqual(counts(report)["failed"], 0)


if __name__ == "__main__":
    unittest.main()
