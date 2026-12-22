#!/usr/bin/env python3
"""Golden harness for the BlackBox port (docs/port/blackbox.md, section 6).

LEGACY (M9, docs/adr/0011-m8-m9-cp-dialect-retire-python.md): runs the Python
reference implementation to (re)write the golden files.  The CP gate
scripts/gate.sh reads only the files; it never runs this script.

Records, for every example, the per-obligation verdicts of the Python
verifier (status + line + column + procedure + label) into
tests/golden/<dir>__<name>.json.  Later CP milestones are diffed against
these files: "identical" = same verdict per obligation and same lines.

  scripts/golden.py            # rewrite all goldens
  scripts/golden.py --check    # compare, exit 1 on difference
  scripts/golden.py --print [--check]   # printer goldens (milestone M2)
  scripts/golden.py --semantics [--check]   # semantic dumps (milestone M3)
  scripts/golden.py --smt [--check]   # SMT-LIB queries of the core subset (milestone M4)
  scripts/golden.py --instrument [--check]   # runtime-ASSERT instrumentation (milestone M6)
  scripts/golden.py --bitvec [--check]   # verdicts under --bitvec (milestone M7)
  scripts/golden.py --proof [--check]   # proof-engine outcomes per obligation (milestone M7)
  scripts/golden.py --certify [--check]   # cvc5/carcara certify summaries (milestone M7)

Modes per directory: examples/*.obn default, examples/pure/*.obn --pure,
examples/rattle/*.obn --check-overflow.  The data are parsed from the CLI
text report, which is the format the CP ObvCli has to reproduce.

Print mode writes tests/golden/print/<key>.txt: the output of
printer.module_to_source(parser.parse_module(source)) for every example,
and for every tests/parse_bad/<name>.obn (key bad__<name>) the error line
"L:C: error: message" (or "error: message" without a position), as the CLI
prints it without the file name.  TypeError of the printer (a construct it
does not print) is kept without the repr of the node.  CP: ObvCli.Print.

Semantics mode writes tests/golden/semantics/<key>.txt: the canonical dump
of oberon_verifier.semdump.check_source (parse + semantic analysis) or the
first error "L:C: error: message", for every example (pure ones with
--pure), every tests/parse_bad and tests/sema_bad input and the stub and
annotation-layer cases of SEMA_SPECIAL.  CP: ObvCli.Check (bin/obv check).

SMT mode (--smt, milestone M4) writes tests/golden/smt/<key>.smt2 for the
examples of SMT_CASES (the core subset that the CP port ObvVc covers): for
every obligation, in solving order, a line ";; <proc> L:C <label>" and the
canonical query SMTBuilder.build_query(assumptions, goal) without a timeout
option.  CP: ObvCli.Verify ... --smt (bin/obv verify FILE --smt); its text
must be byte-identical.  CP verdicts (bin/obv verify FILE) are compared with
the verdict goldens of the same cases (golden_matches).

Instrument mode (--instrument, M6) writes tests/golden/instrument/<key>.txt:
instrument.instrument_source(source) for every example and every
tests/instrument/<name>.obn (key instr__<name>), or the first error
"L:C: error: message".  CP: ObvInstrument.Run (bin/obv instrument FILE).

Safety mode (--safety, M6) writes tests/golden/safety/<key>.json for
SAFETY_CASES (tests/safety/*: the confirmation sources of test_safety.py and
the corpus Strings modules of OBNC and oberonc; optional cases outside the
repository are skipped when their source is missing): the text report of
verify --safety parsed into findings (proc, line, col, label, status and the
OBNC confirmation class CONFIRMED / NOT REPRODUCED / DRIVER FAILED or null).
Concrete input values are not compared: the safety-mode SMT text of CP is
not byte-identical, so z3 may pick another model.  CP: ObvCli.Verify ...
--safety (bin/obv verify FILE --safety).

Bitvec mode (--bitvec, M7) writes tests/golden/bitvec/<key>.json: the
verdict goldens of the default-mode examples under --bitvec (32-bit signed
bitvectors).  examples/owned_ring.obn is left out: Python stops with a
TypeError there (translate_bv_term on the list operator of ((as const ...) 0)).
CP: ObvCli.Verify ... --bitvec.

Proof mode (--proof, M7) writes tests/golden/proof/<key>.json for
PROOF_CASES (the examples where Python hands obligations to the proof
engine): line, col, label and status of every obligation, and "engine" --
the reason when it comes from the proof pipeline ("proof engine: ...",
"proof fallback unavailable: ..."), else null.  CP: ObvCli.Verify ...
--reasons (bin/obv verify FILE --reasons); the reasons must be identical.

Certify mode (--certify, M7) writes tests/golden/certify/<key>.json for
CERTIFY_CASES: the summary line of verify --certify (cvc5 + carcara from
PATH, $CVC5/$CARCARA or ~/.local/bin).  The counts depend on the cvc5 and
carcara versions; the tests skip when cvc5 is missing.  CP: the "certify"
field of ObvCli.Verify ... --certify.

Verdict goldens are run with the pinned vendor/z3-root z3 (unless --z3 is
given).  A golden cell may carry the status "unknown-or-failed" (ADR 0004):
it marks an obligation whose verdict depends on the solver timeout; it
matches "unknown" or "failed", never "proved".  Every other status must match
exactly.  Rewriting keeps such a cell while the new verdict is non-proved.
"""
from __future__ import annotations

