#!/usr/bin/env python3
"""LEGACY (M9, docs/adr/0011-m8-m9-cp-dialect-retire-python.md): freeze what the Python
reference produces live into committed files, so the CP gate
(scripts/gate.sh) needs no Python.

  scripts/freeze_goldens.py

Writes
  tests/golden/manifest.tsv      every CP golden case: kind, key, path, flags
  tests/golden/bb_cases/*.json   Python verdicts of tests/bb_cases (was live)
  tests/golden/bb_cases/*.smt2   Python SMT-LIB queries of tests/bb_cases (was live)
  tests/golden/prove/            handoff packets, proof_cli stdout, exit codes and
                                 cache files (was live in tests/test_bb_proof.py)

The other goldens (print, semantics, smt, instrument, verdicts, safety, bitvec,
proof, certify) were already files; scripts/golden.py rewrites them.  Run this
only to regenerate the frozen set from the Python reference (needs the vendored
z3: the z3 version string is part of the cache files).
"""
from __future__ import annotations

import importlib.util
import json
import os
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GOLDEN = ROOT / "tests" / "golden"
VENDOR_BIN = ROOT / "vendor" / "z3-root" / "usr" / "bin"
VENDOR_LIB = ROOT / "vendor" / "z3-root" / "usr" / "lib" / "x86_64-linux-gnu"


def load_golden():
	spec = importlib.util.spec_from_file_location("golden", ROOT / "scripts" / "golden.py")
	mod = importlib.util.module_from_spec(spec)
	spec.loader.exec_module(mod)
	return mod


def rel(p: Path) -> str:
	return p.relative_to(ROOT).as_posix()


def manifest(g) -> None:
	rows = []
	for key, path in g.print_cases():
		rows.append(("print", key, rel(path), []))
	for key, path, flags in g.sema_cases():
		rows.append(("sema", key, rel(path), flags))
	for key, path in g.instrument_cases():
		rows.append(("instrument", key, rel(path), []))
	for key, path, flags in g.smt_cases():
		rows.append(("smt", key, rel(path), flags))
		rows.append(("verdict", key, rel(path), flags))
	for key, path, flags in g.safety_cases():
		rows.append(("safety", key, rel(path), flags))
	for key, path, flags in g.bitvec_cases():
		rows.append(("bitvec", key, rel(path), flags))
	for key, path, flags in [c for c in g.cases() if c[0] in g.PROOF_CASES]:
		rows.append(("proof", key, rel(path), flags))
	for key, path, flags in [c for c in g.cases() if c[0] in g.CERTIFY_CASES]:
		rows.append(("certify", key, rel(path), flags))
	for key, path, flags in g.BB_CASES:
		rows.append(("bbcase", key, path, flags))
	lines = ["# kind\tkey\tpath\tflags (frozen by scripts/freeze_goldens.py; read by scripts/gate.sh)"]
	for kind, key, path, flags in rows:
		assert "\t" not in " ".join(flags) and " " not in path
		lines.append("\t".join([kind, key, path, " ".join(flags)]))
	(GOLDEN / "manifest.tsv").write_text("\n".join(lines) + "\n", encoding="utf-8")
	print(f"wrote tests/golden/manifest.tsv ({len(rows)} cases)")


