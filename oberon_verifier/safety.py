"""Safety mode reporting: concrete counterexample inputs and OBNC confirmation.

``verify_module(..., safety=True)`` produces obligations for runtime errors of
unannotated code.  This module

* groups the obligations of one source check (unrolled loop iterations
  produce several obligations for the same check) into one finding;
* turns a counterexample into concrete input values of the procedure
  (parameters; module variables are reported but cannot be set by a driver);
* generates a small Oberon-07 driver module that calls the procedure with
  those inputs, builds it with OBNC in a temporary directory and runs it:

  - ``CONFIRMED``      a runtime trap or crash was observed;
  - ``NOT REPRODUCED`` the driver ran cleanly (or timed out);
  - ``DRIVER FAILED``  the driver could not be generated or built.

Drivers are built with ``-ftrapv`` so that signed INTEGER overflow, which is
undefined behaviour in OBNC's generated C, aborts instead of wrapping.  CHR
out of range and shift counts are *not* trapped by OBNC (it uses plain C
casts/shifts), so such findings are expected to be NOT REPRODUCED.
"""

from __future__ import annotations

import os
import re
import shutil
import signal
import subprocess
import tempfile
from dataclasses import dataclass, field
from pathlib import Path
from typing import Optional

from .smt import ObligationResult, SMTBuilder, SolverBackend, _parse_sexprs, _sexpr_to_str, smt_int
from .typesys import ArrayType, PrimType, RecordType, Type, INT_MAX, INT_MIN
from .verifier import ArrayVal, ModuleReport, ProcedureReport, RecordVal, ScalarVal, exact_assumptions

CONFIRMED = "CONFIRMED"
NOT_REPRODUCED = "NOT REPRODUCED"
DRIVER_FAILED = "DRIVER FAILED"

# Kinds of obligations that are proof artefacts rather than runtime checks;
# they are shown only when they are not proved.
_INTERNAL_KINDS = {"loop_entry", "loop_preservation"}

_KIND_TEXT = {
    "bounds": "array index out of bounds",
    "overflow": "INTEGER overflow",
    "division": "division by zero",
    "chr_range": "CHR argument out of 0..255",
    "shift": "shift count out of 0..31",
    "assert": "ASSERT may fail",
    "case_exhaustive": "CASE without matching label",
    "precondition": "precondition of callee",
    "termination": "loop termination",
    "loop_variant": "loop variant (decreases)",
}


# ---------------------------------------------------------------------------
# Concrete inputs
# ---------------------------------------------------------------------------


@dataclass
class InputValue:
    name: str
    type: Type
    by_var: bool
    is_param: bool
    # int / bool for scalars; list of ints/bools for arrays; dict for records.
    value: object


@dataclass
class Counterexample:
    inputs: list[InputValue]
    exact: bool
    note: str = ""


def _parse_value(text: str) -> object:
    text = text.strip()
    if text == "true":
        return True
    if text == "false":
        return False
    m = re.fullmatch(r"-?\d+", text)
    if m:
        return int(text)
    m = re.fullmatch(r"\(-\s*(\d+)\)", text)
    if m:
        return -int(m.group(1))
    return text


def _get_values(solver: SolverBackend, builder: SMTBuilder, assumptions: list[str], goal: str, terms: list[str]):
    """Run a satisfiable query and return ``{term: value}`` for *terms*."""
    if not terms:
        terms = ["true"]
    # Mention every term so that its constants are declared.
    extra = [f"(= {t} {t})" for t in terms]
    script = builder.build_query(assumptions + extra, goal, solver.timeout_ms)
    script += "(get-value (" + " ".join(terms) + "))\n"
    stdout, _ = solver._run(script)
    lines = stdout.strip().splitlines()
    if not lines or lines[0].strip() != "sat":
        return None
    nodes = _parse_sexprs("\n".join(lines[1:]))
    values: dict[str, object] = {}
    for node in nodes:
        if not isinstance(node, list):
            continue
        for pair in node:
            if isinstance(pair, list) and len(pair) == 2:
                values[_sexpr_to_str(pair[0])] = _parse_value(_sexpr_to_str(pair[1]))
    return values


