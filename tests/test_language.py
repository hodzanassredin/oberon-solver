"""Language coverage: SET, REAL, nested procedures, imports with stubs,
POINTER TO RECORD / NEW / NIL / IS / type guards."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import SemanticError
from oberon_verifier.smt import SolverBackend, find_z3


def z3_available() -> bool:
    try:
        return find_z3() is not None
    except Exception:  # pragma: no cover
        return False


class Base(unittest.TestCase):
    solver: SolverBackend

    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def run_mode(self, source: str, *, safety: bool = True, stubs=None, **kw):
        info = analyze_module(
            parse_module(source), "<test>", stub_dirs=stubs, asserts_make_helpers=not safety
        )
        return verify_module(info, solver=self.solver, safety=safety, **kw)

    def statuses(self, report) -> dict[str, dict[str, set[str]]]:
        out: dict[str, dict[str, set[str]]] = {}
        for proc in report.procedures:
            per = out.setdefault(proc.name, {})
            for res in proc.results:
                per.setdefault(res.obligation.kind, set()).add(res.status)
        return out


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class SetTests(Base):
    def test_set_semantics(self) -> None:
        source = """
        MODULE M;
        VAR flags: SET;
        PROCEDURE Ops*(x: INTEGER): BOOLEAN;
          VAR s, t: SET;
        BEGIN
          s := {1, 3..5};
          ASSERT(4 IN s);
          ASSERT(~(2 IN s));
          s := s - {3};
          ASSERT(ORD(s) = 50);
          t := s * {0..4};
          ASSERT(t = {1, 4});
          ASSERT(s / s = {});
          ASSERT(-{} = {0..31});
          INCL(t, 7); EXCL(t, 1);
          ASSERT(t = {4, 7})
          RETURN (x IN s)
        END Ops;
        PROCEDURE Flag*(i: INTEGER);
        BEGIN INCL(flags, i)
        END Flag;
        PROCEDURE SafeFlag*(i: INTEGER);
        BEGIN
          IF (i >= 0) & (i < 32) THEN INCL(flags, i) END
        END SafeFlag;
        END M.
        """
        st = self.statuses(self.run_mode(source))
        self.assertEqual(st["Ops"]["assert"], {"proved"})
        self.assertEqual(st["Ops"]["set_range"], {"failed"})  # x IN s, x unconstrained
        self.assertEqual(st["Flag"]["set_range"], {"failed"})
        self.assertEqual(st["SafeFlag"]["set_range"], {"proved"})

    def test_wrong_set_assert_fails(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*;
          VAR s: SET;
        BEGIN s := {1..3}; ASSERT(ORD(s) = 15)
        END P;
        END M.
        """
        st = self.statuses(self.run_mode(source))
        self.assertEqual(st["P"]["assert"], {"failed"})

    def test_incl_on_integer_rejected(self) -> None:
        source = "MODULE M; PROCEDURE P*(VAR x: INTEGER); BEGIN INCL(x, 1) END P; END M."
        with self.assertRaises(SemanticError):
            self.run_mode(source)


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class RealTests(Base):
    def test_real_is_opaque(self) -> None:
        source = """
        MODULE M;
        PROCEDURE P*(x: REAL): INTEGER;
          VAR y: REAL; a: ARRAY 4 OF INTEGER; k: INTEGER;
        BEGIN
          y := x * 2.0 + 1.5E3;
          k := FLOOR(y);
          ASSERT(FLT(3) > 0.0)
          RETURN a[k MOD 4]
        END P;
        PROCEDURE Q*(x: REAL): INTEGER;
          VAR a: ARRAY 4 OF INTEGER;
        BEGIN
          RETURN a[FLOOR(x)]
        END Q;
        END M.
        """
        st = self.statuses(self.run_mode(source))
        self.assertEqual(st["P"]["bounds"], {"proved"})
        # REAL arithmetic is uninterpreted: no false proof, no fake failure.
        self.assertEqual(st["P"]["assert"], {"unknown"})
        self.assertNotEqual(st["Q"]["bounds"], {"proved"})


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class NestedProcedureTests(Base):
    def test_nested_reads_and_writes_enclosing_locals(self) -> None:
        # Oberon-07 forbids access to intermediate locals (OBNC rejects it);
        # the verifier supports the Oberon-2 style, so this is inline only.
        source = """
        MODULE M;
        PROCEDURE Outer*(n: INTEGER): INTEGER;
          VAR count: INTEGER; a: ARRAY 8 OF INTEGER;
          PROCEDURE Bump(k: INTEGER);
            VAR count: INTEGER;
          BEGIN
            count := k;
            a[count] := 1
          END Bump;
          PROCEDURE Inc;
          BEGIN count := count + 1
          END Inc;
        BEGIN
          count := 0; Inc; Inc;
          ASSERT(count = 2);
          Bump(n)
          RETURN count
        END Outer;
        END M.
        """
        st = self.statuses(self.run_mode(source))
        self.assertEqual(st["Outer"]["assert"], {"proved"})
        self.assertEqual(st["Outer"]["bounds"], {"failed"})  # a[n] with n unconstrained
        self.assertNotIn("Outer.Bump", st)  # nested procedures are checked in context

    def test_nested_in_contract_mode(self) -> None:
        source = """
        MODULE M;
        PROCEDURE Outer*(n: INTEGER): INTEGER;
          VAR count: INTEGER;
          PROCEDURE Inc;
          BEGIN count := count + 1
          END Inc;
        BEGIN
          count := n; Inc;
          ASSERT(count = n + 1)
          RETURN count
        END Outer;
        END M.
        """
        info = analyze_module(parse_module(source), "<test>")
        self.assertIn("Outer.Inc", info.procs)
        self.assertEqual(info.procs["Outer.Inc"].parent, "Outer")
        report = verify_module(info, solver=self.solver)
        # Contract mode is modular: Inc has no contract, so the call havocs
        # the enclosing variable it modifies and the ASSERT is not provable.
        statuses = {r.status for p in report.procedures if p.name == "Outer" for r in p.results
                    if r.obligation.kind == "assert"}
        self.assertEqual(statuses, {"failed"})


