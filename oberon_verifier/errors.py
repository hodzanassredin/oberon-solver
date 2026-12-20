"""Error types and source positions for the Oberon-07 verifier."""

from __future__ import annotations

from dataclasses import dataclass


@dataclass(frozen=True)
class Pos:
    line: int
    col: int

    def __str__(self) -> str:
        return f"{self.line}:{self.col}"


class VerifierError(Exception):
    """Base class for user-facing verifier errors."""

    def __init__(self, message: str, line: int = 0, col: int = 0) -> None:
        super().__init__(message)
        self.message = message
        self.line = line
        self.col = col

    def at(self, pos: Pos) -> "VerifierError":
        self.line = pos.line
        self.col = pos.col
        return self


class LexerError(VerifierError):
    pass


class ParseError(VerifierError):
    pass


class SemanticError(VerifierError):
    pass


class SolverError(VerifierError):
    pass


class InstrumentationError(VerifierError):
    pass