import argparse
import contextlib
import io
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GOLDEN = ROOT / "tests" / "golden"
PRINT_GOLDEN = GOLDEN / "print"
BAD = ROOT / "tests" / "parse_bad"
SEMA_GOLDEN = GOLDEN / "semantics"
SEMA_BAD = ROOT / "tests" / "sema_bad"
SEMA = ROOT / "tests" / "sema"
# key, file, check flags (paths relative to ROOT)
SEMA_SPECIAL = [
	("layer__texts", "tests/sema/Texts.obn", ["--annotations", "corpus_layer/Texts.ann"]),
	("layer__nope", "tests/sema/LayerNope.obn", ["--annotations", "tests/sema/LayerNope.ann"]),
	("layer__files", "tests/sema/UseFiles.obn", ["--stubs", "tests/sema/stubs", "--annotations", "tests/sema/UseFiles.ann"]),
	("layer__files_dir", "tests/sema/UseFiles.obn", ["--stubs", "tests/sema/stubs", "--annotations", "tests/sema"]),
	("stub__display", "tests/sema/UseDisplay.obn", ["--stubs", "corpus_layer/stubs/po"]),
	("stub__readonly", "tests/sema/ReadOnly.obn", ["--stubs", "corpus_layer/stubs/po"]),
	("stub__classformat", "tests/sema/UseCF.obn", ["--stubs", "corpus_layer/stubs/oberonc"]),
	("stub__none", "tests/sema/UseDisplay.obn", []),
]
SMT_GOLDEN = GOLDEN / "smt"
# Examples fully covered by the CP verifier (ObvVc, M4-M5): identical SMT text
# and identical verdicts.  See docs/adr/0004-vc-and-goldens.md, 0006.
SMT_CASES = [
	"examples__arrays", "examples__bad", "examples__bad_invariant", "examples__bad_loop",
	"examples__bounded_buffer", "examples__calls", "examples__control_flow", "examples__fn_calls",
	"examples__function", "examples__globals", "examples__loop", "examples__ring",
	"examples__ring_invariant", "examples__record_arrays", "rattle__first_zero", "rattle__first_zero_bad",
	# M5 stage 2 (ADR 0006): helpers, define-fun-rec, helper_equivalence
	"examples__binary_search_spec", "rattle__adler32", "rattle__adler32_bad", "rattle__adler32_block_bad",
	"rattle__huffman", "rattle__huffman_bad", "rattle__inflate", "rattle__inflate_bad",
	# M5 stages 3-4 (ADR 0007): heap, procedure values, Reach, object invariants, SYSTEM
	"examples__dynamic_dispatch", "examples__list_reach", "examples__owned_ring", "examples__piece_ring",
	"examples__text_objects", "examples__system_memory",
	# M5 (ADR 0008): --pure, decreases candidates chosen by z3
	"pure__adler32", "pure__arrays", "pure__bounded_buffer", "pure__calls", "pure__first_zero",
	"pure__function", "pure__globals", "pure__huffman", "pure__inflate", "pure__loop", "pure__ring_invariant",
]
# Targeted CP-versus-Python cases outside examples/ (ADR 0008): key, file, flags.
# Frozen by scripts/freeze_goldens.py into tests/golden/bb_cases (M9); scripts/gate.sh compares CP to them.
BB_CASES = [
	("stages__text_broken", "tests/bb_cases/text_broken.obn", []),
	("stages__ring_broken", "tests/bb_cases/ring_broken.obn", []),
	("stages__scope_reach", "tests/bb_cases/scope_reach.obn", []),
	("lang__set_ops", "tests/bb_cases/set_ops.obn", []),
	("lang__real_ops", "tests/bb_cases/real_ops.obn", []),
	("lang__strings", "tests/bb_cases/strings.obn", []),
	("lang__system_val", "tests/bb_cases/system_val.obn", []),
	("lang__stub_use", "tests/bb_cases/stub_use.obn", ["--stubs", "tests/bb_cases/stubs"]),
]
MODES = {"": [], "pure": ["--pure"], "rattle": ["--check-overflow"]}
STATUS = {"PASS": "proved", "FAIL": "failed", "UNKNOWN": "unknown"}
# timeout-sensitive cell (ADR 0004): non-proved, either unknown or failed
LOOSE = "unknown-or-failed"
VENDOR_Z3 = ROOT / "vendor" / "z3-root" / "usr" / "bin" / "z3"


