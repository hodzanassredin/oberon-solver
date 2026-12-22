"""Canonical text dump of the result of semantic analysis (port milestone M3).

``dump_module(info)`` prints a resolved :class:`ModuleInfo` as plain text in
a fixed format; the BlackBox port (``bin/obv check``, ``ObvSemDump``) prints
the same text byte for byte, so the two front ends are compared on goldens
(``scripts/golden.py --semantics``).  ``check_source`` runs parse (+ the
annotation layer, or the pure-mode conventions) and the semantic pass, and
returns the dump or the first error as ``L:C: error: msg``.

Format (one item per line, two-space indentation for members):

* ``module M``; ``import A = B stub|opaque|system``; ``note: ...`` (stubs).
* ``const N: T = v`` (INTEGER/CHAR/SET as integers, BOOLEAN as TRUE/FALSE,
  strings as Python ``repr``, REAL as ``<real>``); ``type N = desc``;
  ``var N: T``; ``import var N: T``.
* ``proc N`` with flags, then params, result, locals, contract clauses
  (expressions printed fully parenthesised by ``_src``), effects (``modifies``, ``memory``,
  ``heap``) and the roles of ASSERTs and loops of the body.
* ``spec function``, ``type invariant``, ``module invariant``,
  ``global invariant``, ``object invariant``, ``ghost field``.
* Pure mode: ``pure link``, ``pure clause``, ``pure loop`` lines first.

Sets are printed sorted; dicts in insertion order (as the CP maps).
"""

from __future__ import annotations

from typing import Optional

from .errors import SemanticError, VerifierError
from .oberon_ast import (
    Assert, BinOp, BoolLit, CallExpr, Case, CharLit, Deref, Field, For, Ident, If, Index, IntLit, NilLit,
    OldExpr, QuantExpr, RealLit, Repeat, ResultExpr, SetLit, StrLit, TypeGuard, UnOp, While,
)
from .roles import tag_role
from .typesys import ArrayType, PointerType, PrimType, ProcType, RecordType, UnsupportedType


def _src(e) -> str:
    """Specification expressions, fully parenthesised (like printer.expr_to_source,
    plus old(...), result, set and REAL literals; '->' kept as is)."""
    if e is None:
        return "<none>"
    if isinstance(e, IntLit):
        return f"({e.value})" if e.value < 0 else str(e.value)
    if isinstance(e, BoolLit):
        return "TRUE" if e.value else "FALSE"
    if isinstance(e, CharLit):
        return f"0{e.value:X}X"
    if isinstance(e, StrLit):
        return f'"{e.value}"'
    if isinstance(e, RealLit):
        return e.text
    if isinstance(e, Ident):
        return e.name
    if isinstance(e, NilLit):
        return "NIL"
    if isinstance(e, ResultExpr):
        return "result"
    if isinstance(e, OldExpr):
        return f"old({_src(e.inner)})"
    if isinstance(e, Field):
        return f"{_src(e.base)}.{e.name}"
    if isinstance(e, Index):
        return f"{_src(e.base)}[{_src(e.index)}]"
    if isinstance(e, TypeGuard):
        return f"{_src(e.base)}({e.type_name})"
    if isinstance(e, Deref):
        return f"{_src(e.base)}^"
    if isinstance(e, CallExpr):
        return f"{_src(e.callee)}(" + ", ".join(_src(a) for a in e.args) + ")"
    if isinstance(e, BinOp):
        return f"({_src(e.left)} {e.op} {_src(e.right)})"
    if isinstance(e, UnOp):
        return f"({e.op}({_src(e.operand)}))"
    if isinstance(e, QuantExpr):
        kind = "FORALL" if e.kind == "forall" else "EXISTS"
        return f"({kind} {', '.join(e.vars)}: {_src(e.domain)} -> {_src(e.body)})"
    if isinstance(e, SetLit):
        return "{" + ", ".join(_src(a) if b is None else f"{_src(a)}..{_src(b)}" for a, b in e.elements) + "}"
    return "<?>"


def _ref(t) -> str:
    if t is None:
        return "<none>"
    if isinstance(t, ArrayType):
        return ("ARRAY OF " if t.length is None else f"ARRAY {t.length} OF ") + _ref(t.elem)
    return str(t.name)


