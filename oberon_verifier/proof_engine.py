"""Handoff packets, goal classification, lemma cache and the proof loop."""

from __future__ import annotations

import hashlib
import json
from dataclasses import dataclass, field, replace
from pathlib import Path
from typing import Optional

from .fol import (
    Definition,
    Expr,
    canonical_json,
    contains_quantifier,
    definition_from_dict,
    definition_to_dict,
    expr_from_dict,
    expr_to_dict,
    formula_key,
    free_vars,
    typecheck_formula,
    unfold,
    validate_definitions,
)
from .proof_json import count_proof_nodes, proof_from_dict, proof_to_dict
from .proof_kernel import KernelError, KernelResult, ProofKernel
from .proof_oracle import (
    Certification,
    OracleError,
    ProofCertifier,
    Smt,
    SmtOracle,
)


# ---------------------------------------------------------------------------
# Handoff packet
# ---------------------------------------------------------------------------


@dataclass
class HandoffPacket:
    """Everything an agent/kernel needs in order to prove one goal.

    *definitions* are formal, not just names.  The agent may not add axioms;
    it can only use these definitions and the formulas in assumptions,
    lemmas and axioms.
    """

    goal: Expr
    definitions: list[Definition] = field(default_factory=list)
    variables: dict[str, str] = field(default_factory=dict)
    assumptions: dict[str, Expr] = field(default_factory=dict)
    lemmas: dict[str, Expr] = field(default_factory=dict)
    axioms: dict[str, Expr] = field(default_factory=dict)
    constraints: dict = field(default_factory=dict)
    metadata: dict = field(default_factory=dict)
    version: int = 1

    def all_named_formulas(self) -> dict[str, Expr]:
        combined: dict[str, Expr] = {}
        for group_name, group in (
            ("assumption", self.assumptions),
            ("lemma", self.lemmas),
            ("axiom", self.axioms),
        ):
            for name, formula in group.items():
                if name in combined:
                    raise ValueError(
                        f"duplicate {group_name} name {name!r}; "
                        "assumption/lemma/axiom names share one namespace"
                    )
                combined[name] = formula
        return combined

    def validate(self) -> dict[str, Definition]:
        for name, sort in self.variables.items():
            if not name:
                raise ValueError("empty variable name")
            if sort not in {"Int", "Bool", "ArrayIntInt"}:
                raise ValueError(f"variable {name!r} has unsupported sort {sort!r}")
        definitions = validate_definitions(self.definitions)
        formulas = self.all_named_formulas()
        for name, formula in formulas.items():
            normalized = unfold(formula, definitions)
            typecheck_formula(normalized, self.variables)
        normalized_goal = unfold(self.goal, definitions)
        typecheck_formula(normalized_goal, self.variables)
        return definitions

    def normalized_goal(self, definitions: Optional[dict[str, Definition]] = None) -> Expr:
        defs = definitions if definitions is not None else validate_definitions(self.definitions)
        return unfold(self.goal, defs)

    def to_dict(self) -> dict:
        return {
            "version": self.version,
            "metadata": self.metadata,
            "variables": dict(self.variables),
            "definitions": [definition_to_dict(d) for d in self.definitions],
            "assumptions": {k: expr_to_dict(v) for k, v in self.assumptions.items()},
            "lemmas": {k: expr_to_dict(v) for k, v in self.lemmas.items()},
            "axioms": {k: expr_to_dict(v) for k, v in self.axioms.items()},
            "goal": expr_to_dict(self.goal),
            "constraints": self.constraints,
        }

    @classmethod
    def from_dict(cls, data: dict) -> "HandoffPacket":
        return cls(
            goal=expr_from_dict(data["goal"]),
            definitions=[definition_from_dict(d) for d in data.get("definitions", [])],
            variables=dict(data.get("variables", {})),
            assumptions={k: expr_from_dict(v) for k, v in data.get("assumptions", {}).items()},
            lemmas={k: expr_from_dict(v) for k, v in data.get("lemmas", {}).items()},
            axioms={k: expr_from_dict(v) for k, v in data.get("axioms", {}).items()},
            constraints=dict(data.get("constraints", {})),
            metadata=dict(data.get("metadata", {})),
            version=int(data.get("version", 1)),
        )


