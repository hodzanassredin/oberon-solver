"""The agent side of the Phase-3 handoff.

The built-in :class:`HeuristicAgent` is deterministic and intentionally
untrusted: it only proposes proof terms.  The kernel verifies them.

The agent can:

* introduce top-level universals and implications;
* split conjunction antecedents into named hypotheses (via SMT claims);
* instantiate universally quantified context formulas with relevant terms;
* discharge the remaining goal with SMT;
* try natural-number induction when the goal has the corresponding shape.

An external/LLM agent can implement the same ``propose(packet, feedback)``
interface and plug into :class:`oberon_verifier.proof_engine.ProofEngine`.
"""

from __future__ import annotations

import json
import os
import signal
import subprocess
from typing import Optional

from .fol import (
    INT,
    SORTS,
    App,
    Expr,
    IntConst,
    Quant,
    Var,
    Add,
    contains_quantifier,
    count_nodes,
    expr_str,
    forall_instantiate,
    formula_key,
    free_vars,
    subst,
    unfold,
    validate_definitions,
)
from .proof_engine import HandoffPacket
from .proof_json import proof_from_dict
from .proof_kernel import (
    ForallElim,
    ForallIntro,
    Have,
    ImpliesIntro,
    Induction,
)
from .proof_oracle import Smt, SmtClaim


def _all_var_names(expr: Expr, out: set[str]) -> None:
    if isinstance(expr, Var):
        out.add(expr.name)
    elif isinstance(expr, App):
        for arg in expr.args:
            _all_var_names(arg, out)
    elif isinstance(expr, Quant):
        out.add(expr.var.name)
        _all_var_names(expr.body, out)


class NameGenerator:
    def __init__(self, used: set[str]) -> None:
        self.used = set(used)
        self._next: dict[str, int] = {}

    def fresh(self, base: str) -> str:
        if not base:
            base = "x"
        n = self._next.get(base, 0)
        while True:
            candidate = f"{base}_{n}"
            n += 1
            if candidate not in self.used:
                self.used.add(candidate)
                self._next[base] = n
                return candidate


def _is_nonneg_domain(expr: Expr, var_name: str) -> bool:
    if not isinstance(expr, App) or len(expr.args) != 2:
        return False
    if expr.name == ">=":
        a, b = expr.args
        return isinstance(a, Var) and a.name == var_name and isinstance(b, IntConst) and b.value == 0
    if expr.name == "<=":
        a, b = expr.args
        return isinstance(a, IntConst) and a.value == 0 and isinstance(b, Var) and b.name == var_name
    return False