def _desc(t) -> str:
    if isinstance(t, RecordType):
        out = f"RECORD {t.name}"
        if t.base is not None:
            out += f" ({t.base.name})"
        for f in t.fields:
            out += f" {f.name}: {_ref(f.type)};"
        return out + " END"
    if isinstance(t, PointerType):
        return f"POINTER {t.name} TO {t.target.name if t.target is not None else '?'}"
    if isinstance(t, ProcType):
        return f"PROCEDURE {t.name}{_sig(t.params, t.return_type)}"
    if isinstance(t, UnsupportedType):
        return f"UNSUPPORTED {t.name}: {t.reason}"
    return _ref(t)


def _sig(params, ret) -> str:
    parts = [("VAR " if p.by_var else "") + f"{p.name}: {_ref(p.type)}" for p in params]
    out = "(" + "; ".join(parts) + ")"
    if ret is not None:
        out += ": " + _ref(ret)
    return out


def _value(cv) -> str:
    kind = cv.type.kind
    if kind == "bool":
        return "TRUE" if cv.value else "FALSE"
    if kind == "real":
        return "<real>"
    if kind == "string":
        return repr(cv.value)
    return str(int(cv.value))


def _roles(stmts, out: list[str], indent: str) -> None:
    from .roles import DEFAULT_ROLE_SOURCE

    for stmt in stmts:
        if isinstance(stmt, Assert):
            role = "check" if stmt.tag is None else tag_role(stmt.tag).value
            out.append(f"{indent}assert {stmt.pos.line}:{stmt.pos.col} {role}")
        elif isinstance(stmt, (While, Repeat, For)):
            lead = DEFAULT_ROLE_SOURCE.leading_invariants(stmt.body)
            kind = "WHILE" if isinstance(stmt, While) else "REPEAT" if isinstance(stmt, Repeat) else "FOR"
            ann = getattr(stmt, "loop_annotation", None)
            n = len(lead) + (len(ann.invariants) if ann is not None else 0)
            line = f"{indent}loop {kind} {stmt.pos.line}:{stmt.pos.col} invariants {n}"
            if ann is not None and ann.variant is not None:
                line += f" decreases {_src(ann.variant)}"
            out.append(line)
            for a in lead:
                out.append(f"{indent}  assert {a.pos.line}:{a.pos.col} loop invariant")
            if ann is not None:
                for e in ann.invariants:
                    out.append(f"{indent}  ghost invariant {_src(e)}")
            _roles(stmt.body[len(lead):], out, indent + "  ")
        elif isinstance(stmt, If):
            for _, body in stmt.branches:
                _roles(body, out, indent)
            _roles(stmt.else_body, out, indent)
        elif isinstance(stmt, Case):
            for br in stmt.branches:
                _roles(br.body, out, indent)
            _roles(stmt.else_body, out, indent)


