"""CP side of the verifier: runs the Python-free gate scripts/gate.sh.

The gate compares the CP implementation (bin/obv) with the frozen goldens in
tests/golden only; nothing here calls the Python reference.  It is slow
(several minutes), so it runs only with OBV_GATE=1 and a BlackBox tree.
See docs/adr/0011-m8-m9-cp-dialect-retire-python.md.
"""
from __future__ import annotations

import os
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_BB64 = Path.home() / ".var/app/org.telegram.desktop/data/TelegramDesktop/tdata/temp_data/BB64LIN261221"


def bb_available() -> bool:
    src = Path(os.environ.get("OBV_BB64", DEFAULT_BB64))
    return (src / "blackboxInt").exists() or (ROOT / ".work/bb/blackboxInt").exists()


@unittest.skipUnless(os.environ.get("OBV_GATE") == "1", "set OBV_GATE=1 to run scripts/gate.sh")
@unittest.skipUnless(bb_available(), "BlackBox BB64LIN tree is not available")
class GateTest(unittest.TestCase):
    def test_gate_is_green(self) -> None:
        res = subprocess.run([str(ROOT / "scripts" / "gate.sh")], cwd=ROOT, capture_output=True, text=True,
            timeout=7200)
        self.assertEqual(res.returncode, 0, res.stdout[-4000:] + res.stderr[-2000:])
        self.assertIn("gate: GREEN", res.stdout)


if __name__ == "__main__":
    unittest.main()