def pinned_z3(z3: str | None) -> str | None:
	"""The explicit z3 if given, else the vendored one if present."""
	if z3:
		return z3
	return str(VENDOR_Z3) if VENDOR_Z3.exists() else None


def status_matches(want: str, got: str) -> bool:
	if want == LOOSE:
		return got in ("unknown", "failed")
	return want == got


def golden_matches(want: dict, got: dict) -> bool:
	"""Equal except that LOOSE cells accept unknown/failed (never proved)."""
	wo, go = want.get("obligations", []), got.get("obligations", [])
	if len(wo) != len(go):
		return False
	for a, b in zip(wo, go):
		if {k: v for k, v in a.items() if k != "status"} != {k: v for k, v in b.items() if k != "status"}:
			return False
		if not status_matches(a["status"], b["status"]):
			return False
	rest = lambda d: {k: v for k, v in d.items() if k != "obligations"}
	return rest(want) == rest(got)


def keep_loose(old: dict, got: dict) -> dict:
	"""Carry LOOSE cells of an old golden into a fresh run where still non-proved."""
	if len(old.get("obligations", [])) != len(got["obligations"]):
		return got
	for a, b in zip(old["obligations"], got["obligations"]):
		if a["status"] == LOOSE and b["status"] != "proved" and a["line"] == b["line"] and a["col"] == b["col"]:
			b["status"] = LOOSE
	return got
HEADER = re.compile(r"^  (?!note: |warning: |SKIPPED |\d+ obligation|\d+ procedure)\S")
LINE = re.compile(r"^    (PASS|FAIL|UNKNOWN)\s+(\S+):(\d+):(\d+)  (.*)$")


def cases() -> list[tuple[str, Path, list[str]]]:
	out = []
	for sub, flags in MODES.items():
		for path in sorted((ROOT / "examples" / sub).glob("*.obn")):
			key = f"{sub or 'examples'}__{path.stem}"
			out.append((key, path, flags))
	return out


