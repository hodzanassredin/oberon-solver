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
                got = golden.run_case(path, flags)
                if not golden.golden_matches(want, got):
                    self.assertEqual(got, want)

    def test_loose_cells_never_accept_proved(self) -> None:
        self.assertTrue(golden.status_matches(golden.LOOSE, "unknown"))
        self.assertTrue(golden.status_matches(golden.LOOSE, "failed"))
        self.assertFalse(golden.status_matches(golden.LOOSE, "proved"))
        self.assertFalse(golden.status_matches("unknown", "failed"))
        self.assertFalse(golden.status_matches("proved", "unknown"))


class SmtGoldenTest(unittest.TestCase):
    """SMT-LIB query goldens (tests/golden/smt, milestone M4): no z3 needed."""

    def test_every_smt_case_has_a_golden(self) -> None:
        keys = {key for key, _, _ in golden.smt_cases()}
        self.assertEqual(keys, set(golden.SMT_CASES))
        files = {p.stem for p in golden.SMT_GOLDEN.glob("*.smt2")}
        self.assertEqual(keys, files)

    def test_python_matches_smt_goldens(self) -> None:
        for key, path, flags in golden.smt_cases():
            with self.subTest(key=key):
                want = (golden.SMT_GOLDEN / f"{key}.smt2").read_text(encoding="utf-8")
                self.assertEqual(golden.smt_case(path, flags), want)


class PrintGoldenTest(unittest.TestCase):
    """Printer goldens (tests/golden/print, milestone M2): no z3 needed."""

    def test_every_case_has_a_print_golden(self) -> None:
        keys = {key for key, _ in golden.print_cases()}
        files = {p.stem for p in golden.PRINT_GOLDEN.glob("*.txt")}
        self.assertEqual(keys, files)

    def test_python_matches_print_goldens(self) -> None:
        for key, path in golden.print_cases():
            with self.subTest(key=key):
                want = (golden.PRINT_GOLDEN / f"{key}.txt").read_text(encoding="utf-8")
                self.assertEqual(golden.print_case(path), want)

    def test_bad_inputs_fail_with_position(self) -> None:
        for key, path in golden.print_cases():
            if key.startswith("bad__"):
                with self.subTest(key=key):
                    self.assertRegex(golden.print_case(path), r"^(\d+:\d+: )?error: ")


class SemanticsGoldenTest(unittest.TestCase):
    """Semantic dump goldens (tests/golden/semantics, milestone M3): no z3 needed."""

    def test_every_case_has_a_semantics_golden(self) -> None:
        keys = {key for key, _, _ in golden.sema_cases()}
        files = {p.stem for p in golden.SEMA_GOLDEN.glob("*.txt")}
        self.assertEqual(keys, files)

    def test_python_matches_semantics_goldens(self) -> None:
        for key, path, flags in golden.sema_cases():
            with self.subTest(key=key):
                want = (golden.SEMA_GOLDEN / f"{key}.txt").read_text(encoding="utf-8")
                self.assertEqual(golden.sema_case(path, flags), want)

    def test_semantic_errors_have_position(self) -> None:
        for key, path, flags in golden.sema_cases():
            if key.startswith("sema__"):
                with self.subTest(key=key):
                    self.assertRegex(golden.sema_case(path, flags), r"^\d+:\d+: error: ")


if __name__ == "__main__":
    unittest.main()