def _scalar_terms(value, out: list[str]) -> None:
    if isinstance(value, ScalarVal):
        out.append(value.term)
    elif isinstance(value, ArrayVal):
        out.append(value.length)
    elif isinstance(value, RecordVal):
        for fld in value.type.all_fields():
            _scalar_terms(value.fields[fld.name], out)


def _arrays(value, out: list[ArrayVal]) -> None:
    if isinstance(value, ArrayVal):
        out.append(value)
    elif isinstance(value, RecordVal):
        for fld in value.type.all_fields():
            _arrays(value.fields[fld.name], out)


MAX_DRIVER_ARRAY = 4096


def concrete_counterexample(
    solver: SolverBackend,
    report: ProcedureReport,
    result: ObligationResult,
) -> Optional[Counterexample]:
    """Concrete entry values of the inputs for a failed (or candidate) check."""
    builder = report.builder
    if builder is None:
        return None
    ob = result.obligation
    exact = result.status == "failed"
    assumptions = exact_assumptions(builder, ob) if exact else list(ob.assumptions)
    arrays: list[ArrayVal] = []
    scalars: list[str] = []
    for _, _, value, _ in report.inputs:
        _arrays(value, arrays)
        _scalar_terms(value, scalars)
    lengths = [a.length for a in arrays if not re.fullmatch(r"\d+", a.length)]
    # Prefer small arrays: they make readable inputs and cheap drivers.
    chosen = None
    for bound in (8, 64, None):
        bounded = list(assumptions)
        if bound is not None:
            bounded += [f"(<= {length} {bound})" for length in lengths]
        values = _get_values(solver, builder, bounded, ob.goal, scalars)
        if values is not None:
            chosen = (bounded, values)
            break
    if chosen is None:
        return None
    bounded, values = chosen
    # Second query: pin the lengths and read every array element.
    pinned = list(bounded)
    element_terms: list[str] = []
    for arr in arrays:
        n = values.get(arr.length, _parse_value(arr.length))
        if not isinstance(n, int):
            continue
        if arr.length in values:
            pinned.append(f"(= {arr.length} {n})")
        for k in range(min(n, MAX_DRIVER_ARRAY)):
            term = f"(select {arr.term} {k})"
            element_terms.append(term)
            # Elements the path never reads are unconstrained; keep them
            # within their type so that the driver can write them.
            if arr.type.elem.kind == "char":
                pinned.append(f"(and (<= 0 {term}) (<= {term} 255))")
            elif arr.type.elem.kind == "int":
                pinned.append(f"(and (<= {smt_int(INT_MIN)} {term}) (<= {term} {INT_MAX}))")
    all_values = _get_values(solver, builder, pinned, ob.goal, scalars + element_terms)
    if all_values is None:
        return None

    def build(value) -> object:
        if isinstance(value, ScalarVal):
            return all_values.get(value.term, _parse_value(value.term))
        if isinstance(value, ArrayVal):
            n = all_values.get(value.length, _parse_value(value.length))
            if not isinstance(n, int):
                return []
            return [all_values.get(f"(select {value.term} {k})", 0) for k in range(min(n, MAX_DRIVER_ARRAY))]
        if isinstance(value, RecordVal):
            return {fld.name: build(value.fields[fld.name]) for fld in value.type.all_fields()}
        return None

    inputs: list[InputValue] = []
    param_names = {p.name for p in report.proc.params}
    for name, typ, value, by_var in report.inputs:
        inputs.append(InputValue(name, typ, by_var, name in param_names, build(value)))
    return Counterexample(inputs, exact)


# ---------------------------------------------------------------------------
# Formatting values
# ---------------------------------------------------------------------------


def _char_text(code: object) -> str:
    if not isinstance(code, int):
        return str(code)
    if 32 <= code < 127 and chr(code) != '"':
        return f'"{chr(code)}"'
    return f"0{code:X}X"