def print_cases() -> list[tuple[str, Path]]:
	out = [(key, path) for key, path, _ in cases()]
	for path in sorted(BAD.glob("*.obn")):
		out.append((f"bad__{path.stem}", path))
	return out


def print_case(path: Path) -> str:
	sys.path.insert(0, str(ROOT))
	from oberon_verifier.errors import VerifierError
	from oberon_verifier.parser import parse_module
	from oberon_verifier.printer import module_to_source

	source = path.read_text(encoding="utf-8")
	try:
		return module_to_source(parse_module(source))
	except VerifierError as exc:
		where = f"{exc.line}:{exc.col}: " if exc.line else ""
		return f"{where}error: {exc.message}\n"
	except TypeError as exc:
		msg = str(exc)
		m = re.match(r"(cannot print (?:expression|type expression|statement)) ", msg)
		return f"error: {m.group(1) if m else msg}\n"


def print_main(check: bool, only: list[str]) -> int:
	PRINT_GOLDEN.mkdir(parents=True, exist_ok=True)
	bad = 0
	for key, path in print_cases():
		if only and key not in only:
			continue
		got = print_case(path)
		target = PRINT_GOLDEN / f"{key}.txt"
		if check:
			if not target.exists() or target.read_text(encoding="utf-8") != got:
				print(f"DIFF {key}")
				bad += 1
			else:
				print(f"ok   {key}")
		else:
			target.write_text(got, encoding="utf-8", newline="\n")
			print(f"wrote {target.relative_to(ROOT)}")
	return 1 if bad else 0


def sema_cases() -> list[tuple[str, Path, list[str]]]:
	out = [(key, path, flags if flags == ["--pure"] else []) for key, path, flags in cases()]
	for path in sorted(BAD.glob("*.obn")):
		out.append((f"bad__{path.stem}", path, []))
	for path in sorted(SEMA_BAD.glob("*.obn")):
		out.append((f"sema__{path.stem}", path, []))
	for key, rel, flags in SEMA_SPECIAL:
		out.append((key, ROOT / rel, list(flags)))
	return out


def sema_case(path: Path, flags: list[str]) -> str:
	sys.path.insert(0, str(ROOT))
	from oberon_verifier.semdump import check_source

	stubs, layers, pure = [], [], False
	i = 0
	while i < len(flags):
		if flags[i] == "--stubs":
			stubs.append(str(ROOT / flags[i + 1])); i += 2
		elif flags[i] == "--annotations":
			layers.append(str(ROOT / flags[i + 1])); i += 2
		else:
			pure = flags[i] == "--pure"; i += 1
	source = path.read_text(encoding="utf-8")
	return check_source(source, stub_dirs=stubs, annotations=layers, pure=pure)


def sema_main(check: bool, only: list[str]) -> int:
	SEMA_GOLDEN.mkdir(parents=True, exist_ok=True)
	bad = 0
	for key, path, flags in sema_cases():
		if only and key not in only:
			continue
		got = sema_case(path, flags)
		target = SEMA_GOLDEN / f"{key}.txt"
		if check:
			if not target.exists() or target.read_text(encoding="utf-8") != got:
				print(f"DIFF {key}")
				bad += 1
			else:
				print(f"ok   {key}")
		else:
			target.write_text(got, encoding="utf-8", newline="\n")
			print(f"wrote {target.relative_to(ROOT)}")
	return 1 if bad else 0


def smt_cases() -> list[tuple[str, Path, list[str]]]:
	return [case for case in cases() if case[0] in SMT_CASES]


