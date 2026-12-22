"""Inlining budget (safety mode) and the shared Z3 session.

A call that exceeds the budget is abstracted: everything the callee may
change is havocked under an abstraction selector, so a check that depends
on the callee becomes UNKNOWN, never PROVED and never an exact FAIL.
"""

from __future__ import annotations

import unittest

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import SolverError
from oberon_verifier.smt import SolverBackend, find_z3
from oberon_verifier.verifier import ProcedureVerifier, statement_count


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


SRC = """MODULE M;
PROCEDURE Set(VAR x: INTEGER; v: INTEGER);
BEGIN
  x := v
END Set;
PROCEDURE Bad*;
VAR a: ARRAY 4 OF INTEGER; i: INTEGER;
BEGIN
  Set(i, 5); a[i] := 1
END Bad;
PROCEDURE Good*;
VAR a: ARRAY 4 OF INTEGER; i: INTEGER;
BEGIN
  Set(i, 2); a[i] := 1
END Good;
PROCEDURE Need(x: INTEGER);
(*@ requires: x > 0 *)
BEGIN
END Need;
PROCEDURE CallsNeed*;
BEGIN
  Need(0)
END CallsNeed;
END M.
"""


def bounds(report, proc: str) -> list[str]:
    return [
        r.status
        for p in report.procedures
        if p.name == proc
        for r in p.results
        if r.obligation.kind == "bounds"
    ]


@unittest.skipUnless(z3_available(), "Z3 is not available")
class InlineBudget(unittest.TestCase):
    def run_safety(self, budget: int):
        saved = ProcedureVerifier.INLINE_BUDGET
        ProcedureVerifier.INLINE_BUDGET = budget
        try:
            info = analyze_module(parse_module(SRC), "m.obn", asserts_make_helpers=False)
            return verify_module(info, safety=True)
        finally:
            ProcedureVerifier.INLINE_BUDGET = saved

    def test_inlined(self) -> None:
        report = self.run_safety(1000)
        self.assertIn("failed", bounds(report, "Bad"))
        # (checks proved while building the obligations are not listed)
        self.assertTrue(set(bounds(report, "Good")) <= {"proved"})

    def test_abstracted_is_unknown(self) -> None:
        report = self.run_safety(0)
        self.assertEqual(set(bounds(report, "Bad")), {"unknown"})
        self.assertEqual(set(bounds(report, "Good")), {"unknown"})

    def test_abstracted_call_still_checks_precondition(self) -> None:
        report = self.run_safety(0)
        pre = [
            r.status
            for p in report.procedures
            if p.name == "CallsNeed"
            for r in p.results
            if r.obligation.kind == "precondition"
        ]
        self.assertEqual(pre, ["failed"])

    def test_statement_count(self) -> None:
        module = parse_module(SRC)
        self.assertEqual(statement_count(module.procs[1].body), 2)


@unittest.skipUnless(z3_available(), "Z3 is not available")
class Session(unittest.TestCase):
    def test_session_matches_process(self) -> None:
        script = "(set-logic ALL)\n(declare-const x Int)\n(assert (> x 3))\n(check-sat)\n"
        a = SolverBackend(incremental=True)
        b = SolverBackend(incremental=False)
        try:
            for _ in range(3):
                self.assertEqual(a._run(script)[0].split()[0], "sat")
            self.assertEqual(b._run(script)[0].split()[0], "sat")
            # (reset) between queries: the old declaration is gone.
            out, _ = a._run("(set-logic ALL)\n(declare-const x Bool)\n(assert x)\n(check-sat)\n")
            self.assertEqual(out.split()[0], "sat")
        finally:
            a.close()
