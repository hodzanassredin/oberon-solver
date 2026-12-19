from __future__ import annotations

import contextlib
import io
import tempfile
import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.cli import main as cli_main
from oberon_verifier.errors import SemanticError, SolverError
from oberon_verifier.smt import SolverBackend, find_z3, parse_model

ROOT = Path(__file__).resolve().parent.parent


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


def verify_source(source: str, filename: str = "<test>", solver: SolverBackend | None = None):
    module = parse_module(source)
    info = analyze_module(module, filename)
    return verify_module(info, solver=solver)


def read_example(name: str) -> str:
    return (ROOT / "examples" / name).read_text(encoding="utf-8")


class ParserAndSemanticsTests(unittest.TestCase):
    def test_nested_comments_and_export_marks(self) -> None:
        source = """
        (* outer (* nested *) comment *)
        MODULE M;
        CONST Size* = 4;
        TYPE R* = RECORD
          a*: ARRAY Size OF INTEGER;
          b*: INTEGER
        END;
        VAR g*: INTEGER;
        PROCEDURE P*(VAR r: R; x: INTEGER);
        (*@ requires: (x >= 0) & (r.b >= 0)
            ensures:  r.b = old r.b + 1 *)
        BEGIN
          r.b := r.b + 1;
          r.a[0] := x
        END P;
        END M.
        """
        module = parse_module(source)
        info = analyze_module(module)
        self.assertEqual(info.name, "M")
        self.assertEqual(info.constants["Size"].value, 4)
        self.assertIn("R", info.types)
        self.assertIn("P", info.procs)
        contract = info.procs["P"].contract
        self.assertEqual(len(contract.requires), 1)
        self.assertEqual(len(contract.ensures), 1)

    def test_annotation_before_procedure(self) -> None:
        source = """
        MODULE M;
        (*@ requires: x >= 0
            ensures:  TRUE *)
        PROCEDURE P*(x: INTEGER);
        BEGIN
          ASSERT(x >= 0, 100)
        END P;
        END M.
        """
        info = analyze_module(parse_module(source))
        self.assertEqual(len(info.procs["P"].contract.requires), 1)
        self.assertEqual(len(info.procs["P"].contract.ensures), 1)

    def test_pointer_type_is_rejected(self) -> None:
        source = """
        MODULE M;
        TYPE P = POINTER TO INTEGER;
        END M.
        """
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(source))

    def test_type_bound_procedure_is_rejected_in_phase_1(self) -> None:
        source = """
        MODULE M;
        TYPE R = RECORD x: INTEGER END;
        PROCEDURE (VAR r: R) Invariant;
        BEGIN ASSERT(r.x >= 0, 110) END Invariant;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source))
        self.assertIn("type-bound", ctx.exception.message)

    def test_old_in_requires_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER);
        (*@ requires: x = old x *)
        BEGIN ASSERT(TRUE) END P;
        END M.
        """
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(source))

    def test_result_in_proper_procedure_contract_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER);
        (*@ ensures: result = x *)
        BEGIN ASSERT(TRUE) END P;
        END M.
        """
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(source))

    def test_loop_without_invariant_is_reported(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(n: INTEGER; VAR i: INTEGER);
        BEGIN
          i := 0;
          WHILE i < n DO
            i := i + 1
          END
        END P;
        END M.
        """
        if not z3_available():
            self.skipTest("Z3 is required for this test")
        with self.assertRaises(SemanticError) as ctx:
            verify_source(source)
        self.assertIn("invariant", ctx.exception.message)


