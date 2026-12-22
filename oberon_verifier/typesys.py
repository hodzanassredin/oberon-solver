"""Types used by the Phase-1 verifier."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Optional, Union


@dataclass(frozen=True)
class PrimType:
    name: str
    kind: str  # "int", "bool", "char", "set" or "real"

    @property
    def sort(self) -> str:
        # CHAR is modelled as an SMT Int in the range 0..255; SET as a 32-bit
        # bit-vector (bit i set <=> i IN s); REAL as an SMT Real whose
        # arithmetic is never interpreted (every operation yields a fresh
        # value), so floating-point rounding cannot make a proof unsound.
        if self.kind == "bool":
            return "Bool"
        if self.kind == "set":
            return "(_ BitVec 32)"
        if self.kind == "real":
            return "Real"
        return "Int"

    def __str__(self) -> str:
        return self.name


INT = PrimType("INTEGER", "int")
BOOL = PrimType("BOOLEAN", "bool")
CHAR = PrimType("CHAR", "char")
SET = PrimType("SET", "set")
REAL = PrimType("REAL", "real")
# The type of a string constant (CONST s = "text", more than one character):
# only usable where an ARRAY OF CHAR value is expected.
STRING = PrimType("STRING", "string")
SET_BITS = 32

CHAR_MAX = 255
# OBNC maps INTEGER to the C type int (OBNC_CONFIG_C_INT_TYPE = OBNC_CONFIG_INT
# in OBNCConfig.h), i.e. 32-bit two's complement on the supported targets.
INT_MIN = -(2**31)
INT_MAX = 2**31 - 1


@dataclass(frozen=True)
class ArrayType:
    length: Optional[int]  # None means an open array
    # A scalar, a pointer, a record, or a fixed-length array (ARRAY m OF
    # ARRAY n OF T, also written ARRAY m, n OF T).  An array whose innermost
    # element is a record ("record-ish") has no SMT sort of its own: it is
    # stored column-wise, one SMT array per field (see :func:`record_columns`).
    elem: "PrimType"

    kind = "array"

    @property
    def sort(self) -> str:
        return f"(Array Int {self.elem.sort})"

    @property
    def name(self) -> str:
        return str(self)

    def __str__(self) -> str:
        if self.length is None:
            return f"ARRAY OF {self.elem.name}"
        return f"ARRAY {self.length} OF {self.elem.name}"


@dataclass(frozen=True)
class Field:
    name: str
    type: "Type"


@dataclass(frozen=True)
class RecordType:
    name: str
    fields: tuple[Field, ...]
    base: Optional["RecordType"] = None

    kind = "record"

    def all_fields(self) -> tuple[Field, ...]:
        """Fields of this record including all inherited fields, base-first."""
        if self.base is None:
            return self.fields
        return self.base.all_fields() + self.fields

    def field(self, name: str) -> Optional[Field]:
        if self.base is not None:
            found = self.base.field(name)
            if found is not None:
                return found
        for f in self.fields:
            if f.name == name:
                if isinstance(f.type, UnsupportedType):
                    from .errors import SemanticError

                    raise SemanticError(f"field {self.name}.{name} has an unsupported type: {f.type.reason}")
                return f
        return None

    def extends(self, other: "RecordType") -> bool:
        """Whether this type is *other*, or an extension of *other*."""
        current: Optional[RecordType] = self
        while current is not None:
            if current is other:
                return True
            current = current.base
        return False

    def __str__(self) -> str:
        return self.name


class PointerType:
    """``POINTER TO R``.  The target is filled in after the TYPE section has
    been resolved (pointer types may refer to records declared later).

    A pointer value is an SMT Int: 0 is NIL, any other value is the address
    of a heap object.  Identity is nominal (``is``); assignment compatibility
    follows record extension of the targets (see :func:`pointer_accepts`).
    """

    kind = "ptr"
    sort = "Int"

    def __init__(self, name: str, target: Optional[RecordType] = None) -> None:
        self.name = name
        self.target = target

    def __repr__(self) -> str:  # pragma: no cover - debugging aid
        return f"PointerType({self.name!r})"

    def __str__(self) -> str:
        return self.name


class ProcType:
    """``PROCEDURE (formals): T``, the type of procedure variables.

    A procedure value is an SMT Int: 0 is NIL, every procedure that is used
    as a value has its own positive number.  Procedure types are structural
    (Oberon-07: same formal parameters and result).  *contract* is the
    optional contract of a named procedure type (``(*@ requires/ensures *)``
    on its TYPE declaration), stated over the formal names of *params*;
    every procedure assigned to a variable of the type must refine it.
    *proc* is set for the signature type of a procedure constant (the
    procedure named ``P`` used as a value)."""

    kind = "proc"
    sort = "Int"

    def __init__(self, name: str, params: list, return_type=None, contract=None, proc=None) -> None:
        self.name = name
        self.params = params  # objects with name, type, by_var (ParamInfo)
        self.return_type = return_type
        self.contract = contract
        self.proc = proc
        self.consts: dict = {}

    def __repr__(self) -> str:  # pragma: no cover - debugging aid
        return f"ProcType({self.name!r})"

    def __str__(self) -> str:
        return self.name


def _formal_same(a, b) -> bool:
    if isinstance(a, ArrayType) and isinstance(b, ArrayType):
        return a.length == b.length and _formal_same(a.elem, b.elem)
    return same_type(a, b) and same_type(b, a)


def proc_signature_matches(a: ProcType, b: ProcType) -> bool:
    """Oberon-07 compatibility of procedure types: same number of formals,
    same VAR-ness, identical formal types, identical result type."""
    if len(a.params) != len(b.params):
        return False
    for pa, pb in zip(a.params, b.params):
        if pa.by_var != pb.by_var or not _formal_same(pa.type, pb.type):
            return False
    if (a.return_type is None) != (b.return_type is None):
        return False
    if a.return_type is not None and not _formal_same(a.return_type, b.return_type):
        return False
    return True


# The type of NIL: compatible with every pointer type.
NIL_TYPE = PointerType("NIL", None)


Type = Union[PrimType, ArrayType, RecordType, PointerType, "ProcType"]


def pointer_accepts(formal: "PointerType", actual: "PointerType") -> bool:
    """Whether a pointer of type *actual* may be assigned to *formal*."""
    if actual is NIL_TYPE or formal is actual:
        return True
    if formal.target is None or actual.target is None:
        return False
    return actual.target.extends(formal.target)


def same_type(a: Type, b: Type) -> bool:
    if a is b:
        return True
    if isinstance(a, PrimType) and isinstance(b, PrimType):
        return a.kind == b.kind
    if isinstance(a, PointerType) and isinstance(b, PointerType):
        return pointer_accepts(a, b)
    if isinstance(a, ProcType) and isinstance(b, ProcType):
        return proc_signature_matches(a, b)
    if isinstance(a, ProcType) and b is NIL_TYPE:
        return True
    if isinstance(a, ArrayType) and isinstance(b, ArrayType):
        return a.length == b.length and elem_compatible(a.elem, b.elem)
    if isinstance(a, RecordType) and isinstance(b, RecordType):
        # Record types are nominal.  A derived record is a distinct type; it
        # is not equal to its base type (extension compatibility is handled
        # separately where needed).
        return a is b
    return False


class UnsupportedType:
    """Placeholder for a declaration whose type is not supported (lenient
    analysis): using it is an error, declaring it is not."""

    kind = "unsupported"
    sort = "Int"

    def __init__(self, name: str, reason: str) -> None:
        self.name = name
        self.reason = reason

    def __str__(self) -> str:
        return self.name


def elem_compatible(a, b) -> bool:
    """Array element types: same scalar kind, or compatible pointers."""
    if isinstance(a, RecordType) or isinstance(b, RecordType):
        return a is b
    if isinstance(a, ArrayType) or isinstance(b, ArrayType):
        return (
            isinstance(a, ArrayType)
            and isinstance(b, ArrayType)
            and a.length == b.length
            and elem_compatible(a.elem, b.elem)
        )
    if isinstance(a, ProcType) or isinstance(b, ProcType):
        return isinstance(a, ProcType) and isinstance(b, ProcType) and proc_signature_matches(a, b)
    if isinstance(a, PointerType) or isinstance(b, PointerType):
        return isinstance(a, PointerType) and isinstance(b, PointerType) and (
            pointer_accepts(a, b) or pointer_accepts(b, a)
        )
    return a.kind == b.kind


def param_accepts(formal: Type, actual: Type) -> bool:
    """Whether an actual of type *actual* may be passed to *formal*."""
    if isinstance(formal, ArrayType) and isinstance(actual, ArrayType):
        if formal.length is None:
            return elem_compatible(formal.elem, actual.elem)
        return formal.length == actual.length and elem_compatible(formal.elem, actual.elem)
    return same_type(formal, actual)


def describe_type(t: Type) -> str:
    return str(t)


__all__ = [
    "PrimType",
    "INT",
    "BOOL",
    "CHAR",
    "SET",
    "REAL",
    "STRING",
    "SET_BITS",
    "PointerType",
    "ProcType",
    "proc_signature_matches",
    "NIL_TYPE",
    "pointer_accepts",
    "elem_compatible",
    "UnsupportedType",
    "CHAR_MAX",
    "INT_MIN",
    "INT_MAX",
    "ArrayType",
    "Field",
    "RecordType",
    "Type",
    "same_type",
    "param_accepts",
    "describe_type",
]


# ---------------------------------------------------------------------------
# Arrays of records: column-wise layout
# ---------------------------------------------------------------------------


def is_recordish(t) -> bool:
    """A record, or an array (of arrays ...) whose innermost element is one."""
    while isinstance(t, ArrayType):
        t = t.elem
    return isinstance(t, RecordType)


def innermost_record(t) -> "RecordType":
    while isinstance(t, ArrayType):
        t = t.elem
    assert isinstance(t, RecordType)
    return t


def replace_innermost(t, new):
    if isinstance(t, ArrayType):
        return ArrayType(t.length, replace_innermost(t.elem, new))
    return new


def record_columns(t: ArrayType) -> list[tuple[str, "Type"]]:
    """Columns of an array of records: ``ARRAY n OF R`` is stored as one
    ``ARRAY n OF F`` per field ``f: F`` of R (recursively, when F is itself
    record-ish).  Element ``k`` of the array is the record whose field ``f``
    is element ``k`` of column ``f``; the encoding is exact."""
    rec = innermost_record(t)
    return [(fld.name, replace_innermost(t, fld.type)) for fld in rec.all_fields()]
