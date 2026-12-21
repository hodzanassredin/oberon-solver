"""Lexer for the Phase-1 Oberon-07 subset.

Comments are skipped, except for annotation comments ``(*@ ... *)``, which are
returned as ``ANNOTATION`` tokens and later interpreted as procedure contracts.
"""

from __future__ import annotations

from dataclasses import dataclass

from .errors import LexerError

KEYWORDS = {
    "ARRAY",
    "BEGIN",
    "BY",
    "CASE",
    "CONST",
    "DIV",
    "DO",
    "ELSE",
    "ELSIF",
    "END",
    "EXISTS",
    "FALSE",
    "FORALL",
    "FOR",
    "IF",
    "IMPORT",
    "IN",
    "IS",
    "MOD",
    "MODULE",
    "NIL",
    "OF",
    "OR",
    "POINTER",
    "PROCEDURE",
    "RECORD",
    "REPEAT",
    "RETURN",
    "THEN",
    "TO",
    "TRUE",
    "TYPE",
    "UNTIL",
    "VAR",
    "WHILE",
    "WITH",
}

_TWO_CHAR = {":=", "<=", ">=", "->", ".."}
_ONE_CHAR = set("+-*/=#<>()[],;:.^&|~{}")


@dataclass
class Token:
    kind: str
    value: object
    line: int
    col: int

    def __repr__(self) -> str:  # pragma: no cover - debugging aid
        return f"Token({self.kind!r}, {self.value!r}, {self.line}:{self.col})"


def _is_letter(ch: str) -> bool:
    return ch.isascii() and (ch.isalpha() or ch == "_")


def _is_alnum(ch: str) -> bool:
    return _is_letter(ch) or (ch.isascii() and ch.isdigit())


class Lexer:
    def __init__(self, source: str, line_offset: int = 0) -> None:
        self.src = source
        self.n = len(source)
        self.i = 0
        self.line = 1 + line_offset
        self.col = 1

    # -- character helpers -------------------------------------------------
    def _peek(self, k: int = 0) -> str:
        j = self.i + k
        return self.src[j] if j < self.n else ""

    def _starts(self, text: str) -> bool:
        return self.src.startswith(text, self.i)

    def _advance(self) -> str:
        ch = self.src[self.i]
        self.i += 1
        if ch == "\n":
            self.line += 1
            self.col = 1
        else:
            self.col += 1
        return ch

    # -- skipping ----------------------------------------------------------
    def _skip_comment(self) -> None:
        start_line, start_col = self.line, self.col
        self._advance()  # (
        self._advance()  # *
        depth = 1
        while depth > 0:
            if self.i >= self.n:
                raise LexerError("unterminated comment", start_line, start_col)
            if self._starts("(*"):
                depth += 1
                self._advance()
                self._advance()
            elif self._starts("*)"):
                depth -= 1
                self._advance()
                self._advance()
            else:
                self._advance()

    def _read_annotation(self) -> Token:
        start_line, start_col = self.line, self.col
        # consume "(*@"
        self._advance()
        self._advance()
        self._advance()
        chars: list[str] = []
        while True:
            if self.i >= self.n:
                raise LexerError("unterminated annotation comment", start_line, start_col)
            if self._starts("*)"):
                self._advance()
                self._advance()
                break
            chars.append(self._advance())
        return Token("ANNOTATION", "".join(chars), start_line, start_col)

    # -- token scanning ----------------------------------------------------
    def _read_number(self) -> Token:
        line, col = self.line, self.col
        chars: list[str] = []
        while self.i < self.n and _is_alnum(self._peek()):
            chars.append(self._advance())
        word = "".join(chars)
        if self._peek() == "." and self._peek(1) != "." and word.isdigit():
            # REAL literal: digits "." {digit} [("E" | "D") ["+" | "-"] digits]
            chars.append(self._advance())
            while self.i < self.n and self._peek().isdigit():
                chars.append(self._advance())
            if self._peek() in ("E", "D") and (
                self._peek(1).isdigit() or (self._peek(1) in "+-" and self._peek(2).isdigit())
            ):
                chars.append("E")
                self._advance()
                if self._peek() in "+-":
                    chars.append(self._advance())
                while self.i < self.n and self._peek().isdigit():
                    chars.append(self._advance())
            return Token("REAL", "".join(chars), line, col)
        if word[-1] == "X":
            prefix = word[:-1]
            if not prefix or any(c not in "0123456789abcdefABCDEF" for c in prefix):
                raise LexerError(f"invalid character literal {word!r}", line, col)
            value = int(prefix, 16)
            if value > 255:
                raise LexerError(f"character literal {word!r} is out of range 0X..0FFX", line, col)
            return Token("CHAR", value, line, col)
        if word[-1] in "Hh":
            prefix = word[:-1]
            if not prefix or any(c not in "0123456789abcdefABCDEF" for c in prefix):
                raise LexerError(f"invalid hexadecimal literal {word!r}", line, col)
            value = int(prefix, 16)
        elif word.isdigit():
            value = int(word, 10)
        else:
            raise LexerError(f"invalid numeric literal {word!r}", line, col)
        return Token("INT", value, line, col)

    def _read_identifier(self) -> Token:
        line, col = self.line, self.col
        chars: list[str] = []
        while self.i < self.n and _is_alnum(self._peek()):
            chars.append(self._advance())
        word = "".join(chars)
        if word in KEYWORDS:
            return Token(word, word, line, col)
        return Token("IDENT", word, line, col)

    def _read_string(self) -> Token:
        line, col = self.line, self.col
        self._advance()  # opening quote
        chars: list[str] = []
        while self.i < self.n and self._peek() != '"':
            ch = self._advance()
            if ch == "\n":
                raise LexerError("unterminated string literal", line, col)
            chars.append(ch)
        if self.i >= self.n:
            raise LexerError("unterminated string literal", line, col)
        self._advance()  # closing quote
        return Token("STRING", "".join(chars), line, col)

    def tokens(self) -> list[Token]:
        out: list[Token] = []
        while self.i < self.n:
            ch = self._peek()
            if ch.isspace():
                self._advance()
                continue
            if self._starts("(*@"):
                out.append(self._read_annotation())
                continue
            if self._starts("(*"):
                self._skip_comment()
                continue
            if _is_letter(ch):
                out.append(self._read_identifier())
                continue
            if ch.isdigit():
                out.append(self._read_number())
                continue
            if ch == '"':
                out.append(self._read_string())
                continue
            two = self.src[self.i : self.i + 2]
            if two in _TWO_CHAR:
                line, col = self.line, self.col
                self._advance()
                self._advance()
                out.append(Token(two, two, line, col))
                continue
            if ch in _ONE_CHAR:
                line, col = self.line, self.col
                self._advance()
                out.append(Token(ch, ch, line, col))
                continue
            raise LexerError(f"unexpected character {ch!r}", self.line, self.col)
        out.append(Token("EOF", "", self.line, self.col))
        return out


def lex(source: str, line_offset: int = 0) -> list[Token]:
    return Lexer(source, line_offset=line_offset).tokens()
