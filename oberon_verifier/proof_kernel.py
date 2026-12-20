"""Structural proof kernel.

The kernel checks only proof terms.  It never imports or invokes an SMT
solver.  SMT facts enter the proof as *named lemmas* in the context; those
lemmas must have been certified by the separate oracle/certifier layer in
``proof_oracle.py``.  The kernel checks that a proof term instantiates and
applies such a lemma only in the form permitted by its formula.

Supported proof rules:

* ``Hyp(name)``              - close a goal that is exactly a context formula;
* ``OracleLemma(...)``       - instantiate and apply a named oracle lemma;
* ``ForallIntro(name, p)``   - prove ``forall x. body`` by a fresh constant;
* ``ImpliesIntro(name, p)``  - prove ``A -> B`` by assuming ``A``;
* ``Have(name, fp, p)``      - derive a formula with a formula proof and use it;
* ``Induction(...)``         - natural-number induction for
                               ``forall n: Int. (n >= 0) -> P(n)``.

Formula proofs (used inside ``Have``):

* ``ForallElim(hyp, term)``  - instantiate a named universal hypothesis;
* ``OracleClaim(...)``       - derive a formula by instantiating an oracle lemma;
* ``HypRef(name)``           - refer to an existing hypothesis.

An oracle lemma is a closed formula of the shape

    forall x1 ... xk. (H1 & ... & Hn) -> G

(with the antecedent ``True`` when there are no hypotheses).  The proof
term supplies the instantiation terms and the names of the context hypotheses
``H1 ... Hn``.  The structural kernel checks instantiation, implication,
antecedent and consequent; it does not check whether the oracle really proved
the lemma.  That trust boundary is documented in ``TCB.md``.
"""

from __future__ import annotations

from dataclasses import dataclass
from typing import Optional, Union

from .fol import (
    BOOL,
    INT,
    SORTS,
    Add,
    App,
    BoolConst,
    Definition,
    Expr,
    IntConst,
    Quant,
    Var,
    expr_str,
    forall_instantiate,
    formula_key,
    free_vars,
    subst,
    typecheck_expr,
    typecheck_formula,
    unfold,
    validate_definitions,
)

# ---------------------------------------------------------------------------
# Structural proof terms
# ---------------------------------------------------------------------------


@dataclass(frozen=True)
class Hyp:
    name: str


@dataclass(frozen=True)
class OracleLemma:
    name: str
    terms: tuple[Expr, ...] = ()
    hypotheses: tuple[str, ...] = ()


@dataclass(frozen=True)
class ForallIntro:
    name: str
    body: "Proof"


@dataclass(frozen=True)
class ImpliesIntro:
    name: str
    body: "Proof"


@dataclass(frozen=True)
class Have:
    name: str
    formula_proof: "FormulaProof"
    body: "Proof"


@dataclass(frozen=True)
class Induction:
    fresh: str
    ih_name: str
    base: "Proof"
    step: "Proof"


@dataclass(frozen=True)
class OracleClaim:
    name: str
    terms: tuple[Expr, ...] = ()
    hypotheses: tuple[str, ...] = ()


@dataclass(frozen=True)
class ForallElim:
    hyp: str
    term: Expr


@dataclass(frozen=True)
class HypRef:
    name: str


Proof = Union[Hyp, OracleLemma, ForallIntro, ImpliesIntro, Have, Induction]
FormulaProof = Union[OracleClaim, ForallElim, HypRef]


class KernelError(Exception):
    pass


# ---------------------------------------------------------------------------
# Counting
# ---------------------------------------------------------------------------


def count_formula_nodes(expr: Expr) -> int:
    if isinstance(expr, (App, Quant)):
        if isinstance(expr, App):
            return 1 + sum(count_formula_nodes(a) for a in expr.args)
        return 1 + count_formula_nodes(expr.body)
    return 1


def count_proof_nodes(obj) -> int:
    if isinstance(obj, (Hyp, OracleLemma, HypRef)):
        if isinstance(obj, OracleLemma):
            return 1 + sum(count_formula_nodes(t) for t in obj.terms)
        return 1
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