def format_value(typ: Type, value: object) -> str:
    if isinstance(typ, PrimType):
        if typ.kind == "char":
            return _char_text(value)
        if typ.kind == "bool":
            return "TRUE" if value else "FALSE"
        return str(value)
    if isinstance(typ, ArrayType) and isinstance(value, list):
        limit = 40
        more = f"...({len(value) - limit} more)" if len(value) > limit else ""
        if typ.elem.kind == "char":
            shown = []
            for code in value[:limit]:
                if isinstance(code, int) and 32 <= code < 127 and chr(code) not in '"\\':
                    shown.append(chr(code))
                else:
                    shown.append(f"<{code:X}X>" if isinstance(code, int) else f"<{code}>")
            return f'ARRAY {len(value)} OF CHAR "{"".join(shown)}{more}"'
        return (
            f"ARRAY {len(value)} OF {typ.elem.name} ["
            + ", ".join(format_value(typ.elem, v) for v in value[:limit])
            + (f", {more}" if more else "")
            + "]"
        )
    if isinstance(typ, RecordType) and isinstance(value, dict):
        return "{" + ", ".join(f"{f.name}: {format_value(f.type, value[f.name])}" for f in typ.all_fields()) + "}"
    return str(value)


def format_inputs(cex: Counterexample) -> str:
    parts = []
    for item in cex.inputs:
        prefix = "" if item.is_param else "module variable "
        parts.append(f"{prefix}{item.name} = {format_value(item.type, item.value)}")
    return "; ".join(parts) if parts else "(no inputs)"


# ---------------------------------------------------------------------------
# Drivers
# ---------------------------------------------------------------------------


def find_obnc() -> Optional[str]:
    explicit = os.environ.get("OBNC")
    if explicit and Path(explicit).exists():
        return explicit
    found = shutil.which("obnc")
    if found:
        return found
    local = Path.home() / ".local" / "bin" / "obnc"
    return str(local) if local.exists() else None


class DriverError(Exception):
    pass


def _int_lit(value: object) -> str:
    if not isinstance(value, int):
        raise DriverError(f"no concrete integer value ({value!r})")
    if value == INT_MIN:
        return "(-2147483647 - 1)"
    return str(value)


def _scalar_lit(typ: PrimType, value: object) -> str:
    if typ.kind == "char":
        if not isinstance(value, int) or not 0 <= value <= 255:
            raise DriverError(f"no concrete CHAR value ({value!r})")
        return f"0{value:X}X"
    if typ.kind == "bool":
        return "TRUE" if value else "FALSE"
    return _int_lit(value)


def _type_name(module_types: dict[str, Type], typ: Type, alias: str) -> Optional[str]:
    for name, candidate in module_types.items():
        if candidate is typ or (isinstance(typ, ArrayType) and candidate == typ):
            return f"{alias}.{name}"
    return None


