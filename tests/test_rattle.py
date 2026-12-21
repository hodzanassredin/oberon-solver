"""Rattle demo phase: examples/rattle/*.obn and the features they rely on.

Locks in the verdicts reported in docs/demos/rattle.md:

* every port verifies completely (contract mode + --check-overflow);
* every broken twin is rejected for the documented reason;
* the verifier features added for the demo (--check-overflow, helper loop
  parameters, CHAR-array helpers, the unfold-once retry, ``old`` in ghost
  loop invariants) behave and stay sound;
* with OBNC installed, the ports compute the real thing (zlib's Adler-32,
  zlib's fixed-Huffman deflate output, RFC 1951's next_code example).
"""

from __future__ import annotations

import os
import subprocess
import tempfile
import unittest
import zlib
from collections import Counter
from pathlib import Path

from oberon_verifier import analyze_module, parse_module, verify_module
from oberon_verifier.errors import SemanticError, SolverError
from oberon_verifier.smt import SMTBuilder, SolverBackend, find_z3
from oberon_verifier.safety import find_obnc

ROOT = Path(__file__).resolve().parent.parent
RATTLE = ROOT / "examples" / "rattle"


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


def verify_file(path: Path, timeout_ms: int = 10000, check_overflow: bool = True):
    info = analyze_module(parse_module(path.read_text(encoding="utf-8")), str(path))
    return verify_module(info, timeout_ms=timeout_ms, check_overflow=check_overflow)


def verify_source(source: str, check_overflow: bool = False, timeout_ms: int = 10000):
    info = analyze_module(parse_module(source), "test.obn")
    return verify_module(info, timeout_ms=timeout_ms, check_overflow=check_overflow)


def results(report):
    return [(p.name, r) for p in report.procedures for r in p.results]


def statuses(report) -> Counter:
    return Counter(r.status for _name, r in results(report))


@unittest.skipUnless(z3_available(), "Z3 is not available")
class RattlePortsVerify(unittest.TestCase):
    EXPECTED = {
        "adler32.obn": 80,
        "first_zero.obn": 11,
        "huffman.obn": 41,
        "inflate.obn": 363,
    }

    def test_ports_are_fully_proved(self) -> None:
        for name, count in self.EXPECTED.items():
            with self.subTest(example=name):
                report = verify_file(RATTLE / name)
                st = statuses(report)
                self.assertEqual(st["failed"], 0, name)
                self.assertEqual(st["unknown"], 0, name)
                self.assertEqual(st["proved"], count, name)

    def test_ports_check_overflow(self) -> None:
        report = verify_file(RATTLE / "adler32.obn")
        kinds = Counter(r.obligation.kind for _n, r in results(report))
        self.assertGreater(kinds["overflow"], 0)
        blocked = [r for n, r in results(report) if n == "ChecksumBlocked" and r.obligation.kind == "overflow"]
        self.assertTrue(blocked)
        self.assertTrue(all(r.status == "proved" for r in blocked))


@unittest.skipUnless(z3_available(), "Z3 is not available")
class RattleBrokenTwins(unittest.TestCase):
    def failed(self, report):
        return [(n, r) for n, r in results(report) if r.status == "failed"]

    def test_adler32_swapped_updates_fail(self) -> None:
        report = verify_file(RATTLE / "adler32_bad.obn", timeout_ms=3000)
        failed = self.failed(report)
        self.assertTrue(failed)
        self.assertTrue(all(n == "Checksum" for n, _ in failed))
        self.assertIn("loop_preservation", {r.obligation.kind for _, r in failed})

    def test_adler32_block_4096_overflow_not_proved(self) -> None:
        # Rattle's u32 block size overflows a signed 32-bit INTEGER.  A
        # counterexample needs a ~2900-byte input, which Z3 cannot build
        # through the recursive fold: the verdict is UNKNOWN, never PROVED.
        report = verify_file(RATTLE / "adler32_block_bad.obn", timeout_ms=2000)
        bad = [
            r for n, r in results(report)
            if n == "ChecksumBlocked" and r.obligation.kind == "overflow" and r.status != "proved"
        ]
        self.assertTrue(bad)
        self.assertEqual(statuses(report)["failed"], 0)

    def test_first_zero_reads_past_end(self) -> None:
        report = verify_file(RATTLE / "first_zero_bad.obn")
        failed = self.failed(report)
        self.assertEqual(len(failed), 1)
        self.assertEqual(failed[0][1].obligation.kind, "bounds")

    def test_huffman_bl_count_zero(self) -> None:
        report = verify_file(RATTLE / "huffman_bad.obn")
        failed = self.failed(report)
        self.assertEqual(len(failed), 1)
        name, res = failed[0]
        self.assertEqual(name, "BlCount")
        self.assertEqual(res.obligation.kind, "postcondition")
        model = {b.name: b.value for b in res.model} if res.model else {}
        self.assertIn("0", str(model.get("BlCount:b", "0")))

    def test_inflate_distance_not_checked(self) -> None:
        report = verify_file(RATTLE / "inflate_bad.obn")
        failed = self.failed(report)
        self.assertTrue(failed)
        for name, res in failed:
            self.assertEqual(name, "Inflate")
            self.assertEqual(res.obligation.kind, "precondition")
            self.assertIn("CopyBack", res.obligation.label + res.obligation.description)