def packet_key(packet: HandoffPacket) -> str:
    semantic = {
        "variables": packet.variables,
        "definitions": [definition_to_dict(d) for d in packet.definitions],
        "assumptions": {k: expr_to_dict(v) for k, v in packet.assumptions.items()},
        "lemmas": {k: expr_to_dict(v) for k, v in packet.lemmas.items()},
        "axioms": {k: expr_to_dict(v) for k, v in packet.axioms.items()},
        "goal": expr_to_dict(packet.goal),
    }
    return hashlib.sha256(canonical_json(semantic).encode("utf-8")).hexdigest()


def is_closed_packet(packet: HandoffPacket) -> bool:
    if packet.assumptions or packet.lemmas or packet.axioms:
        return False
    defs = validate_definitions(packet.definitions)
    normalized = unfold(packet.goal, defs)
    return not free_vars(normalized)


# ---------------------------------------------------------------------------
# Classifier
# ---------------------------------------------------------------------------


@dataclass(frozen=True)
class Classification:
    method: str  # "smt" or "agent"
    reason: str


def classify_packet(packet: HandoffPacket) -> Classification:
    defs = validate_definitions(packet.definitions)
    formulas = [
        packet.goal,
        *packet.assumptions.values(),
        *packet.lemmas.values(),
        *packet.axioms.values(),
    ]
    for formula in formulas:
        if contains_quantifier(unfold(formula, defs)):
            return Classification(
                "agent",
                "the goal or an assumption contains quantifiers after unfolding definitions",
            )
    return Classification("smt", "no quantifiers remain after unfolding definitions")


# ---------------------------------------------------------------------------
# Lemma cache
# ---------------------------------------------------------------------------


class LemmaCache:
    """A small JSON-backed cache of proved obligations and closed lemmas."""

    def __init__(self, path: Optional[str | Path] = None) -> None:
        self.path = Path(path) if path is not None else None
        self.data: dict = {"version": 1, "proofs": {}, "closed_lemmas": {}}
        if self.path is not None and self.path.exists():
            raw = json.loads(self.path.read_text(encoding="utf-8"))
            if not isinstance(raw, dict):
                raise ValueError(f"invalid cache file {self.path}")
            self.data = {
                "version": 1,
                "proofs": dict(raw.get("proofs", {})),
                "closed_lemmas": dict(raw.get("closed_lemmas", {})),
            }

    def _save(self) -> None:
        if self.path is None:
            return
        self.path.parent.mkdir(parents=True, exist_ok=True)
        tmp = self.path.with_suffix(self.path.suffix + ".tmp")
        tmp.write_text(
            json.dumps(self.data, ensure_ascii=False, indent=2, sort_keys=True),
            encoding="utf-8",
        )
        tmp.replace(self.path)

    def lookup_proof(self, key: str) -> Optional[dict]:
        entry = self.data.get("proofs", {}).get(key)
        if not isinstance(entry, dict):
            return None
        proof = entry.get("proof")
        return proof if isinstance(proof, dict) else None

    def store_proof(self, key: str, proof_dict: dict) -> None:
        self.data["proofs"][key] = {"proof": proof_dict}
        self._save()

    def closed_lemmas(self) -> list[tuple[str, Expr]]:
        result: list[tuple[str, Expr]] = []
        for entry in self.data.get("closed_lemmas", {}).values():
            if not isinstance(entry, dict):
                continue
            name = entry.get("name")
            formula_data = entry.get("formula")
            if not isinstance(name, str) or not isinstance(formula_data, dict):
                continue
            try:
                formula = expr_from_dict(formula_data)
            except Exception:
                continue
            result.append((name, formula))
        return result

    def add_closed_lemma(self, name: str, formula: Expr, proof_dict: dict) -> None:
        key = formula_key(formula)
        self.data["closed_lemmas"][key] = {
            "name": name,
            "formula": expr_to_dict(formula),
            "proof": proof_dict,
        }
        self._save()


# ---------------------------------------------------------------------------
# Proof loop
# ---------------------------------------------------------------------------


@dataclass
class ProofOutcome:
    status: str  # "proved" or "unproven"
    method: str  # "smt", "agent+kernel", "cache", "cached_lemma"
    attempts: int = 0
    proof: Optional[object] = None
    kernel_result: Optional[KernelResult] = None
    classification: Optional[Classification] = None
    message: str = ""
    cached: bool = False
    smt_checks: int = 0
    smt_log: list[str] = field(default_factory=list)
    oracle_lemmas: dict[str, Expr] = field(default_factory=dict)
    structural_proof: Optional[object] = None