class ModelParsingTests(unittest.TestCase):
    def test_parse_model(self) -> None:
        text = """
        sat
        (
          (define-fun x () Int (- 3))
          (define-fun b () Bool true)
        )
        """
        bindings = parse_model(text, {"x": "P:x"})
        self.assertEqual(len(bindings), 2)
        by_name = {b.name: b for b in bindings}
        self.assertEqual(by_name["x"].value, "(- 3)")
        self.assertEqual(by_name["x"].origin, "P:x")
        self.assertEqual(by_name["b"].value, "true")


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class VerificationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def verify(self, source: str, filename: str = "<test>"):
        return verify_source(source, filename, solver=self.solver)

    def test_ring_buffer(self) -> None:
        report = self.verify(read_example("ring.obn"), "ring.obn")
        self.assertTrue(report.ok)
        self.assertGreater(len(report.procedures), 0)
        labels = [r.obligation.label for p in report.procedures for r in p.results]
        self.assertIn("postcondition #1", labels)
        self.assertTrue(all(r.status == "proved" for p in report.procedures for r in p.results))

    def test_loop_invariant(self) -> None:
        report = self.verify(read_example("loop.obn"), "loop.obn")
        self.assertTrue(report.ok)
        kinds = [r.obligation.kind for p in report.procedures for r in p.results]
        self.assertIn("loop_entry", kinds)
        self.assertIn("loop_preservation", kinds)

    def test_bad_loop_postcondition_has_counterexample(self) -> None:
        report = self.verify(read_example("bad_loop.obn"), "bad_loop.obn")
        self.assertFalse(report.ok)
        failed = [r for p in report.procedures for r in p.results if r.status == "failed"]
        self.assertEqual(len(failed), 1)
        self.assertEqual(failed[0].obligation.kind, "postcondition")
        self.assertTrue(failed[0].model)
        self.assertTrue(any("Bad" in b.origin for b in failed[0].model))

    def test_procedure_calls(self) -> None:
        report = self.verify(read_example("calls.obn"), "calls.obn")
        self.assertTrue(report.ok)
        test_report = next(p for p in report.procedures if p.name == "Test")
        self.assertTrue(any(r.obligation.kind == "precondition" for r in test_report.results))

    def test_wrong_postcondition_and_wrong_precondition(self) -> None:
        report = self.verify(read_example("bad.obn"), "bad.obn")
        self.assertFalse(report.ok)
        failed = [r for p in report.procedures for r in p.results if r.status == "failed"]
        self.assertGreaterEqual(len(failed), 2)
        kinds = {r.obligation.kind for r in failed}
        self.assertIn("postcondition", kinds)
        self.assertIn("precondition", kinds)
        self.assertTrue(all(r.model for r in failed))

    def test_arrays_and_open_array_parameters(self) -> None:
        report = self.verify(read_example("arrays.obn"), "arrays.obn")
        self.assertTrue(report.ok)

    def test_globals_and_effect_analysis(self) -> None:
        report = self.verify(read_example("globals.obn"), "globals.obn")
        self.assertTrue(report.ok)
        caller = next(p for p in report.procedures if p.name == "Caller")
        self.assertTrue(any(r.obligation.kind == "precondition" for r in caller.results))

    def test_function_result_and_pure_function_calls(self) -> None:
        report = self.verify(read_example("function.obn"), "function.obn")
        self.assertTrue(report.ok)
        report = self.verify(read_example("fn_calls.obn"), "fn_calls.obn")
        self.assertTrue(report.ok)

    def test_array_bounds_counterexample(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(VAR a: ARRAY 4 OF INTEGER; i: INTEGER);
        BEGIN
          a[i] := 0
        END P;
        END M.
        """
        report = self.verify(source, "bounds.obn")
        self.assertFalse(report.ok)
        failed = [r for p in report.procedures for r in p.results if r.status == "failed"]
        self.assertTrue(any(r.obligation.kind == "bounds" for r in failed))
        bounds_failure = next(r for r in failed if r.obligation.kind == "bounds")
        self.assertTrue(bounds_failure.model)

    def test_positive_divisor_obligation(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x, y: INTEGER);
        (*@ requires: y >= 0 *)
        BEGIN
          ASSERT((x DIV y) = 0, 200)
        END P;
        END M.
        """
        report = self.verify(source, "div.obn")
        self.assertFalse(report.ok)
        failed = [r for p in report.procedures for r in p.results if r.status == "failed"]
        self.assertTrue(any(r.obligation.kind == "division" for r in failed))

    def test_aliasing_var_arguments_are_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Swap*(VAR a, b: INTEGER);
        BEGIN
        END Swap;
        PROCEDURE Caller*(VAR x: INTEGER);
        BEGIN
          Swap(x, x)
        END Caller;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            verify_source(source, solver=self.solver)
        self.assertIn("alias", ctx.exception.message)

    def test_cli_exit_codes(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            bad_syntax = Path(tmp) / "bad_syntax.obn"
            bad_syntax.write_text("MODULE X; BEGIN END Y.\n", encoding="utf-8")
            sink_out = io.StringIO()
            sink_err = io.StringIO()
            with contextlib.redirect_stdout(sink_out), contextlib.redirect_stderr(sink_err):
                code_ok = cli_main(["--quiet", str(ROOT / "examples" / "ring.obn")])
                code_failed = cli_main(["--quiet", str(ROOT / "examples" / "bad.obn")])
                code_error = cli_main(["--quiet", str(bad_syntax)])
        self.assertEqual(code_ok, 0)
        self.assertEqual(code_failed, 1)
        self.assertEqual(code_error, 2)

    def test_module_body_is_verified(self) -> None:
        source = """
        MODULE M;
        VAR g: INTEGER;
        PROCEDURE Init*;
        (*@ ensures: g = 0 *)
        BEGIN
          g := 0
        END Init;
        BEGIN
          Init();
          ASSERT(g = 0, 200)
        END M.
        """
        report = self.verify(source, "main.obn")
        self.assertTrue(report.ok)
        self.assertTrue(any(p.is_module_body for p in report.procedures))

    def test_elsif_and_multiple_return_paths(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Max*(a, b: INTEGER): INTEGER;
        (*@ ensures: (result >= a) & (result >= b) *)
        BEGIN
          IF a >= b THEN
            RETURN a
          ELSIF b > a THEN
            RETURN b
          ELSE
            RETURN a
          END
        END Max;
        END M.
        """
        report = self.verify(source, "if.obn")
        self.assertTrue(report.ok)

    def test_variant_trap_119_is_treated_as_loop_invariant_in_phase_1(self) -> None:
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
        report = self.verify(source, "variant.obn")
        self.assertTrue(report.ok)

    def test_implication_in_contract(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER);
        (*@ requires: x > 0
            ensures:  (x > 0) -> (x >= 0) *)
        BEGIN
          ASSERT(x > 0, 100)
        END P;
        END M.
        """
        report = self.verify(source, "impl.obn")
        self.assertTrue(report.ok)

    def test_function_with_var_parameter_in_expression_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE F*(VAR x: INTEGER): INTEGER;
        (*@ requires: x >= 0
            ensures:  result = x *)
        BEGIN RETURN x END F;
        PROCEDURE G*(VAR y: INTEGER): INTEGER;
        (*@ requires: y >= 0
            ensures:  result = y *)
        BEGIN RETURN F(y) END G;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            verify_source(source, solver=self.solver)
        self.assertIn("VAR parameters", ctx.exception.message)

    def test_user_function_call_in_contract_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE F*(x: INTEGER): INTEGER;
        (*@ requires: x >= 0
            ensures:  result = x + 1 *)
        BEGIN RETURN x + 1 END F;
        PROCEDURE P*(x: INTEGER);
        (*@ requires: F(x) >= 0 *)
        BEGIN ASSERT(TRUE) END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source))
        self.assertIn("function calls in specifications", ctx.exception.message)


if __name__ == "__main__":
    unittest.main()