def smt_case(path: Path, flags: list[str]) -> str:
	"""Canonical SMT-LIB text of every obligation of *path*, in solving order
	(no solver is run)."""
	sys.path.insert(0, str(ROOT))
	import oberon_verifier.verifier as V
	from oberon_verifier.parser import parse_module
	from oberon_verifier.semantics import analyze_module
	from oberon_verifier.smt import ObligationResult

	out: list[str] = []

	def solve(_solver, _engine, builder, ob):
		out.append(f";; {ob.proc_name} {ob.pos.line}:{ob.pos.col} {ob.label}\n")
		out.append(builder.build_query(ob.assumptions, ob.goal))
		return ObligationResult(ob, "unknown", [])

	source = path.read_text(encoding="utf-8")
	module = parse_module(source)
	if "--pure" in flags:
		# The decreases candidates are chosen by z3 verdicts (pure.verify_pure);
		# the queries are those of the final choice, printed without a solver.
		from oberon_verifier.pure import purify, verify_pure
		from oberon_verifier.smt import SolverBackend

		_, pinfo = verify_pure(source, str(path), verify_kwargs={
			"solver": SolverBackend(z3_path=pinned_z3(None) or "z3"),
			"check_overflow": "--check-overflow" in flags,
		})
		choices = {
			idx: (loop.candidates.index(loop.chosen) if loop.chosen is not None else None)
			for idx, loop in enumerate(pinfo.loops)
		}
		purify(module, choices)
	saved = V._solve_obligation, V._solve_all
	V._solve_obligation = solve
	V._solve_all = lambda s, e, b, obs: [solve(s, e, b, ob) for ob in obs]
	stubs = [str(ROOT / flags[i + 1]) for i, f in enumerate(flags) if f == "--stubs"]
	try:
		info = analyze_module(module, str(path), stub_dirs=stubs or None)
		V.verify_module(info, check_overflow="--check-overflow" in flags)
	finally:
		V._solve_obligation, V._solve_all = saved
	return "".join(out)


def smt_main(check: bool, only: list[str]) -> int:
	SMT_GOLDEN.mkdir(parents=True, exist_ok=True)
	bad = 0
	for key, path, flags in smt_cases():
		if only and key not in only:
			continue
		got = smt_case(path, flags)
		target = SMT_GOLDEN / f"{key}.smt2"
		if check:
			if not target.exists() or target.read_text(encoding="utf-8") != got:
				print(f"DIFF {key}")
				bad += 1
			else:
				print(f"ok   {key}")
		else:
			target.write_text(got, encoding="utf-8", newline="\n")
			print(f"wrote {target.relative_to(ROOT)}")
	return 1 if bad else 0


INSTR_GOLDEN = GOLDEN / "instrument"
INSTR = ROOT / "tests" / "instrument"


def instrument_cases() -> list[tuple[str, Path]]:
	out = [(key, path) for key, path, _ in cases()]
	for path in sorted(INSTR.glob("*.obn")):
		out.append((f"instr__{path.stem}", path))
	return out


def instrument_case(path: Path) -> str:
	sys.path.insert(0, str(ROOT))
	from oberon_verifier.errors import VerifierError
	from oberon_verifier.instrument import instrument_source

	try:
		return instrument_source(path.read_text(encoding="utf-8"))
	except VerifierError as exc:
		where = f"{exc.line}:{exc.col}: " if exc.line else ""
		return f"{where}error: {exc.message}\n"


def instrument_main(check: bool, only: list[str]) -> int:
	INSTR_GOLDEN.mkdir(parents=True, exist_ok=True)
	bad = 0
	for key, path in instrument_cases():
		if only and key not in only:
			continue
		got = instrument_case(path)
		target = INSTR_GOLDEN / f"{key}.txt"
		if check:
			if not target.exists() or target.read_text(encoding="utf-8") != got:
				print(f"DIFF {key}")
				bad += 1
			else:
				print(f"ok   {key}")
		else:
			target.write_text(got, encoding="utf-8", newline="\n")
			print(f"wrote {target.relative_to(ROOT)}")
	return 1 if bad else 0