@unittest.skipUnless(z3_available(), "Z3 is not available")
class CheckOverflowTests(unittest.TestCase):
    SRC = """
MODULE M;
PROCEDURE Inc*(x: INTEGER): INTEGER;
(*@ requires: REQ
    ensures: result = x + 1 *)
VAR y: INTEGER;
BEGIN
  y := x + 1
  RETURN y
END Inc;
END M.
"""

    def test_overflow_fails_without_bound(self) -> None:
        report = verify_source(self.SRC.replace("REQ", "TRUE"), check_overflow=True)
        failed = [r for _n, r in results(report) if r.status == "failed"]
        self.assertEqual([r.obligation.kind for r in failed], ["overflow"])

    def test_overflow_proved_with_bound(self) -> None:
        report = verify_source(self.SRC.replace("REQ", "x < 100"), check_overflow=True)
        self.assertEqual(statuses(report)["proved"], len(results(report)))

    def test_no_overflow_obligations_by_default(self) -> None:
        report = verify_source(self.SRC.replace("REQ", "TRUE"))
        kinds = {r.obligation.kind for _n, r in results(report)}
        self.assertNotIn("overflow", kinds)
        self.assertEqual(statuses(report)["failed"], 0)

    def test_multiplication_and_negation(self) -> None:
        src = """
MODULE M;
PROCEDURE F*(x: INTEGER): INTEGER;
VAR y: INTEGER;
BEGIN
  y := -(x * 2)
  RETURN y
END F;
END M.
"""
        report = verify_source(src, check_overflow=True)
        failed = [r.obligation.kind for _n, r in results(report) if r.status == "failed"]
        self.assertIn("overflow", failed)

    def test_rejects_bitvec(self) -> None:
        info = analyze_module(parse_module(self.SRC.replace("REQ", "TRUE")), "t.obn")
        with self.assertRaises(SemanticError):
            verify_module(info, solver=SolverBackend(bitvec_width=32), check_overflow=True)


FOLD = """
MODULE F;
PROCEDURE SumFrom*(a: ARRAY OF CHAR; i0, s0: INTEGER): INTEGER;
VAR i, s: INTEGER;
BEGIN
  i := i0; s := s0 MOD 1000;
  WHILE (0 <= i) & (i < LEN(a)) DO
    (*@ decreases: LEN(a) - i *)
    ASSERT((0 <= s) & (s < 1000));
    s := (s + ORD(a[i])) MOD 1000;
    i := i + 1
  END
  RETURN s
END SumFrom;

PROCEDURE Sum*(a: ARRAY OF CHAR): INTEGER;
(*@ ensures: result = SumFrom(a, 0, 0) *)
VAR i, s: INTEGER;
BEGIN
  i := 0; s := 0;
  WHILE i < LEN(a) DO
    (*@ decreases: LEN(a) - i *)
    ASSERT((0 <= i) & (i <= LEN(a)) & (0 <= s) & (s < 1000));
    ASSERT(SumFrom(a, i, s) = SumFrom(a, 0, 0));
    s := (s + ORD(a[i])) MOD 1000;
    i := i + UPDATE
  END
  RETURN s
END Sum;
END F.
"""


