"""Prototype verifier for a subset of Oberon-07."""

__version__ = "0.1.0"

from .errors import LexerError, ParseError, SemanticError, SolverError, VerifierError
from .parser import parse_module
from .semantics import analyze_module
from .smt import SolverBackend
from .verifier import verify_module

__all__ = [
    "LexerError",
    "ParseError",
    "SemanticError",
    "SolverError",
    "VerifierError",
    "parse_module",
    "analyze_module",
    "SolverBackend",
    "verify_module",
]
