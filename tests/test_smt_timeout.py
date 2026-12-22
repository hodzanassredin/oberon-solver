import subprocess
import unittest
from unittest import mock

from oberon_verifier import smt


class TimeoutOutputTests(unittest.TestCase):
    def _exc(self, out, err):
        return subprocess.TimeoutExpired(["z3"], 1.0, output=out, stderr=err)

    def test_bytes_none_and_str_are_normalised(self):
        self.assertEqual(smt._timeout_output(self._exc(b"a\xff", None)), "a�")
        self.assertEqual(smt._timeout_output(self._exc(None, b"err")), "err")
        self.assertEqual(smt._timeout_output(self._exc("x", b"y")), "xy")
        self.assertEqual(smt._timeout_output(self._exc(None, None)), "")

    def test_run_smt2_timeout_with_bytes(self):
        exc = self._exc(b"partial", b"\xfe")
        with mock.patch.object(smt, "find_z3", return_value=("z3", None)), \
                mock.patch.object(smt.subprocess, "run", side_effect=exc):
            out, err = smt.run_smt2("(check-sat)")
        self.assertEqual(out, "unknown")
        self.assertIsInstance(err, str)
        self.assertEqual(err, "partial�")


if __name__ == "__main__":
    unittest.main()
