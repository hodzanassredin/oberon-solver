"""Independent re-check of PROVED obligations with cvc5 and Alethe proofs.

``--certify`` sends the SMT query of every obligation that Z3 proved to
cvc5 with proof production in the Alethe format, and checks each proof
with the carcara proof checker when it is installed.  This is a TCB
reduction, not a replacement: the verdict of the verifier is never
changed.  Each proved obligation gets one certificate status:

* ``checked``    -- cvc5 says unsat and carcara accepts the proof as
                    ``valid`` (no trusted steps);
* ``holey``      -- cvc5 says unsat and carcara accepts the proof, but it
                    contains ``hole`` steps (rewrites cvc5 trusts);
* ``unchecked``  -- cvc5 says unsat, the proof was not checked (no carcara,
                    or carcara could not parse it): "cvc5-confirmed, unchecked";
* ``rejected``   -- carcara rejected the proof (reported, never hidden);
* ``unconfirmed``-- cvc5 did not answer unsat (timeout, unsupported
                    construct such as recursive helper definitions);
* ``kernel``     -- proved by the proof pipeline (agent + kernel), which has
                    its own certificate; not re-checked here.

An obligation is *doubly confirmed* when Z3 and cvc5 both answer unsat
(statuses checked, holey, unchecked).
"""

from __future__ import annotations

import os
import shutil
import subprocess
import tempfile
from dataclasses import dataclass, field
from pathlib import Path
from typing import Optional

STATUSES = ("checked", "holey", "unchecked", "rejected", "unconfirmed", "kernel")
CONFIRMED = {"checked", "holey", "unchecked"}


def _find(tool: str, env_var: str) -> Optional[str]:
    explicit = os.environ.get(env_var)
    candidates = [explicit] if explicit else []
    which = shutil.which(tool)
    if which:
        candidates.append(which)
    candidates.append(str(Path.home() / ".local" / "bin" / tool))
    for cand in candidates:
        if cand and os.path.isfile(cand) and os.access(cand, os.X_OK):
            return cand
    return None


def find_cvc5() -> Optional[str]:
    return _find("cvc5", "CVC5")


def find_carcara() -> Optional[str]:
    return _find("carcara", "CARCARA")


@dataclass
class Certificate:
    status: str
    detail: str = ""
    proof_path: Optional[str] = None


@dataclass
class CertifyStats:
    counts: dict[str, int] = field(default_factory=lambda: {s: 0 for s in STATUSES})

    def add(self, cert: Certificate) -> None:
        self.counts[cert.status] = self.counts.get(cert.status, 0) + 1

    @property
    def proved(self) -> int:
        return sum(self.counts.values())

    @property
    def doubly_confirmed(self) -> int:
        return sum(self.counts[s] for s in CONFIRMED)

    def summary(self) -> str:
        c = self.counts
        return (
            f"certify: {self.proved} proved obligation(s); doubly confirmed (Z3 + cvc5): "
            f"{self.doubly_confirmed} [Alethe proof checked by carcara: {c['checked']} valid, "
            f"{c['holey']} valid with trusted holes; cvc5-confirmed, unchecked: {c['unchecked']}]; "
            f"carcara rejected: {c['rejected']}; not confirmed by cvc5: {c['unconfirmed']}; "
            f"kernel-checked (not re-run): {c['kernel']}"
        )


def portable_query(script: str) -> str:
    """The verifier's Z3 query without Z3-only options."""
    out = []
    for line in script.splitlines():
        if line.startswith("(set-option :produce-models") or line.startswith("(set-option :timeout"):
            continue
        out.append(line)
    return "\n".join(out) + "\n"


