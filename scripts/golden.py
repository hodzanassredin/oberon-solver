#!/usr/bin/env python3
"""Golden harness for the BlackBox port (docs/port/blackbox.md, section 6).

Records, for every example, the per-obligation verdicts of the Python
verifier (status + line + column + procedure + label) into
tests/golden/<dir>__<name>.json.  Later CP milestones are diffed against
these files: "identical" = same verdict per obligation and same lines.

  scripts/golden.py            # rewrite all goldens
  scripts/golden.py --check    # compare, exit 1 on difference
  scripts/golden.py --print [--check]   # printer goldens (milestone M2)

Modes per directory: examples/*.obn default, examples/pure/*.obn --pure,
examples/rattle/*.obn --check-overflow.  The data are parsed from the CLI
text report, which is the format the CP ObvCli has to reproduce.

Print mode writes tests/golden/print/<key>.txt: the output of
printer.module_to_source(parser.parse_module(source)) for every example,
and for every tests/parse_bad/<name>.obn (key bad__<name>) the error line
"L:C: error: message" (or "error: message" without a position), as the CLI
prints it without the file name.  TypeError of the printer (a construct it
does not print) is kept without the repr of the node.  CP: ObvCli.Print.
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
MODES = {"": [], "pure": ["--pure"], "rattle": ["--check-overflow"]}
STATUS = {"PASS": "proved", "FAIL": "failed", "UNKNOWN": "unknown"}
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


def run_case(path: Path, flags: list[str], z3: str | None = None) -> dict:
	sys.path.insert(0, str(ROOT))
	from oberon_verifier.cli import main

	rel = path.relative_to(ROOT).as_posix()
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
	ap.add_argument("--z3", default=None)
	ap.add_argument("only", nargs="*", help="golden keys to restrict to")
	args = ap.parse_args()
	if args.print:
		return print_main(args.check, args.only)
	GOLDEN.mkdir(parents=True, exist_ok=True)
	bad = 0
	for key, path, flags in cases():
		if args.only and key not in args.only:
			continue
		got = run_case(path, flags, args.z3)
		target = GOLDEN / f"{key}.json"
		text = json.dumps(got, indent=1, ensure_ascii=False) + "\n"
		if args.check:
			if not target.exists() or json.loads(target.read_text(encoding="utf-8")) != got:
				print(f"DIFF {key}")
				bad += 1
			else:
				print(f"ok   {key}")
		else:
			target.write_text(text, encoding="utf-8")
			print(f"wrote {target.relative_to(ROOT)} ({len(got['obligations'])} obligations, exit {got['exit']})")
	return 1 if bad else 0


if __name__ == "__main__":
	raise SystemExit(main())
