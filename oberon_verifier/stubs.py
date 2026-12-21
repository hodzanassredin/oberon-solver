"""Imported modules: interfaces read from stub files.

``--stubs DIR`` names directories that are searched for an interface of an
imported module ``M``: ``M.def`` (a ``DEFINITION M; ... END M.`` file),
``M.obn`` / ``M.Mod`` / ``M.mod`` (a module: only its exported declarations
and procedure headings are used; bodies are skipped).  A procedure heading
may carry a contract annotation ``(*@ requires: ... ensures: ... *)`` right
before (or right after) the heading.

Trust model (see TCB.md): a stub is trusted.  A stub procedure

* with a contract is used through it: its precondition is checked at the
  call, its postcondition assumed;
* without a contract is *unknown*: the call havocs its VAR arguments, the
  variables of imported modules and the heap fields declared in imported
  modules, and every check that depends on the call is at most UNKNOWN
  (an abstraction selector guards the path).

Declarations of a stub that use unsupported features (procedure types, ...)
are dropped; a use of a dropped name is reported as undefined.
"""

from __future__ import annotations

from dataclasses import dataclass, field
from pathlib import Path
from typing import Optional

from .errors import SemanticError, VerifierError
from .oberon_ast import Contract, RecordTypeExpr, PointerTypeExpr, ArrayTypeExpr
from .parser import parse_interface
from .typesys import RecordType, Type


@dataclass
class StubModule:
    name: str
    path: str
    constants: dict = field(default_factory=dict)
    types: dict = field(default_factory=dict)
    vars: dict = field(default_factory=dict)
    procs: dict = field(default_factory=dict)
    records: set = field(default_factory=set)  # ids of record types declared here
    dropped: dict = field(default_factory=dict)
    notes: list = field(default_factory=list)


STUB_EXTENSIONS = (".def", ".obn", ".Mod", ".mod")


def _hide_private_fields(texpr) -> None:
    """MODULE stubs: non-exported record fields are invisible to importers."""
    if isinstance(texpr, RecordTypeExpr):
        texpr.fields = [fd for fd in texpr.fields if fd.exported]
        for fd in texpr.fields:
            _hide_private_fields(fd.type_expr)
    elif isinstance(texpr, PointerTypeExpr):
        _hide_private_fields(texpr.target)
    elif isinstance(texpr, ArrayTypeExpr):
        _hide_private_fields(texpr.elem)


