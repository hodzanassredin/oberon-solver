"""JSON serialisation for agent-facing and structural proof terms."""

from __future__ import annotations

from .fol import expr_from_dict, expr_to_dict
from .proof_kernel import (
    ForallElim,
    ForallIntro,
    Have,
    Hyp,
    HypRef,
    ImpliesIntro,
    Induction,
    OracleClaim,
    OracleLemma,
    count_formula_nodes,
)
from .proof_oracle import Smt, SmtClaim


def proof_to_dict(obj) -> dict:
    if isinstance(obj, Smt):
        return {
            "node": "smt",
            "using": list(obj.using) if obj.using is not None else None,
        }
    if isinstance(obj, SmtClaim):
        return {
            "node": "smt_claim",
            "formula": expr_to_dict(obj.formula),
            "using": list(obj.using) if obj.using is not None else None,
        }
    if isinstance(obj, Hyp):
        return {"node": "use_hyp", "name": obj.name}
    if isinstance(obj, OracleLemma):
        return {
            "node": "oracle_lemma",
            "name": obj.name,
            "terms": [expr_to_dict(t) for t in obj.terms],
            "hypotheses": list(obj.hypotheses),
        }
    if isinstance(obj, ForallIntro):
        return {"node": "forall_intro", "name": obj.name, "body": proof_to_dict(obj.body)}
    if isinstance(obj, ImpliesIntro):
        return {"node": "implies_intro", "name": obj.name, "body": proof_to_dict(obj.body)}
    if isinstance(obj, Have):
        return {
            "node": "have",
            "name": obj.name,
            "formula_proof": proof_to_dict(obj.formula_proof),
            "body": proof_to_dict(obj.body),
        }
    if isinstance(obj, Induction):
        return {
            "node": "induction",
            "fresh": obj.fresh,
            "ih_name": obj.ih_name,
            "base": proof_to_dict(obj.base),
            "step": proof_to_dict(obj.step),
        }
    if isinstance(obj, OracleClaim):
        return {
            "node": "oracle_claim",
            "name": obj.name,
            "terms": [expr_to_dict(t) for t in obj.terms],
            "hypotheses": list(obj.hypotheses),
        }
    if isinstance(obj, ForallElim):
        return {"node": "forall_elim", "hyp": obj.hyp, "term": expr_to_dict(obj.term)}
    if isinstance(obj, HypRef):
        return {"node": "hyp", "name": obj.name}
    raise TypeError(f"not a proof term: {obj!r}")


def proof_from_dict(data: dict):
    node = data.get("node")
    if node == "smt":
        using = data.get("using")
        return Smt(tuple(using) if using is not None else None)
    if node == "smt_claim":
        using = data.get("using")
        return SmtClaim(
            expr_from_dict(data["formula"]),
            tuple(using) if using is not None else None,
        )
    if node == "use_hyp":
        return Hyp(str(data["name"]))
    if node == "oracle_lemma":
        return OracleLemma(
            str(data["name"]),
            tuple(expr_from_dict(t) for t in data.get("terms", [])),
            tuple(str(h) for h in data.get("hypotheses", [])),
        )
    if node == "forall_intro":
        return ForallIntro(str(data["name"]), proof_from_dict(data["body"]))
    if node == "implies_intro":
        return ImpliesIntro(str(data["name"]), proof_from_dict(data["body"]))
    if node == "have":
        return Have(
            str(data["name"]),
            proof_from_dict(data["formula_proof"]),
            proof_from_dict(data["body"]),
        )
    if node == "induction":
        return Induction(
            str(data["fresh"]),
            str(data["ih_name"]),
            proof_from_dict(data["base"]),
            proof_from_dict(data["step"]),
        )
    if node == "oracle_claim":
        return OracleClaim(
            str(data["name"]),
            tuple(expr_from_dict(t) for t in data.get("terms", [])),
            tuple(str(h) for h in data.get("hypotheses", [])),
        )
    if node == "forall_elim":
        return ForallElim(str(data["hyp"]), expr_from_dict(data["term"]))
    if node == "hyp":
        return HypRef(str(data["name"]))
    raise ValueError(f"unknown proof node {node!r}")


def count_proof_nodes(obj) -> int:
    if isinstance(obj, Smt):
        return 1
    if isinstance(obj, SmtClaim):
        return 1 + count_formula_nodes(obj.formula)
    if isinstance(obj, (Hyp, HypRef)):
        return 1
    if isinstance(obj, OracleLemma):
        return 1 + sum(count_formula_nodes(t) for t in obj.terms)
    if isinstance(obj, OracleClaim):
        return 1 + sum(count_formula_nodes(t) for t in obj.terms)
    if isinstance(obj, ForallElim):
        return 1 + count_formula_nodes(obj.term)
    if isinstance(obj, (ForallIntro, ImpliesIntro)):
        return 1 + count_proof_nodes(obj.body)
    if isinstance(obj, Have):
        return 1 + count_proof_nodes(obj.formula_proof) + count_proof_nodes(obj.body)
    if isinstance(obj, Induction):
        return 1 + count_proof_nodes(obj.base) + count_proof_nodes(obj.step)
    return 1


__all__ = [
    "proof_to_dict",
    "proof_from_dict",
    "count_proof_nodes",
]
