"""M7 of the BlackBox port (docs/adr/0010-proof-stack-cp.md): the proof stack in CP.

bin/obv prove against python3 -m oberon_verifier.proof_cli (same output,
byte-identical lemma caches, kernel re-check of cached proofs, rejection of
tampered and malformed entries, version revalidation, external agents),
ObvCli.Verify --reasons against tests/golden/proof, --bitvec against
tests/golden/bitvec and --certify against tests/golden/certify.
"""
from __future__ import annotations

import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_bb import OBV, ROOT, bb_available, obv  # noqa: E402

VENDOR_BIN = ROOT / "vendor" / "z3-root" / "usr" / "bin"
VENDOR_LIB = ROOT / "vendor" / "z3-root" / "usr" / "lib" / "x86_64-linux-gnu"


def _env() -> dict:
    """Both sides use the same z3 (the version string is part of the cache)."""
    env = dict(os.environ)
    if (VENDOR_BIN / "z3").exists():
        env["PATH"] = f"{VENDOR_BIN}:{env.get('PATH', '')}"
        env["LD_LIBRARY_PATH"] = f"{VENDOR_LIB}:{env.get('LD_LIBRARY_PATH', '')}".rstrip(":")
    return env


def _golden():
    spec = importlib.util.spec_from_file_location("golden", ROOT / "scripts" / "golden.py")
    golden = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(golden)
    return golden


def py_prove(*args: str) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, "-m", "oberon_verifier.proof_cli", *args], cwd=ROOT, env=_env(),
        capture_output=True, text=True, timeout=600)


def cp_prove(*args: str) -> subprocess.CompletedProcess:
    return subprocess.run([str(OBV), "prove", *args], cwd=ROOT, env=_env(), capture_output=True, text=True, timeout=600)


