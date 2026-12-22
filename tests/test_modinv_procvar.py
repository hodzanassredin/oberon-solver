"""Module invariants, the external annotation layer, and procedure types
with contracts (procedure variables, record fields of procedure type)."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import SemanticError
from oberon_verifier.parser import load_annotation_layer
from oberon_verifier.smt import SolverBackend, find_z3


def z3_available() -> bool:
    try:
        return find_z3() is not None
    except Exception:  # pragma: no cover
        return False


COUNTER = """
MODULE Counter;
(*@ module invariant: (count >= 0) & (count <= limit) *)
CONST limit = 100;
VAR count: INTEGER;
  data: ARRAY limit + 1 OF INTEGER;

PROCEDURE Add*(x: INTEGER);
BEGIN
  IF count < limit THEN
    data[count] := x;
    count := count + 1
  END
END Add;

PROCEDURE Bad*;
BEGIN
  count := count + 1
END Bad;

PROCEDURE Twice*(x: INTEGER);
BEGIN
  count := -1;
  Add(x);
  count := 0
END Twice;

BEGIN
  count := 0
END Counter.
"""

SCOPES = """
MODULE Scopes;
TYPE
  Object = POINTER TO ObjDesc;
  ObjDesc = RECORD next, dsc: Object; class: INTEGER END;
VAR topScope: Object;

PROCEDURE Insert*(class: INTEGER);
VAR new: Object;
BEGIN
  NEW(new); new.class := class; new.next := topScope.next; topScope.next := new
END Insert;

PROCEDURE OpenScope*;
VAR s: Object;
BEGIN
  NEW(s); s.dsc := topScope; s.next := NIL; topScope := s
END OpenScope;

BEGIN
  topScope := NIL; OpenScope
END Scopes.
"""


class Base(unittest.TestCase):
    solver: SolverBackend

    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def run_mode(self, source: str, *, safety: bool = False, layer: str | None = None):
        module = parse_module(source)
        if layer is not None:
            module.annotations.extend(load_annotation_layer(layer, module.name))
        info = analyze_module(module, "<test>", asserts_make_helpers=not safety)
        return verify_module(info, solver=self.solver, safety=safety)

    @staticmethod
    def statuses(report) -> dict[str, dict[str, set[str]]]:
        out: dict[str, dict[str, set[str]]] = {}
        for proc in report.procedures:
            per = out.setdefault(proc.name, {})
            for res in proc.results:
                per.setdefault(res.obligation.kind, set()).add(res.status)
        return out


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class ModuleInvariantTests(Base):
    def test_contract_mode(self) -> None:
        st = self.statuses(self.run_mode(COUNTER))
        # Add assumes the invariant (bounds of data[count]) and keeps it.
        self.assertEqual(st["Add"]["bounds"], {"proved"})
        self.assertEqual(st["Add"]["module_invariant"], {"proved"})
        self.assertEqual(st["Bad"]["module_invariant"], {"failed"})
        # Calling an entry point with the invariant broken is an error.
        self.assertIn("failed", st["Twice"]["module_invariant"])
        self.assertEqual(st["<module>"]["module_invariant"], {"proved"})

    def test_body_must_establish(self) -> None:
        source = COUNTER.replace("  count := 0\nEND Counter.", "  count := -5\nEND Counter.")
        st = self.statuses(self.run_mode(source))
        self.assertEqual(st["<module>"]["module_invariant"], {"failed"})

    def test_rejects_locals_and_bad_clauses(self) -> None:
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(
                "MODULE M; (*@ module invariant: y > 0 *) VAR x: INTEGER; END M."))
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(
                "MODULE M; VAR x: INTEGER; (*@ module invariant: x > 0\n requires: x > 1 *) END M."))

    def test_annotation_layer_removes_nil_alarm(self) -> None:
        without = self.statuses(self.run_mode(SCOPES, safety=True))
        self.assertIn("failed", without["Insert"]["nil"])
        with tempfile.TemporaryDirectory() as tmp:
            Path(tmp, "Scopes.ann").write_text(
                "(* layer *) (*@ module invariant: topScope # NIL *)\n", encoding="utf-8")
            report = self.run_mode(SCOPES, safety=True, layer=tmp)
            self.assertEqual(load_annotation_layer(tmp, "Other"), [])
        st = self.statuses(report)
        self.assertEqual(st["Insert"]["nil"], {"proved"})
        self.assertEqual(st["Insert"]["module_invariant"], {"proved"})
        self.assertEqual(st["OpenScope"]["module_invariant"], {"proved"})
        self.assertEqual(st["<module>"]["module_invariant"], {"proved"})


PROCVAR = """
MODULE P;
(*@ module invariant: n >= 0 *)
TYPE
  (*@ requires: x > 0
      ensures:  result >= x *)
  F = PROCEDURE (x: INTEGER): INTEGER;
  Obj = RECORD f: F END;
VAR n: INTEGER; o: Obj;

PROCEDURE Good(x: INTEGER): INTEGER;
(*@ requires: x >= 0
    ensures:  result = x + 1 *)