@unittest.skipUnless(z3_available(), "Z3 is not available")
class HelperFoldTests(unittest.TestCase):
    def test_loop_function_takes_only_read_parameters(self) -> None:
        info = analyze_module(parse_module(FOLD.replace("UPDATE", "1")), "f.obn")
        text = info.spec_functions["SumFrom"].derived_text
        self.assertIn("SumFrom$loop(a, (s0 MOD 1000), i0)", text)
        self.assertIn("SumFrom$loop(a, s, i) =", text)

    def test_char_array_helper_fold_proves(self) -> None:
        report = verify_source(FOLD.replace("UPDATE", "1"), check_overflow=True)
        self.assertEqual(statuses(report)["proved"], len(results(report)))

    def test_wrong_fold_step_is_not_proved(self) -> None:
        # Skipping a byte breaks the invariant: the unfold-once retry must
        # not prove it (it can only ever answer "proved" for valid goals).
        report = verify_source(FOLD.replace("UPDATE", "2"), check_overflow=True, timeout_ms=3000)
        bad = [
            r for n, r in results(report)
            if n == "Sum" and r.obligation.kind == "loop_preservation" and r.status != "proved"
        ]
        self.assertTrue(bad)

    def test_helper_rejects_impure_builtin_call(self) -> None:
        src = FOLD.replace("UPDATE", "1").replace("s := (s + ORD(a[i])) MOD 1000;\n    i := i + 1\n  END\n  RETURN s\nEND SumFrom;",
                                                  "s := (s + ORD(CHR(5))) MOD 1000;\n    i := i + 1\n  END\n  RETURN s\nEND SumFrom;")
        with self.assertRaises(SemanticError):
            analyze_module(parse_module(src), "f.obn")


@unittest.skipUnless(z3_available(), "Z3 is not available")
class UnfoldOnceTests(unittest.TestCase):
    def test_unfold_query_is_an_abstraction(self) -> None:
        builder = SMTBuilder()
        x = builder.declare("x", "Int", "x")
        builder.fun_definitions["f"] = ([("n", "Int")], "Int", "(ite (> n 0) (+ 1 (f (- n 1))) 0)")
        solver = SolverBackend(timeout_ms=3000)
        # One unfolding proves f(x + 1) = f(x) + 1 for x >= 0.
        query = builder.build_unfold_once_query([f"(>= {x} 0)"], f"(= (f (+ {x} 1)) (+ (f {x}) 1))")
        self.assertIn("(declare-fun f (Int) Int)", query)
        ok = solver.check(builder, [f"(>= {x} 0)"], f"(= (f (+ {x} 1)) (+ (f {x}) 1))")
        self.assertEqual(ok.status, "proved")
        # A false goal is never proved.
        bad = solver.check(builder, [f"(>= {x} 0)"], f"(= (f (+ {x} 1)) (+ (f {x}) 2))")
        self.assertNotEqual(bad.status, "proved")

    def test_skipped_under_binders(self) -> None:
        builder = SMTBuilder()
        builder.fun_definitions["f"] = ([("n", "Int")], "Int", "n")
        self.assertIsNone(builder.build_unfold_once_query([], "(forall ((k Int)) (= (f k) k))"))


@unittest.skipUnless(z3_available(), "Z3 is not available")
class GhostOldInvariantTests(unittest.TestCase):
    SRC = """
MODULE G;
PROCEDURE Fill*(VAR a: ARRAY OF INTEGER; from: INTEGER);
(*@ requires: (0 <= from) & (from <= LEN(a))
    ensures: FORALL k: (0 <= k) & (k < from) -> (a[k] = old a[k]) *)
VAR i: INTEGER;
BEGIN
  i := from;
  WHILE i < LEN(a) DO
    (*@ decreases: LEN(a) - i
        invariant: FORALL k: (0 <= k) & (k < from) -> (a[k] = old a[k]) *)
    ASSERT((from <= i) & (i <= LEN(a)));
    a[i] := 0;
    i := i + 1
  END
END Fill;
END G.
"""

    def test_old_in_annotation_invariant(self) -> None:
        report = verify_source(self.SRC)
        self.assertEqual(statuses(report)["proved"], len(results(report)))

    def test_old_in_wrong_annotation_invariant_fails(self) -> None:
        # The loop writes a[0], which lies in the protected prefix when from > 0.
        report = verify_source(self.SRC.replace("a[i] := 0", "a[i - i] := 0"))
        failed = [r.obligation.kind for _n, r in results(report) if r.status == "failed"]
        self.assertIn("loop_preservation", failed)

    def test_old_in_executable_assert_still_rejected(self) -> None:
        src = self.SRC.replace("ASSERT((from <= i) & (i <= LEN(a)));", "ASSERT((from <= i) & (i <= LEN(a)) & (a[0] = old a[0]));")
        with self.assertRaises(SemanticError):
            verify_source(src)