# ---------------------------------------------------------------------------
# Kernel context, result and shared structural helpers
# ---------------------------------------------------------------------------


@dataclass
class KernelContext:
    variables: dict[str, str]
    formulas: dict[str, Expr]
    definitions: dict[str, Definition]

    def clone(self) -> "KernelContext":
        return KernelContext(
            dict(self.variables),
            dict(self.formulas),
            self.definitions,
        )


@dataclass
class KernelResult:
    ok: bool
    error: Optional[str] = None


def oracle_antecedent(formulas: list[Expr]) -> Expr:
    """Encode the conjunction of the hypotheses of a named oracle lemma."""
    if not formulas:
        return BoolConst(True)
    if len(formulas) == 1:
        return formulas[0]
    return App("and", tuple(formulas), BOOL)


def build_initial_context(
    variables: dict[str, str],
    assumptions: dict[str, Expr],
    definitions: dict[str, Definition],
) -> KernelContext:
    for name, sort in variables.items():
        if not name:
            raise KernelError("empty variable name")
        if sort not in SORTS:
            raise KernelError(f"variable {name!r} has unknown sort {sort!r}")
    ctx = KernelContext(
        variables=dict(variables),
        formulas={},
        definitions=definitions,
    )
    for name, formula in assumptions.items():
        if not name:
            raise KernelError("empty hypothesis name")
        if name in ctx.formulas:
            raise KernelError(f"duplicate hypothesis {name!r}")
        normalized = unfold(formula, definitions)
        typecheck_formula(normalized, ctx.variables)
        ctx.formulas[name] = normalized
    return ctx


def require_fresh_constant(name: str, ctx: KernelContext, goal: Expr) -> None:
    if not name:
        raise KernelError("empty fresh constant name")
    if name in ctx.variables:
        raise KernelError(f"constant {name!r} is already declared")
    for formula in ctx.formulas.values():
        if name in free_vars(formula):
            raise KernelError(f"constant {name!r} occurs free in the context")
    if name in free_vars(goal):
        raise KernelError(f"constant {name!r} occurs free in the goal")


def apply_oracle(
    name: str,
    terms: tuple[Expr, ...],
    hypotheses: tuple[str, ...],
    ctx: KernelContext,
) -> Expr:
    """Instantiate a named oracle lemma and check its implication antecedent."""
    if name not in ctx.formulas:
        raise KernelError(f"unknown oracle lemma {name!r}")
    formula = ctx.formulas[name]
    for term in terms:
        if not (isinstance(formula, Quant) and formula.kind == "forall"):
            raise KernelError(
                "oracle lemma has fewer universal quantifiers than supplied terms"
            )
        unfolded_term = unfold(term, ctx.definitions)
        sort = typecheck_expr(unfolded_term, ctx.variables)
        if sort != formula.var.sort:
            raise KernelError(
                f"oracle lemma term has sort {sort}, expected {formula.var.sort}"
            )
        formula = forall_instantiate(formula, unfolded_term)
        typecheck_formula(formula, ctx.variables)
    if not (isinstance(formula, App) and formula.name == "=>" and len(formula.args) == 2):
        raise KernelError(
            "oracle lemma must be a closed universal implication after instantiation"
        )
    antecedent, consequent = formula.args
    for hyp in hypotheses:
        if hyp not in ctx.formulas:
            raise KernelError(f"unknown hypothesis {hyp!r} in oracle lemma use")
    expected = oracle_antecedent([ctx.formulas[hyp] for hyp in hypotheses])
    if formula_key(antecedent) != formula_key(expected):
        raise KernelError("oracle lemma antecedent does not match the named hypotheses")
    return consequent


