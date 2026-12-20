from __future__ import annotations

import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import SemanticError, SolverError
from oberon_verifier.smt import SolverBackend, find_z3

ROOT = Path(__file__).resolve().parent.parent


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class ControlFlowTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def verify(self, source: str, filename: str = "<test>"):
        module = parse_module(source)
        info = analyze_module(module, filename)
        return verify_module(info, solver=self.solver), info

    def test_control_flow_example(self) -> None:
        source = (ROOT / "examples" / "control_flow.obn").read_text(encoding="utf-8")
        report, _ = self.verify(source, "control_flow.obn")
        self.assertTrue(report.ok, report.result_count())
        kinds = {r.obligation.kind for p in report.procedures for r in p.results}
        self.assertIn("case_exhaustive", kinds)
        self.assertIn("loop_variant", kinds)
        self.assertIn("loop_entry", kinds)
        self.assertIn("loop_preservation", kinds)

    def test_case_exhaustiveness_obligation(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER);
        (*@ requires: (x = 0) OR (x = 1)
            ensures:  TRUE *)
        BEGIN
          CASE x OF
            0: ASSERT(TRUE)
          | 1: ASSERT(TRUE)
          END
        END P;
        END M.
        """
        report, _ = self.verify(source, "case_exhaustive.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertTrue(
            any(
                r.obligation.kind == "case_exhaustive"
                for p in report.procedures
                for r in p.results
            )
        )

    def test_case_not_exhaustive_fails(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER);
        (*@ requires: TRUE
            ensures:  TRUE *)
        BEGIN
          CASE x OF
            0: ASSERT(TRUE)
          | 1: ASSERT(TRUE)
          END
        END P;
        END M.
        """
        report, _ = self.verify(source, "case_not_exhaustive.obn")
        self.assertFalse(report.ok)
        failed = [
            r for p in report.procedures for r in p.results
            if r.status == "failed"
        ]
        self.assertTrue(any(r.obligation.kind == "case_exhaustive" for r in failed))

    def test_case_overlapping_labels_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER);
        BEGIN
          CASE x OF
            0..5: ASSERT(TRUE)
          | 5..10: ASSERT(TRUE)
          ELSE ASSERT(TRUE)
          END
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.verify(source, "case_overlap.obn")
        self.assertIn("overlapping CASE labels", ctx.exception.message)

    def test_for_without_user_invariants_has_auto_invariant(self) -> None:
        source = """
        MODULE M;
        PROCEDURE LoopNothing*(n: INTEGER);
        (*@ requires: TRUE
            ensures:  TRUE *)
        VAR i: INTEGER;
        BEGIN
          FOR i := 1 TO n DO
            ASSERT(TRUE)
          END
        END LoopNothing;
        END M.
        """
        report, _ = self.verify(source, "for_auto.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertTrue(
            any(
                r.obligation.kind == "loop_entry"
                for p in report.procedures
                for r in p.results
            )
        )

    def test_for_control_mutation_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER);
        VAR i: INTEGER;
        BEGIN
          FOR i := 1 TO n DO
            i := i + 1
          END
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.verify(source, "for_mutate.obn")
        self.assertIn("FOR control variable", ctx.exception.message)

    def test_for_control_is_undefined_after_loop(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER; VAR i: INTEGER);
        (*@ requires: n >= 1
            ensures:  i = 0 *)
        BEGIN
          i := 0;
          FOR i := 1 TO n DO
            ASSERT(TRUE)
          END
        END P;
        END M.
        """
        report, _ = self.verify(source, "for_undef.obn")
        self.assertFalse(report.ok)
        failed = [
            r for p in report.procedures for r in p.results
            if r.status == "failed"
        ]
        self.assertTrue(any(r.obligation.kind == "postcondition" for r in failed))

    def test_repeat_requires_invariant(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER; VAR i: INTEGER);
        BEGIN
          i := 0;
          REPEAT
            i := i + 1
          UNTIL i >= n
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.verify(source, "repeat_no_inv.obn")
        self.assertIn("loop needs leading invariant", ctx.exception.message)


if __name__ == "__main__":
    unittest.main()