def bb_cases(g) -> None:
	out = GOLDEN / "bb_cases"
	out.mkdir(exist_ok=True)
	for key, path, flags in g.BB_CASES:
		src = ROOT / path
		(out / f"{key}.smt2").write_text(g.smt_case(src, flags), encoding="utf-8")
		pyflags = [str(ROOT / f) if i > 0 and flags[i - 1] == "--stubs" else f for i, f in enumerate(flags)]
		want = g.run_case(src, pyflags)
		want["flags"] = flags
		(out / f"{key}.json").write_text(json.dumps(want, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
		print(f"wrote tests/golden/bb_cases/{key}.{{json,smt2}}")


def env() -> dict:
	e = dict(os.environ)
	if (VENDOR_BIN / "z3").exists():
		e["PATH"] = f"{VENDOR_BIN}:{e.get('PATH', '')}"
		e["LD_LIBRARY_PATH"] = f"{VENDOR_LIB}:{e.get('LD_LIBRARY_PATH', '')}".rstrip(":")
	return e


def prove() -> None:
	sys.path.insert(0, str(ROOT))
	from oberon_verifier.fol import INT, Add, Eq, Forall, Ge, Gt, Implies, IntConst, Var
	from oberon_verifier.proof_engine import HandoffPacket

	out = GOLDEN / "prove"
	if out.exists():
		shutil.rmtree(out)
	(out / "packets").mkdir(parents=True)
	x = Var("x", INT)
	goal = Forall(x, Implies(Ge(x, IntConst(0)), Gt(Add(x, IntConst(1)), x)))
	packets = {
		"closed": HandoffPacket(goal=goal),
		"variant": HandoffPacket(goal=goal, assumptions={"h_true": Eq(IntConst(0), IntConst(0))}),
		"variant2": HandoffPacket(goal=goal, assumptions={"h_true": Gt(IntConst(1), IntConst(0))}),
		"simple": HandoffPacket(goal=Gt(Add(x, IntConst(1)), x), variables={"x": INT}),
		"false": HandoffPacket(goal=Gt(x, IntConst(0)), variables={"x": INT}),
	}
	paths = {"goal114": "examples/binary_search_goal114.json"}
	for name, pk in packets.items():
		(out / "packets" / f"{name}.json").write_text(json.dumps(pk.to_dict()), encoding="utf-8")
		paths[name] = f"tests/golden/prove/packets/{name}.json"
	work = out / ".work"
	work.mkdir()
	script = ["# step ID PACKET CACHE-IN STDERR-SUBSTRING -- ARGS (frozen by scripts/freeze_goldens.py)",
		"# CACHE-IN: - (no --cache), new (fresh cache), or a file in this directory"]

	def run(sid: str, packet: str, args: list[str], cache_in: str | None, need_err: str = "",
			mutate=None) -> None:
		cache_flag = "-"
		argv = [sys.executable, "-m", "oberon_verifier.proof_cli", paths[packet], *args]
		cache = work / "cache.json"
		if cache_in is not None:
			if cache_in == "new":
				cache.unlink(missing_ok=True)
				cache_flag = "new"
			else:
				if mutate:
					raw = json.loads(cache.read_text(encoding="utf-8"))
					mutate(raw)
					cache.write_text(json.dumps(raw, ensure_ascii=False, indent=2, sort_keys=True), encoding="utf-8")
				shutil.copy(cache, out / f"{sid}.cache-in.json")
				cache_flag = f"{sid}.cache-in.json"
			argv += ["--cache", rel(cache)]
		res = subprocess.run(argv, cwd=ROOT, env=env(), capture_output=True, text=True, timeout=600)
		if need_err:
			assert need_err in res.stderr, (sid, res.stderr)
		(out / f"{sid}.out").write_text(res.stdout, encoding="utf-8")
		(out / f"{sid}.rc").write_text(f"{res.returncode}\n", encoding="utf-8")
		if cache_in is not None:
			shutil.copy(cache, out / f"{sid}.cache-out.json")
		script.append(" ".join(["step", sid, packet, cache_flag, shlex.quote(need_err), "--", *map(shlex.quote, args)]))

	n = 0
	for packet in ("goal114", "closed", "simple", "false"):
		for extra in ([], ["--json"], ["--json", "--show-proof"]):
			n += 1
			run(f"plain{n}", packet, extra, None)
	run("g114a", "goal114", ["--json"], "new")
	run("g114b", "goal114", ["--json"], "keep")
	run("life1", "closed", ["--json"], "new")
	run("life2", "closed", ["--json"], "keep")
	run("life3", "variant", ["--json"], "keep")
	run("life4", "simple", ["--json"], "keep")

	def old_versions(raw):
		for entry in raw["closed_lemmas"].values():
			entry["versions"] = {"tool": "old", "kernel": "old", "z3_binary": "old", "z3_python": "old"}

	def tamper(raw):
		for entry in raw["proofs"].values():
			entry["proof"] = {"node": "Hyp", "name": "nope"}

	def legacy(raw):
		for entry in raw["closed_lemmas"].values():
			entry.pop("packet", None)
			entry.pop("proof", None)
			entry["versions"] = None

	run("life5", "variant2", ["--json"], "keep", mutate=old_versions)
	run("life6", "closed", ["--json"], "keep", mutate=tamper)
	run("life7", "variant2", ["--json"], "keep", "LEGACY_UNRECOVERABLE", mutate=legacy)

	def malformed(raw):
		raw.clear()
		raw.update({"version": 2, "versions": {}, "proofs": {},
			"closed_lemmas": {"broken-key": {"name": "broken_lemma", "formula": "not-an-expression-dict"}}})

	run("bad1", "closed", ["--json"], "keep", "CACHE_ENTRY_UNRECOVERABLE", mutate=malformed)
	for i, cmd in enumerate(("cat >/dev/null; echo ''",
			"cat >/dev/null; echo '{\"node\": \"Hyp\", \"name\": \"zz\"}'",
			"cat >/dev/null; echo oops >&2; exit 3",
			"sleep 5"), 1):
		run(f"agent{i}", "closed", ["--json", "--agent-cmd", cmd, "--agent-timeout-ms", "300"], None)
	(out / "steps.sh").write_text("\n".join(script) + "\n", encoding="utf-8")
	shutil.rmtree(work)
	print(f"wrote tests/golden/prove ({len(script) - 2} steps)")


def main() -> int:
	g = load_golden()
	manifest(g)
	bb_cases(g)
	prove()
	return 0


if __name__ == "__main__":
	sys.exit(main())
