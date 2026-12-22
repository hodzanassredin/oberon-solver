"""CHAR/strings/builtins, safety mode and OBNC confirmation of counterexamples."""

from __future__ import annotations

import os
import tempfile
import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import LexerError, ParseError, SemanticError, SolverError
from oberon_verifier.lexer import lex
from oberon_verifier.oberon_ast import CharLit, StrLit
from oberon_verifier.parser import Parser
from oberon_verifier.safety import (
    CONFIRMED,
    DRIVER_FAILED,
    NOT_REPRODUCED,
    analyse_findings,
    export_all_procedures,
    find_obnc,
)
from oberon_verifier.smt import SolverBackend, find_z3

ROOT = Path(__file__).resolve().parent.parent


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


class CharSyntaxTests(unittest.TestCase):
    def test_char_and_string_literals(self) -> None:
        tokens = lex('41X 0X 0FFX "a" "abc"')
        self.assertEqual([t.kind for t in tokens[:5]], ["CHAR", "CHAR", "CHAR", "STRING", "STRING"])
        self.assertEqual([t.value for t in tokens[:3]], [0x41, 0, 255])
        expr = Parser(lex('41X')).parse_expression()
        self.assertIsInstance(expr, CharLit)
        expr = Parser(lex('"abc"')).parse_expression()
        self.assertIsInstance(expr, StrLit)

    def test_char_literal_out_of_range(self) -> None:
        with self.assertRaises(LexerError):
            lex("100X")

    def test_case_with_else_rejected(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER);
        BEGIN
          CASE x OF 0: ASSERT(TRUE) ELSE ASSERT(TRUE) END
        END P;
        END M.
        """
        with self.assertRaises(ParseError) as ctx:
            parse_module(source)
        self.assertIn("CASE with ELSE", ctx.exception.message)

    def test_incl_on_integer_rejected(self) -> None:
        # SET is supported now; INCL still needs a SET variable.
        analyze_module(parse_module("MODULE M; VAR s: SET; END M."))
        source = """
        MODULE M;
        PROCEDURE P*(VAR x: INTEGER);
        BEGIN INCL(x, 1)
        END P;
        END M.
        """
        info = analyze_module(parse_module(source))
        with self.assertRaises(SemanticError) as ctx:
            verify_module(info, safety=True)
        self.assertIn("INCL", ctx.exception.message)

    def test_export_all_procedures(self) -> None:
        text = export_all_procedures("PROCEDURE A; PROCEDURE B*(x: INTEGER); PROCEDURE  C (y: INTEGER)")
        self.assertIn("PROCEDURE A*;", text)
        self.assertIn("PROCEDURE B*(x", text)
        self.assertIn("PROCEDURE  C* (y", text)


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class CharVerificationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def verify(self, source: str, **kwargs):
        info = analyze_module(parse_module(source), "<test>")
        return verify_module(info, solver=self.solver, **kwargs)

    def statuses(self, report) -> dict[str, set[str]]:
        out: dict[str, set[str]] = {}
        for proc in report.procedures:
            for res in proc.results:
                out.setdefault(res.obligation.kind, set()).add(res.status)
        return out

    def test_char_contract_and_builtins(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Up*(c: CHAR): CHAR;
        (*@ requires: ("a" <= c) & (c <= "z")
            ensures:  ORD(result) = ORD(c) - 32 *)
        RETURN CHR(ORD(c) - ORD("a") + ORD("A"))
        END Up;

        PROCEDURE Bits*(x: INTEGER): INTEGER;
        (*@ requires: (x >= 0) & (x < 1000)
            ensures:  result = 3 * x + 1 *)
        VAR y: INTEGER;
        BEGIN
          y := x; INC(y, 2); DEC(y); INC(y); DEC(y, 2);
          ASSERT(y = x);
          ASSERT(ASR(x, 1) = x DIV 2);
          ASSERT(LSL(3, 2) = 12);
          ASSERT(ROR(1, 1) < 0);
          ASSERT(ODD(2 * x + 1) & ~ODD(2 * x));
          ASSERT(ABS(-x) = x);
          ASSERT(ORD(41X) = 65);
          ASSERT(CHR(66) = "B")
        RETURN 3 * x + 1
        END Bits;
        END M.
        """
        report = self.verify(source)
        self.assertTrue(report.ok, self.statuses(report))
        self.assertIn("chr_range", self.statuses(report))

    def test_chr_range_obligation_fails(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: INTEGER): CHAR;
        RETURN CHR(x)
        END P;
        END M.
        """
        report = self.verify(source)
        self.assertEqual(self.statuses(report)["chr_range"], {"failed"})

    def test_case_over_char_and_boolean(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(c: CHAR): INTEGER;
        (*@ requires: ("a" <= c) & (c <= "z") *)
        VAR r: INTEGER;
        BEGIN
          CASE c OF
            "a".."m": r := 1
          | "n".."z": r := 2
          END
        RETURN r
        END P;
        END M.
        """
        self.assertTrue(self.verify(source).ok)
        bad = """
        MODULE M;
        PROCEDURE P*(b: BOOLEAN);
        BEGIN
          CASE b OF TRUE: ASSERT(TRUE) | FALSE: ASSERT(TRUE) END
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.verify(bad)
        self.assertIn("BOOLEAN", ctx.exception.message)

    def test_string_literals(self) -> None:
        source = """
        MODULE M;
        TYPE Name = ARRAY 4 OF CHAR;
        PROCEDURE Len*(s: ARRAY OF CHAR): INTEGER;
        (*@ ensures: result = LEN(s) *)
        RETURN LEN(s)
        END Len;

        PROCEDURE Use*;
        VAR n: Name; k: INTEGER;
        BEGIN
          n[3] := "y";
          n := "ab";
          ASSERT((n[0] = "a") & (n[1] = "b") & (n[2] = 0X) & (n[3] = "y"));
          k := Len("abc");
          ASSERT(k = 4);
          k := Len("a");
          ASSERT(k = 2)
        END Use;
        END M.
        """
        report = self.verify(source)
        self.assertTrue(report.ok, self.statuses(report))
        too_long = """
        MODULE M;
        PROCEDURE P*;
        VAR a: ARRAY 3 OF CHAR;
        BEGIN a := "abc"
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.verify(too_long)
        self.assertIn("string too long", ctx.exception.message)

    def test_and_is_short_circuit(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Find*(VAR a: ARRAY OF INTEGER; i: INTEGER): BOOLEAN;
        (*@ requires: i >= 0 *)
        RETURN (i < LEN(a)) & (a[i] = 0)
        END Find;
        END M.
        """
        self.assertTrue(self.verify(source).ok)


SAFETY_SOURCE = """
MODULE S;
PROCEDURE Length*(s: ARRAY OF CHAR): INTEGER;
  VAR i: INTEGER;
BEGIN
  i := 0;
  WHILE s[i] # 0X DO INC(i) END
RETURN i
END Length;

PROCEDURE Extract*(source: ARRAY OF CHAR; n: INTEGER; VAR dest: ARRAY OF CHAR);
  VAR len, i: INTEGER;
BEGIN
  len := Length(source);
  IF n > len THEN n := len END;
  FOR i := 0 TO n - 1 DO dest[i] := source[i] END;
  dest[n] := 0X
END Extract;

PROCEDURE Inc*(x: INTEGER): INTEGER;
RETURN x + 1
END Inc;

PROCEDURE Div*(x, y: INTEGER): INTEGER;
RETURN x DIV y
END Div;

PROCEDURE Ch*(x: INTEGER): CHAR;
RETURN CHR(x)
END Ch;

PROCEDURE Count*(n: INTEGER): INTEGER;
  VAR i: INTEGER;
BEGIN
  i := n;
  WHILE i > 0 DO (*@ decreases: i *)
    DEC(i)
  END
RETURN i
END Count;

PROCEDURE Fill*;
  VAR a: ARRAY 10 OF INTEGER; i: INTEGER;
BEGIN
  i := 0;
  WHILE i < 10 DO a[i] := 0; INC(i) END
END Fill;
END S.
"""


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class SafetyModeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)
        cls.info = analyze_module(parse_module(SAFETY_SOURCE), "S.obn")
        cls.report = verify_module(cls.info, solver=cls.solver, safety=True, unroll=3)
        cls.findings = analyse_findings(cls.report, cls.solver, source=SAFETY_SOURCE, confirm=False)

    def finding(self, proc: str, kind: str, line: int | None = None):
        matches = [
            f for f in self.findings
            if f.proc_report.name == proc and f.kind == kind and (line is None or f.line == line)
        ]
        self.assertTrue(matches, f"no {kind} finding in {proc}")
        return matches[0]

    def inputs(self, finding) -> dict[str, object]:
        self.assertIsNotNone(finding.counterexample)
        return {item.name: item.value for item in finding.counterexample.inputs}

    def test_unterminated_string_is_exact_failure(self) -> None:
        f = self.finding("Length", "bounds")
        self.assertEqual(f.status, "failed")
        s = self.inputs(f)["s"]
        self.assertIsInstance(s, list)
        self.assertNotIn(0, s)  # no 0X: the scan runs off the end

    def test_dest_index_is_exact_failure(self) -> None:
        f = self.finding("Extract", "bounds", line=17)
        self.assertEqual(f.status, "failed")
        values = self.inputs(f)
        n = min(values["n"], len([c for c in values["source"]]))
        # dest[n] is out of bounds: n < 0 or dest too short.
        self.assertTrue(values["n"] < 0 or n >= len(values["dest"]), values)

    def test_callee_checks_reported_at_call_site(self) -> None:
        # Extract calls Length: the unterminated-source scan is reported at
        # the call (line 14) with the callee position in the label.
        f = self.finding("Extract", "bounds", line=14)
        self.assertEqual(f.status, "failed")
        self.assertIn("in Length (line 7)", f.label)
        self.assertEqual(f.result.obligation.origin_pos.line, 7)

    def test_overflow_division_and_chr(self) -> None:
        f = self.finding("Inc", "overflow")
        self.assertEqual(f.status, "failed")
        self.assertEqual(self.inputs(f)["x"], 2**31 - 1)
        f = self.finding("Div", "division")
        self.assertEqual(f.status, "failed")
        self.assertEqual(self.inputs(f)["y"], 0)
        self.assertEqual(self.finding("Div", "overflow").status, "failed")  # MIN DIV -1
        f = self.finding("Ch", "chr_range")
        self.assertEqual(f.status, "failed")
        self.assertFalse(0 <= self.inputs(f)["x"] <= 255)

    def test_termination(self) -> None:
        self.assertEqual(self.finding("Length", "termination").status, "unknown")
        variants = [f for f in self.findings if f.proc_report.name == "Count" and f.kind == "loop_variant"]
        self.assertTrue(variants)
        self.assertTrue(all(f.status == "proved" for f in variants))
        self.assertFalse([f for f in self.findings if f.proc_report.name == "Count" and f.kind == "termination"])

    def test_abstraction_is_unknown_not_failed(self) -> None:
        # The loop needs 10 iterations; after 3 unrolled ones the havoc
        # abstraction without inferred invariants cannot prove a[i] in
        # bounds, but it must not claim a failure either.
        import oberon_verifier.verifier as V

        saved = V.HOUDINI
        V.HOUDINI = False
        try:
            report = verify_module(self.info, solver=self.solver, safety=True)
        finally:
            V.HOUDINI = saved
        fill = [r for p in report.procedures if p.name == "Fill" for r in p.results if r.obligation.kind == "bounds"]
        self.assertTrue(fill)
        self.assertTrue(all(r.status == "unknown" for r in fill))
        self.assertIn("over-approximation", fill[0].reason)
        # With inference (default) the invariant i >= 0 is found: proved.
        f = self.finding("Fill", "bounds")
        self.assertEqual(f.status, "proved")
        report = verify_module(self.info, solver=self.solver, safety=True, unroll=11)
        fill = [r for p in report.procedures if p.name == "Fill" for r in p.results if r.obligation.kind == "bounds"]
        self.assertTrue(fill)
        self.assertTrue(all(r.status == "proved" for r in fill))

    def test_terminated_strings_assumption(self) -> None:
        report = verify_module(self.info, solver=self.solver, safety=True, unroll=3,
                               assume_terminated_strings=True)
        length = [r for p in report.procedures if p.name == "Length" for r in p.results
                  if r.obligation.kind == "bounds"]
        self.assertTrue(length)
        self.assertFalse([r for r in length if r.status == "failed"])

    def test_cli_safety(self) -> None:
        from io import StringIO
        from contextlib import redirect_stdout

        from oberon_verifier.cli import main

        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp, "S.obn")
            path.write_text(SAFETY_SOURCE, encoding="utf-8")
            out = StringIO()
            with redirect_stdout(out):
                code = main(["--safety", "--no-confirm", str(path)])
        self.assertEqual(code, 1)
        text = out.getvalue()
        self.assertIn("FAIL", text)
        self.assertIn("input: x = 2147483647", text)
        self.assertIn("loop termination", text)


CONFIRM_SOURCE = """
MODULE T;
TYPE Vec = ARRAY 3 OF INTEGER;
PROCEDURE Get*(VAR a: ARRAY OF CHAR; i: INTEGER): CHAR;
RETURN a[i]
END Get;

PROCEDURE Ch*(x: INTEGER): CHAR;
RETURN CHR(x)
END Ch;

PROCEDURE Sum*(v: Vec; i: INTEGER): INTEGER;
RETURN v[i] + 1
END Sum;
END T.
"""


@unittest.skipUnless(z3_available() and find_obnc(), "Z3 or OBNC is not available")
class ConfirmationTests(unittest.TestCase):
    def test_classification(self) -> None:
        solver = SolverBackend(timeout_ms=10000)
        info = analyze_module(parse_module(CONFIRM_SOURCE), "T.obn")
        report = verify_module(info, solver=solver, safety=True)
        before = set(os.listdir(ROOT))
        findings = analyse_findings(report, solver, source=CONFIRM_SOURCE, confirm=True)
        self.assertEqual(before, set(os.listdir(ROOT)))  # drivers live in a temp dir
        by = {(f.proc_report.name, f.kind): f for f in findings if f.status == "failed"}
        get = by[("Get", "bounds")]
        self.assertEqual(get.confirmation.status, CONFIRMED, get.confirmation)
        self.assertIn("array index out of bounds", get.confirmation.detail)
        # OBNC compiles CHR to a C cast: no trap.
        self.assertEqual(by[("Ch", "chr_range")].confirmation.status, NOT_REPRODUCED)
        # Vec is not exported; the driver's copy of the module exports every
        # type, field and top-level procedure, so the argument can be built.
        self.assertEqual(by[("Sum", "bounds")].confirmation.status, CONFIRMED)


if __name__ == "__main__":
    unittest.main()