STUB_DEF = """
DEFINITION Lib;
  CONST Max = 10;
  TYPE Buf = ARRAY 16 OF INTEGER;
  VAR count: INTEGER;
  PROCEDURE Clamp(x: INTEGER): INTEGER;
    (*@ ensures: (0 <= result) & (result < Max) *)
  PROCEDURE Fill(VAR b: Buf; n: INTEGER);
  PROCEDURE Unknown(): INTEGER;
END Lib.
"""


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class ImportTests(Base):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        Path(self.tmp.name, "Lib.def").write_text(STUB_DEF, encoding="utf-8")

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def test_contract_of_stub_is_used(self) -> None:
        source = """
        MODULE M;
        IMPORT L := Lib;
        PROCEDURE P*(x: INTEGER): INTEGER;
          VAR a: ARRAY L.Max OF INTEGER;
        BEGIN
          RETURN a[L.Clamp(x)]
        END P;
        PROCEDURE Q*(): INTEGER;
          VAR a: ARRAY L.Max OF INTEGER;
        BEGIN
          RETURN a[L.Unknown()]
        END Q;
        PROCEDURE R*(): INTEGER;
          VAR b: L.Buf; k, c: INTEGER;
        BEGIN
          k := 3; c := L.count; L.Fill(b, 2);
          ASSERT(k = 3);
          ASSERT(L.count = c)
          RETURN b[k]
        END R;
        END M.
        """
        st = self.statuses(self.run_mode(source, stubs=[self.tmp.name]))
        self.assertEqual(st["P"]["bounds"], {"proved"})
        # No contract: the result is arbitrary, the check depends on it.
        self.assertEqual(st["Q"]["bounds"], {"unknown"})
        # Locals survive, module state of Lib is havocked by the call.
        statuses = st["R"]["assert"]
        self.assertIn("proved", statuses)
        self.assertIn("unknown", statuses)

    def test_opaque_import_without_stub(self) -> None:
        source = """
        MODULE M;
        IMPORT Out;
        PROCEDURE P*(i: INTEGER): INTEGER;
          VAR a: ARRAY 4 OF INTEGER; k: INTEGER;
        BEGIN
          k := 1; Out.Int(i, 0); Out.Ln;
          ASSERT(k = 1)
          RETURN a[k]
        END P;
        END M.
        """
        st = self.statuses(self.run_mode(source))
        self.assertEqual(st["P"]["assert"], {"proved"})

    def test_definition_rejected_as_input(self) -> None:
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(STUB_DEF), "<test>")


