"""A small, deterministic proof kernel for Phase 3.

The agent (untrusted) proposes a proof term.  The kernel checks every rule,
normalises formulas, and discharges ``Smt``/``SmtClaim`` leaves with Z3.  No
rule lets the agent introduce an arbitrary axiom: it can only use formulas
that are already in the context (packet assumptions, provided lemmas, axioms
and previously derived formulas).

Supported proof rules:

* ``Smt()``                 - prove the current goal from the context;
* ``ForallIntro(name, p)``  - prove ``forall x. body`` by a fresh constant;
* ``ImpliesIntro(name, p)`` - prove ``A -> B`` by assuming ``A``;
* ``Have(name, fp, p)``     - derive a formula with a formula proof and use it;
* ``Induction(...)``        - natural-number induction for
                              ``forall n: Int. (n >= 0) -> P(n)``.

Formula proofs (used inside ``Have``):

* ``ForallElim(hyp, term)`` - instantiate a named universal hypothesis;
* ``SmtClaim(formula)``     - prove an intermediate formula with SMT;
* ``HypRef(name)``          - refer to an existing hypothesis.

The kernel itself is deterministic.  Z3 is used as an oracle for ``Smt`` and
``SmtClaim`` leaves; that part of the trusted base is documented explicitly in
``README.md``.  The agent is never trusted.
"""

from __future__ import annotations

import re
from dataclasses import dataclass, field
from typing import Optional, Union

from .fol import (
    BOOL,
    INT,
    SORTS,
    App,
    BoolConst,
    Definition,
    Expr,
    IntConst,
    Quant,
    Var,
    Add,
    Sub,
    Forall,
    Implies,
    Le,
    Ge,
    expr_from_dict,
    expr_to_dict,
    forall_instantiate,
    free_vars,
    smt_of_expr,
    smt_sort,
    subst,
    typecheck_expr,
    typecheck_formula,
    unfold,
    validate_definitions,
)
from .smt import run_smt2

# ---------------------------------------------------------------------------
# Proof terms
# ---------------------------------------------------------------------------


@dataclass(frozen=True)
class Smt:
    using: Optional[tuple[str, ...]] = None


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
class SmtClaim:
    formula: Expr
    using: Optional[tuple[str, ...]] = None


@dataclass(frozen=True)
class ForallElim:
    hyp: str
    term: Expr


@dataclass(frozen=True)
class HypRef:
    name: str


Proof = Union[Smt, ForallIntro, ImpliesIntro, Have, Induction]
FormulaProof = Union[SmtClaim, ForallElim, HypRef]

# Handy aliases.
SmtProof = Smt


class KernelError(Exception):
    pass


# ---------------------------------------------------------------------------
# Proof serialisation
# ---------------------------------------------------------------------------