def generate_driver(
    module_name: str,
    module_types: dict[str, Type],
    report: ProcedureReport,
    cex: Counterexample,
    driver_name: str,
) -> str:
    """Oberon-07 source of a driver that calls the procedure with *cex*."""
    alias = "Target"
    decls: list[str] = []
    stmts: list[str] = []
    args: list[str] = []
    notes: list[str] = []

    def assign(target: str, typ: Type, value: object) -> None:
        if isinstance(typ, PrimType):
            stmts.append(f"{target} := {_scalar_lit(typ, value)}")
        elif isinstance(typ, ArrayType):
            if not isinstance(value, list):
                raise DriverError(f"no concrete array value for {target}")
            for k, elem in enumerate(value):
                stmts.append(f"{target}[{k}] := {_scalar_lit(typ.elem, elem)}")
        elif isinstance(typ, RecordType):
            if not isinstance(value, dict):
                raise DriverError(f"no concrete record value for {target}")
            for fld in typ.all_fields():
                assign(f"{target}.{fld.name}", fld.type, value[fld.name])
        else:
            raise DriverError(f"unsupported input type {typ}")

    if report.is_module_body:
        body = "  (* the module body runs when the module is imported *)"
        return (
            f"MODULE {driver_name};\n  IMPORT {alias} := {module_name};\n"
            f"BEGIN\n{body}\nEND {driver_name}.\n"
        )

    for idx, item in enumerate(cex.inputs):
        if not item.is_param:
            notes.append(f"module variable {item.name} cannot be set by the driver")
            continue
        var = f"v{idx}"
        typ = item.type
        if isinstance(typ, PrimType):
            decls.append(f"{var}: {typ.name}")
        elif isinstance(typ, ArrayType):
            if typ.length is None:
                if not isinstance(item.value, list) or not item.value:
                    raise DriverError(f"no concrete length for open array {item.name}")
                decls.append(f"{var}: ARRAY {len(item.value)} OF {typ.elem.name}")
            else:
                name = _type_name(module_types, typ, alias)
                if name is None:
                    raise DriverError(f"parameter {item.name} has an anonymous array type")
                decls.append(f"{var}: {name}")
        elif isinstance(typ, RecordType):
            name = _type_name(module_types, typ, alias)
            if name is None:
                raise DriverError(f"parameter {item.name} has an anonymous record type")
            decls.append(f"{var}: {name}")
        else:
            raise DriverError(f"unsupported parameter type {typ}")
        assign(var, typ, item.value)
        args.append(var)
    proc = report.proc
    call = f"{alias}.{proc.name}({', '.join(args)})" if args else f"{alias}.{proc.name}"
    if proc.return_type is not None:
        rtype = proc.return_type
        if isinstance(rtype, PrimType):
            decls.append(f"res: {rtype.name}")
        else:
            name = _type_name(module_types, rtype, alias)
            if name is None:
                raise DriverError("function result has an anonymous type")
            decls.append(f"res: {name}")
        if not args:
            call = f"{alias}.{proc.name}()"
        stmts.append(f"res := {call}")
    else:
        stmts.append(call)
    lines = [f"MODULE {driver_name};", f"  IMPORT {alias} := {module_name};"]
    if notes:
        lines.append("  (* " + "; ".join(notes) + " *)")
    if decls:
        lines.append("  VAR")
        lines.extend(f"    {d};" for d in decls)
    lines.append("BEGIN")
    lines.append(";\n".join(f"  {s}" for s in stmts))
    lines.append(f"END {driver_name}.")
    return "\n".join(lines) + "\n"


def export_all_procedures(source: str) -> str:
    """Mark every procedure as exported so that a driver can call it."""
    return re.sub(
        r"\bPROCEDURE(\s+)([A-Za-z][A-Za-z0-9]*)(\s*)(\*?)",
        lambda m: f"PROCEDURE{m.group(1)}{m.group(2)}*{m.group(3)}" if not m.group(4) else m.group(0),
        source,
    )


@dataclass
class Confirmation:
    status: str
    detail: str
    driver: str = ""


