"""The Python verifier still matches the goldens in tests/golden/.

The goldens are the reference for the BlackBox port (docs/port/blackbox.md):
per obligation verdict, line and column.  Regenerate deliberately with
`python3 scripts/golden.py` after an intended change.
"""
from __future__ import annotations

import importlib.util
import json
import unittest
from pathlib import Path

from oberon_verifier.smt import find_z3

ROOT = Path(__file__).resolve().parent.parent
_spec = importlib.util.spec_from_file_location("golden", ROOT / "scripts" / "golden.py")
golden = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(golden)


def z3_available() -> bool:
    try:
        find_z3()
    except Exception:
        return False
    return True


@unittest.skipUnless(z3_available(), "Z3 is not available")
class GoldenTest(unittest.TestCase):
    def test_every_example_has_a_golden(self) -> None:
        keys = {key for key, _, _ in golden.cases()}
        files = {p.stem for p in golden.GOLDEN.glob("*.json")}
        self.assertEqual(keys, files)

    def test_python_matches_goldens(self) -> None:
        for key, path, flags in golden.cases():
            with self.subTest(key=key):
                want = json.loads((golden.GOLDEN / f"{key}.json").read_text(encoding="utf-8"))
                self.assertEqual(golden.run_case(path, flags), want)


if __name__ == "__main__":
    unittest.main()
