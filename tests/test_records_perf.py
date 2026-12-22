"""Arrays of records, type tests on VAR record parameters, path joins at
IF/CASE and the query-building fast paths (third corpus round)."""

from __future__ import annotations

import random
import re
import unittest

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import SemanticError, SolverError
from oberon_verifier.smt import SMTBuilder, SolverBackend, find_z3, occurs_as_word, word_tokens


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


class Base(unittest.TestCase):
    solver: SolverBackend

    @classmethod
    def setUpClass(cls) -> None:
        cls.solver = SolverBackend(timeout_ms=10000)

    def run_mode(self, source: str, *, safety: bool, **kw):
        info = analyze_module(parse_module(source), "<test>", asserts_make_helpers=not safety)
        return verify_module(info, solver=self.solver, safety=safety, **kw)

    def statuses(self, report) -> dict[str, dict[str, set[str]]]:
        out: dict[str, dict[str, set[str]]] = {}
        for proc in report.procedures:
            per = out.setdefault(proc.name, {})
            for res in proc.results:
                per.setdefault(res.obligation.kind, set()).add(res.status)
        return out


RECORD_ARRAYS = """
MODULE RA;
  TYPE
    Entry = RECORD key: INTEGER; name: ARRAY 8 OF CHAR; inner: RECORD a, b: INTEGER END END;
  VAR tab: ARRAY 10 OF Entry;

  (*@ requires: (i >= 0) & (i < 10) & (j >= 0) & (j < 10) & (i # j)
      ensures: (tab[i].key = old(tab[i].key)) & (tab[j].inner.a = 5) & (tab[j].key = old(tab[j].key)) *)
  PROCEDURE Other(i, j: INTEGER);
  BEGIN tab[j].inner.a := 5
  END Other;

  (*@ requires: (i >= 0) & (i < 10) & (j >= 0) & (j < 10)
      ensures: tab[i].inner.a = old(tab[i].inner.a) *)
  PROCEDURE Aliased(i, j: INTEGER);
  BEGIN tab[j].inner.a := 5
  END Aliased;

  (*@ ensures: e.key = 7 *)
  PROCEDURE Fill(VAR e: Entry);
  BEGIN e.key := 7; e.inner.b := 1
  END Fill;

  (*@ requires: (i >= 0) & (i < 10)
      ensures: (tab[i].key = 7) & (r.key = 7) & (r.inner.b = tab[i].inner.b) *)
  PROCEDURE Use(i: INTEGER; VAR r: Entry);
  BEGIN Fill(tab[i]); r := tab[i]
  END Use;

  (*@ requires: (i >= 0) & (i < 10)
      ensures: (tab[i].key = r.key) & (tab[i].name[0] = r.name[0]) *)
  PROCEDURE Store(i: INTEGER; r: Entry);
  BEGIN tab[i] := r
  END Store;

  (*@ requires: LEN(a) > 1
      ensures: (a[0].key = 3) & (a[1].name[1] = "x") *)
  PROCEDURE Open(VAR a: ARRAY OF Entry);
  BEGIN a[0].key := 3; a[1].name[1] := "x"
  END Open;
END RA.
"""


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class RecordArrayTests(Base):
    def test_contract_mode(self) -> None:
        st = self.statuses(self.run_mode(RECORD_ARRAYS, safety=False))
        for name in ("Other", "Fill", "Use", "Store", "Open"):
            for kind, statuses in st[name].items():
                self.assertEqual(statuses, {"proved"}, (name, kind))
        # i = j is allowed: the write through tab[j] changes tab[i].
        self.assertEqual(st["Aliased"]["postcondition"], {"failed"})

    def test_safety_mode(self) -> None:
        source = """
        MODULE RS;
          TYPE P = POINTER TO Node; Node = RECORD v: INTEGER END;
            Item = RECORD p: P; c: CHAR; s: ARRAY 4 OF CHAR END;
          VAR items: ARRAY 5 OF Item; n: INTEGER;
          PROCEDURE Get*(i: INTEGER): INTEGER;
            VAR k: INTEGER;
          BEGIN k := 0;
            IF items[i].p # NIL THEN k := items[i].p.v END
            RETURN k
          END Get;
          PROCEDURE Chr*(i: INTEGER): INTEGER;
            VAR it: Item;
          BEGIN
            IF (i >= 0) & (i < 5) THEN it := items[i] ELSE it := items[0] END;
            ASSERT(ORD(it.c) <= 255)
            RETURN ORD(it.s[3])
          END Chr;
          PROCEDURE Nil*(i: INTEGER): INTEGER;
          BEGIN
            ASSERT((i >= 0) & (i < 5))
            RETURN items[i].p.v
          END Nil;
        END RS.
        """
        st = self.statuses(self.run_mode(source, safety=True, keep_going=True))
        self.assertIn("failed", st["Get"]["bounds"])
        self.assertEqual(st["Get"]["nil"], {"proved"})
        self.assertEqual(st["Chr"]["assert"], {"proved"})  # CHAR range of a column element
        self.assertEqual(st["Nil"]["nil"], {"failed"})

    def test_type_invariant_elements_rejected(self) -> None:
        source = """
        MODULE RI;
          TYPE (*@ invariant: Inv *) R = RECORD x: INTEGER END;
          VAR a: ARRAY 3 OF R;
          PROCEDURE Inv(VAR r: R);
          BEGIN ASSERT(r.x >= 0) END Inv;
          PROCEDURE P*;
          BEGIN a[0].x := 1
          END P;
        END RI.
        """
        report = self.run_mode(source, safety=False, keep_going=True)
        self.assertTrue(any("type invariant" in msg for _, msg in report.skipped), report.skipped)


