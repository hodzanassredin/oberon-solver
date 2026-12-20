"""Command-line interface for the Phase-3 proof subsystem."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from .errors import VerifierError
from .proof_agent import ExternalAgent
from .proof_engine import HandoffPacket, LemmaCache, ProofEngine
from .proof_json import count_proof_nodes, proof_to_dict


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="python3 -m oberon_verifier.proof_cli",
        description=(
            "Verify a Phase-3 handoff packet with the classifier, "
            "agent, SMT oracle and structural proof kernel."
        ),
    )
    parser.add_argument("packet", help="handoff packet JSON")
    parser.add_argument("--cache", default=None, help="lemma/proof cache JSON file")
    parser.add_argument("--z3", default=None, help="path to the Z3 executable")
    parser.add_argument("--timeout-ms", type=int, default=10000)
    parser.add_argument("--max-attempts", type=int, default=2)
    parser.add_argument("--max-proof-nodes", type=int, default=5000)
    parser.add_argument("--agent-cmd", default=None, help="external agent command")
    parser.add_argument(
        "--agent-timeout-ms",
        type=int,
        default=60000,
        help="timeout per external agent invocation in milliseconds (default: 60000)",
    )
    parser.add_argument("--proof-out", default=None, help="write proof term JSON here")
    parser.add_argument("--show-proof", action="store_true")
    parser.add_argument("--json", action="store_true", dest="as_json")
    args = parser.parse_args(argv)

    try:
        raw = Path(args.packet).read_text(encoding="utf-8")
        packet = HandoffPacket.from_dict(json.loads(raw))
        packet.validate()
        cache = LemmaCache(args.cache) if args.cache else None
        if args.agent_cmd:
            if args.agent_timeout_ms <= 0:
                raise ValueError("--agent-timeout-ms must be positive")
            agent = ExternalAgent(
                args.agent_cmd,
                timeout_s=args.agent_timeout_ms / 1000.0,
            )
        else:
            agent = None
        engine = ProofEngine(
            cache=cache,
            agent=agent,
            timeout_ms=args.timeout_ms,
            max_attempts=args.max_attempts,
            max_proof_nodes=args.max_proof_nodes,
            z3_path=args.z3,
            agent_timeout_s=args.agent_timeout_ms / 1000.0,
        )
        outcome = engine.prove(packet)
    except (OSError, json.JSONDecodeError, ValueError, VerifierError, RuntimeError) as exc:
        print(f"{args.packet}: error: {exc}", file=sys.stderr)
        return 2

    if args.proof_out and outcome.proof is not None:
        Path(args.proof_out).write_text(
            json.dumps(proof_to_dict(outcome.proof), ensure_ascii=False, indent=2) + "\n",
            encoding="utf-8",
        )

    if args.as_json:
        data = {
            "status": outcome.status,
            "method": outcome.method,
            "attempts": outcome.attempts,
            "cached": outcome.cached,
            "message": outcome.message,
            "classification": (
                {"method": outcome.classification.method, "reason": outcome.classification.reason}
                if outcome.classification
                else None
            ),
            "smt_checks": outcome.smt_checks,
            "proof_nodes": count_proof_nodes(outcome.proof) if outcome.proof is not None else 0,
        }
        if args.show_proof and outcome.proof is not None:
            data["proof"] = proof_to_dict(outcome.proof)
        print(json.dumps(data, ensure_ascii=False, indent=2))
    else:
        name = packet.metadata.get("name", Path(args.packet).stem)
        print(f"Packet: {name}")
        if outcome.classification:
            print(
                f"Classification: {outcome.classification.method} "
                f"({outcome.classification.reason})"
            )
        print(f"Result: {outcome.status.upper()} by {outcome.method}")
        print(f"Attempts: {outcome.attempts}")
        print(f"Oracle SMT checks: {outcome.smt_checks}")
        if outcome.proof is not None:
            print(f"Proof nodes: {count_proof_nodes(outcome.proof)}")
        if outcome.message:
            print(f"Message: {outcome.message}")
        if args.show_proof and outcome.proof is not None:
            print(json.dumps(proof_to_dict(outcome.proof), ensure_ascii=False, indent=2))

    return 0 if outcome.status == "proved" else 1


if __name__ == "__main__":
    raise SystemExit(main())
