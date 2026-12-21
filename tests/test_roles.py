"""Contract roles, role tags, loop annotations and helper procedures."""

from __future__ import annotations

import unittest

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import ParseError, SemanticError, SolverError
from oberon_verifier.roles import Role, normalize_tag
from oberon_verifier.smt import SolverBackend, find_z3


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


def analyze(source: str):
    return analyze_module(parse_module(source), "<test>")


class RoleSyntaxTests(unittest.TestCase):
    def test_two_argument_assert_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER);
        BEGIN ASSERT(x >= 0, 100) END P;
        END M.
        """
        with self.assertRaises(ParseError) as ctx:
            parse_module(source)
        self.assertIn("exactly one argument", ctx.exception.message)

    def test_tag_normalisation(self) -> None:
        self.assertEqual(normalize_tag("  Loop   Invariant ", 1, 1), "loop invariant")
        self.assertEqual(normalize_tag("requires #2", 1, 1), "requires #2")
        self.assertEqual(normalize_tag("ensures", 1, 1), "ensures")
        with self.assertRaises(ParseError):
            normalize_tag("precondition", 1, 1)
        with self.assertRaises(ParseError):
            normalize_tag("check #1", 1, 1)

    def test_unknown_tag_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER);
        BEGIN ASSERT(x >= 0) (*@ trap 100 *) END P;
        END M.
        """
        with self.assertRaises(ParseError) as ctx:
            parse_module(source)
        self.assertIn("allowed tags", ctx.exception.message)

    def test_stray_annotation_in_body_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(VAR x: INTEGER);
        BEGIN x := 0; (*@ check *) x := 1 END P;
        END M.
        """
        with self.assertRaises(ParseError) as ctx:
            parse_module(source)
        self.assertIn("not attached", ctx.exception.message)

    def test_loop_invariant_tag_must_be_leading(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER; VAR i: INTEGER);
        BEGIN
          i := 0;
          WHILE i < n DO
            i := i + 1;
            ASSERT(i >= 0) (*@ loop invariant *)
          END
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze(source)
        self.assertIn("leading statements", ctx.exception.message)

    def test_anonymous_fixed_array_parameter_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(VAR a: ARRAY 4 OF INTEGER);
        BEGIN a[0] := 0 END P;
        END M.
        """
        with self.assertRaises(ParseError) as ctx:
            parse_module(source)
        self.assertIn("named type", ctx.exception.message)

    def test_named_array_and_open_array_parameters_are_accepted(self) -> None:
        source = """
        MODULE M;
        TYPE Vec = ARRAY 4 OF INTEGER;
        PROCEDURE P*(VAR a: Vec; b: ARRAY OF INTEGER);
        BEGIN a[0] := 0 END P;
        END M.
        """
        parse_module(source)

    def test_loop_annotation_is_parsed(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER; VAR i: INTEGER);
        BEGIN
          i := 0;
          WHILE i < n DO (*@ decreases: n - i
                             invariant: i >= 0 *)
            i := i + 1
          END
        END P;
        END M.
        """
        module = parse_module(source)
        loop = module.procs[0].body[1]
        self.assertIsNotNone(loop.loop_annotation)
        self.assertIsNotNone(loop.loop_annotation.variant)
        self.assertEqual(len(loop.loop_annotation.invariants), 1)


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class RoleVerificationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def verify(self, source: str):
        return verify_module(analyze(source), solver=self.solver)

    def results(self, report):
        return [r for p in report.procedures for r in p.results]

    def test_leading_assert_is_loop_invariant_by_position(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Count*(n: INTEGER; VAR i: INTEGER);
        (*@ requires: n >= 0
            ensures:  i = n *)
        BEGIN
          i := 0;
          WHILE i < n DO
            ASSERT((i >= 0) & (i <= n));
            i := i + 1
          END
        END Count;
        END M.
        """
        report = self.verify(source)
        self.assertTrue(report.ok, report.result_count())
        roles = {r.obligation.kind: r.obligation.role for r in self.results(report)}
        self.assertEqual(roles["loop_entry"], Role.LOOP_INVARIANT.value)

    def test_check_tag_overrides_leading_position(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER; VAR i: INTEGER);
        BEGIN
          i := 0;
          WHILE i < n DO
            ASSERT(i < n) (*@ check *);
            i := i + 1
          END
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.verify(source)
        self.assertIn("loop needs a loop invariant", ctx.exception.message)

    def test_check_tag_after_invariants(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER; VAR i: INTEGER);
        (*@ requires: n >= 0 *)
        BEGIN
          i := 0;
          WHILE i < n DO
            ASSERT(i >= 0) (*@ loop invariant *);
            ASSERT(i < n) (*@ check *);
            i := i + 1
          END
        END P;
        END M.
        """
        report = self.verify(source)
        self.assertTrue(report.ok, report.result_count())
        checks = [r for r in self.results(report) if r.obligation.kind == "assert"]
        self.assertEqual(len(checks), 1)
        self.assertEqual(checks[0].obligation.role, Role.CHECK.value)
        self.assertEqual(checks[0].obligation.label, "ASSERT (check)")

    def test_requires_and_ensures_tags_are_checks_at_their_position(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(VAR x: INTEGER);
        (*@ requires: x >= 0
            ensures:  x >= 1 *)
        BEGIN
          ASSERT(x >= 0) (*@ requires #1 *);
          x := x + 1;
          ASSERT(x >= 1) (*@ ensures *)
        END P;
        END M.
        """
        report = self.verify(source)
        self.assertTrue(report.ok, report.result_count())
        roles = sorted(
            r.obligation.role for r in self.results(report) if r.obligation.kind == "assert"
        )
        self.assertEqual(roles, [Role.POSTCONDITION.value, Role.PRECONDITION.value])

    def test_annotation_invariant_with_quantifier(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Zero*(VAR a: ARRAY OF INTEGER);
        (*@ ensures: FORALL k: (0 <= k) & (k < LEN(a)) -> a[k] = 0 *)
        VAR i: INTEGER;
        BEGIN
          i := 0;
          WHILE i < LEN(a) DO
            (*@ decreases: LEN(a) - i
                invariant: FORALL k: (0 <= k) & (k < i) -> a[k] = 0 *)
            ASSERT((0 <= i) & (i <= LEN(a)));
            a[i] := 0;
            i := i + 1
          END
        END Zero;
        END M.
        """
        report = self.verify(source)
        self.assertEqual(report.result_count()["failed"], 0, report.result_count())


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class HelperTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def verify(self, source: str):
        info = analyze(source)
        return verify_module(info, solver=self.solver), info

    def assert_semantic_error(self, source: str, fragment: str) -> None:
        with self.assertRaises(SemanticError) as ctx:
            analyze(source)
        self.assertIn(fragment, ctx.exception.message)

    def test_helper_with_var_parameter_is_rejected(self) -> None:
        self.assert_semantic_error(
            """
            MODULE M;
            PROCEDURE H(VAR x: INTEGER): BOOLEAN;
            BEGIN RETURN x > 0 END H;
            PROCEDURE P*(x: INTEGER); (*@ requires: H(x) *) BEGIN ASSERT(TRUE) END P;
            END M.
            """,
            "VAR parameter",
        )

    def test_helper_reading_global_is_rejected(self) -> None:
        self.assert_semantic_error(
            """
            MODULE M;
            VAR g: INTEGER;
            PROCEDURE H(x: INTEGER): BOOLEAN;
            BEGIN RETURN x > g END H;
            PROCEDURE P*(x: INTEGER); BEGIN ASSERT(H(x) OR TRUE) END P;
            END M.
            """,
            "not pure",
        )

    def test_helper_writing_global_is_rejected(self) -> None:
        self.assert_semantic_error(
            """
            MODULE M;
            VAR g: INTEGER;
            PROCEDURE H(x: INTEGER): BOOLEAN;
            BEGIN g := x RETURN x > 0 END H;
            PROCEDURE P*(x: INTEGER); (*@ requires: H(x) *) BEGIN ASSERT(TRUE) END P;
            END M.
            """,
            "not pure",
        )

    def test_helper_calling_impure_procedure_is_rejected(self) -> None:
        self.assert_semantic_error(
            """
            MODULE M;
            PROCEDURE F(x: INTEGER): INTEGER;
            (*@ requires: TRUE
                ensures: result = x *)
            BEGIN RETURN x END F;
            PROCEDURE H(x: INTEGER): BOOLEAN;
            BEGIN RETURN F(x) > 0 END H;
            PROCEDURE P*(x: INTEGER); (*@ requires: H(x) *) BEGIN ASSERT(TRUE) END P;
            END M.
            """,
            "is not a helper",
        )

    def test_helper_using_system_is_rejected(self) -> None:
        self.assert_semantic_error(
            """
            MODULE M;
            IMPORT SYSTEM;
            PROCEDURE H(x: INTEGER): BOOLEAN;
            BEGIN RETURN SYSTEM.SIZE(INTEGER) = x END H;
            PROCEDURE P*(x: INTEGER); (*@ requires: H(x) *) BEGIN ASSERT(TRUE) END P;
            END M.
            """,
            "SYSTEM",
        )

    def test_helper_loop_without_decreases_is_rejected(self) -> None:
        self.assert_semantic_error(
            """
            MODULE M;
            PROCEDURE H(n: INTEGER): INTEGER;
            VAR i: INTEGER;
            BEGIN
              i := 0;
              WHILE i < n DO ASSERT(TRUE); i := i + 1 END
              RETURN i
            END H;
            PROCEDURE P*(x: INTEGER); BEGIN ASSERT(H(x) >= 0) END P;
            END M.
            """,
            "decreases",
        )

    def test_recursive_helper_is_rejected(self) -> None:
        self.assert_semantic_error(
            """
            MODULE M;
            PROCEDURE H(n: INTEGER): BOOLEAN;
            BEGIN RETURN H(n - 1) END H;
            PROCEDURE P*(x: INTEGER); (*@ requires: H(x) *) BEGIN ASSERT(TRUE) END P;
            END M.
            """,
            "recursive",
        )

    def test_unsupported_helper_shape_is_rejected(self) -> None:
        self.assert_semantic_error(
            """
            MODULE M;
            PROCEDURE H(x: INTEGER): INTEGER;
            VAR y: INTEGER;
            BEGIN
              IF x > 0 THEN y := x ELSE y := 0 END
              RETURN y
            END H;
            PROCEDURE P*(x: INTEGER); BEGIN ASSERT(H(x) >= 0) END P;
            END M.
            """,
            "unsupported helper shape",
        )

    def test_helper_with_contract_is_rejected(self) -> None:
        self.assert_semantic_error(
            """
            MODULE M;
            PROCEDURE H(x: INTEGER): BOOLEAN;
            (*@ ensures: result = (x > 0)
                definition: H(x) = x > 0 *)
            BEGIN RETURN x > 0 END H;
            PROCEDURE P*(x: INTEGER); BEGIN ASSERT(TRUE) END P;
            END M.
            """,
            "must not have requires/ensures",
        )

    def test_loop_free_helper_derived_definition(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Sq(x: INTEGER): INTEGER;
        VAR y: INTEGER;
        BEGIN y := x * x RETURN y + 0 END Sq;
        PROCEDURE P*(x: INTEGER);
        (*@ requires: Sq(x) = 9 *)
        BEGIN ASSERT(Sq(3) = 9); ASSERT(x * x = 9) END P;
        END M.
        """
        report, info = self.verify(source)
        self.assertTrue(report.ok, report.result_count())
        self.assertIn("Sq", info.helper_procs)
        self.assertIn("Sq(x) = ((x * x) + 0)", info.spec_functions["Sq"].derived_text)
        self.assertTrue(
            any("Sq checked only against itself" in w for w in report.warnings),
            report.warnings,
        )

    def test_loop_helper_derived_recursive_definition(self) -> None:
        source = """
        MODULE M;
        PROCEDURE SumBelow(n: INTEGER): INTEGER;
        VAR i, s: INTEGER;
        BEGIN
          i := 0; s := 0;
          WHILE i < n DO (*@ decreases: n - i *)
            ASSERT(i >= 0);
            s := s + i;
            i := i + 1
          END
          RETURN s
        END SumBelow;
        PROCEDURE P*;
        BEGIN ASSERT(SumBelow(3) = 3) END P;
        END M.
        """
        report, info = self.verify(source)
        self.assertTrue(report.ok, report.result_count())
        text = info.spec_functions["SumBelow"].derived_text
        self.assertIn(
            "SumBelow$loop(n, s, i) = IF (i < n) THEN SumBelow$loop(n, (s + i), (i + 1)) ELSE s",
            text,
        )
        self.assertTrue(any("checked only against itself" in w for w in report.warnings))

    def test_explicit_definition_equivalence_proved(self) -> None:
        source = """
        MODULE M;
        PROCEDURE IsPos(x: INTEGER): BOOLEAN;
        (*@ definition: IsPos(x) = x > 0 *)
        BEGIN RETURN x >= 1 END IsPos;
        PROCEDURE P*(x: INTEGER);
        (*@ requires: IsPos(x) *)
        BEGIN ASSERT(x # 0) END P;
        END M.
        """
        report, _ = self.verify(source)
        self.assertTrue(report.ok, report.result_count())
        kinds = [r.obligation.kind for p in report.procedures for r in p.results]
        self.assertIn("helper_equivalence", kinds)
        self.assertFalse(report.warnings)
        self.assertTrue(any("IsPos" in n for n in report.notes))

    def test_explicit_definition_equivalence_failing_downgrades_uses(self) -> None:
        source = """
        MODULE M;
        PROCEDURE IsPos(x: INTEGER): BOOLEAN;
        (*@ definition: IsPos(x) = x >= 0 *)
        BEGIN RETURN x > 0 END IsPos;
        PROCEDURE P*(x: INTEGER);
        (*@ requires: IsPos(x) *)
        BEGIN ASSERT(x >= 0) END P;
        END M.
        """
        report, _ = self.verify(source)
        self.assertFalse(report.ok)
        by_name = {p.name: p for p in report.procedures}
        equivalence = [
            r for r in by_name["IsPos"].results if r.obligation.kind == "helper_equivalence"
        ]
        self.assertEqual([r.status for r in equivalence], ["failed"])
        uses = by_name["P"].results
        self.assertEqual([r.status for r in uses], ["unknown"])
        self.assertIn("relies on helper(s) IsPos", uses[0].reason)

    def test_explicit_definition_with_loop_and_quantifier(self) -> None:
        source = """
        MODULE M;
        PROCEDURE AllZero(a: ARRAY OF INTEGER): BOOLEAN;
        (*@ definition: AllZero(a) = FORALL k: (0 <= k) & (k < LEN(a)) -> a[k] = 0 *)
        VAR i: INTEGER; ok: BOOLEAN;
        BEGIN
          i := 0; ok := TRUE;
          WHILE ok & (i < LEN(a)) DO
            (*@ decreases: LEN(a) - i
                invariant: ok -> (FORALL k: (0 <= k) & (k < i) -> a[k] = 0)
                invariant: ~ok -> (1 <= i) & (i <= LEN(a)) & (a[i - 1] # 0) *)
            ASSERT(i >= 0);
            ok := a[i] = 0;
            i := i + 1
          END
          RETURN ok
        END AllZero;
        PROCEDURE P*(a: ARRAY OF INTEGER);
        (*@ requires: AllZero(a) & (LEN(a) > 2) *)
        BEGIN ASSERT(a[1] = 0) END P;
        END M.
        """
        report, _ = self.verify(source)
        self.assertTrue(report.ok, report.result_count())


if __name__ == "__main__":
    unittest.main()