def proof_to_dict(obj) -> dict:
    if isinstance(obj, Smt):
        return {
            "node": "smt",
            "using": list(obj.using) if obj.using is not None else None,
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
    if isinstance(obj, SmtClaim):
        return {
            "node": "smt_claim",
            "formula": expr_to_dict(obj.formula),
            "using": list(obj.using) if obj.using is not None else None,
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
    if node == "smt_claim":
        using = data.get("using")
        return SmtClaim(
            expr_from_dict(data["formula"]),
            tuple(using) if using is not None else None,
        )
    if node == "forall_elim":
        return ForallElim(str(data["hyp"]), expr_from_dict(data["term"]))
    if node == "hyp":
        return HypRef(str(data["name"]))
    raise ValueError(f"unknown proof node {node!r}")


def count_proof_nodes(obj) -> int:
    if isinstance(obj, (Smt, HypRef)):
        return 1
    if isinstance(obj, SmtClaim):
        return 1 + count_formula_nodes(obj.formula)
    if isinstance(obj, ForallElim):
        return 1 + count_formula_nodes(obj.term)
    if isinstance(obj, (ForallIntro, ImpliesIntro)):
        return 1 + count_proof_nodes(obj.body)
    if isinstance(obj, Have):
        return 1 + count_proof_nodes(obj.formula_proof) + count_proof_nodes(obj.body)
    if isinstance(obj, Induction):
        return 1 + count_proof_nodes(obj.base) + count_proof_nodes(obj.step)
    return 1


def count_formula_nodes(expr: Expr) -> int:
    if isinstance(expr, (IntConst, BoolConst, Var)):
        return 1
    if isinstance(expr, App):
        return 1 + sum(count_formula_nodes(a) for a in expr.args)
    if isinstance(expr, Quant):
        return 1 + count_formula_nodes(expr.body)
    return 1


# ---------------------------------------------------------------------------
# Kernel context and result
# ---------------------------------------------------------------------------


@dataclass
class KernelContext:
    variables: dict[str, str]
    formulas: dict[str, Expr]
    definitions: dict[str, Definition]
    timeout_ms: int = 10000

    def clone(self) -> "KernelContext":
        return KernelContext(
            dict(self.variables),
            dict(self.formulas),
            self.definitions,
            self.timeout_ms,
        )


@dataclass
class KernelResult:
    ok: bool
    error: Optional[str] = None
    smt_checks: int = 0
    smt_log: list[str] = field(default_factory=list)


# ---------------------------------------------------------------------------
# Kernel
# ---------------------------------------------------------------------------


class ProofKernel:
    def __init__(
        self,
        definitions: Optional[list[Definition]] = None,
        *,
        timeout_ms: int = 10000,
        max_proof_nodes: int = 5000,
        z3_path: Optional[str] = None,
    ) -> None:
        self.definitions = validate_definitions(definitions or [])
        self.timeout_ms = timeout_ms
        self.max_proof_nodes = max_proof_nodes
        self.z3_path = z3_path
        self.smt_checks = 0
        self.smt_log: list[str] = []

    # -- public entry point -------------------------------------------------
    def check(
        self,
        proof,
        variables: dict[str, str],
        assumptions: dict[str, Expr],
        goal: Expr,
    ) -> KernelResult:
        self.smt_checks = 0
        self.smt_log = []
        try:
            ctx = self._initial_context(variables, assumptions)
            normalized_goal = unfold(goal, self.definitions)
            typecheck_formula(normalized_goal, ctx.variables)
            nodes = count_proof_nodes(proof)
            if nodes > self.max_proof_nodes:
                raise KernelError(
                    f"proof has {nodes} nodes, exceeding the limit {self.max_proof_nodes}"
                )
            self._check_proof(proof, ctx, normalized_goal)
            return KernelResult(True, smt_checks=self.smt_checks, smt_log=list(self.smt_log))
        except (KernelError, ValueError, TypeError) as exc:
            return KernelResult(
                False,
                str(exc),
                smt_checks=self.smt_checks,
                smt_log=list(self.smt_log),
            )

    def _initial_context(
        self,
        variables: dict[str, str],
        assumptions: dict[str, Expr],
    ) -> KernelContext:
        for name, sort in variables.items():
            if not name:
                raise KernelError("empty variable name")
            if sort not in SORTS:
                raise KernelError(f"variable {name!r} has unknown sort {sort!r}")
        ctx = KernelContext(
            variables=dict(variables),
            formulas={},
            definitions=self.definitions,
            timeout_ms=self.timeout_ms,
        )
        for name, formula in assumptions.items():
            if not name:
                raise KernelError("empty hypothesis name")
            if name in ctx.formulas:
                raise KernelError(f"duplicate hypothesis {name!r}")
            normalized = unfold(formula, self.definitions)
            typecheck_formula(normalized, ctx.variables)
            ctx.formulas[name] = normalized
        return ctx

    # -- proof rules --------------------------------------------------------
    def _check_proof(self, proof, ctx: KernelContext, goal: Expr) -> None:
        if isinstance(proof, Smt):
            self._check_smt(ctx, goal, proof.using)
            return
        if isinstance(proof, ForallIntro):
            if not isinstance(goal, Quant) or goal.kind != "forall":
                raise KernelError("ForallIntro requires a forall goal")
            self._require_fresh_constant(proof.name, ctx, goal)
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
            "expected a goal proof (Smt/ForallIntro/ImpliesIntro/Have/Induction); "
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
        if not _is_nonneg_domain(domain, goal.var.name):
            raise KernelError(
                "Induction requires the antecedent to be n >= 0 (or 0 <= n)"
            )
        base_goal = subst(phi, {goal.var.name: IntConst(0)})
        typecheck_formula(base_goal, ctx.variables)
        self._check_proof(proof.base, ctx, base_goal)

        self._require_fresh_constant(proof.fresh, ctx, goal)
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
        if isinstance(fp, SmtClaim):
            formula = unfold(fp.formula, self.definitions)
            typecheck_formula(formula, ctx.variables)
            self._check_smt(ctx, formula, fp.using)
            return formula
        if isinstance(fp, ForallElim):
            if fp.hyp not in ctx.formulas:
                raise KernelError(f"unknown hypothesis {fp.hyp!r}")
            source = ctx.formulas[fp.hyp]
            if not isinstance(source, Quant) or source.kind != "forall":
                raise KernelError(f"hypothesis {fp.hyp!r} is not universally quantified")
            term = unfold(fp.term, self.definitions)
            sort = typecheck_expr(term, ctx.variables)
            if sort != source.var.sort:
                raise KernelError(
                    f"ForallElim: term has sort {sort}, expected {source.var.sort}"
                )
            result = forall_instantiate(source, term)
            typecheck_formula(result, ctx.variables)
            return result
        if isinstance(fp, HypRef):
            if fp.name not in ctx.formulas:
                raise KernelError(f"unknown hypothesis {fp.name!r}")
            return ctx.formulas[fp.name]
        raise KernelError(
            "expected a formula proof (SmtClaim/ForallElim/HypRef); "
            f"got {type(fp).__name__}"
        )

    # -- freshness and SMT ---------------------------------------------------
    def _require_fresh_constant(self, name: str, ctx: KernelContext, goal: Expr) -> None:
        if not name:
            raise KernelError("empty fresh constant name")
        if name in ctx.variables:
            raise KernelError(f"constant {name!r} is already declared")
        for formula in ctx.formulas.values():
            if name in free_vars(formula):
                raise KernelError(f"constant {name!r} occurs free in the context")
        if name in free_vars(goal):
            raise KernelError(f"constant {name!r} occurs free in the goal")

    def _selected_formulas(
        self,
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

    def _check_smt(
        self,
        ctx: KernelContext,
        goal: Expr,
        using: Optional[tuple[str, ...]],
    ) -> None:
        selected = self._selected_formulas(ctx, using)
        formulas = [formula for _, formula in selected]
        status, model, reason, output = self._run_smt(
            formulas,
            goal,
            ctx.variables,
        )
        self.smt_checks += 1
        self.smt_log.append(
            f"SMT goal {self._short(goal)}: {status}"
            + (f" ({reason})" if reason else "")
        )
        if status == "unsat":
            return
        if status == "sat":
            detail = f" model: {model}" if model else ""
            raise KernelError(f"SMT step failed: counterexample (sat){detail}")
        reason_text = f": {reason}" if reason else ""
        raise KernelError(f"SMT step failed: unknown{reason_text}")

    def _run_smt(
        self,
        formulas: list[Expr],
        goal: Expr,
        variables: dict[str, str],
    ) -> tuple[str, str, str, str]:
        # Collect all free variables used in the selected formulas and goal.
        free: dict[str, str] = {}
        for formula in [*formulas, goal]:
            for name, sort in free_vars(formula).items():
                if name not in variables:
                    raise KernelError(f"undeclared variable {name!r}")
                if variables[name] != sort:
                    raise KernelError(
                        f"variable {name!r} has sort {sort}, context says {variables[name]}"
                    )
                if name in free and free[name] != sort:
                    raise KernelError(f"conflicting sorts for variable {name!r}")
                free[name] = sort

        # User-friendly safe SMT names for free variables.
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
        # LEN is an uninterpreted function of arrays.  Declaring it even when
        # unused is harmless.
        lines.append("(declare-fun len ((Array Int Int)) Int)")
        for formula in formulas:
            try:
                text = smt_of_expr(formula, name_map)
            except ValueError as exc:
                raise KernelError(f"cannot encode formula for SMT: {exc}") from exc
            if text == "true":
                continue
            lines.append(f"(assert {text})")
        try:
            goal_text = smt_of_expr(goal, name_map)
        except ValueError as exc:
            raise KernelError(f"cannot encode goal for SMT: {exc}") from exc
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
        # unknown or error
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

    @staticmethod
    def _short(expr: Expr, limit: int = 160) -> str:
        from .fol import expr_str

        text = expr_str(expr)
        if len(text) > limit:
            return text[: limit - 3] + "..."
        return text


def _is_nonneg_domain(expr: Expr, var_name: str) -> bool:
    if not isinstance(expr, App) or len(expr.args) != 2:
        return False
    if expr.name == "<=":
        a, b = expr.args
        return isinstance(a, IntConst) and a.value == 0 and isinstance(b, Var) and b.name == var_name
    if expr.name == ">=":
        a, b = expr.args
        return isinstance(a, Var) and a.name == var_name and isinstance(b, IntConst) and b.value == 0
    return False


__all__ = [
    "Smt",
    "ForallIntro",
    "ImpliesIntro",
    "Have",
    "Induction",
    "SmtClaim",
    "ForallElim",
    "HypRef",
    "Proof",
    "FormulaProof",
    "KernelError",
    "KernelContext",
    "KernelResult",
    "ProofKernel",
    "proof_to_dict",
    "proof_from_dict",
    "count_proof_nodes",
]
