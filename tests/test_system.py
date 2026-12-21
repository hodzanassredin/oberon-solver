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
class SystemTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def verify(self, source: str, filename: str = "<test>"):
        module = parse_module(source)
        info = analyze_module(module, filename)
        return verify_module(info, solver=self.solver), info

    def test_system_memory_example(self) -> None:
        source = (ROOT / "examples" / "system_memory.obn").read_text(encoding="utf-8")
        report, info = self.verify(source, "system_memory.obn")
        self.assertTrue(report.ok, report.result_count())
        self.assertTrue(info.procs["Put"].writes_memory)
        self.assertTrue(info.procs["UsePut"].writes_memory)
        self.assertTrue(info.procs["MoveCopy"].writes_memory)
        self.assertTrue(info.procs["LoopPut"].writes_memory)
        self.assertFalse(info.procs["SizeAndVal"].writes_memory)

    def test_memory_effect_propagation_and_contract(self) -> None:
        source = """
        MODULE M;
        IMPORT SYSTEM;
        PROCEDURE Put*(adr, x: INTEGER);
        (*@ requires: TRUE
            ensures:  SYSTEM.GET(adr) = x *)
        BEGIN
          SYSTEM.PUT(adr, x)
        END Put;
        PROCEDURE Use*(adr, x: INTEGER);
        (*@ requires: TRUE
            ensures:  SYSTEM.GET(adr) = x *)
        BEGIN
          Put(adr, x)
        END Use;
        END M.
        """
        report, info = self.verify(source, "mem_effects.obn")
        self.assertTrue(report.ok)
        self.assertTrue(info.procs["Put"].writes_memory)
        self.assertTrue(info.procs["Use"].writes_memory)

    def test_memory_loop(self) -> None:
        source = """
        MODULE M;
        IMPORT SYSTEM;
        PROCEDURE LoopPut*(adr: INTEGER);
        (*@ requires: TRUE
            ensures:  TRUE *)
        VAR i: INTEGER;
        BEGIN
          i := 0;
          WHILE i < 2 DO
            ASSERT(i >= 0, 110);
            SYSTEM.PUT(adr + i, i);
            i := i + 1
          END
        END LoopPut;
        END M.
        """
        report, info = self.verify(source, "mem_loop.obn")
        self.assertTrue(report.ok)
        self.assertTrue(info.procs["LoopPut"].writes_memory)

    def test_system_get_output_and_type_invariant(self) -> None:
        source = """
        MODULE M;
        IMPORT SYSTEM;
        TYPE (*@ invariant: RInv *) R = RECORD x: INTEGER END;
        PROCEDURE RInv(VAR r: R);
        BEGIN ASSERT(r.x >= 0, 110) END RInv;
        PROCEDURE Fill*(adr: INTEGER; VAR r: R);
        BEGIN
          SYSTEM.GET(adr, r.x)
        END Fill;
        END M.
        """
        report, _ = self.verify(source, "mem_invariant.obn")
        self.assertFalse(report.ok)
        failed = [r for p in report.procedures for r in p.results if r.status == "failed"]
        self.assertTrue(any(r.obligation.kind == "type_invariant" for r in failed))

    def test_system_requires_import(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(adr, x: INTEGER);
        (*@ ensures: SYSTEM.GET(adr) = x *)
        BEGIN
          SYSTEM.PUT(adr, x)
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source))
        self.assertIn("SYSTEM", ctx.exception.message)

    def test_move_requires_constant_length(self) -> None:
        source = """
        MODULE M;
        IMPORT SYSTEM;
        PROCEDURE P*(adr, n: INTEGER);
        BEGIN
          SYSTEM.MOVE(adr, adr, n)
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.verify(source, "move.obn")
        self.assertIn("constant length", ctx.exception.message)

    def test_adr_in_contract_is_rejected(self) -> None:
        source = """
        MODULE M;
        IMPORT SYSTEM;
        PROCEDURE P*(adr: INTEGER);
        (*@ requires: SYSTEM.ADR(adr) >= 0
            ensures:  TRUE *)
        BEGIN
          ASSERT(TRUE)
        END P;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            analyze_module(parse_module(source))
        self.assertIn("SYSTEM.ADR", ctx.exception.message)

    def test_impure_function_cannot_be_called_in_expression(self) -> None:
        source = """
        MODULE M;
        IMPORT SYSTEM;
        PROCEDURE F*(adr, x: INTEGER): INTEGER;
        BEGIN
          SYSTEM.PUT(adr, x);
          RETURN 1
        END F;
        PROCEDURE G*(adr, x: INTEGER): INTEGER;
        BEGIN
          RETURN F(adr, x)
        END G;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.verify(source, "impure_fn.obn")
        self.assertIn("SYSTEM memory", ctx.exception.message)

    def test_address_and_byte_type_names(self) -> None:
        source = """
        MODULE M;
        IMPORT SYSTEM;
        PROCEDURE P*(a: ADDRESS; VAR b: BYTE);
        (*@ requires: TRUE
            ensures:  TRUE *)
        BEGIN
          a := a + 1;
          b := b + 1
        END P;
        END M.
        """
        report, _ = self.verify(source, "addrbyte.obn")
        self.assertTrue(report.ok)


if __name__ == "__main__":
    unittest.main()