def dump_module(info, pure_info=None) -> str:
    out: list[str] = [f"module {info.name}"]
    if pure_info is not None:
        for tname, pname in pure_info.invariant_links:
            out.append(f"pure link {tname} {pname}")
        for c in pure_info.clauses:
            line = f"pure clause {c.proc} {c.line} {c.role}: {c.text}"
            if c.reason:
                line += f" ({c.reason})"
            out.append(line)
        for loop in pure_info.loops:
            out.append(
                f"pure loop {loop.proc} {loop.stmt.pos.line}:{loop.stmt.pos.col} ["
                + " | ".join(loop.candidates) + "] chosen " + (loop.chosen or "<none>")
            )
    for alias in info.imports:
        if alias == "SYSTEM":
            out.append(f"import {alias} system")
        elif alias in info.opaque_imports:
            out.append(f"import {alias} opaque")
        else:
            out.append(f"import {alias} stub")
    for note in info.stub_notes:
        out.append(f"note: {note}")
    for name, cv in info.constants.items():
        out.append(f"const {name}: {cv.type.name} = {_value(cv)}")
    for name, t in info.types.items():
        out.append(f"type {name} = {_desc(t)}")
    for name, v in info.globals.items():
        out.append(f"var {name}: {_ref(v.type)}")
    for name, v in info.imported_vars.items():
        out.append(f"import var {name}: {_ref(v.type)}")
    for name, p in info.procs.items():
        flags = []
        if p.source_name and p.source_name != name:
            flags.append(f"source {p.source_name}")
        if p.parent is not None:
            flags.append(f"parent {p.parent}")
        for flag, on in (
            ("exported", p.exported), ("escapes", p.escapes), ("entry", p.entry_point),
            ("imported", p.is_imported), ("opaque", p.opaque),
            ("helper", name in info.helper_procs), ("invariant", name in info.invariant_procs),
        ):
            if on:
                flags.append(flag)
        out.append(f"proc {name}" + "".join(f" [{f}]" for f in flags))
        for prm in p.params:
            out.append(f"  param {'VAR ' if prm.by_var else ''}{prm.name}: {_ref(prm.type)}")
        if p.return_type is not None:
            out.append(f"  result: {_ref(p.return_type)}")
        for lname, v in p.locals.items():
            out.append(f"  local {lname}: {_ref(v.type)}")
        if p.outer:
            out.append("  outer: " + ", ".join(sorted(p.outer)))
        for e in p.contract.requires:
            out.append(f"  requires: {_src(e)}")
        for e in p.contract.ensures:
            out.append(f"  ensures: {_src(e)}")
        for e in p.contract.summary_ensures:
            out.append(f"  summary: {_src(e)}")
        if p.contract.helper_equivalence is not None:
            out.append(f"  helper equivalence: {_src(p.contract.helper_equivalence)}")
        if not p.is_imported:
            out.append("  modifies: " + ", ".join(sorted(p.modified_globals)))
            if p.writes_memory or p.writes_heap:
                out.append("  writes:" + (" memory" if p.writes_memory else "") + (" heap" if p.writes_heap else ""))
            _roles(p.body, out, "  ")
    for name, f in info.spec_functions.items():
        line = f"spec function {name} {f.kind}"
        if f.explicit:
            line += " explicit"
        out.append(line + _sig(f.params, f.return_type))
        if f.body is not None:
            out.append(f"  body: {_src(f.body)}")
        if f.derived_text:
            out.append(f"  derived: {f.derived_text}")
    for inv in info.type_invariants.values():
        out.append(f"type invariant {inv.record_type.name}: {inv.proc_name}({inv.param_name})")
        for e in inv.predicates:
            out.append(f"  pred: {_src(e)}")
    for e in info.module_invariants:
        out.append(f"module invariant: {_src(e)}")
    for e in info.global_invariants:
        out.append(f"global invariant: {_src(e)}")
    for oi in info.object_invariants:
        out.append(
            f"object invariant {oi.type_name} {oi.pos.line}:{oi.pos.col}"
            + (" [allocatable]" if oi.client_allocatable else "") + f": {_src(oi.expr)}"
        )
    for g in info.ghost_owners:
        out.append(
            f"ghost field {g.type_name}.{g.field}: {g.owner_name} links: {', '.join(g.links)}"
            f" roots: {', '.join(g.roots)}"
        )
    return "\n".join(out) + "\n"


def _error(exc: VerifierError) -> str:
    where = f"{exc.line}:{exc.col}: " if exc.line else ""
    return f"{where}error: {exc.message}\n"


def analyze_pure(source: str, filename: str = "<input>", stub_dirs: Optional[list[str]] = None):
    """Pure mode without the verifier: purify, analyze; a candidate variant
    that makes the analysis fail is dropped as in pure.verify_pure."""
    from .parser import parse_module
    from .pure import purify, reject_annotations
    from .semantics import analyze_module

    reject_annotations(source)
    choices: dict = {}
    while True:
        module = parse_module(source)
        info = purify(module, choices)
        try:
            return analyze_module(module, filename, stub_dirs=stub_dirs), info
        except SemanticError as exc:
            bad = [
                idx for idx, loop in enumerate(info.loops)
                if loop.chosen is not None and loop.stmt.pos.line == exc.line
            ]
            if not bad:
                raise
            for idx in bad:
                nxt = (choices.get(idx, 0) or 0) + 1
                choices[idx] = nxt if nxt < len(info.loops[idx].candidates) else None


def check_source(
    source: str,
    *,
    stub_dirs: Optional[list[str]] = None,
    annotations: Optional[list[str]] = None,
    pure: bool = False,
) -> str:
    from .parser import load_annotation_layer, parse_module
    from .semantics import analyze_module

    try:
        if pure:
            info, pinfo = analyze_pure(source, stub_dirs=stub_dirs)
            return dump_module(info, pinfo)
        module = parse_module(source)
        for layer in annotations or []:
            module.annotations.extend(load_annotation_layer(layer, module.name))
        return dump_module(analyze_module(module, stub_dirs=stub_dirs))
    except VerifierError as exc:
        return _error(exc)


__all__ = ["dump_module", "check_source", "analyze_pure"]
