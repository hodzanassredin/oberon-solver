from __future__ import annotations

import ast
import contextlib
import io
import json
import tempfile
import time
import unittest
import warnings
from pathlib import Path

from oberon_verifier.fol import (
    BOOL,
    INT,
    Add,
    And,
    App,
    BoolConst,
    Definition,
    Eq,
    Forall,
    Gt,
    Implies,
    IntConst,
    Le,
    Len,
    Lt,
    Neq,
    Select,
    Var,
    Ge,
)
from oberon_verifier.proof_agent import HeuristicAgent
from oberon_verifier.proof_cli import main as proof_cli_main
from oberon_verifier.proof_engine import (
    HandoffPacket,
    LemmaCache,
    ProofEngine,
    classify_packet,
)
from oberon_verifier.proof_json import (
    count_proof_nodes,
    proof_from_dict,
    proof_to_dict,
)
from oberon_verifier.proof_kernel import (
    ForallElim,
    Have,
    Hyp,
    Induction,
    OracleLemma,
    ProofKernel,
)
from oberon_verifier.proof_oracle import Smt
from oberon_verifier.errors import Pos, SolverError
from oberon_verifier.smt import Obligation, ObligationResult, SMTBuilder, find_z3
from oberon_verifier.verifier import _solve_obligation

ROOT = Path(__file__).resolve().parent.parent


def z3_available() -> bool:
    try:
        find_z3()
        return True
    except SolverError:
        return False


def goal114_packet() -> HandoffPacket:
    raw = (ROOT / "examples" / "binary_search_goal114.json").read_text(encoding="utf-8")
    return HandoffPacket.from_dict(json.loads(raw))


class PacketTests(unittest.TestCase):
    def test_goal114_packet_roundtrip(self) -> None:
        packet = goal114_packet()
        packet.validate()
        again = HandoffPacket.from_dict(packet.to_dict())
        self.assertEqual(again.to_dict(), packet.to_dict())
        self.assertEqual(len(packet.definitions), 3)
        names = [d.name for d in packet.definitions]
        self.assertIn("IsSorted", names)
        self.assertIn("AllLess", names)

    def test_classifier(self) -> None:
        ground = HandoffPacket(goal=Eq(Add(IntConst(1), IntConst(1)), IntConst(2)))
        self.assertEqual(classify_packet(ground).method, "smt")
        self.assertEqual(classify_packet(goal114_packet()).method, "agent")


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class KernelTests(unittest.TestCase):
    def kernel(self) -> ProofKernel:
        return ProofKernel([], max_proof_nodes=5000)

    def test_oracle_lemma_rule(self) -> None:
        kernel = self.kernel()
        goal = Eq(Add(IntConst(1), IntConst(1)), IntConst(2))
        lemma = Implies(BoolConst(True), goal)
        result = kernel.check(
            OracleLemma("arith"),
            {},
            {"arith": lemma},
            goal,
        )
        self.assertTrue(result.ok, result.error)

    def test_hyp_rule_and_wrong_lemma_rejection(self) -> None:
        kernel = self.kernel()
        goal = Eq(IntConst(0), IntConst(0))
        self.assertTrue(kernel.check(Hyp("h"), {}, {"h": goal}, goal).ok)
        result = kernel.check(
            OracleLemma("arith"),
            {},
            {"arith": Implies(BoolConst(True), Eq(IntConst(1), IntConst(1)))},
            Eq(IntConst(0), IntConst(0)),
        )
        self.assertFalse(result.ok)
        self.assertIn("consequent", result.error or "")

    def test_forall_elim(self) -> None:
        x = Var("x", INT)
        y = Var("y", INT)
        h = Forall(x, Gt(Add(x, IntConst(1)), x))
        goal = Gt(Add(y, IntConst(1)), y)
        proof = Have("inst", ForallElim("h", y), Hyp("inst"))
        result = self.kernel().check(proof, {"y": INT}, {"h": h}, goal)
        self.assertTrue(result.ok, result.error)

    def test_forall_elim_sort_mismatch(self) -> None:
        b = Var("b", BOOL)
        x = Var("x", INT)
        h = Forall(b, Eq(b, b))
        proof = Have("inst", ForallElim("h", x), Hyp("h"))
        result = self.kernel().check(
            proof,
            {"x": INT},
            {"h": h},
            Eq(IntConst(0), IntConst(0)),
        )
        self.assertFalse(result.ok)
        self.assertIn("sort", result.error or "")

    def test_induction_rule(self) -> None:
        n = Var("n", INT)
        goal = Forall(n, Implies(Ge(n, IntConst(0)), Gt(Add(n, IntConst(1)), n)))
        base_goal = Gt(Add(IntConst(0), IntConst(1)), IntConst(0))
        k = Var("k", INT)
        step_goal = Gt(Add(Add(k, IntConst(1)), IntConst(1)), Add(k, IntConst(1)))
        assumptions = {
            "base_lem": Implies(BoolConst(True), base_goal),
            "step_lem": Forall(k, Implies(Ge(k, IntConst(0)), step_goal)),
        }
        proof = Induction(
            fresh="k",
            ih_name="ih",
            base=OracleLemma("base_lem"),
            step=OracleLemma(
                "step_lem",
                terms=(Var("k", INT),),
                hypotheses=("ih_domain",),
            ),
        )
        result = self.kernel().check(proof, {}, assumptions, goal)
        self.assertTrue(result.ok, result.error)

    def test_induction_without_matching_lemma_is_rejected(self) -> None:
        n = Var("n", INT)
        goal = Forall(n, Implies(Ge(n, IntConst(0)), Gt(Add(n, IntConst(1)), n)))
        proof = Induction(
            fresh="k",
            ih_name="ih",
            base=OracleLemma("missing"),
            step=OracleLemma("missing"),
        )
        result = self.kernel().check(proof, {}, {}, goal)
        self.assertFalse(result.ok)
        self.assertIn("unknown oracle lemma", result.error or "")