class HeuristicAgent:
    def __init__(self, *, term_cap: int = 20, max_instances: int = 800) -> None:
        self.term_cap = term_cap
        self.max_instances = max_instances
        self._attempt = 0

    # -- public interface ---------------------------------------------------
    def propose(self, packet: HandoffPacket, feedback: Optional[str] = None):
        if feedback is None:
            self._attempt = 0
        self._attempt += 1

        defs = validate_definitions(packet.definitions)
        context = {
            name: unfold(formula, defs)
            for name, formula in packet.all_named_formulas().items()
        }
        goal = unfold(packet.goal, defs)
        variables = dict(packet.variables)

        used: set[str] = set(variables) | set(context) | {d.name for d in defs.values()}
        for formula in [goal, *context.values()]:
            used.update(free_vars(formula))
            _all_var_names(formula, used)
        names = NameGenerator(used)

        if self._attempt == 1:
            hypothesis = self._prove(goal, context, variables, names, self.term_cap)
            if hypothesis is None and self._is_induction_goal(goal):
                hypothesis = self._prove_induction(
                    goal, context, variables, names, self.term_cap
                )
            return hypothesis
        if self._attempt == 2 and self._is_induction_goal(goal):
            return self._prove_induction(
                goal,
                context,
                variables,
                names,
                max(self.term_cap, 40),
            )
        return self._prove(goal, context, variables, names, max(self.term_cap, 40))

    # -- goal-directed proof construction ----------------------------------
    def _prove(
        self,
        goal: Expr,
        context: dict[str, Expr],
        variables: dict[str, str],
        names: NameGenerator,
        term_cap: int,
    ):
        # forall introduction
        if isinstance(goal, Quant) and goal.kind == "forall":
            fresh = names.fresh(goal.var.name + "_c")
            new_goal = subst(goal.body, {goal.var.name: Var(fresh, goal.var.sort)})
            variables2 = dict(variables)
            variables2[fresh] = goal.var.sort
            body = self._prove(new_goal, context, variables2, names, term_cap)
            if body is None:
                return None
            return ForallIntro(fresh, body)

        # implication introduction; conjunction antecedents are flattened so
        # that the prover can use the individual assumptions.
        if isinstance(goal, App) and goal.name == "=>" and len(goal.args) == 2:
            antecedent, consequent = goal.args
            h_name = names.fresh("h")
            context2 = dict(context)
            context2[h_name] = antecedent
            conjunct_steps: list[tuple[str, Expr]] = []
            if isinstance(antecedent, App) and antecedent.name == "and" and antecedent.args:
                for arg in antecedent.args:
                    cname = names.fresh("h_conj")
                    context2[cname] = arg
                    conjunct_steps.append((cname, arg))
            inner = self._prove(consequent, context2, variables, names, term_cap)
            if inner is None:
                return None
            body = inner
            for cname, arg in reversed(conjunct_steps):
                body = Have(cname, SmtClaim(arg), body)
            return ImpliesIntro(h_name, body)

        return self._prove_leaf(goal, context, variables, names, term_cap)

    def _prove_leaf(
        self,
        goal: Expr,
        context: dict[str, Expr],
        variables: dict[str, str],
        names: NameGenerator,
        term_cap: int,
    ):
        terms = self._collect_terms(goal, context, term_cap)
        sources = [
            (name, formula)
            for name, formula in context.items()
            if isinstance(formula, Quant) and formula.kind == "forall"
        ]

        steps: list[tuple[str, object]] = []
        ground_instance_names: list[str] = []
        budget = self.max_instances

        def rec(source_name: str, formula: Expr) -> None:
            nonlocal budget
            if not (isinstance(formula, Quant) and formula.kind == "forall"):
                return
            candidate_terms = terms.get(formula.var.sort, [])
            for term in candidate_terms:
                if budget <= 0:
                    return
                budget -= 1
                try:
                    new_formula = forall_instantiate(formula, term)
                except ValueError:
                    continue
                new_name = names.fresh("inst_" + source_name)
                steps.append((new_name, ForallElim(source_name, term)))
                if isinstance(new_formula, Quant) and new_formula.kind == "forall":
                    rec(new_name, new_formula)
                elif not contains_quantifier(new_formula):
                    ground_instance_names.append(new_name)

        for source_name, formula in sources:
            rec(source_name, formula)

        ground_context_names = [
            name
            for name, formula in context.items()
            if not contains_quantifier(formula)
        ]
        using = tuple(ground_context_names + ground_instance_names)
        proof = Smt(using=using)
        for step_name, formula_proof in reversed(steps):
            proof = Have(step_name, formula_proof, proof)
        return proof

    def _collect_terms(
        self,
        goal: Expr,
        context: dict[str, Expr],
        term_cap: int,
    ) -> dict[str, list[Expr]]:
        buckets: dict[str, dict[str, Expr]] = {}

        def add(expr: Expr) -> None:
            if isinstance(expr, Quant):
                return
            if expr.sort in SORTS:
                buckets.setdefault(expr.sort, {})[formula_key(expr)] = expr
            if isinstance(expr, App):
                for arg in expr.args:
                    add(arg)

        for formula in [goal, *context.values()]:
            if not contains_quantifier(formula):
                add(formula)
            # Free constants of quantified formulas are legal instantiation
            # terms even though the formula itself is not used in SMT.
            for name, sort in free_vars(formula).items():
                if sort in SORTS:
                    var = Var(name, sort)
                    buckets.setdefault(sort, {})[formula_key(var)] = var

        for constant in (0, 1):
            value = IntConst(constant)
            buckets.setdefault(INT, {})[formula_key(value)] = value

        result: dict[str, list[Expr]] = {}
        for sort, bucket in buckets.items():
            items = list(bucket.values())
            items.sort(key=lambda e: (count_nodes(e), expr_str(e)))
            result[sort] = items[:term_cap]
        return result

    # -- natural-number induction fallback ---------------------------------
    @staticmethod
    def _is_induction_goal(goal: Expr) -> bool:
        if not (isinstance(goal, Quant) and goal.kind == "forall" and goal.var.sort == INT):
            return False
        body = goal.body
        if not (isinstance(body, App) and body.name == "=>" and len(body.args) == 2):
            return False
        return _is_nonneg_domain(body.args[0], goal.var.name)

    def _prove_induction(
        self,
        goal: Expr,
        context: dict[str, Expr],
        variables: dict[str, str],
        names: NameGenerator,
        term_cap: int,
    ):
        if not self._is_induction_goal(goal):
            return None
        assert isinstance(goal, Quant)
        body = goal.body
        assert isinstance(body, App)
        domain, phi = body.args

        fresh = names.fresh("ind_k")
        while True:
            ih_name = names.fresh("ih")
            if ih_name + "_domain" not in context:
                break

        base_goal = subst(phi, {goal.var.name: IntConst(0)})
        base_proof = self._prove(base_goal, context, variables, names, term_cap)
        if base_proof is None:
            return None

        k = Var(fresh, INT)
        ih_formula = subst(phi, {goal.var.name: k})
        domain_formula = subst(domain, {goal.var.name: k})
        step_goal = subst(phi, {goal.var.name: Add(k, IntConst(1))})
        context_step = dict(context)
        context_step[ih_name] = ih_formula
        context_step[ih_name + "_domain"] = domain_formula
        variables_step = dict(variables)
        variables_step[fresh] = INT
        step_proof = self._prove(step_goal, context_step, variables_step, names, term_cap)
        if step_proof is None:
            return None
        return Induction(
            fresh=fresh,
            ih_name=ih_name,
            base=base_proof,
            step=step_proof,
        )


