"""Every example must be valid Oberon-07: it must compile with OBNC."""

from __future__ import annotations

import os
import shutil
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "scripts" / "check_obnc.sh"


def find_obnc() -> str | None:
    explicit = os.environ.get("OBNC")
    if explicit and Path(explicit).exists():
        return explicit
    found = shutil.which("obnc")
    if found:
        return found
    local = Path.home() / ".local" / "bin" / "obnc"
    return str(local) if local.exists() else None


@unittest.skipUnless(find_obnc(), "OBNC (Oberon-07 compiler) is not installed; install obnc or set OBNC=path")
class ObncCompileTests(unittest.TestCase):
    def test_all_examples_compile_with_obnc(self) -> None:
        examples = sorted((ROOT / "examples").glob("*.obn"))  # not examples/pending/
        self.assertTrue(examples)
        proc = subprocess.run(
            [str(SCRIPT), *map(str, examples)],
            capture_output=True,
            text=True,
            timeout=600,
        )
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)
        for example in examples:
            self.assertIn(f"PASS {example.name}", proc.stdout)


if __name__ == "__main__":
    unittest.main()
