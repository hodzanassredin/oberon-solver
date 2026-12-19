"""SMT-LIB encoding helpers and the Z3 backend."""

from __future__ import annotations

import os
import re
import shutil
import subprocess
from dataclasses import dataclass
from pathlib import Path
from typing import Optional

from .errors import Pos, SolverError


# ---------------------------------------------------------------------------
# SMT terms and declarations
# ---------------------------------------------------------------------------


def smt_int(value: int) -> str:
    return str(value) if value >= 0 else f"(- {abs(value)})"


def smt_bool(value: bool) -> str:
    return "true" if value else "false"


def smt_and(terms: list[str]) -> str:
    if not terms:
        return "true"
    if len(terms) == 1:
        return terms[0]
    return f"(and {' '.join(terms)})"


def smt_or(terms: list[str]) -> str:
    if not terms:
        return "false"
    if len(terms) == 1:
        return terms[0]
    return f"(or {' '.join(terms)})"


class SMTBuilder:
    """Tracks SMT declarations and their mapping back to source variables."""

    def __init__(self) -> None:
        self.declarations: dict[str, str] = {}
        self.origins: dict[str, str] = {}
        self._counter = 0

    @staticmethod
    def _sanitize(hint: str) -> str:
        text = re.sub(r"[^A-Za-z0-9_]", "_", hint)
        text = re.sub(r"_+", "_", text).strip("_")
        if not text:
            text = "v"
        # Always use a private prefix so user identifiers cannot collide with
        # SMT-LIB reserved words or built-in function names (and, or, select,
        # store, div, mod, ...).
        return "v_" + text

    def declare(self, hint: str, sort: str, origin: str = "") -> str:
        base = self._sanitize(hint)
        name = base
        while name in self.declarations:
            self._counter += 1
            name = f"{base}_{self._counter}"
        self.declarations[name] = sort
        self.origins[name] = origin or hint
        return name

    def used_names(self, text: str) -> list[str]:
        names: list[str] = []
        for name in self.declarations:
            if re.search(rf"(?<![A-Za-z0-9_]){re.escape(name)}(?![A-Za-z0-9_])", text):
                names.append(name)
        return sorted(names)

    def build_query(self, assumptions: list[str], goal: str, timeout_ms: Optional[int] = None) -> str:
        combined = [a for a in assumptions if a != "true"]
        all_text = smt_and(combined) + " " + goal
        used = self.used_names(all_text)

        lines = ["(set-logic ALL)", "(set-option :produce-models true)"]
        if timeout_ms is not None and timeout_ms > 0:
            lines.append(f"(set-option :timeout {timeout_ms})")
        for name in used:
            lines.append(f"(declare-const {name} {self.declarations[name]})")
        if combined:
            if len(combined) == 1:
                lines.append(f"(assert {combined[0]})")
            else:
                lines.append(f"(assert (and {' '.join(combined)}))")
        lines.append(f"(assert (not {goal}))")
        lines.append("(check-sat)")
        return "\n".join(lines) + "\n"


# ---------------------------------------------------------------------------
# Obligations and results
# ---------------------------------------------------------------------------


@dataclass
class Obligation:
    label: str
    kind: str
    pos: Pos
    assumptions: list[str]
    goal: str
    trap_code: Optional[int]
    proc_name: str
    description: str
    seq: int


@dataclass
class ModelBinding:
    name: str
    sort: str
    value: str
    origin: str = ""


@dataclass
class QueryResult:
    status: str  # "proved", "failed", "unknown"
    model: list[ModelBinding]
    reason: Optional[str] = None
    output: str = ""


@dataclass
class ObligationResult:
    obligation: Obligation
    status: str  # "proved", "failed", "unknown"
    model: list[ModelBinding]
    reason: Optional[str] = None
    output: str = ""


# ---------------------------------------------------------------------------
# Z3 backend
# ---------------------------------------------------------------------------


def find_z3(explicit: Optional[str] = None) -> tuple[str, Optional[str]]:
    """Return (z3 executable, library directory to add to LD_LIBRARY_PATH)."""
    repo_root = Path(__file__).resolve().parent.parent
    candidates: list[Path] = []
    if explicit:
        candidates.append(Path(explicit))
    env_z3 = os.environ.get("Z3")
    if env_z3:
        candidates.append(Path(env_z3))
    which = shutil.which("z3")
    if which:
        candidates.append(Path(which))
    candidates.append(repo_root / "vendor" / "z3-root" / "usr" / "bin" / "z3")

    for path in candidates:
        if path.exists() and os.access(path, os.X_OK):
            lib_dir: Optional[str] = None
            maybe = path.parent.parent / "lib" / "x86_64-linux-gnu"
            if maybe.is_dir():
                lib_dir = str(maybe)
            return str(path), lib_dir
    raise SolverError(
        "Z3 executable not found. Install Z3 (e.g. apt install z3), "
        "set the Z3 environment variable, or run scripts/fetch_z3.sh."
    )


