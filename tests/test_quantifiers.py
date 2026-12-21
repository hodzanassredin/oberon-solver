from __future__ import annotations

import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import SemanticError, SolverError
from oberon_verifier.proof_engine import HandoffPacket
from oberon_verifier.smt import SMTBuilder, SolverBackend, find_z3
from oberon_verifier.verifier import ProcedureVerifier, _packet_for_obligation

ROOT = Path(__file__).resolve().parent.parent


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class QuantifierTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def verify(self, source: str, filename: str = "<test>"):
        info = analyze_module(parse_module(source), filename)
        return verify_module(info, solver=self.solver), info

    def test_quantified_helper_and_assert(self) -> None:
        source = """
        MODULE M;
        (*@ function: IsZero(a: ARRAY OF INTEGER): BOOLEAN
            definition: IsZero(a) = FORALL i: (0 <= i) & (i < LEN(a)) -> a[i] = 0 *)
        PROCEDURE P*(a: ARRAY OF INTEGER);
        (*@ requires: IsZero(a)
            ensures:  TRUE *)
        BEGIN
          ASSERT(IsZero(a))
        END P;
        END M.
        """
        report, info = self.verify(source, "iszero.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertIn("IsZero", info.spec_functions)
        reasons = [
            r.reason or ""
            for p in report.procedures
            for r in p.results
        ]
        self.assertTrue(any(reason.startswith("proof engine") for reason in reasons))

    def test_binary_search_goal_114_in_annotations(self) -> None:
        source = """
        MODULE BS;
        (*@ function: IsSorted(a: ARRAY OF INTEGER): BOOLEAN
            definition: IsSorted(a) = FORALL i, j: 0 <= i < j < LEN(a) -> a[i] <= a[j]
            function: AllLess(a: ARRAY OF INTEGER; lo: INTEGER; key: INTEGER): BOOLEAN
            definition: AllLess(a, lo, key) = FORALL i: lo <= i < LEN(a) -> a[i] < key *)
        PROCEDURE Step*(a: ARRAY OF INTEGER; lo, mid, hi, key: INTEGER);
        (*@ requires: (0 <= lo) & (mid < hi) & (hi <= LEN(a)) & (lo <= mid) &
                      IsSorted(a) & AllLess(a, lo, key) & (a[mid] < key)
            ensures:  TRUE *)
        BEGIN
          ASSERT(AllLess(a, mid + 1, key))
        END Step;
        END BS.
        """
        report, _ = self.verify(source, "bs.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertTrue(
            any(
                r.obligation.kind == "assert"
                for p in report.procedures
                for r in p.results
            )
        )

    def test_proof_packet_keeps_named_helper_definitions(self) -> None:
        source = """
        MODULE M;
        (*@ function: Positive(x: INTEGER): BOOLEAN
            definition: Positive(x) = (x > 0)
            function: AllPositive(a: ARRAY OF INTEGER): BOOLEAN
            definition: AllPositive(a) = FORALL i: 0 <= i < LEN(a) -> Positive(a[i]) *)
        PROCEDURE P*(a: ARRAY OF INTEGER);
        (*@ requires: AllPositive(a)
            ensures:  TRUE *)
        BEGIN
          ASSERT(AllPositive(a))
        END P;
        END M.
        """
        info = analyze_module(parse_module(source), "named_helpers.obn")
        report = verify_module(info, solver=self.solver)
        self.assertTrue(report.ok, report.result_count())
        proc = info.procs["P"]
        builder = SMTBuilder()
        verifier = ProcedureVerifier(info, proc, builder)
        obligations = verifier.verify()
        packet = None
        for obligation in obligations:
            candidate = _packet_for_obligation(obligation, builder)
            if candidate is not None:
                packet = candidate
                break
        self.assertIsNotNone(packet)
        assert packet is not None
        self.assertEqual(
            {definition.name for definition in packet.definitions},
            {"Positive", "AllPositive"},
        )
        self.assertEqual(getattr(packet.goal, "name", None), "AllPositive")
        self.assertTrue(
            any(
                getattr(formula, "name", None) == "AllPositive"
                for formula in packet.assumptions.values()
            )
        )
        roundtrip = HandoffPacket.from_dict(packet.to_dict())
        self.assertEqual(
            {definition.name for definition in roundtrip.definitions},
            {"Positive", "AllPositive"},
        )
        self.assertEqual(getattr(roundtrip.goal, "name", None), "AllPositive")

    def test_direct_quantifier_in_assert_and_loop_invariant(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER);
        (*@ requires: n >= 0
            ensures:  TRUE *)
        VAR i: INTEGER;
        BEGIN
          i := 0;
          WHILE i < n DO
            ASSERT(FORALL k: (0 <= k) & (k < n) -> k >= 0);
            i := i + 1
          END;
          ASSERT(EXISTS j: (j = n) -> TRUE)
        END P;
        END M.
        """
        report, _ = self.verify(source, "quant_assert.obn")
        self.assertTrue(report.ok, report.result_count())
        kinds = {
            r.obligation.kind
            for p in report.procedures
            for r in p.results
        }
        self.assertIn("loop_entry", kinds)
        self.assertIn("loop_preservation", kinds)

    def test_integer_helper_return(self) -> None:
        source = """
        MODULE M;
        (*@ function: Add(a, b: INTEGER): INTEGER
            definition: Add(a, b) = a + b *)
        PROCEDURE P*(x: INTEGER);
        (*@ requires: Add(x, 1) = x + 1
            ensures:  TRUE *)
        BEGIN
          ASSERT(TRUE)
        END P;
        END M.
        """
        report, _ = self.verify(source, "add.obn")
        self.assertTrue(report.ok, report.result_count())

    def test_old_and_result_inside_quantified_ensures(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Inc*(VAR x: INTEGER);
        (*@ requires: x >= 0
            ensures:  FORALL i: (i = 0) -> (x = old x + 1) *)
        BEGIN
          x := x + 1
        END Inc;
        PROCEDURE F*(x: INTEGER): INTEGER;
        (*@ requires: TRUE
            ensures:  FORALL i: (i = 0) -> (result = x) *)
        BEGIN
          RETURN x
        END F;
        END M.
        """
        report, _ = self.verify(source, "quant_old_result.obn")
        self.assertTrue(report.ok, report.result_count())
        reasons = [
            r.reason or ""
            for p in report.procedures
            for r in p.results
        ]
        self.assertTrue(any(reason.startswith("proof engine") for reason in reasons))

    def test_quantified_type_invariant(self) -> None:
        source = """
        MODULE M;
        TYPE (*@ invariant: RInv *) R = RECORD a: ARRAY 2 OF INTEGER END;
        PROCEDURE RInv(VAR r: R);
        BEGIN
          ASSERT(FORALL i: (0 <= i) & (i < 2) -> r.a[i] >= 0)
        END RInv;
        PROCEDURE P*(VAR r: R);
        (*@ requires: TRUE
            ensures:  TRUE *)
        BEGIN
          ASSERT(TRUE)
        END P;
        END M.
        """
        report, _ = self.verify(source, "quant_invariant.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertTrue(
            any(
                r.obligation.kind == "type_invariant"
                for p in report.procedures
                for r in p.results
            )
        )

    def test_bitvec_quantifier_example(self) -> None:
        source = (ROOT / "examples" / "binary_search_spec.obn").read_text(
            encoding="utf-8"
        )
        info = analyze_module(parse_module(source), "binary_search_spec.obn")
        solver = SolverBackend(timeout_ms=10000, bitvec_width=32)
        report = verify_module(info, solver=solver)
        # The proof pipeline is disabled in --bitvec mode, so the quantified
        # helper loop invariants may stay unknown; nothing may fail, and the
        # goal that uses the helpers must then not count as proved.
        counts = report.result_count()
        self.assertEqual(counts["failed"], 0, counts)
        step = [
            r
            for p in report.procedures
            if p.name == "BinarySearchStep"
            for r in p.results
        ]
        self.assertEqual(len(step), 1)
        if counts["unknown"]:
            self.assertEqual(step[0].status, "unknown")
            self.assertIn("relies on helper", step[0].reason or "")

    def test_old_style_annotations_still_work(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Inc*(VAR x: INTEGER);
        (*@ requires: x >= 0
            ensures:  x = old x + 1 *)
        BEGIN
          x := x + 1
        END Inc;
        END M.
        """
        report, _ = self.verify(source, "legacy.obn")
        self.assertTrue(report.ok, report.result_count())

    def test_helper_name_collision_with_module_identifier(self) -> None:
        source = """
        MODULE M;
        CONST F = 1;
        (*@ function: F(x: INTEGER): BOOLEAN
            definition: F(x) = (x = 0) *)
        PROCEDURE P*;
        BEGIN ASSERT(TRUE) END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source), "collision.obn")
        self.assertIn("collides with a module identifier", ctx.exception.message)

    def test_recursive_helper_is_rejected(self) -> None:
        source = """
        MODULE M;
        (*@ function: F(x: INTEGER): BOOLEAN
            definition: F(x) = F(x) *)
        PROCEDURE P*;
        BEGIN ASSERT(TRUE) END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source), "recursive.obn")
        self.assertIn("recursive", ctx.exception.message)

    def test_helper_global_reference_is_rejected(self) -> None:
        source = """
        MODULE M;
        VAR g: INTEGER;
        (*@ function: F(x: INTEGER): BOOLEAN
            definition: F(x) = (g = x) *)
        PROCEDURE P*;
        BEGIN ASSERT(TRUE) END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source), "global.obn")
        self.assertIn("unknown identifier 'g'", ctx.exception.message)

    def test_helper_definition_requires_signature(self) -> None:
        source = """
        MODULE M;
        (*@ definition: F(x) = (x = 0) *)
        PROCEDURE P*;
        BEGIN ASSERT(TRUE) END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source), "missing.obn")
        self.assertIn("without signature", ctx.exception.message)

    def test_quantifier_variable_cannot_collide_with_helper(self) -> None:
        source = """
        MODULE M;
        (*@ function: F(x: INTEGER): BOOLEAN
            definition: F(x) = (x = 0) *)
        PROCEDURE P*(x: INTEGER);
        (*@ requires: FORALL F: (F = 0) -> TRUE
            ensures:  TRUE *)
        BEGIN
          ASSERT(TRUE)
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source), "quant_collision.obn")
        self.assertIn("collides with a specification function", ctx.exception.message)


if __name__ == "__main__":
    unittest.main()