def derive_formula(fp, ctx: KernelContext) -> Expr:
    if isinstance(fp, HypRef):
        if fp.name not in ctx.formulas:
            raise KernelError(f"unknown hypothesis {fp.name!r}")
        return ctx.formulas[fp.name]
    if isinstance(fp, ForallElim):
        if fp.hyp not in ctx.formulas:
            raise KernelError(f"unknown hypothesis {fp.hyp!r}")
        source = ctx.formulas[fp.hyp]
        if not isinstance(source, Quant) or source.kind != "forall":
            raise KernelError(f"hypothesis {fp.hyp!r} is not universally quantified")
        term = unfold(fp.term, ctx.definitions)
        sort = typecheck_expr(term, ctx.variables)
        if sort != source.var.sort:
            raise KernelError(
                f"ForallElim: term has sort {sort}, expected {source.var.sort}"
            )
        result = forall_instantiate(source, term)
        typecheck_formula(result, ctx.variables)
        return result
    if isinstance(fp, OracleClaim):
        return apply_oracle(fp.name, fp.terms, fp.hypotheses, ctx)
    raise KernelError(
        "expected a formula proof (OracleClaim/ForallElim/HypRef); "
        f"got {type(fp).__name__}"
    )


# ---------------------------------------------------------------------------
# Kernel
# ---------------------------------------------------------------------------