class KernelBoundaryTests(unittest.TestCase):
    def test_kernel_does_not_import_smt_or_z3(self) -> None:
        source = (ROOT / "oberon_verifier" / "proof_kernel.py").read_text(encoding="utf-8")
        tree = ast.parse(source)
        modules: set[str] = set()
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                modules.update(alias.name for alias in node.names)
            elif isinstance(node, ast.ImportFrom):
                modules.add(node.module or "")
        self.assertFalse(any("smt" in module.lower() for module in modules))
        self.assertFalse(any("z3" in module.lower() for module in modules))
        self.assertNotIn("run_smt2", source)
        self.assertNotIn("z3", source.lower())


@unittest.skipUnless(z3_available(), "Z3 is not available; run scripts/fetch_z3.sh")
class EngineTests(unittest.TestCase):
    def test_binary_search_goal_114(self) -> None:
        packet = goal114_packet()
        outcome = ProofEngine(agent=HeuristicAgent(), timeout_ms=10000).prove(packet)
        self.assertEqual(outcome.status, "proved", outcome.message)
        self.assertEqual(outcome.method, "agent+kernel")
        self.assertEqual(outcome.attempts, 1)
        self.assertIsNotNone(outcome.classification)
        self.assertEqual(outcome.classification.method, "agent")
        self.assertIsNotNone(outcome.kernel_result)
        assert outcome.kernel_result is not None
        self.assertTrue(outcome.kernel_result.ok)
        self.assertGreater(outcome.smt_checks, 0)
        self.assertTrue(outcome.oracle_lemmas)
        self.assertIsNotNone(outcome.structural_proof)
        self.assertIsNotNone(outcome.proof)
        # The proof term must survive JSON serialisation.
        assert outcome.proof is not None
        encoded = proof_to_dict(outcome.proof)
        decoded = proof_from_dict(encoded)
        self.assertEqual(count_proof_nodes(decoded), count_proof_nodes(outcome.proof))

    def test_feedback_loop_agent_proposes_rejected_then_valid(self) -> None:
        packet = goal114_packet()

        class FlakyAgent:
            def __init__(self) -> None:
                self.inner = HeuristicAgent()
                self.feedbacks: list[str | None] = []

            def propose(self, packet, feedback=None):
                self.feedbacks.append(feedback)
                if len(self.feedbacks) == 1:
                    return Have(
                        "bad",
                        ForallElim("no_such_hypothesis", Var("i", INT)),
                        Smt(),
                    )
                return self.inner.propose(packet, feedback)

        agent = FlakyAgent()
        outcome = ProofEngine(agent=agent, timeout_ms=10000, max_attempts=2).prove(packet)
        self.assertEqual(outcome.status, "proved", outcome.message)
        self.assertEqual(outcome.attempts, 2)
        self.assertIsNotNone(agent.feedbacks[1])
        self.assertIn("no_such_hypothesis", agent.feedbacks[1] or "")

    def test_cache_reuse_and_closed_lemma(self) -> None:
        x = Var("x", INT)
        goal = Forall(x, Implies(Ge(x, IntConst(0)), Gt(Add(x, IntConst(1)), x)))
        packet = HandoffPacket(goal=goal)

        with tempfile.TemporaryDirectory() as tmp:
            cache_path = Path(tmp) / "cache.json"
            cache = LemmaCache(cache_path)
            first = ProofEngine(cache=cache, agent=HeuristicAgent()).prove(packet)
            self.assertEqual(first.status, "proved", first.message)
            self.assertEqual(first.method, "agent+kernel")
            self.assertTrue(cache.closed_lemmas())

            cache2 = LemmaCache(cache_path)
            second = ProofEngine(cache=cache2, agent=HeuristicAgent()).prove(packet)
            self.assertEqual(second.status, "proved", second.message)
            self.assertEqual(second.method, "cache")
            self.assertTrue(second.cached)

            # A different packet with the same goal can use the closed lemma
            # as an axiom.  packet_key differs because of the extra assumption.
            variant = HandoffPacket(
                goal=goal,
                assumptions={"h_true": Eq(IntConst(0), IntConst(0))},
            )
            third = ProofEngine(cache=cache2, agent=HeuristicAgent()).prove(variant)
            self.assertEqual(third.status, "proved", third.message)
            self.assertEqual(third.method, "cached_lemma")
            self.assertTrue(third.cached)

    def test_cache_versions_and_stale_lemma_revalidation(self) -> None:
        x = Var("x", INT)
        goal = Forall(x, Implies(Ge(x, IntConst(0)), Gt(Add(x, IntConst(1)), x)))
        packet = HandoffPacket(goal=goal)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "cache.json"
            cache = LemmaCache(path)
            first = ProofEngine(cache=cache, agent=HeuristicAgent()).prove(packet)
            self.assertEqual(first.status, "proved", first.message)
            raw = json.loads(path.read_text(encoding="utf-8"))
            self.assertIn("tool", raw.get("versions", {}))
            self.assertIn("kernel", raw.get("versions", {}))
            self.assertIn("z3_binary", raw.get("versions", {}))
            self.assertIn("z3_python", raw.get("versions", {}))
            entries = raw.get("closed_lemmas", {})
            self.assertTrue(entries)
            for entry in entries.values():
                entry["versions"] = {
                    "tool": "old-tool",
                    "kernel": "old-kernel",
                    "z3_binary": "old-z3-binary",
                    "z3_python": "old-z3-python",
                }
            path.write_text(
                json.dumps(raw, ensure_ascii=False, indent=2, sort_keys=True),
                encoding="utf-8",
            )
            cache2 = LemmaCache(path)
            variant = HandoffPacket(
                goal=goal,
                assumptions={"h_true": Gt(IntConst(1), IntConst(0))},
            )
            second = ProofEngine(cache=cache2, agent=HeuristicAgent()).prove(variant)
            self.assertEqual(second.status, "proved", second.message)
            self.assertEqual(second.method, "cached_lemma")
            self.assertTrue(second.cached)
            updated = json.loads(path.read_text(encoding="utf-8"))
            for entry in updated["closed_lemmas"].values():
                self.assertEqual(entry["versions"]["tool"], raw["versions"]["tool"])
                self.assertEqual(entry["versions"]["kernel"], raw["versions"]["kernel"])
                self.assertEqual(entry["versions"]["z3_binary"], raw["versions"]["z3_binary"])
                self.assertEqual(entry["versions"]["z3_python"], raw["versions"]["z3_python"])

    def test_malformed_cache_entry_warns_loudly(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "cache.json"
            path.write_text(
                json.dumps(
                    {
                        "version": 2,
                        "versions": {},
                        "proofs": {},
                        "closed_lemmas": {
                            "broken-key": {
                                "name": "broken_lemma",
                                "formula": "not-an-expression-dict",
                            }
                        },
                    }
                ),
                encoding="utf-8",
            )
            cache = LemmaCache(path)
            with warnings.catch_warnings(record=True) as caught:
                warnings.simplefilter("always")
                entries = cache.closed_lemma_entries()
            self.assertEqual(entries, [])
            self.assertTrue(
                any(
                    "CACHE_ENTRY_UNRECOVERABLE" in str(item.message)
                    and "broken_lemma" in str(item.message)
                    for item in caught
                ),
                [str(item.message) for item in caught],
            )

    def test_unrecoverable_legacy_lemma_warns_loudly(self) -> None:
        x = Var("x", INT)
        goal = Forall(x, Implies(Ge(x, IntConst(0)), Gt(Add(x, IntConst(1)), x)))
        packet = HandoffPacket(goal=goal)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "cache.json"
            cache = LemmaCache(path)
            first = ProofEngine(cache=cache, agent=HeuristicAgent()).prove(packet)
            self.assertEqual(first.status, "proved", first.message)
            raw = json.loads(path.read_text(encoding="utf-8"))
            entry = next(iter(raw["closed_lemmas"].values()))
            name = entry["name"]
            entry.pop("packet", None)
            entry.pop("proof", None)
            entry["versions"] = None
            path.write_text(
                json.dumps(raw, ensure_ascii=False, indent=2, sort_keys=True),
                encoding="utf-8",
            )
            variant = HandoffPacket(
                goal=goal,
                assumptions={"h_true": Gt(IntConst(1), IntConst(0))},
            )
            with warnings.catch_warnings(record=True) as caught:
                warnings.simplefilter("always")
                outcome = ProofEngine(
                    cache=LemmaCache(path), agent=HeuristicAgent()
                ).prove(variant)
            self.assertEqual(outcome.status, "proved", outcome.message)
            messages = [str(item.message) for item in caught]
            self.assertTrue(
                any(
                    "LEGACY_UNRECOVERABLE" in message
                    and name in message
                    and "missing" in message
                    for message in messages
                ),
                messages,
            )

    def test_unknown_obligation_falls_back_to_proof_engine(self) -> None:
        class UnknownSolver:
            def check_obligation(self, builder, obligation):
                return ObligationResult(
                    obligation,
                    "unknown",
                    [],
                    reason="simulated timeout",
                )

        obligation = Obligation(
            label="test",
            kind="assert",
            pos=Pos(1, 1),
            assumptions=[],
            goal="(= 1 1)",
            trap_code=None,
            proc_name="P",
            description="test",
            seq=1,
        )
        result = _solve_obligation(
            UnknownSolver(),
            ProofEngine(agent=HeuristicAgent()),
            SMTBuilder(),
            obligation,
        )
        self.assertEqual(result.status, "proved")
        self.assertIn("UNKNOWN fallback", result.reason or "")

    def test_agent_failure_remains_unknown(self) -> None:
        class UnknownSolver:
            def check_obligation(self, builder, obligation):
                return ObligationResult(
                    obligation,
                    "unknown",
                    [],
                    reason="simulated timeout",
                )

        class FailingAgent:
            def propose(self, packet, feedback=None):
                raise RuntimeError("agent crashed")

        obligation = Obligation(
            label="test",
            kind="assert",
            pos=Pos(1, 1),
            assumptions=[],
            goal="(forall ((x Int)) (=> (>= x 0) (> (+ x 1) x)))",
            trap_code=None,
            proc_name="P",
            description="test",
            seq=1,
        )
        result = _solve_obligation(
            UnknownSolver(),
            ProofEngine(agent=FailingAgent()),
            SMTBuilder(),
            obligation,
        )
        self.assertEqual(result.status, "unknown")
        self.assertIn("agent attempted, no proof", result.reason or "")

    def test_kernel_rejected_agent_proof_remains_unknown(self) -> None:
        class UnknownSolver:
            def check_obligation(self, builder, obligation):
                return ObligationResult(
                    obligation,
                    "unknown",
                    [],
                    reason="simulated timeout",
                )

        class InvalidAgent:
            def propose(self, packet, feedback=None):
                return Hyp("missing_hypothesis")

        obligation = Obligation(
            label="test",
            kind="assert",
            pos=Pos(1, 1),
            assumptions=[],
            goal="(forall ((x Int)) (=> (>= x 0) (> (+ x 1) x)))",
            trap_code=None,
            proc_name="P",
            description="test",
            seq=1,
        )
        result = _solve_obligation(
            UnknownSolver(),
            ProofEngine(agent=InvalidAgent()),
            SMTBuilder(),
            obligation,
        )
        self.assertEqual(result.status, "unknown")
        self.assertIn("agent attempted, no proof", result.reason or "")

    def test_builtin_agent_unknown_hints_external_agent(self) -> None:
        class UnknownSolver:
            def check_obligation(self, builder, obligation):
                return ObligationResult(
                    obligation,
                    "unknown",
                    [],
                    reason="simulated timeout",
                )

        obligation = Obligation(
            label="test",
            kind="assert",
            pos=Pos(1, 1),
            assumptions=[],
            goal="(forall ((x Int)) (= x (+ x 1)))",
            trap_code=None,
            proc_name="P",
            description="test",
            seq=1,
        )
        result = _solve_obligation(
            UnknownSolver(),
            ProofEngine(),
            SMTBuilder(),
            obligation,
        )
        self.assertEqual(result.status, "unknown")
        self.assertIn("--agent-cmd", result.reason or "")

    def test_agent_timeout_is_enforced(self) -> None:
        class HangingAgent:
            def propose(self, packet, feedback=None):
                time.sleep(5)
                return None

        x = Var("x", INT)
        goal = Forall(x, Implies(Ge(x, IntConst(0)), Gt(Add(x, IntConst(1)), x)))
        packet = HandoffPacket(goal=goal)
        outcome = ProofEngine(
            agent=HangingAgent(),
            agent_timeout_s=0.05,
            max_attempts=1,
        ).prove(packet)
        self.assertEqual(outcome.status, "unproven")
        self.assertIn("timed out", outcome.message)

    def test_fol_bridge_failure_is_reported_on_unknown(self) -> None:
        class UnknownSolver:
            def check_obligation(self, builder, obligation):
                return ObligationResult(
                    obligation,
                    "unknown",
                    [],
                    reason="simulated timeout",
                )

        obligation = Obligation(
            label="test",
            kind="assert",
            pos=Pos(1, 1),
            assumptions=[],
            goal="(= (ite true 1 2) 2)",
            trap_code=None,
            proc_name="P",
            description="test",
            seq=1,
        )
        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter("always")
            result = _solve_obligation(
                UnknownSolver(),
                ProofEngine(agent=HeuristicAgent()),
                SMTBuilder(),
                obligation,
            )
        self.assertEqual(result.status, "unknown")
        self.assertIn("proof fallback unavailable", result.reason or "")
        self.assertIn("ite", result.reason or "")
        self.assertTrue(
            any("proof fallback unavailable" in str(item.message) for item in caught)
        )

    def test_simple_goal_uses_smt(self) -> None:
        packet = HandoffPacket(goal=Eq(Add(IntConst(1), IntConst(1)), IntConst(2)))
        outcome = ProofEngine(agent=HeuristicAgent()).prove(packet)
        self.assertEqual(outcome.status, "proved", outcome.message)
        self.assertEqual(outcome.method, "smt")
        self.assertEqual(outcome.classification.method, "smt")
        self.assertGreater(outcome.smt_checks, 0)
        self.assertTrue(outcome.oracle_lemmas)
        self.assertIsNotNone(outcome.structural_proof)

    def test_false_goal_is_rejected(self) -> None:
        packet = HandoffPacket(goal=Eq(IntConst(1), IntConst(2)))
        outcome = ProofEngine(
            agent=HeuristicAgent(),
            max_attempts=1,
        ).prove(packet)
        self.assertEqual(outcome.status, "unproven")
        self.assertIn("SMT step failed", outcome.message)

    def test_proof_cli_goal114(self) -> None:
        out = io.StringIO()
        err = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = proof_cli_main(
                [str(ROOT / "examples" / "binary_search_goal114.json"), "--json"]
            )
        self.assertEqual(code, 0, err.getvalue())
        data = json.loads(out.getvalue())
        self.assertEqual(data["status"], "proved")
        self.assertEqual(data["method"], "agent+kernel")


if __name__ == "__main__":
    unittest.main()


class EngineCrashAndAgentKillTests(unittest.TestCase):
    def _unknown_obligation(self):
        return Obligation(
            label="test",
            kind="assert",
            pos=Pos(1, 1),
            assumptions=[],
            goal="(= 1 1)",
            trap_code=None,
            proc_name="P",
            description="test",
            seq=1,
        )

    def test_engine_crash_is_reported_not_swallowed(self) -> None:
        class UnknownSolver:
            def check_obligation(self, builder, obligation):
                return ObligationResult(obligation, "unknown", [], reason="simulated")

        class CrashingEngine:
            agent = None

            def prove(self, packet):
                raise RuntimeError("boom in engine")

        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter("always")
            result = _solve_obligation(
                UnknownSolver(), CrashingEngine(), SMTBuilder(), self._unknown_obligation()
            )
        self.assertEqual(result.status, "unknown")
        self.assertIn("proof engine crashed", result.reason or "")
        self.assertIn("boom in engine", result.reason or "")
        self.assertTrue(any("boom in engine" in str(w.message) for w in caught))

    def test_external_agent_timeout_kills_grandchildren(self) -> None:
        from oberon_verifier.proof_agent import ExternalAgent

        with tempfile.TemporaryDirectory() as tmp:
            marker = Path(tmp) / "alive"
            # The shell starts a child that would write the marker after 2 s.
            command = f"sh -c 'sleep 2; touch {marker}' ; true"
            agent = ExternalAgent(command, timeout_s=0.3)
            packet = HandoffPacket.from_dict(
                json.loads(Path("examples/binary_search_goal114.json").read_text())
            )
            with self.assertRaises(RuntimeError):
                agent.propose(packet)
            time.sleep(2.5)
            self.assertFalse(marker.exists(), "agent subprocess survived the timeout")
