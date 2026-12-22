"""LEGACY reference implementation of the Oberon-07 verifier (Python).

The main implementation is Component Pascal in console BlackBox (bb/Obv/Mod,
CLI bin/obv, gate scripts/gate.sh).  This package is kept as the reference
from which the frozen goldens in tests/golden were produced
(scripts/golden.py, scripts/freeze_goldens.py); it is not on the runtime path.
See docs/adr/0011-m8-m9-cp-dialect-retire-python.md.
"""



from .errors import (
    InstrumentationError,
    LexerError,
    ParseError,
    SemanticError,
    SolverError,
    VerifierError,
)
from .instrument import instrument_source
from .parser import parse_module
from .semantics import analyze_module
from .version import TOOL_VERSION
from .smt import SolverBackend
from .verifier import verify_module

__version__ = TOOL_VERSION

__all__ = [
    "LexerError",
    "ParseError",
    "SemanticError",
    "SolverError",
    "VerifierError",
    "InstrumentationError",
    "parse_module",
    "instrument_source",
    "analyze_module",
    "SolverBackend",
    "verify_module",
]