TYPE_TESTS = """
MODULE TT;
  TYPE
    Msg = RECORD id: INTEGER END;
    DrawMsg = RECORD (Msg) x: INTEGER END;
    CopyMsg = RECORD (Msg) y: INTEGER END;
    P = POINTER TO Msg;

  (*@ ensures: (result >= 0) & (result <= 2) *)
  PROCEDURE Kind(VAR m: Msg): INTEGER;
    VAR k: INTEGER;
  BEGIN
    IF m IS DrawMsg THEN k := 1 ELSIF m IS CopyMsg THEN k := 2 ELSE k := 0 END
    RETURN k
  END Kind;

  (*@ ensures: result = 1 *)
  PROCEDURE Wrong(VAR m: Msg): INTEGER;
    VAR k: INTEGER;
  BEGIN
    IF m IS DrawMsg THEN k := 1 ELSE k := 0 END
    RETURN k
  END Wrong;

  PROCEDURE Handle(VAR m: Msg);
  BEGIN
    IF m IS DrawMsg THEN m(DrawMsg).x := 5 END
  END Handle;

  PROCEDURE BadGuard(VAR m: Msg);
  BEGIN m(CopyMsg).y := 1
  END BadGuard;
END TT.
"""


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class RecordTypeTestTests(Base):
    def by_variant(self, report) -> dict[str, dict[str, set[str]]]:
        return self.statuses(report)

    def test_contract_mode_variants(self) -> None:
        st = self.statuses(self.run_mode(TYPE_TESTS, safety=False))
        for name, per in st.items():
            if name.startswith("Kind"):
                self.assertEqual(per["postcondition"], {"proved"}, name)
        # Contract mode checks the postcondition per path.
        self.assertEqual(st["Wrong [m: DrawMsg]"]["postcondition"], {"proved"})
        self.assertIn("failed", st["Wrong [m: CopyMsg]"]["postcondition"])
        self.assertIn("failed", st["Wrong"]["postcondition"])
        self.assertNotIn("type_guard", st.get("Handle [m: DrawMsg]", {}))
        self.assertEqual(st["BadGuard [m: CopyMsg]"].get("type_guard", {"proved"}), {"proved"})
        self.assertEqual(st["BadGuard [m: DrawMsg]"]["type_guard"], {"failed"})

    def test_safety_mode_guard_and_write(self) -> None:
        source = """
        MODULE TS;
          TYPE Msg = RECORD id: INTEGER END;
            DrawMsg = RECORD (Msg) x: INTEGER END;
          PROCEDURE Set(VAR m: Msg);
          BEGIN
            IF m IS DrawMsg THEN m(DrawMsg).x := 5 END
          END Set;
          PROCEDURE Caller*;
            VAR d: DrawMsg; m: Msg;
          BEGIN d.x := 0; Set(d); ASSERT(d.x = 5);
            m.id := 1; Set(m); ASSERT(m.id = 1)
          END Caller;
        END TS.
        """
        st = self.statuses(self.run_mode(source, safety=True, keep_going=True))
        self.assertEqual(st["Caller"]["assert"], {"proved"})

    def test_dereferenced_record_rejected(self) -> None:
        # p^ may be an extension of its static type: a type test on it
        # (through an inlined VAR parameter) is not supported.
        source = """
        MODULE TD;
          TYPE Msg = RECORD id: INTEGER END;
            DrawMsg = RECORD (Msg) x: INTEGER END;
            P = POINTER TO Msg;
          PROCEDURE Is(VAR m: Msg): BOOLEAN;
          BEGIN RETURN m IS DrawMsg
          END Is;
          PROCEDURE Q*(p: P): BOOLEAN;
            VAR b: BOOLEAN;
          BEGIN b := FALSE;
            IF p # NIL THEN b := Is(p^) END
            RETURN b
          END Q;
        END TD.
        """
        report = self.run_mode(source, safety=True, keep_going=True)
        skipped = dict(report.skipped)
        self.assertIn("Q", skipped)
        self.assertIn("dereferenced record", skipped["Q"])


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class JoinAndEffectTests(Base):
    def test_if_case_join_is_exact(self) -> None:
        source = """
        MODULE J;
          PROCEDURE P*(a, b, c: INTEGER; ch: CHAR): INTEGER;
            VAR x, y: INTEGER;
          BEGIN x := 0; y := 0;
            IF a > 0 THEN x := 1 ELSIF a < 0 THEN x := 2 ELSE x := 3 END;
            IF b > 0 THEN y := 10 END;
            CASE c OF 0: y := y + 100 | 1: y := y + 200 | 2: x := x + 1 END;
            ASSERT((x >= 1) & (x <= 4));
            ASSERT(ORD(ch) <= 255);
            ASSERT(y # 110)
            RETURN x + y
          END P;
        END J.
        """
        report = self.run_mode(source, safety=True, keep_going=True)
        results = [r for p in report.procedures for r in p.results if r.obligation.kind == "assert"]
        self.assertEqual([r.status for r in results], ["proved", "proved", "failed"])
        self.assertEqual(self.statuses(report)["P"]["case_exhaustive"], {"failed"})  # c outside 0..2

    def test_indirect_call_in_loop_is_havocked(self) -> None:
        source = """
        MODULE PV;
          TYPE Q = PROCEDURE; F = PROCEDURE (): INTEGER;
          VAR g, k: INTEGER; p: Q; f: F;
          PROCEDURE Inc;
          BEGIN g := 1
          END Inc;
          PROCEDURE Get(): INTEGER;
          BEGIN g := 1
            RETURN 0
          END Get;
          PROCEDURE T1*;
            VAR i: INTEGER;
          BEGIN g := 0; i := 0;
            WHILE i < 5 DO p; INC(i) END;
            ASSERT(g = 0)
          END T1;
          PROCEDURE T2*;
            VAR i: INTEGER;
          BEGIN g := 0; i := 0;
            WHILE i < 5 DO k := f(); INC(i) END;
            ASSERT(g = 0)
          END T2;
        BEGIN p := Inc; f := Get
        END PV.
        """
        st = self.statuses(self.run_mode(source, safety=True, keep_going=True))
        self.assertNotIn("proved", st["T1"]["assert"])
        self.assertNotIn("proved", st["T2"]["assert"])