class ProofKernel:
    def __init__(
        self,
        definitions: Optional[list[Definition]] = None,
        *,
        max_proof_nodes: int = 5000,
    ) -> None:
        self.definitions = validate_definitions(definitions or [])
        self.max_proof_nodes = max_proof_nodes

    def check(
        self,
        proof,
        variables: dict[str, str],
        assumptions: dict[str, Expr],
        goal: Expr,
    ) -> KernelResult:
        try:
            ctx = build_initial_context(variables, assumptions, self.definitions)
            normalized_goal = unfold(goal, self.definitions)
            typecheck_formula(normalized_goal, ctx.variables)
            nodes = count_proof_nodes(proof)
            if nodes > self.max_proof_nodes:
                raise KernelError(
                    f"proof has {nodes} nodes, exceeding the limit {self.max_proof_nodes}"
                )
            self._check_proof(proof, ctx, normalized_goal)
            return KernelResult(True)
        except (KernelError, ValueError, TypeError) as exc:
            return KernelResult(False, str(exc))

    # -- proof rules --------------------------------------------------------
    def _check_proof(self, proof, ctx: KernelContext, goal: Expr) -> None:
        if isinstance(proof, Hyp):
            if proof.name not in ctx.formulas:
                raise KernelError(f"unknown hypothesis {proof.name!r}")
            if formula_key(ctx.formulas[proof.name]) != formula_key(goal):
                raise KernelError(f"hypothesis {proof.name!r} does not match the goal")
            return
        if isinstance(proof, OracleLemma):
            consequent = apply_oracle(
                proof.name, proof.terms, proof.hypotheses, ctx
            )
            if formula_key(consequent) != formula_key(goal):
                raise KernelError(
                    "oracle lemma consequent does not match the goal"
                )
            return
        if isinstance(proof, ForallIntro):
            if not isinstance(goal, Quant) or goal.kind != "forall":
                raise KernelError("ForallIntro requires a forall goal")
            require_fresh_constant(proof.name, ctx, goal)
            ctx2 = ctx.clone()
            ctx2.variables[proof.name] = goal.var.sort
            new_goal = subst(
                goal.body,
                {goal.var.name: Var(proof.name, goal.var.sort)},
            )
            typecheck_formula(new_goal, ctx2.variables)
            self._check_proof(proof.body, ctx2, new_goal)
            return
        if isinstance(proof, ImpliesIntro):
            if not (isinstance(goal, App) and goal.name == "=>" and len(goal.args) == 2):
                raise KernelError("ImpliesIntro requires an implication goal")
            if not proof.name:
                raise KernelError("empty hypothesis name")
            if proof.name in ctx.formulas:
                raise KernelError(f"hypothesis {proof.name!r} already exists")
            ctx2 = ctx.clone()
            ctx2.formulas[proof.name] = goal.args[0]
            self._check_proof(proof.body, ctx2, goal.args[1])
            return
        if isinstance(proof, Have):
            if not proof.name:
                raise KernelError("empty derived-hypothesis name")
            if proof.name in ctx.formulas:
                raise KernelError(f"hypothesis {proof.name!r} already exists")
            formula = self._check_formula_proof(proof.formula_proof, ctx)
            ctx2 = ctx.clone()
            ctx2.formulas[proof.name] = formula
            self._check_proof(proof.body, ctx2, goal)
            return
        if isinstance(proof, Induction):
            self._check_induction(proof, ctx, goal)
            return
        raise KernelError(
            "expected a structural goal proof "
            "(Hyp/OracleLemma/ForallIntro/ImpliesIntro/Have/Induction); "
            f"got {type(proof).__name__}"
        )

    def _check_induction(self, proof: Induction, ctx: KernelContext, goal: Expr) -> None:
        if not isinstance(goal, Quant) or goal.kind != "forall":
            raise KernelError("Induction requires a forall goal")
        if goal.var.sort != INT:
            raise KernelError("Induction is only supported for INTEGER variables")
        body = goal.body
        if not (isinstance(body, App) and body.name == "=>" and len(body.args) == 2):
            raise KernelError(
                "Induction requires a goal of the form forall n:INT. (n >= 0) -> P(n)"
            )
        domain, phi = body.args
        if not is_nonneg_domain(domain, goal.var.name):
            raise KernelError(
                "Induction requires the antecedent to be n >= 0 (or 0 <= n)"
            )
        base_goal = subst(phi, {goal.var.name: IntConst(0)})
        typecheck_formula(base_goal, ctx.variables)
        self._check_proof(proof.base, ctx, base_goal)

        require_fresh_constant(proof.fresh, ctx, goal)
        if not proof.ih_name:
            raise KernelError("Induction needs a non-empty induction-hypothesis name")
        domain_name = f"{proof.ih_name}_domain"
        if proof.ih_name in ctx.formulas or domain_name in ctx.formulas:
            raise KernelError(
                f"induction hypothesis name {proof.ih_name!r} is already in use"
            )
        k = Var(proof.fresh, INT)
        ctx_step = ctx.clone()
        ctx_step.variables[proof.fresh] = INT
        ih = subst(phi, {goal.var.name: k})
        dom = subst(domain, {goal.var.name: k})
        step_goal = subst(phi, {goal.var.name: Add(k, IntConst(1))})
        typecheck_formula(ih, ctx_step.variables)
        typecheck_formula(dom, ctx_step.variables)
        typecheck_formula(step_goal, ctx_step.variables)
        ctx_step.formulas[proof.ih_name] = ih
        ctx_step.formulas[domain_name] = dom
        self._check_proof(proof.step, ctx_step, step_goal)

    def _check_formula_proof(self, fp, ctx: KernelContext) -> Expr:
        return derive_formula(fp, ctx)


def is_nonneg_domain(expr: Expr, var_name: str) -> bool:
    if not isinstance(expr, App) or len(expr.args) != 2:
        return False
    if expr.name == "<=":
        a, b = expr.args
        return (
            isinstance(a, IntConst)
            and a.value == 0
            and isinstance(b, Var)
            and b.name == var_name
        )
    if expr.name == ">=":
        a, b = expr.args
        return (
            isinstance(a, Var)
            and a.name == var_name
            and isinstance(b, IntConst)
            and b.value == 0
        )
    return False


__all__ = [
    "Hyp",
    "OracleLemma",
    "ForallIntro",
    "ImpliesIntro",
    "Have",
    "Induction",
    "OracleClaim",
    "ForallElim",
    "HypRef",
    "Proof",
    "FormulaProof",
    "KernelError",
    "KernelContext",
    "KernelResult",
    "ProofKernel",
    "oracle_antecedent",
    "build_initial_context",
    "require_fresh_constant",
    "apply_oracle",
    "derive_formula",
    "is_nonneg_domain",
    "count_proof_nodes",
    "count_formula_nodes",
]