SAFETY_GOLDEN = GOLDEN / "safety"
SAFETY = ROOT / "tests" / "safety"
CONFIRM = re.compile(r"^       (CONFIRMED|NOT REPRODUCED|DRIVER FAILED): ")
# (key, source, extra flags); a source outside the repository is optional
SAFETY_EXTRA: list[tuple[str, Path, list[str]]] = []


def safety_cases() -> list[tuple[str, Path, list[str]]]:
	out = []
	for path in sorted(list(SAFETY.glob("*.obn")) + list(SAFETY.glob("*.Mod"))):
		out.append((f"safety__{path.stem}", path, ["--safety", "--show-proved"]))
	for key, path, flags in SAFETY_EXTRA:
		if path.exists():
			out.append((key, path, ["--safety", "--show-proved"] + flags))
	return out


def parse_safety(text: str, rel: str, flags: list[str], code: int) -> dict:
	"""Findings of a verify --safety text report (Python or CP)."""
	proc = None
	findings = []
	for line in text.splitlines():
		m = LINE.match(line)
		if m:
			findings.append({
				"proc": proc, "status": STATUS[m.group(1)], "line": int(m.group(3)),
				"col": int(m.group(4)), "label": m.group(5), "confirm": None,
			})
			continue
		m = CONFIRM.match(line)
		if m and findings:
			findings[-1]["confirm"] = m.group(1)
		elif HEADER.match(line) and not line.startswith("  " + "SKIPPED"):
			proc = line[2:]
	return {"file": rel, "flags": flags, "exit": code, "obligations": findings,
		"total": next((l for l in text.splitlines() if l.startswith("Total: ")), None),
		"skipped": [l[len("  SKIPPED "):] for l in text.splitlines() if l.startswith("  SKIPPED ")]}


def safety_case(path: Path, flags: list[str], z3: str | None = None) -> dict:
	sys.path.insert(0, str(ROOT))
	from oberon_verifier.cli import main

	rel = path.relative_to(ROOT).as_posix() if path.is_relative_to(ROOT) else path.name
	z3 = pinned_z3(z3)
	argv = list(flags) + ([f"--z3={z3}"] if z3 else []) + [str(path)]
	out, err = io.StringIO(), io.StringIO()
	with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
		code = main(argv)
	return parse_safety(out.getvalue(), rel, flags, code)


