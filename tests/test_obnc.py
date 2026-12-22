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
        examples = sorted((ROOT / "examples").glob("*.obn"))
        examples += sorted((ROOT / "examples" / "rattle").glob("*.obn"))
        examples += sorted((ROOT / "examples" / "pure").glob("*.obn"))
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

    def test_instrumented_ring_examples_compile_with_obnc(self) -> None:
        # The old r.data snapshot needs a named array type and the
        # "r.data = old r.data" postcondition an element-wise comparison.
        import tempfile

        from oberon_verifier.instrument import instrument_source

        with tempfile.TemporaryDirectory() as tmp:
            outputs = []
            for name in ("ring.obn", "ring_invariant.obn"):
                source = (ROOT / "examples" / name).read_text(encoding="utf-8")
                out = Path(tmp) / name
                out.write_text(instrument_source(source, name), encoding="utf-8")
                outputs.append(str(out))
            proc = subprocess.run(
                [str(SCRIPT), *outputs], capture_output=True, text=True, timeout=600
            )
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)


if __name__ == "__main__":
    unittest.main()