class Confirmer:
    """Builds and runs drivers for one module in a private temp directory."""

    def __init__(self, module_name: str, source: str, *, obnc: Optional[str] = None, keep_dir: bool = False,
                 run_timeout_s: float = 10.0) -> None:
        self.module_name = module_name
        self.obnc = obnc or find_obnc()
        self.keep_dir = keep_dir
        self.run_timeout_s = run_timeout_s
        self.dir = tempfile.mkdtemp(prefix="oberon-safety-")
        Path(self.dir, f"{module_name}.obn").write_text(export_all_procedures(source), encoding="utf-8")
        self.counter = 0

    def close(self) -> None:
        if not self.keep_dir:
            shutil.rmtree(self.dir, ignore_errors=True)

    def _env(self) -> dict[str, str]:
        env = os.environ.copy()
        cflags = env.get("CFLAGS", "")
        ldflags = env.get("LDFLAGS", "")
        home = Path.home()
        if (home / ".local" / "include" / "gc.h").exists():
            cflags += f" -I{home}/.local/include"
            ldflags += f" -L{home}/.local/lib -Wl,-rpath,{home}/.local/lib"
        # Signed overflow is undefined behaviour in the generated C; make it trap.
        env["CFLAGS"] = (cflags + " -ftrapv").strip()
        env["LDFLAGS"] = ldflags.strip()
        return env

    def driver_name(self) -> str:
        while True:
            self.counter += 1
            name = f"SafetyDrv{self.counter}"
            if name != self.module_name:
                return name

    def confirm(self, module_types: dict[str, Type], report: ProcedureReport, cex: Counterexample,
                line: Optional[int] = None) -> Confirmation:
        if self.obnc is None:
            return Confirmation(DRIVER_FAILED, "OBNC not found (set OBNC=path/to/obnc)")
        name = self.driver_name()
        try:
            source = generate_driver(self.module_name, module_types, report, cex, name)
        except DriverError as exc:
            return Confirmation(DRIVER_FAILED, f"cannot generate driver: {exc}")
        path = Path(self.dir, f"{name}.obn")
        path.write_text(source, encoding="utf-8")
        env = self._env()
        try:
            build = subprocess.run(
                [self.obnc, path.name], cwd=self.dir, env=env, capture_output=True, text=True, timeout=300
            )
        except (OSError, subprocess.TimeoutExpired) as exc:
            return Confirmation(DRIVER_FAILED, f"build failed: {exc}", source)
        exe = Path(self.dir, name)
        if build.returncode != 0 or not exe.exists():
            tail = (build.stdout + build.stderr).strip().splitlines()[-3:]
            return Confirmation(DRIVER_FAILED, "build failed: " + " | ".join(tail), source)
        try:
            run = subprocess.run([str(exe)], cwd=self.dir, capture_output=True, text=True,
                                 timeout=self.run_timeout_s)
        except subprocess.TimeoutExpired:
            return Confirmation(NOT_REPRODUCED, f"no trap; driver timed out after {self.run_timeout_s:g}s", source)
        output = (run.stderr + run.stdout).strip()
        if run.returncode == 0:
            return Confirmation(NOT_REPRODUCED, "driver ran cleanly (exit 0)", source)
        if run.returncode < 0:
            try:
                signame = signal.Signals(-run.returncode).name
            except ValueError:
                signame = f"signal {-run.returncode}"
            what = {"SIGABRT": "abort (-ftrapv overflow trap or C assert)", "SIGFPE": "SIGFPE (division trap)",
                    "SIGSEGV": "SIGSEGV (crash)"}.get(signame, signame)
            detail = what + (f": {output.splitlines()[0]}" if output else "")
            return Confirmation(CONFIRMED, detail, source)
        first = output.splitlines()[0] if output else f"exit status {run.returncode}"
        # OBNC reports the source position of a trap: "(Module.obn:LINE)".
        where = re.search(rf"\({re.escape(self.module_name)}\.obn:(\d+)\)", first)
        if line is not None and where is not None and int(where.group(1)) != line:
            return Confirmation(NOT_REPRODUCED, f"driver trapped elsewhere: {first}", source)
        return Confirmation(CONFIRMED, first, source)


# ---------------------------------------------------------------------------
# Findings
# ---------------------------------------------------------------------------


@dataclass
class Finding:
    proc_report: ProcedureReport
    kind: str
    label: str
    line: int
    col: int
    status: str  # proved / failed / unknown
    result: ObligationResult
    reason: str = ""
    counterexample: Optional[Counterexample] = None
    confirmation: Optional[Confirmation] = None
    candidate: bool = False
    occurrences: int = 1


def collect_findings(report: ModuleReport) -> list[Finding]:
    """One finding per source check and procedure (iterations are merged)."""
    findings: list[Finding] = []
    for proc_report in report.procedures:
        groups: dict[tuple, list[ObligationResult]] = {}
        order: list[tuple] = []
        for res in proc_report.results:
            ob = res.obligation
            key = (ob.pos.line, ob.pos.col, ob.kind, ob.label)
            if key not in groups:
                groups[key] = []
                order.append(key)
            groups[key].append(res)
        for key in order:
            results = groups[key]
            failed = [r for r in results if r.status == "failed"]
            unknown = [r for r in results if r.status == "unknown"]
            if failed:
                status, rep = "failed", failed[0]
            elif unknown:
                status = "unknown"
                with_model = [r for r in unknown if getattr(r, "candidate", False)]
                rep = with_model[0] if with_model else unknown[0]
            else:
                status, rep = "proved", results[0]
            findings.append(
                Finding(
                    proc_report,
                    key[2],
                    key[3],
                    key[0],
                    key[1],
                    status,
                    rep,
                    reason=rep.reason or "",
                    candidate=getattr(rep, "candidate", False),
                    occurrences=len(results),
                )
            )
    findings.sort(key=lambda f: (f.proc_report.proc.pos.line, f.line, f.col))
    return findings