LIST_SOURCE = """
MODULE Lists;
  TYPE
    Node* = POINTER TO NodeDesc;
    NodeDesc* = RECORD key*: INTEGER; next*: Node END;
    Big* = POINTER TO BigDesc;
    BigDesc* = RECORD (NodeDesc) extra*: INTEGER END;
  VAR head: Node;

  PROCEDURE Push*(k: INTEGER);
    VAR n: Node;
  BEGIN
    NEW(n); n.key := k; n.next := head; head := n
  END Push;

  PROCEDURE FirstKey*(): INTEGER;
  BEGIN
    RETURN head.key
  END FirstKey;

  PROCEDURE SafeFirst*(): INTEGER;
    VAR r: INTEGER;
  BEGIN
    r := 0;
    IF head # NIL THEN r := head.key END
    RETURN r
  END SafeFirst;

  PROCEDURE Extra*(n: Node): INTEGER;
    VAR r: INTEGER;
  BEGIN
    r := 0;
    IF n IS Big THEN r := n(Big).extra END
    RETURN r
  END Extra;

  PROCEDURE BadExtra*(n: Node): INTEGER;
  BEGIN
    RETURN n(Big).extra
  END BadExtra;

  PROCEDURE NewTwo*(): INTEGER;
    VAR a, b: Node;
  BEGIN
    NEW(a); NEW(b); a.key := 1; b.key := 2;
    ASSERT(a.key = 1);
    ASSERT(a # b);
    ASSERT(a.next = NIL);
    ASSERT(~(a IS Big))
    RETURN a.key + b.key
  END NewTwo;

  PROCEDURE Alias*(p, q: Node);
  BEGIN
    IF (p # NIL) & (q # NIL) THEN
      p.key := 1; q.key := 2;
      ASSERT(p.key = 1)
    END
  END Alias;
END Lists.
"""


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class PointerTests(Base):
    def test_pointer_safety(self) -> None:
        st = self.statuses(self.run_mode(LIST_SOURCE))
        self.assertEqual(st["Push"].get("nil", {"proved"}), {"proved"})
        self.assertEqual(st["FirstKey"]["nil"], {"failed"})
        self.assertEqual(st["SafeFirst"]["nil"], {"proved"})
        self.assertEqual(st["Extra"]["type_guard"], {"proved"})
        self.assertEqual(st["BadExtra"]["type_guard"], {"failed"})
        self.assertEqual(st["NewTwo"]["assert"], {"proved"})
        # p and q may be the same object.
        self.assertEqual(st["Alias"]["assert"], {"failed"})

    def test_contract_mode_heap(self) -> None:
        source = """
        MODULE M;
        TYPE P = POINTER TO R; R = RECORD v: INTEGER END;
        PROCEDURE Set(p: P; x: INTEGER);
          (*@ requires: p # NIL
              ensures: p.v = x *)
        BEGIN p.v := x
        END Set;
        PROCEDURE Use*(x: INTEGER): INTEGER;
          VAR p: P;
        BEGIN NEW(p); Set(p, x)
          RETURN p.v
        END Use;
        END M.
        """
        report = self.run_mode(source, safety=False)
        failed = [r for p in report.procedures for r in p.results if r.status != "proved"]
        self.assertEqual(failed, [])

    def test_pointer_variable_keeps_static_type(self) -> None:
        source = """
        MODULE M;
        TYPE Node = POINTER TO NodeDesc; NodeDesc = RECORD key: INTEGER; next: Node END;
          Big = POINTER TO BigDesc; BigDesc = RECORD (NodeDesc) extra: INTEGER END;
        VAR head: Node;
        PROCEDURE Find*(k: INTEGER): Node;
          VAR x: Node; b: Big;
        BEGIN
          x := NIL; NEW(b); x := b; x := head;
          WHILE (x # NIL) & (x.key # k) DO x := x.next END
          RETURN x
        END Find;
        END M.
        """
        st = self.statuses(self.run_mode(source))
        self.assertEqual(st["Find"]["nil"], {"proved"})

    def test_procedure_variable_signature_mismatch_rejected(self) -> None:
        source = """
        MODULE M;
        TYPE H = PROCEDURE (x: INTEGER);
        VAR h: H;
        PROCEDURE P(VAR x: INTEGER); BEGIN x := 0 END P;
        PROCEDURE Q*; BEGIN h := P END Q;
        END M.
        """
        with self.assertRaises(SemanticError) as ctx:
            self.run_mode(source)
        self.assertIn("not compatible", ctx.exception.message)


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class NestedArrayTests(Base):
    def test_two_dimensional(self) -> None:
        source = """
        MODULE M;
        VAR g: ARRAY 3, 4 OF INTEGER;
        PROCEDURE P*(i, j: INTEGER): INTEGER;
        BEGIN
          g[1][2] := 7; g[2, 3] := 8;
          ASSERT(g[1, 2] = 7);
          ASSERT(LEN(g[0]) = 4)
          RETURN g[i, j]
        END P;
        END M.
        """
        st = self.statuses(self.run_mode(source))
        self.assertEqual(st["P"]["assert"], {"proved"})
        self.assertEqual(st["P"]["bounds"], {"failed"})  # g[i, j]


if __name__ == "__main__":
    unittest.main()
