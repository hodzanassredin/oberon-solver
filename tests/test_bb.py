"""CP side of the BlackBox port: Unit tests in bb/Obv_dev run through bin/obv.

Skipped when no BB64LIN tree is available (OBV_BB64 or the default path in
scripts/bb_setup.sh) and .work/bb is not set up.  See docs/adr/0001-runtime.md.
"""
from __future__ import annotations

import importlib.util
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OBV = ROOT / "bin" / "obv"
DEFAULT_BB64 = Path.home() / ".var/app/org.telegram.desktop/data/TelegramDesktop/tdata/temp_data/BB64LIN261221"


def bb_available() -> bool:
    src = Path(os.environ.get("OBV_BB64", DEFAULT_BB64))
    return (src / "blackboxInt").exists() or (ROOT / ".work/bb/blackboxInt").exists()


def obv(*args: str, timeout: int = 300) -> subprocess.CompletedProcess:
    return subprocess.run(
        [str(OBV), *args], cwd=ROOT, capture_output=True, text=True, timeout=timeout
    )


@unittest.skipUnless(bb_available(), "BlackBox BB64LIN tree is not available")
class BlackBoxTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        res = obv("setup")
        if res.returncode != 0:
            raise AssertionError(f"bb_setup failed:\n{res.stdout}\n{res.stderr}")

    def test_unit_tests_pass(self) -> None:
        res = obv("test")
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertRegex(res.stdout, r"== Unit: passed \d+, failed 0, empty 0")
        self.assertNotIn("FAIL ", res.stdout)

    def test_exit_codes(self) -> None:
        self.assertEqual(obv("run", "ObvRun.Fail").returncode, 1)
        self.assertEqual(obv("run", "ObvRun.Trap").returncode, 70)
        self.assertEqual(obv("run", "NoSuchModule.Cmd").returncode, 70)
        self.assertEqual(obv("--z3=/nonexistent/z3", "z3").returncode, 1)

    def test_z3_smoke(self) -> None:
        res = obv("z3")
        if "cannot start" in res.stdout or res.returncode != 0 and "z3: \n" in res.stdout:
            self.skipTest("z3 is not available to bin/obv")
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertIn("z3: sat", res.stdout)

    def test_printer_matches_python_goldens(self) -> None:
        """M2: ObvCli.Print output is byte-identical to tests/golden/print/*.txt
        (examples, pure, rattle; parse errors of tests/parse_bad with line,
        column and message)."""
        spec = importlib.util.spec_from_file_location("golden", ROOT / "scripts" / "golden.py")
        golden = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(golden)
        cases = golden.print_cases()
        with tempfile.TemporaryDirectory() as tmp:
            cmds = [f"ObvCli.Print {path} {tmp}/{key}.txt" for key, path in cases]
            res = obv("run", *cmds)
            self.assertIn(res.returncode, (0, 1), res.stdout + res.stderr)
            same = 0
            for key, _ in cases:
                with self.subTest(key=key):
                    got = Path(tmp, f"{key}.txt").read_bytes()
                    want = (golden.PRINT_GOLDEN / f"{key}.txt").read_bytes()
                    self.assertEqual(got, want)
                    same += 1
            self.assertEqual(same, len(cases))

    def test_print_command(self) -> None:
        res = obv("print", "examples/loop.obn")
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertEqual(res.stdout, (ROOT / "tests/golden/print/examples__loop.txt").read_text(encoding="utf-8"))
        res = obv("print", "tests/parse_bad/unknown_tag.obn")
        self.assertEqual(res.returncode, 1)
        self.assertTrue(res.stderr.startswith("tests/parse_bad/unknown_tag.obn:3:22: error: unknown ASSERT role tag"))

    def test_instrument_matches_python_goldens(self) -> None:
        """M6: ObvInstrument.Run output is byte-identical to tests/golden/instrument/*.txt
        (instrument.instrument_source on examples and tests/instrument, errors
        as "L:C: error: message"); bin/obv instrument prefixes errors with the file."""
        spec = importlib.util.spec_from_file_location("golden", ROOT / "scripts" / "golden.py")
        golden = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(golden)
        cases = golden.instrument_cases()
        with tempfile.TemporaryDirectory() as tmp:
            cmds = [f"ObvInstrument.Run {path} {tmp}/{key}.txt" for key, path in cases]
            res = obv("run", *cmds)
            self.assertIn(res.returncode, (0, 1), res.stdout + res.stderr)
            same = 0
            for key, _ in cases:
                with self.subTest(key=key):
                    got = Path(tmp, f"{key}.txt").read_bytes()
                    want = (golden.INSTR_GOLDEN / f"{key}.txt").read_bytes()
                    self.assertEqual(got, want)
                    same += 1
            self.assertEqual(same, len(cases))
        res = obv("instrument", "tests/instrument/open_array.obn")
        self.assertEqual(res.returncode, 2)
        self.assertEqual(res.stderr, "tests/instrument/open_array.obn:4:14: error: cannot snapshot an old expression of open-array type\n")

    def test_semantics_matches_python_goldens(self) -> None:
        """M3: ObvCli.Check output is byte-identical to tests/golden/semantics/*.txt
        (oberon_verifier/semdump.py: examples, --pure, bad and semantic-error
        inputs, stubs and annotation layers)."""
        spec = importlib.util.spec_from_file_location("golden", ROOT / "scripts" / "golden.py")
        golden = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(golden)
        cases = golden.sema_cases()
        with tempfile.TemporaryDirectory() as tmp:
            cmds = []
            for key, path, flags in cases:
                args, i = [], 0
                while i < len(flags):
                    if flags[i] in ("--stubs", "--annotations"):
                        args += [flags[i], str(ROOT / flags[i + 1])]
                        i += 2
                    else:
                        args.append(flags[i])
                        i += 1
                cmds.append(" ".join([f"ObvCli.Check {path} {tmp}/{key}.txt"] + args))
            res = obv("run", *cmds)
            self.assertIn(res.returncode, (0, 1), res.stdout + res.stderr)
            same = 0
            for key, _, _ in cases:
                with self.subTest(key=key):
                    got = Path(tmp, f"{key}.txt").read_bytes()
                    want = (golden.SEMA_GOLDEN / f"{key}.txt").read_bytes()
                    self.assertEqual(got, want)
                    same += 1
            self.assertEqual(same, len(cases))

    def _verify_all(self, smt: bool) -> tuple[object, dict, str]:
        spec = importlib.util.spec_from_file_location("golden", ROOT / "scripts" / "golden.py")
        golden = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(golden)
        tmp = tempfile.mkdtemp()
        cmds = []
        for key, path, flags in golden.smt_cases():
            rel = path.relative_to(ROOT).as_posix()
            extra = flags + (["--smt"] if smt else [])
            cmds.append(" ".join([f"ObvCli.Verify {path} {tmp}/{key}.out {rel}"] + extra))
        res = obv("run", *cmds, timeout=900)
        self.assertIn(res.returncode, (0, 1), res.stdout + res.stderr)
        return golden, {key: Path(tmp, f"{key}.out") for key, _, _ in golden.smt_cases()}, tmp

    def test_vc_smt_matches_python_goldens(self) -> None:
        """M4: ObvCli.Verify --smt prints the same SMT-LIB queries as Python
        (tests/golden/smt/*.smt2), byte for byte."""
        golden, outs, _ = self._verify_all(smt=True)
        for key, out in outs.items():
            with self.subTest(key=key):
                self.assertEqual(out.read_bytes(), (golden.SMT_GOLDEN / f"{key}.smt2").read_bytes())

    def test_vc_verdicts_match_goldens(self) -> None:
        """M4: ObvCli.Verify (z3 through ObvProc) gives the verdict goldens
        tests/golden/*.json (ADR 0004 matching rule)."""
        if obv("z3").returncode != 0:
            self.skipTest("z3 is not available to bin/obv")
        golden, outs, _ = self._verify_all(smt=False)
        import json
        for key, out in outs.items():
            with self.subTest(key=key):
                want = json.loads((golden.GOLDEN / f"{key}.json").read_text(encoding="utf-8"))
                got = json.loads(out.read_text(encoding="utf-8"))
                self.assertTrue(golden.golden_matches(want, got), f"{got}\n!=\n{want}")

    def test_safety_matches_python_goldens(self) -> None:
        """M6 (ADR 0009): ObvCli.Verify --safety gives the findings and OBNC
        confirmation classes of tests/golden/safety/*.json (golden_matches)."""
        if obv("z3").returncode != 0:
            self.skipTest("z3 is not available to bin/obv")
        spec = importlib.util.spec_from_file_location("golden", ROOT / "scripts" / "golden.py")
        golden = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(golden)
        import json
        tmp = tempfile.mkdtemp()
        cases = golden.safety_cases()
        cmds = []
        for key, path, flags in cases:
            rel = path.relative_to(ROOT).as_posix()
            cmds.append(" ".join([f"ObvCli.Verify {path} {tmp}/{key}.out {rel}"] + flags))
        res = obv("run", *cmds, timeout=1800)
        self.assertIn(res.returncode, (0, 1), res.stdout + res.stderr)
        for key, path, flags in cases:
            with self.subTest(key=key):
                rel = path.relative_to(ROOT).as_posix()
                text = Path(tmp, f"{key}.out").read_text(encoding="utf-8")
                want = json.loads((golden.SAFETY_GOLDEN / f"{key}.json").read_text(encoding="utf-8"))
                got = golden.parse_safety(text, rel, flags, want["exit"])
                self.assertTrue(golden.golden_matches(want, got), f"{got}\n!=\n{want}")

    def test_verify_command(self) -> None:
        res = obv("verify", "examples/loop.obn")
        if res.returncode == 1 and "unknown" in res.stdout:
            self.skipTest("z3 is not available to bin/obv")
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertEqual(res.stdout, (ROOT / "tests/golden/examples__loop.json").read_text(encoding="utf-8"))
        res = obv("verify", "tests/sema_bad/duplicate_decl.obn")
        self.assertEqual(res.returncode, 2)
        self.assertIn('"errors": [\n  {\n   "line": 3,\n   "col": 5', res.stdout)
        with tempfile.TemporaryDirectory() as tmp:
            real = Path(tmp, "R.obn")
            real.write_text("MODULE R;\nVAR x: REAL;\nPROCEDURE P*;\nBEGIN x := 1.5\nEND P;\nEND R.\n", encoding="utf-8")
            res = obv("verify", str(real))
        # REAL is in the VC since M5 (ADR 0008): opaque values, no obligations here.
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertIn('"obligations": []', res.stdout)
        res = obv("verify", "examples/pure/loop.obn", "--pure")
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertEqual(res.stdout, (ROOT / "tests/golden/pure__loop.json").read_text(encoding="utf-8"))

    def test_cases_match_python(self) -> None:
        """M5 (ADR 0008): tests/bb_cases — obligations that reach the
        object-invariant and bounded-Reach stages of SolverBackend.check,
        SET/REAL/strings/CHAR, SYSTEM.VAL with REAL/SET and stub imports.
        CP prints the same SMT-LIB queries as Python and gives the same
        verdicts (never PROVED where Python is not)."""
        if obv("z3").returncode != 0:
            self.skipTest("z3 is not available to bin/obv")
        spec = importlib.util.spec_from_file_location("golden", ROOT / "scripts" / "golden.py")
        golden = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(golden)
        with tempfile.TemporaryDirectory() as tmp:
            cmds = []
            for key, rel, flags in golden.BB_CASES:
                args = []
                for i, f in enumerate(flags):
                    args.append(str(ROOT / f) if i > 0 and flags[i - 1] == "--stubs" else f)
                cmds.append(" ".join([f"ObvCli.Verify {ROOT / rel} {tmp}/{key}.json {rel}"] + args))
                cmds.append(" ".join([f"ObvCli.Verify {ROOT / rel} {tmp}/{key}.smt2 {rel}"] + args + ["--smt"]))
            res = obv("run", *cmds, timeout=900)
            self.assertIn(res.returncode, (0, 1), res.stdout + res.stderr)
            import json
            for key, rel, flags in golden.BB_CASES:
                with self.subTest(key=key):
                    path = ROOT / rel
                    self.assertEqual(Path(tmp, f"{key}.smt2").read_text(encoding="utf-8"), golden.smt_case(path, flags))
                    pyflags = [str(ROOT / f) if i > 0 and flags[i - 1] == "--stubs" else f for i, f in enumerate(flags)]
                    want = golden.run_case(path, pyflags)
                    got = json.loads(Path(tmp, f"{key}.json").read_text(encoding="utf-8"))
                    got["flags"] = want["flags"]
                    self.assertTrue(golden.golden_matches(want, got), f"{got}\n!=\n{want}")
                    for a, b in zip(want["obligations"], got["obligations"]):
                        self.assertFalse(b["status"] == "proved" and a["status"] != "proved", (a, b))

    def test_check_command(self) -> None:
        res = obv("check", "examples/loop.obn")
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertEqual(res.stdout, (ROOT / "tests/golden/semantics/examples__loop.txt").read_text(encoding="utf-8"))
        res = obv("check", "tests/sema/UseDisplay.obn", "--stubs", "corpus_layer/stubs/po")
        self.assertEqual(res.returncode, 0, res.stderr)
        res = obv("check", "tests/sema_bad/duplicate_decl.obn")
        self.assertEqual(res.returncode, 1)
        self.assertEqual(res.stderr, "tests/sema_bad/duplicate_decl.obn:3:5: error: duplicate declaration of 'n' in this scope\n")


if __name__ == "__main__":
    unittest.main()