def analyse_findings(
    report: ModuleReport,
    solver: SolverBackend,
    *,
    source: Optional[str] = None,
    confirm: bool = False,
    confirm_candidates: bool = True,
    obnc: Optional[str] = None,
    keep_dir: bool = False,
) -> list[Finding]:
    """Collect findings, attach concrete inputs and (optionally) confirm them."""
    findings = collect_findings(report)
    confirmer: Optional[Confirmer] = None
    if confirm and source is not None:
        confirmer = Confirmer(report.module.name, source, obnc=obnc, keep_dir=keep_dir)
    try:
        for finding in findings:
            if finding.status == "failed" or (finding.status == "unknown" and finding.candidate):
                finding.counterexample = concrete_counterexample(solver, finding.proc_report, finding.result)
                if confirmer is None:
                    continue
                if finding.status == "unknown" and not confirm_candidates:
                    continue
                if finding.counterexample is None:
                    finding.confirmation = Confirmation(DRIVER_FAILED, "no concrete counterexample")
                    continue
                origin = finding.result.obligation.origin_pos
                finding.confirmation = confirmer.confirm(report.module.types, finding.proc_report,
                                                         finding.counterexample,
                                                         origin.line if origin is not None else finding.line)
    finally:
        if confirmer is not None:
            if keep_dir:
                print(f"safety drivers kept in {confirmer.dir}")
            confirmer.close()
    return findings


def print_safety_report(findings: list[Finding], report: ModuleReport, filename: str, out,
                        *, show_proved: bool = False) -> dict[str, int]:
    print(f"Safety check of {filename} ({report.module.name}): parameters unconstrained", file=out)
    counts = {"proved": 0, "failed": 0, "unknown": 0}
    current = None
    for f in findings:
        counts[f.status] += 1
        if f.status == "proved" and (not show_proved or f.kind in _INTERNAL_KINDS):
            continue
        name = "module body" if f.proc_report.is_module_body else f.proc_report.name
        if name != current:
            print(f"  {name}", file=out)
            current = name
        status = {"proved": "PASS", "failed": "FAIL", "unknown": "UNKNOWN"}[f.status]
        text = _KIND_TEXT.get(f.kind, f.label)
        if f.result.obligation.origin_pos is not None and " in " in f.label:
            text += f.label[f.label.rfind(" in "):]
        print(f"    {status:<7} {filename}:{f.line}:{f.col}  {text}", file=out)
        if f.status == "unknown" and f.reason:
            print(f"       reason: {f.reason}", file=out)
        if f.counterexample is not None:
            tag = "input" if f.counterexample.exact else "candidate input"
            print(f"       {tag}: {format_inputs(f.counterexample)}", file=out)
        elif f.status == "failed":
            print("       input: (could not extract concrete values)", file=out)
        if f.confirmation is not None:
            print(f"       {f.confirmation.status}: {f.confirmation.detail}", file=out)
    print(
        f"  {len(findings)} check(s): {counts['proved']} proved, {counts['failed']} failed, "
        f"{counts['unknown']} unknown",
        file=out,
    )
    print("", file=out)
    return counts


__all__ = [
    "CONFIRMED",
    "NOT_REPRODUCED",
    "DRIVER_FAILED",
    "InputValue",
    "Counterexample",
    "Finding",
    "Confirmation",
    "Confirmer",
    "concrete_counterexample",
    "collect_findings",
    "analyse_findings",
    "generate_driver",
    "export_all_procedures",
    "print_safety_report",
    "format_value",
    "format_inputs",
    "find_obnc",
]
