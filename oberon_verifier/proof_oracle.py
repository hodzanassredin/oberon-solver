"""SMT oracle and certifier for the proof subsystem.

This module is deliberately separate from :mod:`proof_kernel`.  The
structural kernel never imports Z3.  The oracle runs Z3 on a leaf and the
certifier turns that result into a named closed lemma; the structural kernel
then checks a proof term that *uses* the lemma.  The trusted-base consequences
are documented in ``TCB.md``.

Agent-facing proof terms may still contain ``Smt`` and ``SmtClaim`` leaves.
They are untrusted proposals.  :class:`ProofCertifier` replaces every such
leaf with a structural rule that references a freshly generated named lemma.
"""

from __future__ import annotations

import re
from dataclasses import dataclass, field
from typing import Optional

from .fol import (
    App,
    Definition,
    Expr,
    Forall,
    Implies,
    IntConst,
    Quant,
    Var,
    expr_str,
    formula_key,
    free_vars,
    smt_of_expr,
    smt_sort,
    subst,
    typecheck_formula,
    unfold,
    validate_definitions,
)
from .proof_kernel import (
    ForallElim,
    ForallIntro,
    Have,
    Hyp,
    HypRef,
    ImpliesIntro,
    Induction,
    KernelContext,
    KernelError,
    OracleClaim,
    OracleLemma,
    apply_oracle,
    build_initial_context,
    derive_formula,
    is_nonneg_domain,
    oracle_antecedent,
    require_fresh_constant,
)
from .smt import run_smt2


class OracleError(Exception):
    pass


@dataclass(frozen=True)
class Smt:
    using: Optional[tuple[str, ...]] = None


@dataclass(frozen=True)
class SmtClaim:
    formula: Expr
    using: Optional[tuple[str, ...]] = None


@dataclass
class Certification:
    proof: object
    lemmas: dict[str, Expr]
    smt_checks: int
    smt_log: list[str]


@dataclass
class SmtOracle:
    timeout_ms: int = 10000
    z3_path: Optional[str] = None
    smt_checks: int = 0
    smt_log: list[str] = field(default_factory=list)

    def check_formulas(
        self,
        formulas: list[Expr],
        goal: Expr,
        variables: dict[str, str],
    ) -> None:
        status, model, reason, output = self._run_smt(formulas, goal, variables)
        self.smt_checks += 1
        self.smt_log.append(
            f"SMT goal {_short(goal)}: {status}"
            + (f" ({reason})" if reason else "")
        )
        if status == "unsat":
            return
        if status == "sat":
            detail = f" model: {model}" if model else ""
            raise OracleError(f"SMT step failed: counterexample (sat){detail}")
        reason_text = f": {reason}" if reason else ""
        raise OracleError(f"SMT step failed: unknown{reason_text}")

    def _run_smt(
        self,
        formulas: list[Expr],
        goal: Expr,
        variables: dict[str, str],
    ) -> tuple[str, str, str, str]:
        free: dict[str, str] = {}
        for formula in [*formulas, goal]:
            for name, sort in free_vars(formula).items():
                if name not in variables:
                    raise OracleError(f"undeclared variable {name!r}")
                if variables[name] != sort:
                    raise OracleError(
                        f"variable {name!r} has sort {sort}, context says {variables[name]}"
                    )
                if name in free and free[name] != sort:
                    raise OracleError(f"conflicting sorts for variable {name!r}")
                free[name] = sort

        used: set[str] = set()
        name_map: dict[str, str] = {}
        for name in sorted(free):
            base = "v_" + re.sub(r"[^A-Za-z0-9_]", "_", name)
            candidate = base
            counter = 1
            while candidate in used:
                candidate = f"{base}_{counter}"
                counter += 1
            used.add(candidate)
            name_map[name] = candidate

        lines = [
            "(set-logic ALL)",
            "(set-option :produce-models true)",
            f"(set-option :timeout {self.timeout_ms})",
        ]
        for name in sorted(free):
            lines.append(f"(declare-const {name_map[name]} {smt_sort(free[name])})")
        lines.append("(declare-fun len ((Array Int Int)) Int)")
        for formula in formulas:
            try:
                text = smt_of_expr(formula, name_map)
            except ValueError as exc:
                raise OracleError(f"cannot encode formula for SMT: {exc}") from exc
            if text == "true":
                continue
            lines.append(f"(assert {text})")
        try:
            goal_text = smt_of_expr(goal, name_map)
        except ValueError as exc:
            raise OracleError(f"cannot encode goal for SMT: {exc}") from exc
        lines.append(f"(assert (not {goal_text}))")
        lines.append("(check-sat)")
        script = "\n".join(lines) + "\n"
        stdout, stderr = run_smt2(
            script,
            z3_path=self.z3_path,
            timeout_ms=self.timeout_ms,
        )
        first = stdout.strip().splitlines()[0].strip() if stdout.strip() else ""
        if first == "unsat":
            return "unsat", "", "", stdout + stderr
        if first == "sat":
            model_out, model_err = run_smt2(
                script + "(get-model)\n",
                z3_path=self.z3_path,
                timeout_ms=self.timeout_ms,
            )
            return "sat", " ".join(model_out.split()), "", model_out + model_err
        reason_out, reason_err = run_smt2(
            script + "(get-info :reason-unknown)\n",
            z3_path=self.z3_path,
            timeout_ms=self.timeout_ms,
        )
        reason = ""
        match = re.search(r":reason-unknown\s+\"?([^\s)\"]+)\"?", reason_out)
        if match:
            reason = match.group(1)
        if not reason:
            combined = (stdout + stderr + reason_err).strip()
            reason = combined.splitlines()[0] if combined else first or "unknown"
        return "unknown", "", reason, stdout + stderr + reason_out + reason_err


