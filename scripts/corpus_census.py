#!/usr/bin/env python3
"""Language-coverage census: which procedures of a corpus the verifier accepts.

Unlike a token-level feature count, this runs the real front end and the
safety-mode symbolic execution (no Z3) on every procedure: a procedure is
*analysable* when its module parses, its declarations resolve and building
its safety obligations raises no "unsupported" error.  Imports are resolved
from --stubs directories (bodies skipped); calls of imported procedures
without a contract are havoc abstractions.

Sources are only read.  Usage:
  python3 -I scripts/corpus_census.py [--stubs DIR ...] [--stub-tree DIR] [--json OUT] FILE...

--stub-tree corpus_layer/stubs adds, per file, the handwritten interfaces of
its corpus (a subdirectory named like a component of the file's path).
"""

from __future__ import annotations

import argparse
import collections
import json
import re
import signal
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from oberon_verifier.errors import VerifierError  # noqa: E402
from oberon_verifier.parser import parse_module  # noqa: E402
from oberon_verifier.semantics import analyze_module  # noqa: E402
from oberon_verifier.smt import SMTBuilder  # noqa: E402
from oberon_verifier.stubs import StubLoader  # noqa: E402
from oberon_verifier.verifier import ProcedureVerifier  # noqa: E402


def _lines(proc_pos_line: int, source_lines: list[str], name: str) -> int:
    end = re.compile(rf"^\s*END\s+{re.escape(name.split('.')[-1])}\s*;")
    for k in range(proc_pos_line - 1, len(source_lines)):
        if end.match(source_lines[k]):
            return k - proc_pos_line + 2
    return 1


def census(path: Path, loader: StubLoader) -> dict:
    source = path.read_text(encoding="latin-1").replace("\r", "\n")
    lines = source.split("\n")
    out = {"module": path.name, "path": str(path), "procs": [], "error": None}
    try:
        module = parse_module(source)
    except VerifierError as exc:
        out["error"] = f"parse: {exc.message}"
        return out
    if module.is_definition:
        out["error"] = "DEFINITION (interface only, not counted)"
        return out
    top = {pd.name: pd for pd in module.procs}
    try:
        info = analyze_module(module, path.name, stub_loader=loader, lenient=True, asserts_make_helpers=False)
    except VerifierError as exc:
        out["error"] = f"module: {exc.message}"
        for pd in module.procs:
            out["procs"].append(
                {"name": pd.name, "lines": _lines(pd.pos.line, lines, pd.name), "ok": False, "reason": out["error"]}
            )
        return out
    for name, pd in top.items():
        nlines = _lines(pd.pos.line, lines, name)
        if name in info.unsupported:
            out["procs"].append({"name": name, "lines": nlines, "ok": False, "reason": info.unsupported[name]})
            continue
        nested_bad = [n for n in info.unsupported if n.startswith(name + ".")]
        if nested_bad:
            out["procs"].append(
                {"name": name, "lines": nlines, "ok": False, "reason": f"nested {nested_bad[0]}: {info.unsupported[nested_bad[0]]}"}
            )
            continue
        proc = info.procs.get(name)
        if proc is None:
            out["procs"].append({"name": name, "lines": nlines, "ok": False, "reason": "not analysed"})
            continue
        signal.alarm(PROC_SECONDS)
        try:
            ProcedureVerifier(info, proc, SMTBuilder(), safety=True).verify()
            out["procs"].append({"name": name, "lines": nlines, "ok": True, "reason": ""})
        except TimeoutError:
            out["procs"].append({"name": name, "lines": nlines, "ok": False,
                                 "reason": f"symbolic execution exceeded {PROC_SECONDS}s"})
        except VerifierError as exc:
            out["procs"].append({"name": name, "lines": nlines, "ok": False, "reason": exc.message})
        except RecursionError:
            out["procs"].append({"name": name, "lines": nlines, "ok": False, "reason": "recursion limit"})
        finally:
            signal.alarm(0)
    return out


PROC_SECONDS = 20


def _alarm(signum, frame):
    raise TimeoutError()


def normalise(reason: str) -> str:
    reason = re.sub(r"'[^']*'", "'X'", reason)
    reason = re.sub(r"\b[A-Z][A-Za-z0-9]*(\.[A-Za-z0-9]+)+\b", "M.X", reason)
    reason = re.sub(r"\d+", "N", reason)
    return reason[:110]


def stub_tree_dirs(tree: str, source: Path) -> list[str]:
    """Interface directories of a stub tree that apply to *source*: a
    subdirectory is used when its name is a component of the source path
    (``stubs/po`` for Project Oberon sources, ``stubs/oberonc`` for
    oberonc), so that same-named modules of different corpora (Files,
    Input) do not shadow each other."""
    root = Path(tree)
    parts = set(source.resolve().parts)
    return [str(d) for d in sorted(root.iterdir()) if d.is_dir() and d.name in parts]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--stubs", action="append", default=[])
    ap.add_argument("--stub-tree", action="append", default=[],
                    help="directory of per-corpus stub directories (see stub_tree_dirs)")
    ap.add_argument("--json")
    ap.add_argument("files", nargs="+")
    args = ap.parse_args()
    sys.setrecursionlimit(10000)
    results = []
    signal.signal(signal.SIGALRM, _alarm)
    for f in args.files:
        print(f"... {f}", file=sys.stderr, flush=True)
        loader = StubLoader(args.stubs + [d for t in args.stub_tree for d in stub_tree_dirs(t, Path(f))] + [str(Path(f).parent)])
        results.append(census(Path(f), loader))
    procs = [p for r in results for p in r["procs"]]
    ok = [p for p in procs if p["ok"]]
    tot_lines = sum(p["lines"] for p in procs) or 1
    ok_lines = sum(p["lines"] for p in ok)
    print(f"modules={len(results)} procs={len(procs)} analysable={len(ok)} "
          f"({100 * len(ok) / max(1, len(procs)):.1f}%) lines={tot_lines} analysable_lines={ok_lines} "
          f"({100 * ok_lines / tot_lines:.1f}%)")
    print("\nper module (analysable/procs):")
    for r in results:
        n = len(r["procs"])
        k = sum(1 for p in r["procs"] if p["ok"])
        extra = f"  [{r['error']}]" if r["error"] else ""
        print(f"  {r['path']}: {k}/{n}{extra}")
    print("\nblockers (first error per procedure):")
    counter = collections.Counter(normalise(p["reason"]) for p in procs if not p["ok"])
    for reason, count in counter.most_common(40):
        print(f"  {count:4d}  {reason}")
    if args.json:
        Path(args.json).write_text(json.dumps(results, indent=1), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