BEGIN
  n := 0
  RETURN x + 1
END Good;

PROCEDURE Strict(x: INTEGER): INTEGER;
(*@ requires: x > 5
    ensures:  result = x *)
BEGIN
  RETURN x
END Strict;

PROCEDURE Breaks(x: INTEGER): INTEGER;
BEGIN
  n := -1
  RETURN x
END Breaks;

PROCEDURE Install*(k: INTEGER);
BEGIN
  IF k = 0 THEN o.f := Good ELSIF k = 1 THEN o.f := Strict ELSE o.f := NIL END
END Install;

PROCEDURE UseIt*(x: INTEGER): INTEGER;
(*@ requires: x > 0 *)
VAR r: INTEGER;
BEGIN
  r := o.f(x);
  ASSERT(r >= x)
  RETURN r
END UseIt;

PROCEDURE Leak*;
VAR g: F;
BEGIN
  g := Breaks
END Leak;
END P.
"""


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class ProcedureTypeTests(Base):
    def test_refinement_and_calls(self) -> None:
        report = self.run_mode(PROCVAR)
        st = self.statuses(report)
        install = [r for p in report.procedures if p.name == "Install" for r in p.results]
        by_label = {r.obligation.label: r.status for r in install if r.obligation.kind == "proc_refinement"}
        self.assertEqual(by_label["precondition #1 of Good follows from the contract of F"], "proved")
        self.assertEqual(by_label["precondition #1 of Strict follows from the contract of F"], "failed")
        self.assertEqual(by_label["postcondition #1 of F follows from the contract of Good"], "proved")
        # The call through the field uses the type's contract; the field may
        # be NIL, so the NIL check fails, the rest is proved.
        self.assertEqual(st["UseIt"]["nil"], {"failed"})
        self.assertEqual(st["UseIt"]["assert"], {"proved"})
        self.assertEqual(st["UseIt"]["precondition"], {"proved"})
        # Escaping procedures are entry points: Breaks must keep n >= 0.
        self.assertEqual(st["Breaks"]["module_invariant"], {"failed"})
        self.assertEqual(st["Good"]["module_invariant"], {"proved"})

    def test_call_uses_static_type_contract(self) -> None:
        # After h := Inv the call h(y) still needs the precondition of H.
        source = """
        MODULE PV;
        TYPE
          (*@ requires: x > 0 *)
          H = PROCEDURE (x: INTEGER): INTEGER;
        VAR h: H;
        PROCEDURE Inv(x: INTEGER): INTEGER;
        (*@ requires: x > 0 *)
        BEGIN
          RETURN 100 DIV x
        END Inv;
        PROCEDURE Use*(y: INTEGER): INTEGER;
        VAR r: INTEGER;
        BEGIN
          h := Inv;
          r := h(y)
          RETURN r
        END Use;
        END PV.
        """
        st = self.statuses(self.run_mode(source))
        self.assertEqual(st["Use"]["precondition"], {"failed"})
        self.assertEqual(st["Use"]["nil"], {"proved"})
        self.assertEqual(st["Use"]["proc_refinement"], {"proved"})

    def test_safety_mode_nil_call(self) -> None:
        st = self.statuses(self.run_mode(PROCVAR, safety=True))
        self.assertEqual(st["UseIt"]["nil"], {"failed"})

    def test_local_procedure_cannot_escape(self) -> None:
        source = """
        MODULE M;
        TYPE H = PROCEDURE;
        VAR h: H;
        PROCEDURE Outer*;
          PROCEDURE Inner; BEGIN END Inner;
        BEGIN h := Inner
        END Outer;
        END M.
        """
        with self.assertRaises(SemanticError):
            self.run_mode(source)


if __name__ == "__main__":
    unittest.main()


class CertifyPlumbingTests(unittest.TestCase):
    def test_portable_query_drops_z3_options(self) -> None:
        from oberon_verifier.certify import portable_query

        q = "(set-logic ALL)\n(set-option :produce-models true)\n(set-option :timeout 5)\n(check-sat)\n"
        self.assertEqual(portable_query(q), "(set-logic ALL)\n(check-sat)\n")


def _cvc5():
    from oberon_verifier.certify import find_cvc5

    return find_cvc5()


@unittest.skipUnless(z3_available() and _cvc5(), "cvc5 (and Z3) not available: --certify is skipped")
class CertifyTests(Base):
    def test_ring_doubly_confirmed(self) -> None:
        from oberon_verifier.certify import Certifier

        source = (Path(__file__).resolve().parent.parent / "examples" / "ring.obn").read_text(encoding="utf-8")
        report = self.run_mode(source)
        certifier = Certifier()
        try:
            stats = certifier.certify_report(report)
        finally:
            certifier.close()
        proved = sum(1 for p in report.procedures for r in p.results if r.status == "proved")
        self.assertEqual(stats.proved, proved)
        self.assertEqual(stats.doubly_confirmed, proved)
        self.assertEqual(stats.counts["rejected"], 0)
        if certifier.carcara is not None:
            self.assertGreater(stats.counts["checked"] + stats.counts["holey"], 0)