class ProofEngine:
    def __init__(
        self,
        *,
        cache: Optional[LemmaCache] = None,
        agent=None,
        timeout_ms: int = 10000,
        max_attempts: int = 2,
        max_proof_nodes: int = 5000,
        z3_path: Optional[str] = None,
    ) -> None:
        self.cache = cache
        self.agent = agent
        self.timeout_ms = timeout_ms
        self.max_attempts = max_attempts
        self.max_proof_nodes = max_proof_nodes
        self.z3_path = z3_path

    def _check_candidate(
        self,
        proof,
        packet: HandoffPacket,
        context: dict[str, Expr],
        kernel: ProofKernel,
    ) -> tuple[Optional[KernelResult], Optional[Certification], str]:
        try:
            nodes = count_proof_nodes(proof)
        except (TypeError, ValueError) as exc:
            return None, None, str(exc)
        if nodes > self.max_proof_nodes:
            return (
                None,
                None,
                f"proof has {nodes} nodes, exceeding the limit {self.max_proof_nodes}",
            )
        oracle = SmtOracle(timeout_ms=self.timeout_ms, z3_path=self.z3_path)
        certifier = ProofCertifier(packet.definitions, oracle)
        try:
            cert = certifier.certify(
                proof,
                packet.variables,
                context,
                packet.goal,
            )
        except (KernelError, OracleError, ValueError, TypeError) as exc:
            return None, None, str(exc)
        final_context = dict(context)
        final_context.update(cert.lemmas)
        result = kernel.check(
            cert.proof,
            packet.variables,
            final_context,
            packet.goal,
        )
        if not result.ok:
            return result, cert, result.error or "kernel rejected the proof term"
        return result, cert, ""

    def prove(self, packet: HandoffPacket) -> ProofOutcome:
        definitions = validate_definitions(packet.definitions)
        original_context = packet.all_named_formulas()
        classification = classify_packet(packet)
        key = packet_key(packet)
        kernel = ProofKernel(
            packet.definitions,
            max_proof_nodes=self.max_proof_nodes,
        )

        # Cached closed lemmas are available as trusted library lemmas.  They
        # are normalised formulas, so they are independent of the current
        # packet's definitions.
        cached_extra_lemmas: dict[str, Expr] = {}
        agent_context: dict[str, Expr] = dict(original_context)
        existing_formula_keys = {formula_key(f) for f in original_context.values()}
        if self.cache is not None:
            for cname, cformula in self.cache.closed_lemmas():
                if formula_key(cformula) in existing_formula_keys:
                    continue
                safe = cname
                suffix = 1
                while safe in agent_context:
                    safe = f"{cname}_{suffix}"
                    suffix += 1
                agent_context[safe] = cformula
                cached_extra_lemmas[safe] = cformula

        def success(
            proof,
            method: str,
            attempts: int,
            result: KernelResult,
            cert: Certification,
            *,
            cached: bool = False,
        ) -> ProofOutcome:
            if self.cache is not None:
                proof_dict = proof_to_dict(proof)
                self.cache.store_proof(key, proof_dict)
                if is_closed_packet(packet):
                    normalized_goal = unfold(packet.goal, definitions)
                    short = hashlib.sha256(
                        formula_key(normalized_goal).encode("utf-8")
                    ).hexdigest()[:12]
                    self.cache.add_closed_lemma(
                        f"cached_{short}",
                        normalized_goal,
                        proof_dict,
                    )
            return ProofOutcome(
                "proved",
                method,
                attempts=attempts,
                proof=proof,
                kernel_result=result,
                classification=classification,
                cached=cached,
                smt_checks=cert.smt_checks,
                smt_log=list(cert.smt_log),
                oracle_lemmas=dict(cert.lemmas),
                structural_proof=cert.proof,
            )

        # 1. Exact proof cache.  Re-certify and re-check the cached proof.
        if self.cache is not None:
            cached_proof = self.cache.lookup_proof(key)
            if cached_proof is not None:
                try:
                    proof = proof_from_dict(cached_proof)
                except (ValueError, TypeError):
                    proof = None
                if proof is not None:
                    result, cert, error = self._check_candidate(
                        proof,
                        packet,
                        agent_context,
                        kernel,
                    )
                    if result is not None and cert is not None and result.ok:
                        return ProofOutcome(
                            "proved",
                            "cache",
                            attempts=0,
                            proof=proof,
                            kernel_result=result,
                            classification=classification,
                            cached=True,
                            message=(
                                "exact proof reused from cache, re-certified "
                                "by the oracle and re-checked by the kernel"
                            ),
                            smt_checks=cert.smt_checks,
                            smt_log=list(cert.smt_log),
                            oracle_lemmas=dict(cert.lemmas),
                            structural_proof=cert.proof,
                        )

        # 2. A closed goal can be discharged directly by a cached closed lemma.
        normalized_goal = unfold(packet.goal, definitions)
        goal_key = formula_key(normalized_goal)
        for cname, cformula in cached_extra_lemmas.items():
            if formula_key(cformula) != goal_key:
                continue
            proof = Smt(using=(cname,))
            result, cert, error = self._check_candidate(
                proof,
                packet,
                agent_context,
                kernel,
            )
            if result is not None and cert is not None and result.ok:
                return ProofOutcome(
                    "proved",
                    "cached_lemma",
                    attempts=0,
                    proof=proof,
                    kernel_result=result,
                    classification=classification,
                    cached=True,
                    message=f"goal is a cached closed lemma ({cname})",
                    smt_checks=cert.smt_checks,
                    smt_log=list(cert.smt_log),
                    oracle_lemmas=dict(cert.lemmas),
                    structural_proof=cert.proof,
                )

        # 3. Simple goals: try the SMT oracle directly.
        if classification.method == "smt":
            proof = Smt(using=tuple(original_context.keys()))
            result, cert, error = self._check_candidate(
                proof,
                packet,
                original_context,
                kernel,
            )
            if result is not None and cert is not None and result.ok:
                return success(proof, "smt", 1, result, cert)
            # Try again with cached lemmas available.
            if cached_extra_lemmas:
                proof = Smt(using=tuple(agent_context.keys()))
                result, cert, error = self._check_candidate(
                    proof,
                    packet,
                    agent_context,
                    kernel,
                )
                if result is not None and cert is not None and result.ok:
                    return success(proof, "smt", 1, result, cert)

        # 4. Agent loop: propose -> certify/check -> error feedback -> propose.
        agent = self.agent
        if agent is None:
            from .proof_agent import HeuristicAgent

            agent = HeuristicAgent()
        agent_packet = replace(
            packet,
            lemmas={**packet.lemmas, **cached_extra_lemmas},
        )

        feedback: Optional[str] = None
        attempts = 0
        last_result: Optional[KernelResult] = None
        last_cert: Optional[Certification] = None
        for _ in range(self.max_attempts):
            attempts += 1
            try:
                candidate = agent.propose(agent_packet, feedback)
            except Exception as exc:  # agent failures must not break the kernel
                return ProofOutcome(
                    "unproven",
                    "agent+kernel",
                    attempts=attempts,
                    classification=classification,
                    message=f"agent failed: {exc}",
                )
            if candidate is None:
                break
            result, cert, error = self._check_candidate(
                candidate,
                packet,
                agent_context,
                kernel,
            )
            last_result = result
            last_cert = cert
            if result is not None and cert is not None and result.ok:
                return success(
                    candidate,
                    "agent+kernel",
                    attempts,
                    result,
                    cert,
                )
            feedback = error or "kernel rejected the proof term"

        message = feedback or "agent could not propose a proof"
        return ProofOutcome(
            "unproven",
            "agent+kernel",
            attempts=attempts,
            kernel_result=last_result,
            classification=classification,
            message=message,
            smt_checks=last_cert.smt_checks if last_cert is not None else 0,
            smt_log=list(last_cert.smt_log) if last_cert is not None else [],
            oracle_lemmas=dict(last_cert.lemmas) if last_cert is not None else {},
            structural_proof=last_cert.proof if last_cert is not None else None,
        )


__all__ = [
    "HandoffPacket",
    "Classification",
    "classify_packet",
    "packet_key",
    "is_closed_packet",
    "LemmaCache",
    "ProofOutcome",
    "ProofEngine",
]
