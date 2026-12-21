from __future__ import annotations

import contextlib
import io
import tempfile
import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import InstrumentationError, SolverError
from oberon_verifier.instrument import instrument_source
from oberon_verifier.instrument_cli import main as instrument_cli_main
from oberon_verifier.printer import module_to_source
from oberon_verifier.smt import SolverBackend, find_z3

ROOT = Path(__file__).resolve().parent.parent


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


class PrinterTests(unittest.TestCase):
    def test_roundtrip_all_examples(self) -> None:
        for path in sorted((ROOT / "examples").glob("*.obn")):
            with self.subTest(example=path.name):
                source = path.read_text(encoding="utf-8")
                module = parse_module(source)
                analyze_module(module, str(path))
                rendered = module_to_source(module)
                reparsed = parse_module(rendered)
                analyze_module(reparsed, str(path) + ".roundtrip")

    def test_export_markers_are_preserved(self) -> None:
        source = """
        MODULE E;
        CONST C* = 1;
        TYPE R* = RECORD x*: INTEGER END;
        VAR g*: INTEGER;
        PROCEDURE P*;
        BEGIN
          g := 1
        END P;
        BEGIN
        END E.
        """
        rendered = module_to_source(parse_module(source))
        self.assertIn("C* =", rendered)
        self.assertIn("R* =", rendered)
        self.assertIn("x*:", rendered)
        self.assertIn("g*:", rendered)
        self.assertIn("P*", rendered)

    def test_quantified_contract_not_instrumentable(self) -> None:
        source = """
        MODULE M;
        (*@ function: IsZero(a: ARRAY OF INTEGER): BOOLEAN
            definition: IsZero(a) = FORALL i: (0 <= i) & (i < LEN(a)) -> a[i] = 0 *)
        PROCEDURE P*(a: ARRAY OF INTEGER);
        (*@ requires: IsZero(a)
            ensures:  TRUE *)
        BEGIN
          ASSERT(TRUE)
        END P;
        END M.
        """
        with self.assertRaises(InstrumentationError) as ctx:
            instrument_source(source, "quantified.obn")
        self.assertIn("quantified", ctx.exception.message)

    def test_cli_writes_output(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(VAR x: INTEGER);
        (*@ requires: x >= 0
            ensures:  x >= 0 *)
        BEGIN
          x := x + 0
        END P;
        END M.
        """
        with tempfile.TemporaryDirectory() as tmp:
            input_path = Path(tmp) / "m.obn"
            output_path = Path(tmp) / "m_rt.obn"
            input_path.write_text(source, encoding="utf-8")
            code = instrument_cli_main(
                [str(input_path), "-o", str(output_path)]
            )
            self.assertEqual(code, 0)
            rendered = output_path.read_text(encoding="utf-8")
            parse_module(rendered)
            self.assertIn("(*@ requires #1 *)", rendered)
            self.assertIn("(*@ ensures #1 *)", rendered)


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class InstrumentationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def instrument_and_verify(self, source: str, filename: str = "input.obn"):
        rendered = instrument_source(source, filename)
        module = parse_module(rendered)
        info = analyze_module(module, filename + ".instrumented")
        report = verify_module(info, solver=self.solver)
        return rendered, report

    def test_simple_requires_ensures(self) -> None:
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
        rendered, report = self.instrument_and_verify(source, "inc.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertIn("ASSERT((x >= 0)) (*@ requires #1 *)", rendered)
        self.assertIn("(*@ ensures #1 *)", rendered)
        self.assertNotRegex(rendered, r"ASSERT\(.*, \d+\)")
        self.assertIn("rtOld", rendered)

    def test_old_record_snapshot(self) -> None:
        source = """
        MODULE M;
        TYPE R = RECORD x: INTEGER END;
        PROCEDURE Q*(VAR r: R);
        (*@ requires: TRUE
            ensures:  r = old r *)
        BEGIN
          r.x := r.x
        END Q;
        END M.
        """
        rendered, report = self.instrument_and_verify(source, "record_old.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertIn("rtOld", rendered)

    def test_function_result_local_and_single_return(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Max*(a, b: INTEGER): INTEGER;
        (*@ requires: TRUE
            ensures:  result >= a
            ensures:  result >= b *)
        VAR m: INTEGER;
        BEGIN
          IF a > b THEN
            m := a
          ELSE
            m := b
          END
          RETURN m
        END Max;
        END M.
        """
        rendered, report = self.instrument_and_verify(source, "max.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertIn("rtResult", rendered)
        self.assertEqual(rendered.count("RETURN rtResult"), 1)
        # Postcondition ASSERTs come right before the single final RETURN.
        lines = [line.strip() for line in rendered.splitlines()]
        ret = next(i for i, line in enumerate(lines) if line.startswith("RETURN rtResult"))
        self.assertTrue(lines[ret - 1].endswith("(*@ ensures #2 *);"))
        self.assertIn("(*@ ensures #1 *)", rendered)

    def test_procedure_postcondition_at_end_of_body(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(VAR x: INTEGER);
        (*@ requires: x >= 0
            ensures:  x >= 0 *)
        BEGIN
          IF x > 0 THEN
            x := x + 0
          END
        END P;
        END M.
        """
        rendered, report = self.instrument_and_verify(source, "exit.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertEqual(rendered.count("(*@ ensures #1 *)"), 1)
        self.assertNotIn("RETURN", rendered)

    def test_nested_old_is_flattened(self) -> None:
        source = """
        MODULE M;
        TYPE R = RECORD
          a: ARRAY 2 OF INTEGER;
          i: INTEGER
        END;
        PROCEDURE P*(VAR r: R);
        (*@ requires: r.i = 0
            ensures:  r.a[0] = old r.a[old r.i] *)
        BEGIN
          ASSERT(TRUE)
        END P;
        END M.
        """
        rendered, report = self.instrument_and_verify(source, "nested_old.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertIn("rtOld", rendered)
        self.assertNotIn("old r", rendered.split("PROCEDURE", 1)[1])

    def test_ring_example_instrumented(self) -> None:
        source = (ROOT / "examples" / "ring.obn").read_text(encoding="utf-8")
        rendered, report = self.instrument_and_verify(source, "ring.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertIn("rtOld", rendered)

    def test_many_ensures_have_no_code_limit(self) -> None:
        clauses = "\n".join(
            f"    ensures:  x = x" for _ in range(11)
        )
        source = f"""
        MODULE M;
        PROCEDURE P*(VAR x: INTEGER);
        (*@ requires: TRUE
{clauses} *)
        BEGIN
          x := x
        END P;
        END M.
        """
        rendered = instrument_source(source, "many.obn")
        self.assertIn("(*@ ensures #11 *)", rendered)
        info = analyze_module(parse_module(rendered), "many_rt.obn")
        report = verify_module(info, solver=self.solver)
        self.assertTrue(report.ok, report.result_count())

    def test_old_open_array_snapshot_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(VAR a: ARRAY OF INTEGER);
        (*@ requires: TRUE
            ensures:  LEN(a) = LEN(old a) *)
        BEGIN
          ASSERT(TRUE)
        END P;
        END M.
        """
        with self.assertRaises(InstrumentationError) as ctx:
            instrument_source(source, "open_array.obn")
        self.assertIn("open-array", ctx.exception.message)


if __name__ == "__main__":
    unittest.main()
