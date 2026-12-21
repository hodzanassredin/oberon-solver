"""Types used by the Phase-1 verifier."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Optional, Union


@dataclass(frozen=True)
class PrimType:
    name: str
    kind: str  # "int", "bool" or "char"

    @property
    def sort(self) -> str:
        # CHAR is modelled as an SMT Int in the range 0..255.
        return "Bool" if self.kind == "bool" else "Int"

    def __str__(self) -> str:
        return self.name


INT = PrimType("INTEGER", "int")
BOOL = PrimType("BOOLEAN", "bool")
CHAR = PrimType("CHAR", "char")

CHAR_MAX = 255
# OBNC maps INTEGER to the C type int (OBNC_CONFIG_C_INT_TYPE = OBNC_CONFIG_INT
# in OBNCConfig.h), i.e. 32-bit two's complement on the supported targets.
INT_MIN = -(2**31)
INT_MAX = 2**31 - 1


@dataclass(frozen=True)
class ArrayType:
    length: Optional[int]  # None means an open array
    elem: PrimType

    @property
    def sort(self) -> str:
        return f"(Array Int {self.elem.sort})"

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


Type = Union[PrimType, ArrayType, RecordType]


def same_type(a: Type, b: Type) -> bool:
    if a is b:
        return True
    if isinstance(a, PrimType) and isinstance(b, PrimType):
        return a.kind == b.kind
    if isinstance(a, ArrayType) and isinstance(b, ArrayType):
        return a.length == b.length and a.elem.kind == b.elem.kind
    if isinstance(a, RecordType) and isinstance(b, RecordType):
        # Record types are nominal.  A derived record is a distinct type; it
        # is not equal to its base type (extension compatibility is handled
        # separately where needed).
        return a is b
    return False


def param_accepts(formal: Type, actual: Type) -> bool:
    """Whether an actual of type *actual* may be passed to *formal*."""
    if isinstance(formal, ArrayType) and isinstance(actual, ArrayType):
        if formal.length is None:
            return formal.elem.kind == actual.elem.kind
        return formal.length == actual.length and formal.elem.kind == actual.elem.kind
    return same_type(formal, actual)


def describe_type(t: Type) -> str:
    return str(t)


__all__ = [
    "PrimType",
    "INT",
    "BOOL",
    "CHAR",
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