@unittest.skipUnless(find_obnc() and z3_available(), "OBNC is not installed")
class RattlePortsRunWithObnc(unittest.TestCase):
    """The ports compute the real thing (checked against zlib and RFC 1951)."""

    def test_against_zlib_and_rfc(self) -> None:
        data = (
            b"Hello, hello, hello! abracadabra abracadabra abracadabra. "
            b"The quick brown fox jumps over the lazy dog. " * 3
        )
        comp = zlib.compressobj(9, zlib.DEFLATED, -15, 9, zlib.Z_FIXED)
        raw = comp.compress(data) + comp.flush()
        self.assertEqual(raw[0] & 7, 3)  # one final fixed-Huffman block
        lines = [
            "MODULE Driver;",
            "IMPORT Inflate, Adler32, Huffman, Out;",
            f"VAR in: ARRAY {len(raw)} OF CHAR; out: ARRAY {len(data)} OF CHAR;",
            "  n, i, a, b: INTEGER; ok: BOOLEAN; ls: ARRAY 8 OF INTEGER;",
            "BEGIN",
        ]
        lines += [f"  in[{i}] := CHR({x});" for i, x in enumerate(raw)]
        lines.append(
            """  Inflate.Inflate(in, out, n, ok);
  IF ok THEN Out.String("OK ") ELSE Out.String("FAIL ") END; Out.Int(n, 0); Out.Ln;
  FOR i := 0 TO n - 1 DO Out.Char(out[i]) END; Out.Ln;
  Adler32.Checksum(out, a, b); Out.Int(a, 0); Out.Char(" "); Out.Int(b, 0); Out.Ln;
  Adler32.ChecksumBlocked(out, a, b); Out.Int(a, 0); Out.Char(" "); Out.Int(b, 0); Out.Ln;
  ls[0] := 3; ls[1] := 3; ls[2] := 3; ls[3] := 3; ls[4] := 3; ls[5] := 2; ls[6] := 4; ls[7] := 4;
  FOR i := 0 TO 4 DO Out.Int(Huffman.NextCode(ls, i), 0); Out.Char(" ") END; Out.Ln
END Driver."""
        )
        adler = zlib.adler32(data)
        sums = f"{adler & 0xFFFF} {adler >> 16}"
        expected = f"OK {len(data)}\n{data.decode()}\n{sums}\n{sums}\n0 0 0 2 14 \n"
        env = os.environ.copy()
        home = Path.home()
        if (home / ".local" / "include" / "gc.h").exists():
            env["CFLAGS"] = env.get("CFLAGS", "") + f" -I{home}/.local/include"
            env["LDFLAGS"] = env.get("LDFLAGS", "") + f" -L{home}/.local/lib -Wl,-rpath,{home}/.local/lib"
        with tempfile.TemporaryDirectory() as tmp:
            for src, mod in (("inflate.obn", "Inflate"), ("adler32.obn", "Adler32"), ("huffman.obn", "Huffman")):
                (Path(tmp) / f"{mod}.obn").write_text((RATTLE / src).read_text(encoding="utf-8"), encoding="utf-8")
            (Path(tmp) / "Driver.obn").write_text("\n".join(lines) + "\n", encoding="utf-8")
            build = subprocess.run([find_obnc(), "Driver.obn"], cwd=tmp, env=env, capture_output=True, text=True, timeout=300)
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            run = subprocess.run([str(Path(tmp) / "Driver")], capture_output=True, text=True, timeout=60)
        self.assertEqual(run.stdout, expected)


if __name__ == "__main__":
    unittest.main()
