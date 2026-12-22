"""Command-line interface for the Oberon-07 verifier prototype."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path
from typing import Optional

from .errors import VerifierError
from .parser import load_annotation_layer, parse_module
from .proof_agent import ExternalAgent
from .semantics import analyze_module
from .smt import SolverBackend
from .verifier import ModuleReport, ObligationResult, verify_module


def _format_model(result: ObligationResult, max_bindings: int = 30) -> list[str]:
    lines: list[str] = []
    bindings = result.model
    if not bindings:
        lines.append("       (no model)")
        return lines
    for binding in bindings[:max_bindings]:
        name = binding.origin or binding.name
        value = binding.value
        if len(value) > 160:
            value = value[:157] + "..."
        lines.append(f"       {name} = {value}")
    if len(bindings) > max_bindings:
        lines.append(f"       ... and {len(bindings) - max_bindings} more binding(s)")
    return lines


def _print_report(report: ModuleReport, filename: str, out, quiet: bool = False) -> None:
    print(f"Verifying {filename} ({report.module.name})", file=out)
    total = 0
    for proc_report in report.procedures:
        if proc_report.is_module_body:
            header = "  module body"
        else:
            header = f"  {proc_report.name}"
        if not proc_report.results:
            print(f"{header}: no verification conditions", file=out)
            continue
        print(header, file=out)
        for result in proc_report.results:
            total += 1
            ob = result.obligation
            status = {"proved": "PASS", "failed": "FAIL", "unknown": "UNKNOWN"}[result.status]
            loc = f"{filename}:{ob.pos.line}:{ob.pos.col}"
            print(f"    {status:<7} {loc}  {ob.label}", file=out)
            if result.status == "failed":
                for line in _format_model(result):
                    print(line, file=out)
            elif result.status == "unknown":
                print(f"       reason: {result.reason or 'unknown'}", file=out)
    for note in report.notes:
        print(f"  note: {note}", file=out)
    for warning in report.warnings:
        print(f"  warning: {warning}", file=out)
    counts = report.result_count()
    print(
        f"  {total} obligation(s): {counts['proved']} proved, "
        f"{counts['failed']} failed, {counts['unknown']} unknown",
        file=out,
    )
    print("", file=out)


def _print_skipped(report: ModuleReport, filename: str, out) -> None:
    for name, reason in report.skipped:
        print(f"  SKIPPED {name}: {reason}", file=out)
    for note in getattr(report.module, "stub_notes", []):
        print(f"  note: {note}", file=out)
    if report.skipped:
        print(f"  {len(report.skipped)} procedure(s) skipped (unsupported constructs)", file=out)
        print("", file=out)


def _parse_with_layers(source: str, layers: list[str]):
    module = parse_module(source)
    for layer in layers:
        module.annotations.extend(load_annotation_layer(layer, module.name))
    return module


def _pure_notes(info) -> list[str]:
    notes: list[str] = []
    for tname, pname in info.invariant_links:
        notes.append(f"pure: type {tname} has invariant procedure {pname} (naming convention)")
    for c in info.clauses:
        if c.role == "check":
            notes.append(f"pure: {c.proc} line {c.line}: ASSERT({c.text}) stays a local check ({c.reason})")
        else:
            notes.append(f"pure: {c.proc} line {c.line}: {c.role}: {c.text}")
    for loop in info.loops:
        where = f"{loop.proc} line {loop.stmt.pos.line}"
        if loop.chosen is not None:
            notes.append(f"pure: {where}: decreases {loop.chosen} (inferred, proved)")
        else:
            notes.append(f"pure: {where}: no ranking function proved; termination UNKNOWN")
    return notes


def main(argv: Optional[list[str]] = None) -> int:
    parser = argparse.ArgumentParser(
        prog="oberon-verifier",
        description=(
            "Prototype verifier for an Oberon-07 subset "
            "(contracts, type invariants, SYSTEM, BitVec, proof handoff)."
        ),
    )
    parser.add_argument("files", nargs="+", help="Oberon-07 source file(s) to verify")
    parser.add_argument("--z3", dest="z3", default=None, help="path to the Z3 executable")
    parser.add_argument(
        "--timeout-ms",
        dest="timeout_ms",
        type=int,
        default=10000,
        help="Z3 timeout per obligation in milliseconds (default: 10000)",
    )
    parser.add_argument(
        "--bitvec",
        dest="bitvec_width",
        nargs="?",
        const=32,
        type=int,
        default=None,
        metavar="WIDTH",
        help="model INTEGER as signed WIDTH-bit bitvectors (default width 32)",
    )
    parser.add_argument(
        "--agent-cmd",
        dest="agent_cmd",
        default=None,
        help=(
            "external proof-agent command for quantifier/UNKNOWN handoff "
            "(same protocol as proof_cli --agent-cmd)"
        ),
    )
    parser.add_argument(
        "--agent-timeout-ms",
        dest="agent_timeout_ms",
        type=int,
        default=60000,
        help="timeout per external agent invocation in milliseconds (default: 60000)",
    )
    parser.add_argument("--quiet", action="store_true", help="only print failures and the final summary")
    parser.add_argument(
        "--safety",
        action="store_true",
        help=(
            "safety mode, no annotations needed: check array bounds, 32-bit INTEGER "
            "overflow, division by zero, CHR range, ASSERT, CASE and loop termination "
            "with unconstrained parameters; counterexamples are confirmed with OBNC"
        ),
    )
    parser.add_argument(
        "--check-overflow",
        dest="check_overflow",
        action="store_true",
        help=(
            "contract mode: INTEGER is 32-bit; every +, -, *, unary minus, ABS and LSL "
            "must stay within the 32-bit range (extra 'overflow' obligations)"
        ),
    )
    parser.add_argument(
        "--unroll",
        type=int,
        default=3,
        metavar="N",
        help="safety mode: loop iterations executed exactly before abstraction (default: 3)",
    )
    parser.add_argument(
        "--no-confirm",
        dest="confirm",
        action="store_false",
        help="safety mode: do not build and run OBNC drivers for counterexamples",
    )
    parser.add_argument(
        "--keep-drivers",
        action="store_true",
        help="safety mode: keep the temporary directory with the generated drivers",
    )
    parser.add_argument(
        "--assume-terminated-strings",
        action="store_true",
        help="safety mode: assume every ARRAY OF CHAR parameter contains a 0X",
    )
    parser.add_argument(
        "--stubs",
        action="append",
        default=[],
        metavar="DIR",
        help=(
            "directory with interfaces of imported modules (M.def, or M.obn/M.Mod whose "
            "exported declarations and procedure headings are used; contracts optional); "
            "may be repeated"
        ),
    )
    parser.add_argument(
        "--certify",
        action="store_true",
        help=(
            "re-check every PROVED obligation with cvc5 and an Alethe proof, checked by "
            "carcara when installed (TCB reduction; never changes a verdict)"
        ),
    )
    parser.add_argument(
        "--certify-out",
        default=None,
        metavar="DIR",
        help="with --certify: keep the SMT problems and Alethe proofs in DIR",
    )
    parser.add_argument(
        "--annotations",
        action="append",
        default=[],
        metavar="PATH",
        help=(
            "annotation layer kept outside the source: a file, or a directory with "
            "<Module>.ann, holding '(*@ module invariant: P *)' and '(*@ global invariant: P *)' "
            "blocks; may be repeated"
        ),
    )
    parser.add_argument(
        "--keep-going",
        action="store_true",
        help="skip procedures that use unsupported constructs instead of rejecting the module",
    )
    parser.add_argument(
        "--show-proved",
        action="store_true",
        help="safety mode: also list the checks that are proved",
    )
    parser.add_argument(
        "--pure",
        action="store_true",
        help=(
            "pure Oberon-07: no (*@ *) annotations; contracts come from code by "
            "convention (leading ASSERTs = requires, trailing = ensures, local "
            "snapshots = old, <T>Inv procedures = type invariants, inferred decreases)"
        ),
    )
    args = parser.parse_args(argv)
    if args.pure and (args.safety or args.annotations):
        parser.error("--pure cannot be combined with --safety or --annotations")
    if args.safety and args.bitvec_width is not None:
        parser.error("--safety models 32-bit INTEGER itself and cannot be combined with --bitvec")
    if args.check_overflow and args.bitvec_width is not None:
        parser.error("--check-overflow works on mathematical integers; do not combine it with --bitvec")
    if args.unroll < 0:
        parser.error("--unroll must be non-negative")

    overall_ok = True
    had_error = False
    overall_counts = {"proved": 0, "failed": 0, "unknown": 0}
    if args.agent_timeout_ms <= 0:
        parser.error("--agent-timeout-ms must be positive")
    if args.bitvec_width is not None:
        print(
            "warning: proof pipeline disabled in --bitvec mode",
            file=sys.stderr,
        )
    agent = (
        ExternalAgent(
            args.agent_cmd,
            timeout_s=args.agent_timeout_ms / 1000.0,
        )
        if args.agent_cmd
        else None
    )

    try:
        solver = SolverBackend(
            z3_path=args.z3,
            timeout_ms=args.timeout_ms,
            bitvec_width=args.bitvec_width,
        )
    except VerifierError as exc:
        print(f"error: {exc.message}", file=sys.stderr)
        return 2

    certifier = None
    if args.certify:
        from .certify import Certifier

        try:
            certifier = Certifier(timeout_ms=args.timeout_ms, out_dir=args.certify_out)
        except FileNotFoundError as exc:
            print(f"error: --certify: {exc}", file=sys.stderr)
            return 2
        if certifier.carcara is None:
            print("warning: carcara not found; cvc5 proofs are reported as unchecked", file=sys.stderr)

    for filename in args.files:
        path = Path(filename)
        try:
            source = path.read_text(encoding="utf-8")
        except OSError as exc:
            print(f"{filename}: error: cannot read file: {exc}", file=sys.stderr)
            had_error = True
            overall_ok = False
            continue
        if args.safety:
            try:
                module = _parse_with_layers(source, args.annotations)
                info = analyze_module(
                    module,
                    filename,
                    stub_dirs=args.stubs,
                    lenient=args.keep_going,
                    asserts_make_helpers=False,
                )
                report = verify_module(
                    info,
                    solver=solver,
                    timeout_ms=args.timeout_ms,
                    safety=True,
                    unroll=args.unroll,
                    assume_terminated_strings=args.assume_terminated_strings,
                    keep_going=args.keep_going,
                )
                from .safety import analyse_findings, print_safety_report

                findings = analyse_findings(
                    report,
                    solver,
                    source=source,
                    confirm=args.confirm,
                    keep_dir=args.keep_drivers,
                )
            except VerifierError as exc:
                if exc.line:
                    print(f"{filename}:{exc.line}:{exc.col}: error: {exc.message}", file=sys.stderr)
                else:
                    print(f"{filename}: error: {exc.message}", file=sys.stderr)
                had_error = True
                overall_ok = False
                continue
            counts = print_safety_report(findings, report, filename, sys.stdout, show_proved=args.show_proved)
            _print_skipped(report, filename, sys.stdout)
            if certifier is not None:
                certifier.certify_report(report)
            for key in overall_counts:
                overall_counts[key] += counts[key]
            if counts["failed"] or counts["unknown"]:
                overall_ok = False
            continue
        try:
            if args.pure:
                from .pure import verify_pure

                report, pure_info = verify_pure(
                    source,
                    filename,
                    analyze_kwargs={"stub_dirs": args.stubs, "lenient": args.keep_going},
                    verify_kwargs={
                        "solver": solver,
                        "timeout_ms": args.timeout_ms,
                        "agent": agent,
                        "agent_timeout_ms": args.agent_timeout_ms,
                        "check_overflow": args.check_overflow,
                        "keep_going": args.keep_going,
                    },
                )
                for note in _pure_notes(pure_info):
                    report.notes.append(note)
            else:
                module = _parse_with_layers(source, args.annotations)
                info = analyze_module(module, filename, stub_dirs=args.stubs, lenient=args.keep_going)
                report = verify_module(
                    info,
                    solver=solver,
                    timeout_ms=args.timeout_ms,
                    agent=agent,
                    agent_timeout_ms=args.agent_timeout_ms,
                    check_overflow=args.check_overflow,
                    keep_going=args.keep_going,
                )
        except VerifierError as exc:
            if exc.line:
                print(f"{filename}:{exc.line}:{exc.col}: error: {exc.message}", file=sys.stderr)
            else:
                print(f"{filename}: error: {exc.message}", file=sys.stderr)
            had_error = True
            overall_ok = False
            continue

        if args.quiet:
            for proc_report in report.procedures:
                for result in proc_report.results:
                    if result.status != "proved":
                        print(
                            f"{filename}:{result.obligation.pos.line}:{result.obligation.pos.col}: "
                            f"{result.status}: {result.obligation.proc_name} {result.obligation.label}",
                            file=sys.stderr,
                        )
            for warning in report.warnings:
                print(f"{filename}: warning: {warning}", file=sys.stderr)
            counts = report.result_count()
            print(
                f"{filename}: {counts['proved']} proved, {counts['failed']} failed, {counts['unknown']} unknown",
                file=sys.stdout,
            )
        else:
            _print_report(report, filename, sys.stdout)
        _print_skipped(report, filename, sys.stdout)
        if certifier is not None:
            certifier.certify_report(report, bitvec_width=args.bitvec_width)
        counts = report.result_count()
        for key in overall_counts:
            overall_counts[key] += counts[key]
        if counts["failed"] or counts["unknown"]:
            overall_ok = False

    print(
        f"Total: {overall_counts['proved']} proved, {overall_counts['failed']} failed, "
        f"{overall_counts['unknown']} unknown",
        file=sys.stdout,
    )
    if certifier is not None:
        print(certifier.stats.summary(), file=sys.stdout)
        if args.certify_out:
            print(f"certify: problems and proofs in {args.certify_out}", file=sys.stdout)
        certifier.close()
    if had_error:
        return 2
    return 0 if overall_ok else 1


if __name__ == "__main__":  # pragma: no cover
    raise SystemExit(main())