def run_smt2(
    script: str,
    *,
    z3_path: Optional[str] = None,
    timeout_ms: int = 10000,
) -> tuple[str, str]:
    """Run an arbitrary SMT-LIB script and return (stdout, stderr)."""
    path, lib_dir = find_z3(z3_path)
    env = os.environ.copy()
    if lib_dir:
        existing = env.get("LD_LIBRARY_PATH", "")
        env["LD_LIBRARY_PATH"] = lib_dir + (":" + existing if existing else "")
    try:
        proc = subprocess.run(
            [path, "-in"],
            input=script,
            capture_output=True,
            text=True,
            env=env,
            timeout=max(10.0, timeout_ms / 1000.0 + 10.0),
        )
    except FileNotFoundError as exc:
        raise SolverError(f"cannot execute Z3 at {path!r}: {exc}") from exc
    except subprocess.TimeoutExpired as exc:
        return "unknown", (exc.stdout or "") + (exc.stderr or "")
    return proc.stdout, proc.stderr


def _parse_sexprs(text: str) -> list:
    tokens = re.findall(r"\(|\)|[^\s()]+", text)
    stack: list[list] = [[]]
    for tok in tokens:
        if tok == "(":
            stack.append([])
        elif tok == ")":
            if len(stack) == 1:
                continue
            node = stack.pop()
            stack[-1].append(node)
        else:
            stack[-1].append(tok)
    return stack[0]


def _sexpr_to_str(node) -> str:
    if isinstance(node, str):
        return node
    return "(" + " ".join(_sexpr_to_str(x) for x in node) + ")"


def _find_define_funs(nodes) -> list[list]:
    found: list[list] = []
    if not isinstance(nodes, list):
        return found
    if nodes and nodes[0] == "define-fun":
        found.append(nodes)
        return found
    for child in nodes:
        if isinstance(child, list):
            found.extend(_find_define_funs(child))
    return found


def parse_model(text: str, origins: Optional[dict[str, str]] = None) -> list[ModelBinding]:
    origins = origins or {}
    bindings: list[ModelBinding] = []
    for node in _find_define_funs(_parse_sexprs(text)):
        if len(node) < 5:
            continue
        name = _sexpr_to_str(node[1])
        sort = _sexpr_to_str(node[3])
        value = _sexpr_to_str(node[4])
        bindings.append(ModelBinding(name, sort, value, origins.get(name, "")))
    bindings.sort(key=lambda b: (b.origin or b.name, b.name))
    return bindings


class SolverBackend:
    def __init__(self, z3_path: Optional[str] = None, timeout_ms: int = 10000) -> None:
        self.z3_path, self.lib_dir = find_z3(z3_path)
        self.timeout_ms = timeout_ms

    def _run(self, script: str) -> tuple[str, str]:
        env = os.environ.copy()
        if self.lib_dir:
            existing = env.get("LD_LIBRARY_PATH", "")
            env["LD_LIBRARY_PATH"] = self.lib_dir + (":" + existing if existing else "")
        try:
            proc = subprocess.run(
                [self.z3_path, "-in"],
                input=script,
                capture_output=True,
                text=True,
                env=env,
                timeout=max(10.0, self.timeout_ms / 1000.0 + 10.0),
            )
        except FileNotFoundError as exc:
            raise SolverError(f"cannot execute Z3 at {self.z3_path!r}: {exc}") from exc
        except subprocess.TimeoutExpired as exc:
            output = (exc.stdout or "") + (exc.stderr or "")
            return "unknown", output
        return proc.stdout, proc.stderr

    def check(self, builder: SMTBuilder, assumptions: list[str], goal: str) -> QueryResult:
        base = builder.build_query(assumptions, goal, self.timeout_ms)
        stdout, stderr = self._run(base)
        status = stdout.strip().splitlines()[0].strip() if stdout.strip() else ""
        if status not in {"sat", "unsat", "unknown"}:
            raise SolverError(f"unexpected Z3 response: {stdout!r} {stderr!r}")

        if status == "unsat":
            return QueryResult("proved", [], output=stdout)
        if status == "sat":
            model_stdout, model_stderr = self._run(base + "(get-model)\n")
            return QueryResult(
                "failed",
                parse_model(model_stdout, builder.origins),
                output=model_stdout + model_stderr,
            )
        reason_stdout, reason_stderr = self._run(base + "(get-info :reason-unknown)\n")
        reason = None
        match = re.search(r":reason-unknown\s+\"?([^\s)\"]+)\"?", reason_stdout)
        if match:
            reason = match.group(1)
        if not reason:
            first = (reason_stdout + reason_stderr).strip().splitlines()
            reason = "unknown"
            if first:
                reason = first[0]
        return QueryResult("unknown", [], reason=reason, output=reason_stdout + reason_stderr)

    def check_obligation(self, builder: SMTBuilder, obligation: Obligation) -> ObligationResult:
        result = self.check(builder, obligation.assumptions, obligation.goal)
        return ObligationResult(
            obligation,
            result.status,
            result.model,
            reason=result.reason,
            output=result.output,
        )


__all__ = [
    "smt_int",
    "smt_bool",
    "smt_and",
    "smt_or",
    "SMTBuilder",
    "Obligation",
    "ModelBinding",
    "QueryResult",
    "ObligationResult",
    "SolverBackend",
    "find_z3",
    "run_smt2",
    "parse_model",
]
