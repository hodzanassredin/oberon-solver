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
class Phase5Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)
        cls.bv_solver = SolverBackend(timeout_ms=10000, bitvec_width=32)

    def verify(self, source: str, solver: SolverBackend | None = None, filename: str = "<test>"):
        module = parse_module(source)
        info = analyze_module(module, filename)
        return verify_module(info, solver=solver or self.solver), info

    def test_loop_variant_decreases(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Count*(n: INTEGER; VAR i: INTEGER);
        (*@ requires: n >= 0
            ensures:  i = n *)
        BEGIN
          i := 0;
          WHILE i < n DO
            ASSERT((i >= 0) & (i <= n), 110);
            ASSERT((n - i) >= 0, 119);
            i := i + 1
          END
        END Count;
        END M.
        """
        report, _ = self.verify(source, filename="variant.obn")
        self.assertTrue(report.ok, report.result_count())
        variants = [
            r for p in report.procedures for r in p.results
            if r.obligation.kind == "loop_variant"
        ]
        self.assertTrue(variants)
        self.assertTrue(all(r.status == "proved" for r in variants))
        self.assertTrue(all(r.obligation.trap_code == 119 for r in variants))

    def test_loop_variant_accepts_zero_on_left(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Count*(n: INTEGER; VAR i: INTEGER);
        (*@ requires: n >= 0
            ensures:  i = n *)
        BEGIN
          i := 0;
          WHILE i < n DO
            ASSERT((i >= 0) & (i <= n), 110);
            ASSERT(0 <= (n - i), 119);
            i := i + 1
          END
        END Count;
        END M.
        """
        report, _ = self.verify(source, filename="variant_zero_left.obn")
        self.assertTrue(report.ok, report.result_count())

    def test_loop_variant_not_decreasing_fails(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Bad*(n: INTEGER; VAR i: INTEGER);
        (*@ requires: n >= 0
            ensures:  TRUE *)
        BEGIN
          i := 0;
          WHILE i < n DO
            ASSERT((i >= 0) & (i <= n), 110);
            ASSERT((n - i) >= 0, 119);
            i := i
          END
        END Bad;
        END M.
        """
        report, _ = self.verify(source, filename="variant_bad.obn")
        self.assertFalse(report.ok)
        failed = [r for p in report.procedures for r in p.results if r.status == "failed"]
        self.assertTrue(any(r.obligation.kind == "loop_variant" for r in failed))

    def test_malformed_variant_assertion_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER; VAR i: INTEGER);
        BEGIN
          i := 0;
          WHILE i < n DO
            ASSERT(TRUE, 119);
            i := i + 1
          END
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.verify(source, filename="variant_malformed.obn")
        self.assertIn("V >= 0", ctx.exception.message)

    def test_bitvec_overflow_is_honest(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Overflow*(x: INTEGER);
        (*@ requires: x = 2147483647
            ensures:  x + 1 = -2147483648 *)
        BEGIN
          ASSERT(TRUE)
        END Overflow;
        END M.
        """
        module = parse_module(source)
        info = analyze_module(module, "overflow.obn")
        int_report = verify_module(info, solver=self.solver)
        bv_report = verify_module(info, solver=self.bv_solver)
        self.assertFalse(int_report.ok)
        self.assertTrue(bv_report.ok, bv_report.result_count())

    def test_bitvec_ring_and_modulo(self) -> None:
        source = (ROOT / "examples" / "ring.obn").read_text(encoding="utf-8")
        report, _ = self.verify(source, solver=self.bv_solver, filename="ring_bv.obn")
        self.assertTrue(report.ok, report.result_count())

        source2 = """
        MODULE M;
        PROCEDURE Q*(x: INTEGER);
        (*@ requires: x = -5
            ensures:  (x MOD 2) = 1 *)
        BEGIN
          ASSERT(TRUE)
        END Q;
        END M.
        """
        report2, _ = self.verify(source2, solver=self.bv_solver, filename="mod_bv.obn")
        self.assertTrue(report2.ok, report2.result_count())


if __name__ == "__main__":
    unittest.main()
