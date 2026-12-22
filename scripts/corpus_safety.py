#!/usr/bin/env python3
"""Safety run over a corpus module, one procedure at a time.

Each top-level procedure (and the module body) is verified in safety mode
with its own time limit, so one slow procedure does not hide the others.
Counterexamples are not replayed (the corpus modules import their own
libraries, so an OBNC driver cannot be built); findings are classified by
reading the code.  Sources are only read.

  python3 -I scripts/corpus_safety.py [--stubs DIR] [--stub-tree DIR]
          [--annotations PATH] [--seconds N] [--timeout-ms MS] FILE

--stub-tree corpus_layer/stubs adds the handwritten interfaces of the
corpus the file belongs to (corpus_layer/stubs/po, .../oberonc).
"""

from __future__ import annotations

import argparse
import collections
import signal
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from oberon_verifier.errors import VerifierError  # noqa: E402
from oberon_verifier.parser import load_annotation_layer, parse_module  # noqa: E402
from oberon_verifier.safety import collect_findings  # noqa: E402
from oberon_verifier.semantics import analyze_module  # noqa: E402
from oberon_verifier.smt import SolverBackend  # noqa: E402
from oberon_verifier.stubs import StubLoader  # noqa: E402
from oberon_verifier.verifier import verify_module  # noqa: E402


def _alarm(signum, frame):
    raise TimeoutError()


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
    ap.add_argument("--annotations", action="append", default=[])
    ap.add_argument("--seconds", type=int, default=90)
    ap.add_argument("--timeout-ms", type=int, default=10000)
    ap.add_argument("--procs", default=None, help="comma-separated subset")
    ap.add_argument("--reasons", action="store_true", help="print the reason of each UNKNOWN")
    ap.add_argument("file")
    args = ap.parse_args()
    sys.setrecursionlimit(10000)
    signal.signal(signal.SIGALRM, _alarm)
    path = Path(args.file)
    source = path.read_text(encoding="latin-1").replace("\r", "\n")
    module = parse_module(source)
    for layer in args.annotations:
        module.annotations.extend(load_annotation_layer(layer, module.name))
    loader = StubLoader(args.stubs + [d for t in args.stub_tree for d in stub_tree_dirs(t, path)] + [str(path.parent)])
    info = analyze_module(module, path.name, stub_loader=loader, lenient=True, asserts_make_helpers=False)
    solver = SolverBackend(timeout_ms=args.timeout_ms)
    names = list(info.proc_order) + (["<module>"] if info.module_body.body or info.object_invariants else [])
    if args.procs:
        wanted = set(args.procs.split(","))
        names = [n for n in names if n in wanted]
    totals = collections.Counter()
    analysed, timeouts = 0, []
    skipped = dict(info.unsupported)
    for name in names:
        proc = info.procs.get(name)
        if proc is not None and proc.parent is not None:
            continue
        signal.alarm(args.seconds)
        try:
            report = verify_module(info, solver=solver, safety=True, keep_going=True, only={name})
        except TimeoutError:
            timeouts.append(name)
            continue
        except (VerifierError, RecursionError) as exc:
            skipped[name] = getattr(exc, "message", str(exc))
            continue
        finally:
            signal.alarm(0)
        for sname, msg in report.skipped:
            if sname == name:
                skipped[name] = msg
        if not report.procedures:
            continue
        analysed += 1
        for f in collect_findings(report):
            totals[f.status] += 1
            if f.status == "failed":
                print(f"FAIL {f.proc_report.name} line {f.line} {f.kind}: {f.label}", flush=True)
            elif f.status == "unknown":
                print(f"UNKNOWN {f.proc_report.name} line {f.line} {f.kind}: {f.label}", flush=True)
                if args.reasons:
                    print(f"    reason: {(f.reason or f.result.reason or '')[:300]}", flush=True)
    print(f"analysed procs: {analysed} skipped: {len(skipped)} timeouts: {timeouts}")
    for sname, msg in sorted(skipped.items()):
        print(f"  skipped {sname}: {msg[:120]}")
    print(f"totals: proved={totals['proved']} failed={totals['failed']} unknown={totals['unknown']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