@unittest.skipUnless(bb_available(), "BlackBox BB64LIN tree is not available")
class ProofStackTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        res = obv("setup")
        if res.returncode != 0:
            raise AssertionError(f"bb_setup failed:\n{res.stdout}\n{res.stderr}")
        if obv("z3").returncode != 0:
            raise unittest.SkipTest("z3 is not available to bin/obv")
        sys.path.insert(0, str(ROOT))
        from oberon_verifier.fol import INT, Add, Eq, Forall, Ge, Gt, Implies, IntConst, Var
        from oberon_verifier.proof_engine import HandoffPacket

        cls.tmp = Path(tempfile.mkdtemp(prefix="obv-m7-"))
        x = Var("x", INT)
        goal = Forall(x, Implies(Ge(x, IntConst(0)), Gt(Add(x, IntConst(1)), x)))

        def write(name: str, packet) -> str:
            path = cls.tmp / name
            path.write_text(json.dumps(packet.to_dict()), encoding="utf-8")
            return str(path)

        cls.goal114 = str(ROOT / "examples" / "binary_search_goal114.json")
        cls.closed = write("closed.json", HandoffPacket(goal=goal))
        cls.variant = write("variant.json", HandoffPacket(goal=goal, assumptions={"h_true": Eq(IntConst(0), IntConst(0))}))
        cls.variant2 = write("variant2.json", HandoffPacket(goal=goal, assumptions={"h_true": Gt(IntConst(1), IntConst(0))}))
        cls.simple = write("simple.json", HandoffPacket(goal=Gt(Add(x, IntConst(1)), x), variables={"x": INT}))
        cls.false = write("false.json", HandoffPacket(goal=Gt(x, IntConst(0)), variables={"x": INT}))

    @classmethod
    def tearDownClass(cls) -> None:
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def same(self, args: list[str], caches: tuple[str, str] | None = None) -> tuple:
        if caches:
            a = py_prove(*args, "--cache", caches[0])
            b = cp_prove(*args, "--cache", caches[1])
        else:
            a, b = py_prove(*args), cp_prove(*args)
        self.assertEqual((b.returncode, b.stdout), (a.returncode, a.stdout), b.stderr)
        if caches:
            self.assertEqual(Path(caches[1]).read_bytes(), Path(caches[0]).read_bytes(), "cache files differ")
        return a, b

    def test_prove_output_matches_python(self) -> None:
        for packet in (self.goal114, self.closed, self.simple, self.false):
            for extra in ([], ["--json"], ["--json", "--show-proof"]):
                with self.subTest(packet=Path(packet).name, extra=extra):
                    self.same([packet, *extra])

    def test_goal114_cache_is_reused_and_rechecked(self) -> None:
        """Goal 114: the second run takes the exact proof from the cache, the
        oracle re-certifies it and the CP kernel re-checks it; the cache
        written by CP is byte-identical to Python's."""
        pc, cc = str(self.tmp / "g114_py.json"), str(self.tmp / "g114_cp.json")
        _, first = self.same([self.goal114, "--json"], (pc, cc))
        self.assertEqual(json.loads(first.stdout)["method"], "agent+kernel")
        _, second = self.same([self.goal114, "--json"], (pc, cc))
        data = json.loads(second.stdout)
        self.assertEqual((data["method"], data["cached"], data["status"]), ("cache", True, "proved"))
        self.assertGreater(data["smt_checks"], 0)

    def test_cache_lifecycle_matches_python(self) -> None:
        pc, cc = str(self.tmp / "life_py.json"), str(self.tmp / "life_cp.json")
        methods = []
        for packet in (self.closed, self.closed, self.variant, self.simple):
            _, b = self.same([packet, "--json"], (pc, cc))
            methods.append(json.loads(b.stdout)["method"])
        self.assertEqual(methods, ["agent+kernel", "cache", "cached_lemma", "smt"])
        raw = json.loads(Path(cc).read_text(encoding="utf-8"))
        self.assertEqual(raw["versions"]["kernel"], "1")
        # version mismatch: the closed lemma is revalidated before use
        for f in (pc, cc):
            raw = json.loads(Path(f).read_text(encoding="utf-8"))
            for entry in raw["closed_lemmas"].values():
                entry["versions"] = {"tool": "old", "kernel": "old", "z3_binary": "old", "z3_python": "old"}
            Path(f).write_text(json.dumps(raw, ensure_ascii=False, indent=2, sort_keys=True), encoding="utf-8")
        _, b = self.same([self.variant2, "--json"], (pc, cc))
        self.assertEqual(json.loads(b.stdout)["method"], "cached_lemma")
        for entry in json.loads(Path(cc).read_text(encoding="utf-8"))["closed_lemmas"].values():
            self.assertEqual(entry["versions"]["kernel"], "1")
        # tampered stored proof: rejected by the kernel, the agent proves again
        for f in (pc, cc):
            raw = json.loads(Path(f).read_text(encoding="utf-8"))
            for entry in raw["proofs"].values():
                entry["proof"] = {"node": "Hyp", "name": "nope"}
            Path(f).write_text(json.dumps(raw, ensure_ascii=False, indent=2, sort_keys=True), encoding="utf-8")
        _, b = self.same([self.closed, "--json"], (pc, cc))
        self.assertNotEqual(json.loads(b.stdout)["method"], "cache")
        # legacy entry without proof: ignored with a loud warning
        for f in (pc, cc):
            raw = json.loads(Path(f).read_text(encoding="utf-8"))
            for entry in raw["closed_lemmas"].values():
                entry.pop("packet", None)
                entry.pop("proof", None)
                entry["versions"] = None
            Path(f).write_text(json.dumps(raw, ensure_ascii=False, indent=2, sort_keys=True), encoding="utf-8")
        a, b = self.same([self.variant2, "--json"], (pc, cc))
        self.assertIn("LEGACY_UNRECOVERABLE", a.stderr)
        self.assertIn("LEGACY_UNRECOVERABLE", b.stderr)

    def test_malformed_cache_entry_warns(self) -> None:
        bad = {"version": 2, "versions": {}, "proofs": {},
            "closed_lemmas": {"broken-key": {"name": "broken_lemma", "formula": "not-an-expression-dict"}}}
        pc, cc = str(self.tmp / "bad_py.json"), str(self.tmp / "bad_cp.json")
        for f in (pc, cc):
            Path(f).write_text(json.dumps(bad), encoding="utf-8")
        a, b = self.same([self.closed, "--json"], (pc, cc))
        self.assertIn("CACHE_ENTRY_UNRECOVERABLE", b.stderr)
        self.assertIn("broken_lemma", b.stderr)

    def test_external_agent(self) -> None:
        for cmd in ("cat >/dev/null; echo ''",
                "cat >/dev/null; echo '{\"node\": \"Hyp\", \"name\": \"zz\"}'",
                "cat >/dev/null; echo oops >&2; exit 3",
                "sleep 5"):
            with self.subTest(cmd=cmd):
                self.same([self.closed, "--json", "--agent-cmd", cmd, "--agent-timeout-ms", "300"])

    def test_external_agent_timeout_kills_group(self) -> None:
        """The agent runs in its own process group; on timeout the whole group dies."""
        marker = self.tmp / "grandchild.txt"
        cmd = f"(sleep 2; echo alive > {marker}) & sleep 5"
        res = cp_prove(self.closed, "--json", "--agent-cmd", cmd, "--agent-timeout-ms", "300")
        self.assertIn("agent timed out", json.loads(res.stdout)["message"])
        import time
        time.sleep(2.5)
        self.assertFalse(marker.exists())

    def test_engine_outcomes_match_goldens(self) -> None:
        """ObvCli.Verify uses the proof engine like verify_module: same verdicts
        and the same proof-pipeline reasons (tests/golden/proof)."""
        golden = _golden()
        tmp = tempfile.mkdtemp()
        items = [c for c in golden.cases() if c[0] in golden.PROOF_CASES]
        cmds = [" ".join([f"ObvCli.Verify {path} {tmp}/{key}.out x", *flags, "--reasons"]) for key, path, flags in items]
        res = obv("run", *cmds, timeout=1800)
        self.assertIn(res.returncode, (0, 1), res.stdout + res.stderr)
        engine = 0
        for key, path, flags in items:
            with self.subTest(key=key):
                want = json.loads((golden.PROOF_GOLDEN / f"{key}.json").read_text(encoding="utf-8"))
                got = json.loads(Path(tmp, f"{key}.out").read_text(encoding="utf-8"))
                rows = [{"line": o["line"], "col": o["col"], "label": o["label"], "status": o["status"],
                    "engine": golden.engine_reason(o.get("reason"))} for o in got["obligations"]]
                self.assertTrue(golden.proof_matches(want, {"file": want["file"], "flags": want["flags"], "obligations": rows}),
                    [(a, b) for a, b in zip(want["obligations"], rows) if a != b])
                engine += sum(1 for o in want["obligations"] if o["engine"])
        self.assertGreater(engine, 40)
        shutil.rmtree(tmp, ignore_errors=True)

    def test_bitvec_matches_goldens(self) -> None:
        golden = _golden()
        tmp = tempfile.mkdtemp()
        items = golden.bitvec_cases()
        cmds = []
        for key, path, flags in items:
            rel = path.relative_to(ROOT).as_posix()
            cmds.append(" ".join([f"ObvCli.Verify {path} {tmp}/{key}.out {rel}", *flags]))
        res = obv("run", *cmds, timeout=1800)
        self.assertIn(res.returncode, (0, 1, 2), res.stdout + res.stderr)
        for key, path, flags in items:
            with self.subTest(key=key):
                want = json.loads((golden.BITVEC_GOLDEN / f"{key}.json").read_text(encoding="utf-8"))
                got = json.loads(Path(tmp, f"{key}.out").read_text(encoding="utf-8"))
                self.assertTrue(golden.golden_matches(want, got), f"{got}\n!=\n{want}")
        res = obv("verify", "examples/loop.obn", "--bitvec", "--safety")
        self.assertEqual(res.returncode, 2)
        shutil.rmtree(tmp, ignore_errors=True)

    def test_certify_matches_goldens(self) -> None:
        if not (shutil.which("cvc5") or (Path.home() / ".local/bin/cvc5").exists() or os.environ.get("CVC5")):
            self.skipTest("cvc5 is not installed")
        golden = _golden()
        for key, path, flags in [c for c in golden.cases() if c[0] in golden.CERTIFY_CASES]:
            with self.subTest(key=key):
                rel = path.relative_to(ROOT).as_posix()
                res = subprocess.run([str(OBV), "verify", rel, *flags, "--certify"], cwd=ROOT, env=_env(),
                    capture_output=True, text=True, timeout=1800)
                want = json.loads((golden.CERTIFY_GOLDEN / f"{key}.json").read_text(encoding="utf-8"))
                self.assertEqual(json.loads(res.stdout).get("certify"), want["summary"], res.stderr)


if __name__ == "__main__":
    unittest.main()
