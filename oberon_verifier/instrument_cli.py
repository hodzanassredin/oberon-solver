"""CLI for the runtime-ASSERT instrumentation preprocessor."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

from .errors import VerifierError
from .instrument import instrument_source


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="python3 -m oberon_verifier.instrument_cli",
        description=(
            "Instrument Oberon contract annotations with runtime ASSERTs "
            "(ASSERT(cond) (*@ requires #i *) at entry, ASSERT(cond) (*@ ensures #i *) at exit)."
        ),
    )
    parser.add_argument("input", help="Oberon source file with annotations")
    parser.add_argument(
        "-o",
        "--output",
        default=None,
        help="write instrumented source here (default: standard output)",
    )
    args = parser.parse_args(argv)
    try:
        source = Path(args.input).read_text(encoding="utf-8")
        output = instrument_source(source, args.input)
    except (OSError, VerifierError) as exc:
        if isinstance(exc, VerifierError) and exc.line:
            print(
                f"{args.input}:{exc.line}:{exc.col}: error: {exc.message}",
                file=sys.stderr,
            )
        else:
            print(f"{args.input}: error: {exc}", file=sys.stderr)
        return 2
    if args.output:
        Path(args.output).write_text(output, encoding="utf-8")
    else:
        sys.stdout.write(output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
