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