class Certifier:
    def __init__(
        self,
        cvc5: Optional[str] = None,
        carcara: Optional[str] = None,
        timeout_ms: int = 10000,
        out_dir: Optional[str] = None,
    ) -> None:
        self.cvc5 = cvc5 or find_cvc5()
        if self.cvc5 is None:
            raise FileNotFoundError("cvc5 not found (PATH, $CVC5 or ~/.local/bin/cvc5)")
        self.carcara = carcara if carcara is not None else find_carcara()
        self.timeout_ms = timeout_ms
        self._tmp = None
        if out_dir is None:
            self._tmp = tempfile.TemporaryDirectory(prefix="oberon-certify-")
            out_dir = self._tmp.name
        self.out_dir = Path(out_dir)
        self.out_dir.mkdir(parents=True, exist_ok=True)
        self.stats = CertifyStats()
        self._seq = 0

    def close(self) -> None:
        if self._tmp is not None:
            self._tmp.cleanup()
            self._tmp = None

    def certify_query(self, script: str) -> Certificate:
        self._seq += 1
        base = self.out_dir / f"q{self._seq:05d}"
        problem = base.with_suffix(".smt2")
        problem.write_text(portable_query(script), encoding="utf-8")
        try:
            proc = subprocess.run(
                [
                    self.cvc5,
                    "--dump-proofs",
                    "--proof-format-mode=alethe",
                    "--simplification=none",
                    "--dag-thresh=0",
                    f"--tlimit={max(1000, self.timeout_ms)}",
                    str(problem),
                ],
                capture_output=True,
                text=True,
                timeout=self.timeout_ms / 1000.0 + 20.0,
            )
        except subprocess.TimeoutExpired:
            return Certificate("unconfirmed", "cvc5 timeout")
        lines = proc.stdout.splitlines()
        if not lines or lines[0].strip() != "unsat":
            first = lines[0].strip() if lines else (proc.stderr.strip().splitlines() or ["no answer"])[0]
            return Certificate("unconfirmed", f"cvc5: {first[:120]}")
        proof = base.with_suffix(".alethe")
        proof.write_text("\n".join(lines[1:]) + "\n", encoding="utf-8")
        if self.carcara is None:
            return Certificate("unchecked", "carcara not installed", str(proof))
        verdict = self._carcara(proof, problem, [])
        if verdict is None:
            verdict = self._carcara(proof, problem, ["--allow-int-real-subtyping", "--expand-let-bindings"])
        if verdict is None:
            return Certificate("unchecked", "carcara could not check the proof (parse error or RARE rewrite steps)", str(proof))
        if verdict == "valid":
            return Certificate("checked", "carcara: valid", str(proof))
        if verdict == "holey":
            return Certificate("holey", "carcara: valid with holes", str(proof))
        return Certificate("rejected", f"carcara: {verdict}", str(proof))

    def _carcara(self, proof: Path, problem: Path, extra: list[str]) -> Optional[str]:
        try:
            proc = subprocess.run(
                [self.carcara, "check", *extra, str(proof), str(problem)],
                capture_output=True,
                text=True,
                timeout=self.timeout_ms / 1000.0 + 60.0,
            )
        except subprocess.TimeoutExpired:
            return None
        out = proc.stdout.strip().splitlines()
        if proc.returncode == 0 and out and out[-1].strip() in {"valid", "holey"}:
            return out[-1].strip()
        if proc.returncode == 0:
            return None
        err = (proc.stderr or "").strip()
        if "with rule rare_rewrite" in err:
            # cvc5 justified a step by a RARE rewrite rule; carcara needs the
            # rule file (--rare-file) to check it.  Not a rejection.
            return None
        err = (proc.stderr or "").strip()
        if "checking failed" not in err:
            return None  # parse/sort error: the proof could not be read
        return "invalid (" + (err.splitlines()[0][:120] if err else f"exit {proc.returncode}") + ")"

    def certify_result(self, builder, result, bitvec_width: Optional[int] = None) -> Optional[Certificate]:
        if result.status != "proved":
            return None
        if result.reason and str(result.reason).startswith("proof engine"):
            cert = Certificate("kernel", str(result.reason))
        else:
            ob = result.obligation
            script = builder.build_query(ob.assumptions, ob.goal, None, bitvec_width=bitvec_width)
            cert = self.certify_query(script)
            if cert.status == "unconfirmed" and bitvec_width is None:
                unfold = builder.build_unfold_once_query(ob.assumptions, ob.goal, None)
                if unfold is not None:
                    second = self.certify_query(unfold)
                    if second.status != "unconfirmed":
                        cert = second
        self.stats.add(cert)
        result.certificate = cert  # type: ignore[attr-defined]
        return cert

    def certify_report(self, report, bitvec_width: Optional[int] = None) -> CertifyStats:
        for proc_report in report.procedures:
            builder = getattr(proc_report, "builder", None)
            for result in proc_report.results:
                if builder is None:
                    if result.status == "proved":
                        self.stats.add(Certificate("unconfirmed", "no SMT query recorded"))
                    continue
                self.certify_result(builder, result, bitvec_width)
        return self.stats


__all__ = ["Certifier", "Certificate", "CertifyStats", "find_cvc5", "find_carcara", "portable_query"]
