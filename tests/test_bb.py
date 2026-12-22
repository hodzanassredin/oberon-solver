"""CP side of the BlackBox port: Unit tests in bb/Obv_dev run through bin/obv.

Skipped when no BB64LIN tree is available (OBV_BB64 or the default path in
scripts/bb_setup.sh) and .work/bb is not set up.  See docs/adr/0001-runtime.md.
"""
from __future__ import annotations

import os
import subprocess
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


if __name__ == "__main__":
    unittest.main()