class QueryTokenTests(unittest.TestCase):
    def test_word_occurrence_matches_regex(self) -> None:
        rng = random.Random(7)
        alphabet = "v_ab1() "
        for _ in range(300):
            text = "".join(rng.choice(alphabet) for _ in range(rng.randint(0, 40)))
            name = "v_" + "".join(rng.choice("ab1_") for _ in range(rng.randint(0, 3)))
            expected = re.search(rf"(?<![A-Za-z0-9_]){re.escape(name)}(?![A-Za-z0-9_])", text) is not None
            self.assertEqual(occurs_as_word(name, text, word_tokens(text)), expected, (name, text))

    def test_used_names(self) -> None:
        b = SMTBuilder()
        x = b.declare("x", "Int")
        xs = b.declare("x_s", "Int")
        self.assertEqual(b.used_names(f"(+ {xs} 1)"), [xs])
        self.assertEqual(b.used_names(f"(+ {x} {xs})"), sorted([x, xs]))


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class InlineBindingTests(Base):
    def test_open_array_and_nil_actuals(self) -> None:
        source = """
        MODULE IB;
          TYPE Obj = POINTER TO ObjDesc; ObjDesc = RECORD v: INTEGER END;
            KW = RECORD id: ARRAY 8 OF CHAR; sym: INTEGER END;
          VAR tab: ARRAY 4 OF KW; k, r: INTEGER;
          PROCEDURE Enter(sym: INTEGER; name: ARRAY OF CHAR);
          BEGIN tab[k].id := name; tab[k].sym := sym; INC(k)
          END Enter;
          PROCEDURE Val(o: Obj): INTEGER;
            VAR x: INTEGER;
          BEGIN x := 0;
            IF o # NIL THEN x := o.v END
            RETURN x
          END Val;
        BEGIN k := 0;
          Enter(1, "IF"); Enter(2, "WHILE");
          r := Val(NIL);
          ASSERT((k = 2) & (tab[1].sym = 2) & (r = 0))
        END IB.
        """
        report = self.run_mode(source, safety=True, keep_going=True, only={"<module>"})
        self.assertEqual(report.skipped, [])
        st = self.statuses(report)
        self.assertEqual(st["<module>"]["assert"], {"proved"})
        self.assertEqual(st["<module>"]["array_copy"], {"proved"})

    def test_system_val_real_is_opaque(self) -> None:
        source = """
        MODULE SR;
          IMPORT SYSTEM;
          PROCEDURE P*(i: INTEGER): INTEGER;
            VAR x: REAL; j: INTEGER;
          BEGIN x := SYSTEM.VAL(REAL, i); j := SYSTEM.VAL(INTEGER, x);
            ASSERT(j = i)
            RETURN j
          END P;
        END SR.
        """
        st = self.statuses(self.run_mode(source, safety=True, keep_going=True))
        self.assertEqual(st["P"]["assert"], {"unknown"})