class StubLoader:
    def __init__(self, dirs: Optional[list[str]] = None) -> None:
        self.dirs = [Path(d) for d in (dirs or [])]
        self.cache: dict[str, Optional[StubModule]] = {}
        self._loading: set[str] = set()

    def find(self, name: str) -> Optional[Path]:
        for directory in self.dirs:
            for ext in STUB_EXTENSIONS:
                candidate = directory / f"{name}{ext}"
                if candidate.is_file():
                    return candidate
        return None

    def load(self, name: str) -> Optional[StubModule]:
        if name in self.cache:
            return self.cache[name]
        if name in self._loading:
            return None  # import cycle: treat as opaque
        path = self.find(name)
        if path is None:
            self.cache[name] = None
            return None
        self._loading.add(name)
        try:
            stub = self._load(name, path)
        finally:
            self._loading.discard(name)
        self.cache[name] = stub
        return stub

    def _load(self, name: str, path: Path) -> StubModule:
        from .semantics import LENIENT_FIELDS

        saved = LENIENT_FIELDS[0]
        LENIENT_FIELDS[0] = True  # unsupported fields become inaccessible placeholders
        try:
            return self._load_impl(name, path)
        finally:
            LENIENT_FIELDS[0] = saved

    def _load_impl(self, name: str, path: Path) -> StubModule:
        # Imported here to avoid a cycle (semantics imports this module).
        from .semantics import (
            ParamInfo,
            ProcInfo,
            VarInfo,
            build_contract,
            const_eval,
            resolve_type_expr,
            resolve_type_section,
        )

        try:
            module = parse_interface(path.read_text(encoding="latin-1"))
        except VerifierError as exc:
            raise SemanticError(f"cannot parse stub {path}: {exc.message} (line {exc.line})")
        if module.name != name:
            raise SemanticError(f"stub {path} declares module {module.name!r}, expected {name!r}")
        stub = StubModule(name, str(path))
        public = module.is_definition
        constants: dict = {}
        types: dict[str, Type] = {}
        for alias, real in module.import_map.items():
            if real == "SYSTEM":
                continue
            try:
                sub = self.load(real)
            except SemanticError as exc:
                # An unreadable interface of an indirect import: its
                # declarations stay unknown here (types using them become
                # unsupported placeholders), the stub itself remains usable.
                stub.notes.append(f"{real}: {exc.message}")
                sub = None
            if sub is None:
                continue
            for k, v in sub.constants.items():
                constants[f"{alias}.{k}"] = v
            for k, v in sub.types.items():
                types[f"{alias}.{k}"] = v

        def drop(decl, exc) -> None:
            stub.dropped[decl.name] = exc.message

        for cd in module.consts:
            try:
                constants[cd.name] = const_eval(cd.expr, constants)
            except SemanticError as exc:
                drop(cd, exc)
        if not public:
            for td in module.types:
                _hide_private_fields(td.type_expr)
        before = set(map(id, types.values()))
        resolve_type_section(module.types, types, constants, prefix=f"{name}.", on_error=drop)
        for t in types.values():
            if id(t) not in before:
                for rec in _records_in(t):
                    stub.records.add(id(rec))
        for cd in module.consts:
            if (public or cd.exported) and cd.name in constants:
                stub.constants[cd.name] = constants[cd.name]
        for td in module.types:
            if (public or td.exported) and td.name in types:
                stub.types[td.name] = types[td.name]
        for vd in module.vars:
            if not (public or vd.exported):
                continue
            try:
                vtype = resolve_type_expr(vd.type_expr, types, constants, allow_open=False, owner_name=f"{name}.{vd.name}")
            except SemanticError as exc:
                drop(vd, exc)
                continue
            for rec in _records_in(vtype):
                stub.records.add(id(rec))
            stub.vars[vd.name] = VarInfo(vd.name, vtype, vd.pos, is_global=True)
        for pd in module.procs:
            if not (public or pd.exported):
                continue
            try:
                params = []
                for prm in pd.params:
                    ptype = resolve_type_expr(prm.type_expr, types, constants, allow_open=True, owner_name=f"{name}.{pd.name}.{prm.name}")
                    params.append(ParamInfo(prm.name, ptype, prm.by_var, prm.pos))
                rtype = None
                if pd.return_type is not None:
                    rtype = resolve_type_expr(pd.return_type, types, constants, allow_open=False, owner_name=f"{name}.{pd.name}.result")
                contract = build_contract(
                    f"{name}.{pd.name}",
                    pd.annotations,
                    params,
                    set(),
                    constants,
                    set(),
                    rtype is not None,
                )
            except SemanticError as exc:
                drop(pd, exc)
                continue
            stub.procs[pd.name] = ProcInfo(
                name=pd.name,
                params=params,
                return_type=rtype,
                consts=constants,
                types=types,
                locals={},
                body=[],
                contract=contract,
                pos=pd.pos,
                is_imported=True,
            )
        return stub


def _records_in(t) -> list[RecordType]:
    from .typesys import ArrayType, PointerType

    out: list[RecordType] = []
    seen: set[int] = set()

    def walk(t) -> None:
        if t is None or id(t) in seen:
            return
        seen.add(id(t))
        if isinstance(t, PointerType):
            walk(t.target)
        elif isinstance(t, ArrayType):
            walk(t.elem)
        elif isinstance(t, RecordType):
            out.append(t)
            for f in t.fields:
                walk(f.type)
            walk(t.base)

    walk(t)
    return out


__all__ = ["StubLoader", "StubModule", "STUB_EXTENSIONS"]
