from __future__ import annotations

import contextlib
import io
import tempfile
import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.cli import main as cli_main
from oberon_verifier.errors import ParseError, SemanticError, SolverError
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

    def test_invariant_annotation_is_accepted(self) -> None:
        source = """
        MODULE M;
        TYPE (*@ invariant: RInv *) R = RECORD x: INTEGER END;
        PROCEDURE RInv(VAR r: R);
        BEGIN ASSERT(r.x >= 0, 110) END RInv;
        END M.
        """
        info = analyze_module(parse_module(source))
        names = [t.name for t in info.type_invariants]
        self.assertEqual(names, ["R"])
        self.assertIn("RInv", info.invariant_procs)
        self.assertNotIn("RInv", info.proc_order)

    def test_type_bound_procedure_syntax_is_rejected(self) -> None:
        source = """
        MODULE M;
        TYPE R = RECORD x: INTEGER END;
        PROCEDURE (VAR r: R) Invariant;
        BEGIN ASSERT(r.x >= 0, 110) END Invariant;
        END M.
        """
        with self.assertRaises(ParseError) as ctx:
            parse_module(source)
        self.assertIn("(*@ invariant:", ctx.exception.message)

    def test_method_call_syntax_is_rejected(self) -> None:
        source = """
        MODULE M;
        TYPE (*@ invariant: RInv *) R = RECORD x: INTEGER END;
        PROCEDURE RInv(VAR r: R);
        BEGIN ASSERT(r.x >= 0, 110) END RInv;
        PROCEDURE P*(VAR r: R);
        BEGIN r.Invariant END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source))
        self.assertIn("type-bound", ctx.exception.message)

    def test_invariant_annotation_missing_procedure(self) -> None:
        source = """
        MODULE M;
        TYPE (*@ invariant: Nope *) R = RECORD x: INTEGER END;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source))
        self.assertIn("'Nope'", ctx.exception.message)
        self.assertIn("not declared", ctx.exception.message)

    def test_invariant_annotation_wrong_signature(self) -> None:
        bad_headers = [
            "PROCEDURE RInv(r: R);",  # not VAR
            "PROCEDURE RInv(VAR r: R; n: INTEGER);",  # two parameters
            "PROCEDURE RInv(VAR n: INTEGER);",  # wrong type
        ]
        for header in bad_headers:
            with self.subTest(header=header):
                source = f"""
                MODULE M;
                TYPE (*@ invariant: RInv *) R = RECORD x: INTEGER END;
                {header}
                BEGIN ASSERT(TRUE, 110) END RInv;
                END M.
                """
                with self.assertRaises(SemanticError) as ctx:
                    analyze_module(parse_module(source))
                self.assertIn("exactly one VAR parameter", ctx.exception.message)

    def test_invariant_annotation_on_non_record(self) -> None:
        source = """
        MODULE M;
        TYPE (*@ invariant: P *) A = ARRAY 3 OF INTEGER;
        PROCEDURE P(VAR a: A);
        BEGIN ASSERT(a[0] >= 0, 110) END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source))
        self.assertIn("only record types", ctx.exception.message)

    def test_early_return_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE F(a: INTEGER): INTEGER;
        BEGIN
          IF a > 0 THEN RETURN a END
          RETURN 0
        END F;
        END M.
        """
        with self.assertRaises(ParseError) as ctx:
            parse_module(source)
        self.assertIn("early return", ctx.exception.message)

    def test_return_in_proper_procedure_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P(VAR a: INTEGER);
        BEGIN
          a := 1
          RETURN
        END P;
        END M.
        """
        with self.assertRaises(ParseError) as ctx:
            parse_module(source)
        self.assertIn("must not contain RETURN", ctx.exception.message)

    def test_function_without_final_return_is_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE F(a: INTEGER): INTEGER;
        BEGIN
          a := 1
        END F;
        END M.
        """
        with self.assertRaises(ParseError) as ctx:
            parse_module(source)
        self.assertIn("must end with 'RETURN expression'", ctx.exception.message)

    def test_record_extension_field_collision_is_rejected(self) -> None:
        source = """
        MODULE M;
        TYPE
          A = RECORD x: INTEGER END;
          B = RECORD (A) x: INTEGER END;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source))
        self.assertIn("inherited", ctx.exception.message)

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

    def test_ring_with_type_invariants(self) -> None:
        report = self.verify(read_example("ring_invariant.obn"), "ring_invariant.obn")
        self.assertTrue(report.ok)
        kinds = [r.obligation.kind for p in report.procedures for r in p.results]
        self.assertIn("type_invariant", kinds)
        self.assertNotIn("RingInvariant", [p.name for p in report.procedures])

    def test_bounded_buffer_override(self) -> None:
        report = self.verify(read_example("bounded_buffer.obn"), "bounded_buffer.obn")
        self.assertTrue(report.ok)
        names = sorted(t.name for t in report.module.type_invariants)
        self.assertEqual(names, ["Bounded", "Buffer"])
        strength = [p for p in report.procedures if "strengthening" in p.name]
        self.assertEqual(len(strength), 1)
        self.assertTrue(all(r.status == "proved" for r in strength[0].results))

    def test_invariant_strengthening_is_checked(self) -> None:
        source = """
        MODULE M;
        TYPE
          (*@ invariant: BaseInv *) Base = RECORD x: INTEGER END;
          (*@ invariant: DerivedInv *) Derived = RECORD (Base) y: INTEGER END;
        PROCEDURE BaseInv(VAR b: Base);
        BEGIN ASSERT(b.x >= 0, 110) END BaseInv;
        PROCEDURE DerivedInv(VAR d: Derived);
        BEGIN ASSERT(d.y >= 0, 111) END DerivedInv;
        END M.
        """
        report = self.verify(source, "strengthening.obn")
        self.assertFalse(report.ok)
        failed = [r for p in report.procedures for r in p.results if r.status == "failed"]
        self.assertTrue(any(r.obligation.kind == "invariant_strengthening" for r in failed))

    def test_bad_type_invariant_has_counterexample(self) -> None:
        report = self.verify(read_example("bad_invariant.obn"), "bad_invariant.obn")
        self.assertFalse(report.ok)
        failed = [r for p in report.procedures for r in p.results if r.status == "failed"]
        self.assertTrue(any(r.obligation.kind == "type_invariant" for r in failed))
        self.assertTrue(any(r.model for r in failed))

    def test_explicit_invariant_call(self) -> None:
        source = """
        MODULE M;
        TYPE (*@ invariant: RInv *) R = RECORD x: INTEGER END;
        PROCEDURE RInv(VAR r: R);
        BEGIN ASSERT(r.x >= 0, 110) END RInv;
        PROCEDURE P*(VAR r: R);
        (*@ requires: TRUE
            ensures:  TRUE *)
        BEGIN
          RInv(r)
        END P;
        END M.
        """
        report = self.verify(source, "explicit_invariant.obn")
        self.assertTrue(report.ok)
        descriptions = [
            r.obligation.description
            for p in report.procedures
            for r in p.results
            if r.obligation.kind == "type_invariant"
        ]
        self.assertTrue(any("explicit call" in d for d in descriptions))

    def test_inherited_invariant_without_override(self) -> None:
        source = """
        MODULE M;
        TYPE
          (*@ invariant: BaseInv *) Base = RECORD x: INTEGER END;
          Derived = RECORD (Base) y: INTEGER END;
        PROCEDURE BaseInv(VAR b: Base);
        BEGIN ASSERT(b.x >= 0, 110) END BaseInv;
        PROCEDURE P*(VAR d: Derived);
        BEGIN
          d.x := d.x + 1
        END P;
        END M.
        """
        report = self.verify(source, "inherited_invariant.obn")
        self.assertTrue(report.ok)

    def test_function_returning_invariant_record(self) -> None:
        source = """
        MODULE M;
        TYPE (*@ invariant: RInv *) R = RECORD x: INTEGER END;
        PROCEDURE RInv(VAR r: R);
        BEGIN ASSERT(r.x >= 0, 110) END RInv;
        PROCEDURE Make*(n: INTEGER): R;
        (*@ requires: n >= 0
            ensures:  result.x = n *)
        VAR r: R;
        BEGIN
          r.x := n;
          RETURN r
        END Make;
        PROCEDURE Use*(n: INTEGER): INTEGER;
        (*@ requires: n >= 0
            ensures:  result = n *)
        BEGIN
          RETURN Make(n).x
        END Use;
        END M.
        """
        report = self.verify(source, "return_invariant.obn")
        self.assertTrue(report.ok)

    def test_local_record_invariant_established_by_assignment(self) -> None:
        source = """
        MODULE M;
        TYPE (*@ invariant: RInv *) R = RECORD x: INTEGER END;
        PROCEDURE RInv(VAR r: R);
        BEGIN ASSERT(r.x >= 0, 110) END RInv;
        PROCEDURE P*(VAR src: R);
        (*@ requires: TRUE
            ensures:  TRUE *)
        VAR r: R;
        BEGIN
          r.x := src.x;
          ASSERT(r.x = src.x, 200)
        END P;
        END M.
        """
        report = self.verify(source, "local_invariant.obn")
        self.assertTrue(report.ok)

    def test_invariant_method_shape_errors(self) -> None:
        source = """
        MODULE M;
        TYPE (*@ invariant: RInv *) R = RECORD x: INTEGER END;
        PROCEDURE RInv(VAR r: R);
        BEGIN
          r.x := 0
        END RInv;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source))
        self.assertIn("ASSERT", ctx.exception.message)

    @unittest.skip(
        "examples/pending/dynamic_dispatch.obn uses Oberon-2 type-bound procedures; "
        "awaits rewrite to Oberon-07 procedure-variable fields"
    )
    def test_dynamic_dispatch_success(self) -> None:
        report = self.verify(read_example("dynamic_dispatch.obn"), "dynamic_dispatch.obn")
        self.assertTrue(report.ok)
        names = [p.name for p in report.procedures]
        self.assertIn("Bump", names)
        self.assertIn("Bump [b: Derived]", names)

    def test_dynamic_dispatch_detects_derived_violation(self) -> None:
        source = """
        MODULE M;
        TYPE
          (*@ invariant: BaseInv *) Base = RECORD x: INTEGER END;
          (*@ invariant: DerivedInv *) Derived = RECORD (Base) tag: INTEGER END;
        PROCEDURE BaseInv(VAR b: Base);
        BEGIN ASSERT(b.x >= 0, 110) END BaseInv;
        PROCEDURE DerivedInv(VAR d: Derived);
        BEGIN ASSERT((d.x >= 0) & ((d.x MOD 2) = 0), 110) END DerivedInv;
        PROCEDURE Bump*(VAR b: Base);
        (*@ requires: TRUE
            ensures:  b.x = old b.x + 1 *)
        BEGIN
          b.x := b.x + 1
        END Bump;
        END M.
        """
        report = self.verify(source, "dynamic_dispatch_bad.obn")
        self.assertFalse(report.ok)
        derived = next(p for p in report.procedures if p.name == "Bump [b: Derived]")
        failed = [r for r in derived.results if r.status == "failed"]
        self.assertTrue(failed)
        self.assertTrue(any(r.obligation.kind == "type_invariant" for r in failed))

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

    def test_elsif_with_single_final_return(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Max*(a, b: INTEGER): INTEGER;
        (*@ ensures: (result >= a) & (result >= b) *)
        VAR m: INTEGER;
        BEGIN
          IF a >= b THEN
            m := a
          ELSIF b > a THEN
            m := b
          ELSE
            m := a
          END
          RETURN m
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