def safety_main(check: bool, only: list[str], z3: str | None) -> int:
	SAFETY_GOLDEN.mkdir(parents=True, exist_ok=True)
	bad = 0
	for key, path, flags in safety_cases():
		if only and key not in only:
			continue
		got = safety_case(path, flags, z3)
		target = SAFETY_GOLDEN / f"{key}.json"
		if check:
			if not target.exists() or not match(json.loads(target.read_text(encoding="utf-8")), got):
				print(f"DIFF {key}")
				bad += 1
			else:
				print(f"ok   {key}")
		else:
			if target.exists():
				got = keep_loose(json.loads(target.read_text(encoding="utf-8")), got)
			target.write_text(json.dumps(got, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
			print(f"wrote {target.relative_to(ROOT)} ({len(got['obligations'])} findings, exit {got['exit']})")
	return 1 if bad else 0


BITVEC_GOLDEN = GOLDEN / "bitvec"
BITVEC_SKIP = {"examples__owned_ring"}
PROOF_GOLDEN = GOLDEN / "proof"
PROOF_CASES = [
	"examples__binary_search_spec", "rattle__first_zero", "rattle__first_zero_bad", "rattle__inflate", "rattle__inflate_bad",
]
CERTIFY_GOLDEN = GOLDEN / "certify"
CERTIFY_CASES = [
	"examples__arrays", "examples__bad", "examples__binary_search_spec", "examples__bounded_buffer",
	"examples__control_flow", "examples__loop", "examples__ring_invariant", "examples__system_memory",
	"pure__bounded_buffer", "rattle__first_zero",
]


def bitvec_cases() -> list[tuple[str, Path, list[str]]]:
	return [(key, path, ["--bitvec"]) for key, path, flags in cases() if not flags and key not in BITVEC_SKIP]


def proof_matches(want: dict, got: dict) -> bool:
	"""golden_matches; a LOOSE cell (z3 time limit) also accepts any engine reason."""
	got = json.loads(json.dumps(got))
	for a, b in zip(want.get("obligations", []), got.get("obligations", [])):
		if a["status"] == LOOSE:
			b["engine"] = a["engine"]
	return golden_matches(want, got)


def engine_reason(reason) -> str | None:
	text = reason or ""
	return text if ("proof engine" in text or "proof fallback" in text) else None


def proof_case(path: Path, flags: list[str], z3: str | None = None) -> dict:
	"""Per-obligation verdicts and proof-pipeline reasons (verify_module as the CLI runs it)."""
	sys.path.insert(0, str(ROOT))
	from oberon_verifier.parser import parse_module
	from oberon_verifier.semantics import analyze_module
	from oberon_verifier.smt import SolverBackend
	from oberon_verifier.verifier import verify_module
	import warnings

	rel = path.relative_to(ROOT).as_posix()
	info = analyze_module(parse_module(path.read_text(encoding="utf-8")), str(path))
	solver = SolverBackend(z3_path=pinned_z3(z3), timeout_ms=10000)
	with warnings.catch_warnings():
		warnings.simplefilter("ignore")
		report = verify_module(info, solver=solver, timeout_ms=10000, check_overflow="--check-overflow" in flags)
	rows = []
	for proc_report in report.procedures:
		for r in proc_report.results:
			rows.append({"line": r.obligation.pos.line, "col": r.obligation.pos.col, "label": r.obligation.label,
				"status": r.status, "engine": engine_reason(r.reason)})
	return {"file": rel, "flags": flags, "obligations": rows}


def certify_case(path: Path, flags: list[str], z3: str | None = None) -> dict:
	sys.path.insert(0, str(ROOT))
	from oberon_verifier.cli import main

	rel = path.relative_to(ROOT).as_posix()
	z3 = pinned_z3(z3)
	argv = ["--certify"] + list(flags) + ([f"--z3={z3}"] if z3 else []) + [str(path)]
	out, err = io.StringIO(), io.StringIO()
	with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
		main(argv)
	summary = next((l for l in out.getvalue().splitlines() if l.startswith("certify: ") and "proved obligation" in l), None)
	return {"file": rel, "flags": flags, "summary": summary}


def m7_main(mode: str, check: bool, only: list[str], z3: str | None) -> int:
	"""--bitvec / --proof / --certify goldens (M7)."""
	if mode == "bitvec":
		target_dir, items, run = BITVEC_GOLDEN, bitvec_cases(), run_case
	elif mode == "proof":
		target_dir, items, run = PROOF_GOLDEN, [c for c in cases() if c[0] in PROOF_CASES], proof_case
	else:
		target_dir, items, run = CERTIFY_GOLDEN, [c for c in cases() if c[0] in CERTIFY_CASES], certify_case
	target_dir.mkdir(parents=True, exist_ok=True)
	bad = 0
	for key, path, flags in items:
		if only and key not in only:
			continue
		got = run(path, flags, z3)
		target = target_dir / f"{key}.json"
		match = proof_matches if mode == "proof" else golden_matches
		if check and mode == "proof" and target.exists() and not match(json.loads(target.read_text(encoding="utf-8")), got):
			got = run(path, flags, z3)  # z3 time limits inside the proof pipeline: one retry
		if check:
			if not target.exists() or not match(json.loads(target.read_text(encoding="utf-8")), got):
				print(f"DIFF {key}")
				bad += 1
			else:
				print(f"ok   {key}")
		else:
			if target.exists() and mode == "bitvec":
				got = keep_loose(json.loads(target.read_text(encoding="utf-8")), got)
			target.write_text(json.dumps(got, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
			print(f"wrote {target.relative_to(ROOT)}")
	return 1 if bad else 0


def run_case(path: Path, flags: list[str], z3: str | None = None) -> dict:
	sys.path.insert(0, str(ROOT))
	from oberon_verifier.cli import main

	rel = path.relative_to(ROOT).as_posix()
	z3 = pinned_z3(z3)
	argv = list(flags) + ([f"--z3={z3}"] if z3 else []) + [str(path)]
	out, err = io.StringIO(), io.StringIO()
	with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
		code = main(argv)
	proc = None
	obligations = []
	for line in out.getvalue().splitlines():
		m = LINE.match(line)
		if m:
			obligations.append({
				"proc": proc, "status": STATUS[m.group(1)],
				"line": int(m.group(3)), "col": int(m.group(4)), "label": m.group(5),
			})
		elif HEADER.match(line):
			proc = line[2:].removesuffix(": no verification conditions")
	errors = []
	for line in err.getvalue().splitlines():
		m = re.match(r"^.*?:(\d+):(\d+): error: ", line)
		if m:
			errors.append({"line": int(m.group(1)), "col": int(m.group(2))})
	return {"file": rel, "flags": flags, "exit": code, "obligations": obligations, "errors": errors}


def main() -> int:
	ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
	ap.add_argument("--check", action="store_true", help="compare instead of writing")
	ap.add_argument("--print", action="store_true", help="printer goldens (tests/golden/print)")
	ap.add_argument("--semantics", action="store_true", help="semantic dumps (tests/golden/semantics)")
	ap.add_argument("--smt", action="store_true", help="SMT-LIB query goldens (tests/golden/smt)")
	ap.add_argument("--instrument", action="store_true", help="instrumentation goldens (tests/golden/instrument)")
	ap.add_argument("--safety", action="store_true", help="safety-mode goldens (tests/golden/safety)")
	ap.add_argument("--bitvec", action="store_true", help="--bitvec verdict goldens (tests/golden/bitvec)")
	ap.add_argument("--proof", action="store_true", help="proof-engine goldens (tests/golden/proof)")
	ap.add_argument("--certify", action="store_true", help="certify summaries (tests/golden/certify)")
	ap.add_argument("--z3", default=None)
	ap.add_argument("only", nargs="*", help="golden keys to restrict to")
	args = ap.parse_args()
	if args.print:
		return print_main(args.check, args.only)
	if args.semantics:
		return sema_main(args.check, args.only)
	if args.smt:
		return smt_main(args.check, args.only)
	if args.instrument:
		return instrument_main(args.check, args.only)
	if args.safety:
		return safety_main(args.check, args.only, args.z3)
	for mode in ("bitvec", "proof", "certify"):
		if getattr(args, mode):
			return m7_main(mode, args.check, args.only, args.z3)
	GOLDEN.mkdir(parents=True, exist_ok=True)
	bad = 0
	for key, path, flags in cases():
		if args.only and key not in args.only:
			continue
		got = run_case(path, flags, args.z3)
		target = GOLDEN / f"{key}.json"
		text = json.dumps(got, indent=1, ensure_ascii=False) + "\n"
		if args.check:
			if not target.exists() or not match(json.loads(target.read_text(encoding="utf-8")), got):
				print(f"DIFF {key}")
				bad += 1
			else:
				print(f"ok   {key}")
		else:
			if target.exists():
				got = keep_loose(json.loads(target.read_text(encoding="utf-8")), got)
				text = json.dumps(got, indent=1, ensure_ascii=False) + "\n"
			target.write_text(text, encoding="utf-8")
			print(f"wrote {target.relative_to(ROOT)} ({len(got['obligations'])} obligations, exit {got['exit']})")
	return 1 if bad else 0


if __name__ == "__main__":
	raise SystemExit(main())