class ExternalAgent:
    """Adapter for an external (e.g. LLM) agent process.

    The process receives a JSON object ``{"packet": ..., "feedback": ...}``
    on stdin and must print a proof-term JSON object on stdout (or an empty
    output to decline).  The output is still checked by the kernel.
    """

    def __init__(self, command: str, *, timeout_s: float = 60.0) -> None:
        self.command = command
        self.timeout_s = timeout_s

    def propose(self, packet: HandoffPacket, feedback: Optional[str] = None):
        payload = {
            "packet": packet.to_dict(),
            "feedback": feedback,
        }
        # Run the agent in its own process group so that a timeout kills the
        # whole tree (``shell=True`` would otherwise leave grandchildren).
        proc = subprocess.Popen(
            self.command,
            shell=True,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            start_new_session=True,
        )
        try:
            stdout, stderr = proc.communicate(
                json.dumps(payload, ensure_ascii=False), timeout=self.timeout_s
            )
        except subprocess.TimeoutExpired as exc:
            _kill_process_group(proc)
            raise RuntimeError(f"external agent timed out: {exc}") from exc
        except BaseException:
            _kill_process_group(proc)
            raise
        if proc.returncode != 0:
            raise RuntimeError(
                f"external agent failed with exit code {proc.returncode}: {stderr.strip()}"
            )
        text = stdout.strip()
        if not text:
            return None
        data = json.loads(text)
        if isinstance(data, dict) and "proof" in data and "node" not in data:
            data = data["proof"]
        return proof_from_dict(data)


def _kill_process_group(proc: subprocess.Popen) -> None:
    try:
        os.killpg(proc.pid, signal.SIGKILL)
    except (ProcessLookupError, PermissionError):
        pass
    try:
        proc.communicate(timeout=5)
    except subprocess.TimeoutExpired:
        pass


__all__ = ["NameGenerator", "HeuristicAgent", "ExternalAgent"]