def _short(expr: Expr, limit: int = 160) -> str:
    text = expr_str(expr)
    if len(text) > limit:
        return text[: limit - 3] + "..."
    return text


def select_formulas(
    ctx: KernelContext,
    using: Optional[tuple[str, ...]],
) -> list[tuple[str, Expr]]:
    if using is None:
        return list(ctx.formulas.items())
    selected: list[tuple[str, Expr]] = []
    for name in using:
        if name not in ctx.formulas:
            raise KernelError(f"unknown hypothesis {name!r} in SMT step")
        selected.append((name, ctx.formulas[name]))
    return selected


class ProofCertifier:
    """Turn agent-facing SMT leaves into named structural lemmas.

    The certifier is trusted to add only lemmas that the oracle has checked.
    A malicious certifier could add arbitrary formulas; it is therefore part
    of the trusted base in ``TCB.md``.  The agent remains untrusted: its proof
    is only checked after this rewriting step by the structural kernel.
    """

    def __init__(self, definitions: list[Definition], oracle: SmtOracle) -> None:
        self.definitions = validate_definitions(definitions)
        self.oracle = oracle
        self._lemmas: dict[str, Expr] = {}
        self._counter = 0
        self._used: set[str] = set()

    def certify(
        self,
        proof,
        variables: dict[str, str],
        assumptions: dict[str, Expr],
        goal: Expr,
    ) -> Certification:
        self._lemmas = {}
        self._counter = 0
        ctx = build_initial_context(variables, assumptions, self.definitions)
        self._used = set(ctx.variables) | set(ctx.formulas) | set(self.definitions)
        normalized_goal = unfold(goal, self.definitions)
        typecheck_formula(normalized_goal, ctx.variables)
        structural = self._rewrite_proof(proof, ctx, normalized_goal)
        return Certification(
            structural,
            dict(self._lemmas),
            self.oracle.smt_checks,
            list(self.oracle.smt_log),
        )

    # -- named oracle lemmas ------------------------------------------------
    def _fresh_lemma_name(self, ctx: KernelContext) -> str:
        while True:
            self._counter += 1
            name = f"oracle_lemma_{self._counter}"
            if (
                name not in self._lemmas
                and name not in ctx.formulas
                and name not in ctx.variables
                and name not in self._used
            ):
                self._used.add(name)
                return name

    def _make_lemma(
        self,
        ctx: KernelContext,
        selected: list[tuple[str, Expr]],
        goal: Expr,
    ) -> tuple[str, tuple[Expr, ...], tuple[str, ...]]:
        names = tuple(name for name, _ in selected)
        formulas = [formula for _, formula in selected]
        free: dict[str, str] = {}
        for formula in [*formulas, goal]:
            for name, sort in free_vars(formula).items():
                if name not in ctx.variables:
                    raise KernelError(f"undeclared variable {name!r}")
                if ctx.variables[name] != sort:
                    raise KernelError(
                        f"variable {name!r} has sort {sort}, context says {ctx.variables[name]}"
                    )
                if name in free and free[name] != sort:
                    raise KernelError(f"conflicting sorts for variable {name!r}")
                free[name] = sort
        terms = tuple(Var(name, sort) for name, sort in sorted(free.items()))
        lemma = Implies(oracle_antecedent(formulas), goal)
        for name, sort in reversed(sorted(free.items())):
            lemma = Forall(Var(name, sort), lemma)
        typecheck_formula(lemma, ctx.variables)
        lemma_name = self._fresh_lemma_name(ctx)
        self._lemmas[lemma_name] = lemma
        return lemma_name, terms, names

    def _oracle_leaf(
        self,
        ctx: KernelContext,
        goal: Expr,
        using: Optional[tuple[str, ...]],
    ) -> tuple[str, tuple[Expr, ...], tuple[str, ...]]:
        selected = select_formulas(ctx, using)
        self.oracle.check_formulas(
            [formula for _, formula in selected],
            goal,
            ctx.variables,
        )
        return self._make_lemma(ctx, selected, goal)

    # -- rewriting ----------------------------------------------------------
    def _rewrite_proof(self, proof, ctx: KernelContext, goal: Expr):
        if isinstance(proof, Smt):
            name, terms, hypotheses = self._oracle_leaf(ctx, goal, proof.using)
            return OracleLemma(name, terms, hypotheses)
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
            return ForallIntro(
                proof.name,
                self._rewrite_proof(proof.body, ctx2, new_goal),
            )
        if isinstance(proof, ImpliesIntro):
            if not (isinstance(goal, App) and goal.name == "=>" and len(goal.args) == 2):
                raise KernelError("ImpliesIntro requires an implication goal")
            if not proof.name:
                raise KernelError("empty hypothesis name")
            if proof.name in ctx.formulas:
                raise KernelError(f"hypothesis {proof.name!r} already exists")
            ctx2 = ctx.clone()
            ctx2.formulas[proof.name] = goal.args[0]
            return ImpliesIntro(
                proof.name,
                self._rewrite_proof(proof.body, ctx2, goal.args[1]),
            )
        if isinstance(proof, Have):
            if not proof.name:
                raise KernelError("empty derived-hypothesis name")
            if proof.name in ctx.formulas:
                raise KernelError(f"hypothesis {proof.name!r} already exists")
            fp = proof.formula_proof
            if isinstance(fp, SmtClaim):
                claim_goal = unfold(fp.formula, self.definitions)
                typecheck_formula(claim_goal, ctx.variables)
                name, terms, hypotheses = self._oracle_leaf(
                    ctx, claim_goal, fp.using
                )
                new_fp = OracleClaim(name, terms, hypotheses)
                formula = claim_goal
            elif isinstance(fp, (OracleClaim, ForallElim, HypRef)):
                new_fp = fp
                formula = derive_formula(fp, ctx)
            else:
                raise KernelError(
                    "expected a formula proof (SmtClaim/ForallElim/HypRef); "
                    f"got {type(fp).__name__}"
                )
            ctx2 = ctx.clone()
            ctx2.formulas[proof.name] = formula
            return Have(
                proof.name,
                new_fp,
                self._rewrite_proof(proof.body, ctx2, goal),
            )
        if isinstance(proof, Induction):
            return self._rewrite_induction(proof, ctx, goal)
        if isinstance(proof, (Hyp, OracleLemma)):
            # Already structural; the final kernel checks it.  Agents normally
            # use Smt/SmtClaim, but accepting a structural leaf here is useful
            # for tests and for re-checking proofs that were already rewritten.
            return proof
        raise KernelError(
            "expected an agent proof term "
            "(Smt/ForallIntro/ImpliesIntro/Have/Induction); "
            f"got {type(proof).__name__}"
        )

    def _rewrite_induction(self, proof: Induction, ctx: KernelContext, goal: Expr):
        if not isinstance(goal, Quant) or goal.kind != "forall":
            raise KernelError("Induction requires a forall goal")
        if goal.var.sort != "Int":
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
        base = self._rewrite_proof(proof.base, ctx, base_goal)

        require_fresh_constant(proof.fresh, ctx, goal)
        if not proof.ih_name:
            raise KernelError("Induction needs a non-empty induction-hypothesis name")
        domain_name = f"{proof.ih_name}_domain"
        if proof.ih_name in ctx.formulas or domain_name in ctx.formulas:
            raise KernelError(
                f"induction hypothesis name {proof.ih_name!r} is already in use"
            )
        k = Var(proof.fresh, "Int")
        ctx_step = ctx.clone()
        ctx_step.variables[proof.fresh] = "Int"
        ih = subst(phi, {goal.var.name: k})
        dom = subst(domain, {goal.var.name: k})
        step_goal = subst(
            phi,
            {goal.var.name: App("+", (k, IntConst(1)), "Int")},
        )
        typecheck_formula(ih, ctx_step.variables)
        typecheck_formula(dom, ctx_step.variables)
        typecheck_formula(step_goal, ctx_step.variables)
        ctx_step.formulas[proof.ih_name] = ih
        ctx_step.formulas[domain_name] = dom
        step = self._rewrite_proof(proof.step, ctx_step, step_goal)
        return Induction(proof.fresh, proof.ih_name, base, step)


__all__ = [
    "Smt",
    "SmtClaim",
    "OracleError",
    "Certification",
    "SmtOracle",
    "ProofCertifier",
    "select_formulas",
]
