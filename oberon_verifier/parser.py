"""Recursive-descent parser for the Phase-1 Oberon-07 subset."""

from __future__ import annotations

import re

from .errors import ParseError, Pos
from .lexer import Token, lex
from .roles import normalize_tag
from .oberon_ast import (
    AnnotationBlock,
    ArrayTypeExpr,
    Assert,
    Assign,
    BinOp,
    BoolLit,
    CallExpr,
    CallStmt,
    Case,
    CaseBranch,
    CaseLabel,
    CharLit,
    ConstDecl,
    Field,
    FieldDecl,
    For,
    Ident,
    If,
    Index,
    IntLit,
    LoopAnnotation,
    Module,
    NamedTypeExpr,
    NilLit,
    ProcTypeExpr,
    RealLit,
    SetLit,
    Deref,
    TypeGuard,
    OldExpr,
    Param,
    PointerTypeExpr,
    ProcDecl,
    QuantExpr,
    RecordTypeExpr,
    Repeat,
    ResultExpr,
    Return,
    StrLit,
    TypeDecl,
    UnOp,
    VarDecl,
    While,
)


class Parser:
    """Parser for modules and annotated specification expressions.

    ``spec_mode`` enables the contract-only ``old`` prefix and the ``result``
    pseudo-identifier.  It is used when parsing annotation expressions.
    """

    def __init__(self, tokens: list[Token], spec_mode: bool = False, *, interface: bool = False) -> None:
        self.tokens = tokens
        self.i = 0
        self.spec_mode = spec_mode
        # Interface mode (stub files): procedure bodies and the module body
        # are skipped; only declarations, headings and their annotations
        # are kept.
        self.interface = interface
        self.is_definition = False
        # Import aliases (other than SYSTEM): ``M.x`` is parsed as the
        # qualified identifier ``Ident("M.x")``.
        self.import_aliases: set[str] = set()
        self.import_map: dict[str, str] = {}

    # -- token helpers -----------------------------------------------------
    def peek(self, k: int = 0) -> Token:
        j = self.i + k
        if j >= len(self.tokens):
            return self.tokens[-1]
        return self.tokens[j]

    def at(self, kind: str) -> bool:
        return self.peek().kind == kind

    def at_ident(self, value: str | None = None) -> bool:
        tok = self.peek()
        return tok.kind == "IDENT" and (value is None or tok.value == value)

    def advance(self) -> Token:
        tok = self.peek()
        if tok.kind != "EOF":
            self.i += 1
        return tok

    def accept(self, kind: str) -> Token | None:
        if self.at(kind):
            return self.advance()
        return None

    def expect(self, kind: str) -> Token:
        tok = self.peek()
        if tok.kind != kind:
            raise ParseError(f"expected {kind!r}, found {tok.kind!r} ({tok.value!r})", tok.line, tok.col)
        return self.advance()

    def expect_ident(self) -> Token:
        tok = self.peek()
        if tok.kind != "IDENT":
            raise ParseError(f"expected identifier, found {tok.kind!r} ({tok.value!r})", tok.line, tok.col)
        return self.advance()

    def error(self, message: str, tok: Token | None = None) -> None:
        tok = tok or self.peek()
        raise ParseError(message, tok.line, tok.col)

    # -- identifiers and lists --------------------------------------------
    def parse_identdef_with_export(self) -> tuple[Token, bool]:
        tok = self.expect_ident()
        exported = self.accept("*") is not None
        return tok, exported

    def parse_identdef(self) -> Token:
        """Parse ``ident [*]`` and return the name token."""
        tok, _ = self.parse_identdef_with_export()
        return tok

    def parse_ident_list_exported(self) -> list[tuple[Token, bool]]:
        """Parse ``identdef {, identdef}`` keeping export markers."""
        names = [self.parse_identdef_with_export()]
        while self.accept(","):
            names.append(self.parse_identdef_with_export())
        return names

    def parse_ident_list(self) -> list[Token]:
        """Parse ``identdef {, identdef}`` and return only names."""
        return [tok for tok, _ in self.parse_ident_list_exported()]

    # -- module ------------------------------------------------------------
    def parse_module(self) -> Module:
        if self.at_ident("DEFINITION"):
            start = self.advance()
            self.is_definition = True
            self.interface = True
        else:
            start = self.expect("MODULE")
        name_tok = self.expect_ident()
        self.expect(";")

        imports: list[str] = []
        consts: list[ConstDecl] = []
        types: list[TypeDecl] = []
        vars_: list[VarDecl] = []
        procs: list[ProcDecl] = []
        pending_annotations: list[AnnotationBlock] = []
        # ``(*@ module invariant: P *)`` blocks at declaration level.
        module_annotations: list[AnnotationBlock] = []

        while not self.at("BEGIN") and not self.at("END") and not self.at("EOF"):
            if self.at("ANNOTATION"):
                pending_annotations.append(self._annotation_block(self.advance()))
            elif self.at("IMPORT"):
                imports.extend(self.parse_import())
            elif self.at("CONST"):
                consts.extend(self.parse_const_section())
            elif self.at("TYPE"):
                section = self.parse_type_section()
                for td in section:
                    # ``(*@ object invariant T: P *)`` written on a type
                    # declaration is a module-level annotation.
                    module_annotations.extend(b for b in td.annotations if _is_module_annotation(b))
                    td.annotations = [b for b in td.annotations if not _is_module_annotation(b)]
                types.extend(section)
                pending_annotations.extend(self.leftover_annotations)
            elif self.at("VAR"):
                vars_.extend(self.parse_var_section())
            elif self.at("PROCEDURE"):
                module_annotations.extend(b for b in pending_annotations if _is_module_annotation(b))
                pending_annotations = [b for b in pending_annotations if not _is_module_annotation(b)]
                procs.append(self.parse_procedure(pending_annotations))
                pending_annotations = []
            else:
                self.error(f"unexpected token {self.peek().kind!r} in module declarations")
        module_annotations.extend(b for b in pending_annotations if _is_module_annotation(b))

        body: list[object] = []
        if self.interface and self.at("BEGIN"):
            self._skip_to_end_name(str(name_tok.value))
        elif self.accept("BEGIN"):
            body = self.parse_stmt_list({"END"})
        self.expect("END")
        end_name = self.expect_ident()
        if end_name.value != name_tok.value:
            raise ParseError(
                f"module END name {end_name.value!r} does not match {name_tok.value!r}",
                end_name.line,
                end_name.col,
            )
        self.expect(".")
        if not self.at("EOF"):
            self.error("unexpected token after module end")
        return Module(
            name=name_tok.value,
            imports=imports,
            consts=consts,
            types=types,
            vars=vars_,
            procs=procs,
            body=body,  # type: ignore[arg-type]
            pos=Pos(start.line, start.col),
            import_map=dict(self.import_map),
            is_definition=self.is_definition,
            annotations=module_annotations,
        )

    def _skip_to_end_name(self, name: str) -> None:
        """Interface mode: skip tokens up to (not including) ``END name``."""
        while not self.at("EOF"):
            if self.at("END") and self.peek(1).kind == "IDENT" and self.peek(1).value == name:
                return
            self.advance()
        self.error(f"missing 'END {name}'")

    def parse_import(self) -> list[str]:
        """``IMPORT [A :=] M, ...``; returns the aliases (the names used in code)."""
        self.expect("IMPORT")
        names: list[str] = []
        while True:
            first = str(self.expect_ident().value)
            real = first
            if self.accept(":="):
                real = str(self.expect_ident().value)
            names.append(first)
            self.import_map[first] = real
            if first != "SYSTEM":
                self.import_aliases.add(first)
            if not self.accept(","):
                break
        self.expect(";")
        return names

    def parse_qualident(self) -> Token:
        """``[alias "."] ident``: a qualified name becomes one token ``alias.ident``."""
        tok = self.expect_ident()
        if (
            tok.value in self.import_aliases
            and self.at(".")
            and self.peek(1).kind == "IDENT"
        ):
            self.advance()
            name = self.expect_ident()
            return Token("IDENT", f"{tok.value}.{name.value}", tok.line, tok.col)
        return tok

    def _annotation_block(self, tok: Token) -> AnnotationBlock:
        return AnnotationBlock(str(tok.value), tok.line, tok.col)

    # -- declaration sections ---------------------------------------------
    def parse_const_section(self) -> list[ConstDecl]:
        self.expect("CONST")
        out: list[ConstDecl] = []
        while self.at("IDENT"):
            name, exported = self.parse_identdef_with_export()
            self.expect("=")
            expr = self.parse_expression()
            self.expect(";")
            out.append(
                ConstDecl(
                    name.value,
                    expr,
                    Pos(name.line, name.col),
                    exported=exported,
                )
            )
        return out

    def parse_type_section(self) -> list[TypeDecl]:
        self.expect("TYPE")
        out: list[TypeDecl] = []
        pending: list[AnnotationBlock] = []
        while self.at("IDENT") or self.at("ANNOTATION"):
            if self.at("ANNOTATION"):
                pending.append(self._annotation_block(self.advance()))
                continue
            name, exported = self.parse_identdef_with_export()
            self.expect("=")
            texpr = self.parse_type()
            self.expect(";")
            out.append(
                TypeDecl(
                    name.value,
                    texpr,
                    Pos(name.line, name.col),
                    exported=exported,
                    annotations=pending,
                )
            )
            pending = []
        # Trailing annotations belong to whatever follows the TYPE section
        # (usually a procedure contract).
        self.leftover_annotations = pending
        return out

    def parse_var_section(self) -> list[VarDecl]:
        self.expect("VAR")
        out: list[VarDecl] = []
        while self.at("IDENT"):
            names = self.parse_ident_list_exported()
            self.expect(":")
            texpr = self.parse_type()
            self.expect(";")
            for name, exported in names:
                out.append(
                    VarDecl(
                        name.value,
                        texpr,
                        Pos(name.line, name.col),
                        exported=exported,
                    )
                )
        return out

    # -- types -------------------------------------------------------------
    def parse_type(self):
        tok = self.peek()
        if self.at("IDENT"):
            qtok = self.parse_qualident()
            return NamedTypeExpr(qtok.value, Pos(tok.line, tok.col))
        if self.at("PROCEDURE"):
            self.advance()
            params = []
            ret = None
            if self.at("("):
                params = self.parse_formals(oberon_params=False)
            if self.accept(":"):
                ret = self.parse_type()
            return ProcTypeExpr(Pos(tok.line, tok.col), params, ret)
        if self.at("ARRAY"):
            self.advance()
            lengths = []
            if self.at("OF"):
                lengths.append(None)
            else:
                lengths.append(self.parse_expression())
                while self.accept(","):
                    lengths.append(self.parse_expression())
            self.expect("OF")
            elem = self.parse_type()
            return ArrayTypeExpr(lengths, elem, Pos(tok.line, tok.col))
        if self.at("RECORD"):
            self.advance()
            base = None
            if self.accept("("):
                base = self.parse_qualident().value
                self.expect(")")
            fields: list[FieldDecl] = []
            while not self.at("END"):
                if self.accept(";"):
                    continue
                if not self.at("IDENT"):
                    self.error("expected record field declaration or END")
                names = self.parse_ident_list_exported()
                self.expect(":")
                field_type = self.parse_type()
                for name, exported in names:
                    fields.append(
                        FieldDecl(
                            name.value,
                            field_type,
                            Pos(name.line, name.col),
                            exported=exported,
                        )
                    )
                if not self.accept(";"):
                    if self.at("END"):
                        break
                    self.error("expected ';' or END after record field")
            self.expect("END")
            return RecordTypeExpr(fields, base, Pos(tok.line, tok.col))
        if self.at("POINTER"):
            self.advance()
            self.expect("TO")
            target = self.parse_type()
            return PointerTypeExpr(target, Pos(tok.line, tok.col))
        self.error(f"expected a type, found {tok.kind!r}")

    # -- procedures --------------------------------------------------------
    def parse_procedure(self, pending_annotations: list[AnnotationBlock]) -> ProcDecl:
        start = self.expect("PROCEDURE")
        if self.at("("):
            self.error(
                "type-bound procedures (PROCEDURE (r: T) Name) are Oberon-2, not Oberon-07; "
                "write an ordinary procedure PROCEDURE Name(VAR r: T) and link it to the type "
                "with (*@ invariant: Name *) before the TYPE declaration"
            )
        name_tok = self.expect_ident()
        exported = self.accept("*") is not None
        params: list[Param] = []
        if self.at("("):
            params = self.parse_formals()
        return_type = None
        if self.accept(":"):
            return_type = self.parse_type()
        self.accept(";") if self.is_definition else self.expect(";")

        annotations = list(pending_annotations)
        consts: list[ConstDecl] = []
        types: list[TypeDecl] = []
        vars_: list[VarDecl] = []
        nested: list[ProcDecl] = []
        if self.is_definition or self.interface:
            # Leading annotations right after the heading belong to it.
            while self.at("ANNOTATION"):
                annotations.append(self._annotation_block(self.advance()))
        if self.is_definition:
            return ProcDecl(
                name=str(name_tok.value),
                params=params,
                return_type=return_type,
                consts=[],
                types=[],
                vars=[],
                body=[],
                annotations=annotations,
                exported=True,
                pos=Pos(start.line, start.col),
                heading_only=True,
            )
        if self.interface:
            self._skip_to_end_name(str(name_tok.value))
            self.expect("END")
            self.expect_ident()
            self.accept(";")
            return ProcDecl(
                name=str(name_tok.value),
                params=params,
                return_type=return_type,
                consts=[],
                types=[],
                vars=[],
                body=[],
                annotations=annotations,
                exported=exported,
                pos=Pos(start.line, start.col),
                heading_only=True,
            )

        while not self.at("BEGIN") and not self.at("END") and not self.at("RETURN") and not self.at("EOF"):
            if self.at("ANNOTATION"):
                annotations.append(self._annotation_block(self.advance()))
            elif self.at("CONST"):
                consts.extend(self.parse_const_section())
            elif self.at("TYPE"):
                types.extend(self.parse_type_section())
                annotations.extend(self.leftover_annotations)
            elif self.at("VAR"):
                vars_.extend(self.parse_var_section())
            elif self.at("PROCEDURE"):
                nested.append(self.parse_procedure([]))
            elif self.at("IMPORT"):
                self.error("IMPORT inside a procedure is not supported")
            else:
                self.error(f"unexpected token {self.peek().kind!r} in procedure declarations")

        body: list[object] = []
        if self.accept("BEGIN"):
            body = self.parse_stmt_list({"END", "RETURN"})
        if self.at("RETURN"):
            ret_tok = self.advance()
            if return_type is None:
                raise ParseError(
                    f"proper procedure {name_tok.value!r} must not contain RETURN "
                    "(Oberon-07: only function procedures have a single final RETURN)",
                    ret_tok.line,
                    ret_tok.col,
                )
            value = self.parse_expression()
            body.append(Return(value, Pos(ret_tok.line, ret_tok.col)))
        elif return_type is not None:
            tok = self.peek()
            raise ParseError(
                f"function procedure {name_tok.value!r} must end with 'RETURN expression' "
                "immediately before END",
                tok.line,
                tok.col,
            )
        self.expect("END")
        end_name = self.expect_ident()
        if end_name.value != name_tok.value:
            raise ParseError(
                f"procedure END name {end_name.value!r} does not match {name_tok.value!r}",
                end_name.line,
                end_name.col,
            )
        self.accept(";")

        return ProcDecl(
            name=str(name_tok.value),
            params=params,
            return_type=return_type,
            consts=consts,
            types=types,
            vars=vars_,
            body=body,  # type: ignore[arg-type]
            annotations=annotations,
            exported=exported,
            pos=Pos(start.line, start.col),
            nested=nested,
        )

    def parse_formals(self, *, oberon_params: bool = True) -> list[Param]:
        self.expect("(")
        params: list[Param] = []
        while not self.at(")"):
            if self.accept(";"):
                continue
            by_var = self.accept("VAR") is not None
            names = self.parse_ident_list()
            self.expect(":")
            type_tok = self.peek()
            texpr = self.parse_type()
            if oberon_params:
                self._check_formal_type(texpr, type_tok)
            for name in names:
                params.append(Param(str(name.value), texpr, by_var, Pos(name.line, name.col)))
            if self.accept(";"):
                continue
            if self.at(")"):
                break
            self.error("expected ';' or ')' after formal parameter")
        self.expect(")")
        return params

    def _check_formal_type(self, texpr, tok: Token) -> None:
        """Oberon-07 FormalType = {ARRAY OF} qualident: no anonymous fixed arrays."""
        while isinstance(texpr, ArrayTypeExpr):
            if any(length is not None for length in texpr.lengths):
                raise ParseError(
                    "anonymous fixed-size array type in a parameter list is not Oberon-07 "
                    "(FormalType = {ARRAY OF} qualident); declare a named type, e.g. "
                    "TYPE Vec = ARRAY 4 OF INTEGER, and use it for the parameter",
                    tok.line,
                    tok.col,
                )
            texpr = texpr.elem
        if isinstance(texpr, (RecordTypeExpr, PointerTypeExpr, ProcTypeExpr)):
            raise ParseError(
                "anonymous RECORD/POINTER type in a parameter list is not Oberon-07; "
                "declare a named type",
                tok.line,
                tok.col,
            )

    # -- annotations inside statements ------------------------------------
    def _annotation_error(self, tok: Token) -> None:
        raise ParseError(
            "annotation (*@ ... *) is not attached to anything here; inside a body "
            "annotations are allowed only as an ASSERT role tag 'ASSERT(c) (*@ check *)' "
            "or as a loop-head annotation right after 'WHILE c DO' / 'REPEAT' "
            "('(*@ decreases: V  invariant: P *)')",
            tok.line,
            tok.col,
        )

    def parse_loop_annotation(self) -> LoopAnnotation | None:
        """Parse optional ``(*@ decreases: V  invariant: P ... *)`` loop-head annotations."""
        if not self.at("ANNOTATION"):
            return None
        annotation = LoopAnnotation()
        while self.at("ANNOTATION"):
            tok = self.advance()
            text = str(tok.value)
            clauses = _split_loop_clauses(text, tok)
            for keyword, body, line in clauses:
                expr = Parser.parse_spec_expression(body, line)
                if keyword == "decreases":
                    if annotation.variant is not None:
                        raise ParseError("loop has more than one decreases clause", line, tok.col)
                    annotation.variant = expr
                    annotation.variant_pos = Pos(line, tok.col)
                else:
                    annotation.invariants.append(expr)
        return annotation

    # -- statements --------------------------------------------------------
    def parse_stmt_list(self, terminators: set[str]) -> list:
        stmts: list = []
        while self.peek().kind not in terminators:
            if self.at("ANNOTATION"):
                self._annotation_error(self.peek())
            if self.at(";"):
                self.advance()
                continue
            stmts.append(self.parse_statement())
            if self.accept(";"):
                continue
            if self.peek().kind in terminators:
                break
            # A statement's expression parser consumes everything it can; if we
            # end up here there is no separator and no terminator.
            self.error(f"expected ';' or {sorted(terminators)!r}")
        return stmts

    def parse_statement(self):
        if self.at("IF"):
            return self.parse_if()
        if self.at("WHILE"):
            return self.parse_while()
        if self.at("CASE"):
            return self.parse_case()
        if self.at("FOR"):
            return self.parse_for()
        if self.at("REPEAT"):
            return self.parse_repeat()
        if self.at("RETURN"):
            return self.parse_return()
        if self.at("WITH"):
            self.error("statement 'WITH' is not supported in the prototype")
        if self.at_ident("ASSERT"):
            start = self.advance()
            self.expect("(")
            old_spec_mode = self.spec_mode
            self.spec_mode = True
            try:
                cond = self.parse_expression()
            finally:
                self.spec_mode = old_spec_mode
            if self.at(","):
                self.error(
                    "Oberon-07 ASSERT takes exactly one argument; the trap code is not "
                    "used for roles: leading ASSERTs of a loop body are loop invariants, "
                    "other ASSERTs are checks, and a tag 'ASSERT(c) (*@ check *)' / "
                    "'(*@ loop invariant *)' can state the role explicitly"
                )
            self.expect(")")
            tag = None
            if self.at("ANNOTATION"):
                tag_tok = self.advance()
                tag = normalize_tag(str(tag_tok.value), tag_tok.line, tag_tok.col)
            return Assert(cond, None, Pos(start.line, start.col), tag=tag)
        if self.at("IDENT"):
            designator = self.parse_designator()
            if self.accept(":="):
                value = self.parse_expression()
                return Assign(designator, value, designator.pos)
            args: list = []
            if self.at("("):
                args = self.parse_actuals()
            # A bare identifier/designator at statement position is a
            # parameterless procedure call, as in Oberon.
            return CallStmt(designator, args, designator.pos)
        self.error("expected a statement")

    def parse_if(self):
        start = self.expect("IF")
        branches: list[tuple] = []
        cond = self.parse_expression()
        self.expect("THEN")
        body = self.parse_stmt_list({"ELSIF", "ELSE", "END"})
        branches.append((cond, body))
        while self.accept("ELSIF"):
            cond = self.parse_expression()
            self.expect("THEN")
            body = self.parse_stmt_list({"ELSIF", "ELSE", "END"})
            branches.append((cond, body))
        else_body: list = []
        if self.accept("ELSE"):
            else_body = self.parse_stmt_list({"END"})
        self.expect("END")
        return If(branches, else_body, Pos(start.line, start.col))

    def parse_while(self):
        start = self.expect("WHILE")
        cond = self.parse_expression()
        self.expect("DO")
        annotation = self.parse_loop_annotation()
        body = self.parse_stmt_list({"END"})
        self.expect("END")
        return While(cond, body, Pos(start.line, start.col), loop_annotation=annotation)

    def parse_case(self):
        start = self.expect("CASE")
        expr = self.parse_expression()
        self.expect("OF")
        branches: list[CaseBranch] = []
        while not self.at("ELSE") and not self.at("END") and not self.at("EOF"):
            while self.accept("|"):
                pass
            if self.at("ELSE") or self.at("END") or self.at("EOF"):
                break
            labels: list[CaseLabel] = []
            while True:
                label_start = self.parse_expression()
                label_end = None
                if self.accept(".."):
                    label_end = self.parse_expression()
                labels.append(CaseLabel(label_start, label_end))
                if not self.accept(","):
                    break
            self.expect(":")
            pos = Pos(start.line, start.col)
            body = self.parse_stmt_list({"|", "ELSE", "END"})
            branches.append(CaseBranch(labels, body, pos))
        if self.at("ELSE"):
            self.error(
                "CASE with ELSE is not Oberon-07 (OBNC rejects it: CaseStatement = "
                "CASE expression OF case {'|' case} END); cover every value with labels, "
                "or test the remaining values with an IF around the CASE"
            )
        has_else = False
        else_body: list = []
        self.expect("END")
        return Case(expr, branches, else_body, has_else, Pos(start.line, start.col))

    def parse_for(self):
        start = self.expect("FOR")
        if not self.at("IDENT"):
            self.error("FOR expects a control variable")
        tok = self.advance()
        control = Ident(str(tok.value), Pos(tok.line, tok.col))
        self.expect(":=")
        start_expr = self.parse_expression()
        self.expect("TO")
        end_expr = self.parse_expression()
        step = None
        if self.accept("BY"):
            step = self.parse_expression()
        self.expect("DO")
        if self.at("ANNOTATION"):
            tok = self.peek()
            raise ParseError(
                "FOR loops terminate by construction and get their range invariant "
                "automatically; write invariants as leading ASSERTs, no loop-head annotation",
                tok.line,
                tok.col,
            )
        body = self.parse_stmt_list({"END"})
        self.expect("END")
        return For(control, start_expr, end_expr, step, body, Pos(start.line, start.col))

    def parse_repeat(self):
        start = self.expect("REPEAT")
        annotation = self.parse_loop_annotation()
        body = self.parse_stmt_list({"UNTIL"})
        self.expect("UNTIL")
        cond = self.parse_expression()
        return Repeat(body, cond, Pos(start.line, start.col), loop_annotation=annotation)

    def parse_return(self):
        self.error(
            "RETURN is only allowed once, at the very end of a function procedure body "
            "(Oberon-07: ProcedureBody = ... [BEGIN StatementSequence] [RETURN expression] END); "
            "use a result variable instead of an early return"
        )

    # -- expressions -------------------------------------------------------
    def parse_expression(self):
        left = self.parse_relation_expression()
        if self.at("->"):
            op = self.advance()
            if not self.spec_mode:
                self.error("implication '->' is only available in annotations", op)
            right = self.parse_expression()
            return BinOp("->", left, right, Pos(op.line, op.col))
        return left

    def parse_relation_expression(self):
        left = self.parse_simple_expression()
        relation_ops = {"=", "#", "<", "<=", ">", ">=", "IN", "IS"}
        if self.peek().kind not in relation_ops:
            return left
        if not self.spec_mode:
            op = self.advance()
            right = self.parse_simple_expression()
            return BinOp(op.kind, left, right, Pos(op.line, op.col))
        comparisons = []
        current_left = left
        while self.peek().kind in relation_ops:
            op = self.advance()
            right = self.parse_simple_expression()
            comparisons.append(
                BinOp(op.kind, current_left, right, Pos(op.line, op.col))
            )
            current_left = right
        result = comparisons[0]
        for comparison in comparisons[1:]:
            result = BinOp("&", result, comparison, result.pos)
        return result

    def parse_simple_expression(self):
        sign = None
        if self.peek().kind in {"+", "-"}:
            sign = self.advance()
        first = self.parse_term()
        if sign is not None and sign.kind == "-":
            first = UnOp("-", first, Pos(sign.line, sign.col))
        while self.peek().kind in {"+", "-", "OR"}:
            op = self.advance()
            right = self.parse_term()
            first = BinOp(op.kind, first, right, Pos(op.line, op.col))
        return first

    def parse_term(self):
        first = self.parse_factor()
        while self.peek().kind in {"*", "/", "DIV", "MOD", "&"}:
            op = self.advance()
            right = self.parse_factor()
            first = BinOp(op.kind, first, right, Pos(op.line, op.col))
        return first

    def parse_factor(self):
        tok = self.peek()
        if self.at("INT"):
            self.advance()
            return IntLit(int(tok.value), Pos(tok.line, tok.col))
        if self.at("TRUE"):
            self.advance()
            return BoolLit(True, Pos(tok.line, tok.col))
        if self.at("FALSE"):
            self.advance()
            return BoolLit(False, Pos(tok.line, tok.col))
        if self.spec_mode and (self.at("FORALL") or self.at("EXISTS")):
            start = self.advance()
            kind = "forall" if start.kind == "FORALL" else "exists"
            vars_ = [str(self.expect_ident().value)]
            while self.accept(","):
                vars_.append(str(self.expect_ident().value))
            self.expect(":")
            domain = self.parse_relation_expression()
            self.expect("->")
            body = self.parse_expression()
            return QuantExpr(
                kind,
                tuple(vars_),
                domain,
                body,
                Pos(start.line, start.col),
            )
        if self.at("IDENT"):
            if self.spec_mode and tok.value == "old":
                self.advance()
                inner = self.parse_old_operand()
                return OldExpr(inner, Pos(tok.line, tok.col))
            if self.spec_mode and tok.value == "result":
                self.advance()
                expr = ResultExpr(Pos(tok.line, tok.col))
                expr = self.parse_selectors(expr)
                return expr
            expr = self.parse_designator()
            if self.at("("):
                args = self.parse_actuals()
                expr = CallExpr(expr, args, expr.pos)
            return self.parse_selectors(expr)
        if self.at("("):
            self.advance()
            expr = self.parse_expression()
            self.expect(")")
            return expr
        if self.at("~"):
            self.advance()
            operand = self.parse_factor()
            return UnOp("~", operand, Pos(tok.line, tok.col))
        if self.at("NIL"):
            self.advance()
            return NilLit(Pos(tok.line, tok.col))
        if self.at("REAL"):
            self.advance()
            return RealLit(str(tok.value), Pos(tok.line, tok.col))
        if self.at("{"):
            self.advance()
            elements: list = []
            if not self.at("}"):
                while True:
                    first = self.parse_expression()
                    last = None
                    if self.accept(".."):
                        last = self.parse_expression()
                    elements.append((first, last))
                    if not self.accept(","):
                        break
            self.expect("}")
            return SetLit(elements, Pos(tok.line, tok.col))
        if self.at("CHAR"):
            self.advance()
            return CharLit(int(tok.value), Pos(tok.line, tok.col))
        if self.at("STRING"):
            self.advance()
            return StrLit(str(tok.value), Pos(tok.line, tok.col))
        self.error(f"expected an expression, found {tok.kind!r}")

    def parse_old_operand(self):
        """Parse the operand of ``old``: a parenthesized expression or a designator."""
        if self.at("("):
            self.advance()
            expr = self.parse_expression()
            self.expect(")")
            return expr
        expr = self.parse_designator()
        if self.at("("):
            args = self.parse_actuals()
            expr = CallExpr(expr, args, expr.pos)
        return self.parse_selectors(expr)

    def parse_selectors(self, expr):
        while True:
            if self.at("."):
                dot = self.advance()
                name = self.expect_ident()
                expr = Field(expr, str(name.value), Pos(dot.line, dot.col))
            elif self.at("["):
                bracket = self.advance()
                index = self.parse_expression()
                expr = Index(expr, index, Pos(bracket.line, bracket.col))
                while self.at(","):  # a[i, j] = a[i][j]
                    self.advance()
                    index = self.parse_expression()
                    expr = Index(expr, index, Pos(bracket.line, bracket.col))
                self.expect("]")
            elif self.at("^"):
                hat = self.advance()
                expr = Deref(expr, Pos(hat.line, hat.col))
            elif self.at("(") and self._at_type_guard():
                paren = self.advance()
                name = self.parse_qualident()
                self.expect(")")
                expr = TypeGuard(expr, str(name.value), Pos(paren.line, paren.col))
            else:
                return expr

    def _at_type_guard(self) -> bool:
        """``( qualident )`` followed by a selector is a type guard: a
        function call cannot be followed by selectors in Oberon-07."""
        k = 1
        if self.peek(k).kind != "IDENT":
            return False
        k += 1
        if self.peek(k).kind == "." and self.peek(k + 1).kind == "IDENT":
            k += 2
        if self.peek(k).kind != ")":
            return False
        return self.peek(k + 1).kind in {".", "[", "^"}

    def parse_designator(self):
        tok = self.parse_qualident()
        expr = Ident(str(tok.value), Pos(tok.line, tok.col))
        return self.parse_selectors(expr)

    def parse_actuals(self) -> list:
        self.expect("(")
        args: list = []
        if not self.at(")"):
            args.append(self.parse_expression())
            while self.accept(","):
                args.append(self.parse_expression())
        self.expect(")")
        return args

    # -- specification expressions ----------------------------------------
    @classmethod
    def parse_spec_signature(cls, text: str, line: int):
        """Parse ``Name(param: Type; ...): ReturnType`` for a helper definition."""
        tokens = lex(text, line_offset=line - 1)
        parser = cls(tokens, spec_mode=True)
        name = str(parser.expect_ident().value)
        params = parser.parse_formals(oberon_params=False) if parser.at("(") else []
        parser.expect(":")
        return_type = parser.parse_type()
        if not parser.at("EOF"):
            tok = parser.peek()
            raise ParseError(
                f"unexpected token {tok.kind!r} in specification signature",
                tok.line,
                tok.col,
            )
        return name, params, return_type

    @classmethod
    def parse_spec_definition(cls, text: str, line: int):
        """Parse ``Name(a, b) = expr`` for a helper definition."""
        tokens = lex(text, line_offset=line - 1)
        parser = cls(tokens, spec_mode=True)
        name = str(parser.expect_ident().value)
        arg_names: list[str] = []
        if parser.accept("("):
            if not parser.at(")"):
                arg_names.append(str(parser.expect_ident().value))
                while parser.accept(","):
                    arg_names.append(str(parser.expect_ident().value))
            parser.expect(")")
        parser.expect("=")
        body = parser.parse_expression()
        if not parser.at("EOF"):
            tok = parser.peek()
            raise ParseError(
                f"unexpected token {tok.kind!r} in specification definition",
                tok.line,
                tok.col,
            )
        return name, arg_names, body

    @classmethod
    def parse_spec_expression(cls, text: str, line: int):
        tokens = lex(text, line_offset=line - 1)
        parser = cls(tokens, spec_mode=True)
        expr = parser.parse_expression()
        if not parser.at("EOF"):
            tok = parser.peek()
            raise ParseError(
                f"unexpected token {tok.kind!r} in annotation expression",
                tok.line,
                tok.col,
            )
        return expr


_LOOP_CLAUSE_RE = re.compile(r"^\s*(decreases|invariant)\s*:\s*(.*)$", re.IGNORECASE)


_LAYER_PROC_RE = re.compile(r"\s*procedure\s+([A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)?)\s*(?:\n|$)")


def _is_module_annotation(block: AnnotationBlock) -> bool:
    return re.match(
        r"\s*(?:(?:module|global)\s+invariant|object\s+invariant\s+[A-Za-z][A-Za-z0-9_]*"
        r"|ghost\s+field\s+[A-Za-z][A-Za-z0-9_]*\.[A-Za-z][A-Za-z0-9_]*)\s*:",
        block.content, re.IGNORECASE,
    ) is not None


def _split_loop_clauses(text: str, tok: Token) -> list[tuple[str, str, int]]:
    clauses: list[list] = []
    for idx, raw in enumerate(text.splitlines()):
        line = tok.line + idx
        if not raw.strip():
            continue
        match = _LOOP_CLAUSE_RE.match(raw)
        if match:
            clauses.append([match.group(1).lower(), match.group(2).strip(), line])
        elif clauses:
            clauses[-1][1] = (clauses[-1][1] + " " + raw.strip()).strip()
        else:
            raise ParseError(
                "loop-head annotation must consist of 'decreases: V' and/or "
                "'invariant: P' clauses",
                line,
                tok.col,
            )
    for keyword, body, line in clauses:
        if not body:
            raise ParseError(f"empty {keyword} clause", line, tok.col)
    return [(k, b, l) for k, b, l in clauses]


def parse_module(source: str) -> Module:
    tokens = lex(source)
    return Parser(tokens).parse_module()


def parse_interface(source: str) -> Module:
    """Parse a stub: a ``DEFINITION`` module, or a ``MODULE`` whose procedure
    bodies and module body are skipped (only declarations, procedure
    headings and their contract annotations are kept)."""
    tokens = lex(source)
    return Parser(tokens, interface=True).parse_module()


def load_annotation_layer(path: str, module_name: str) -> list[AnnotationBlock]:
    """Annotations kept outside a (third-party) source file.

    *path* is a file, or a directory holding ``<Module>.ann``.  The file
    contains ``(*@ module invariant: P *)`` blocks (any other text is
    ignored, ordinary comments included).  The blocks are added to the
    module as if they were written at its declaration level; a missing
    per-module file in a directory means no extra annotations."""
    import os

    from .lexer import lex

    if os.path.isdir(path):
        path = os.path.join(path, f"{module_name}.ann")
        if not os.path.exists(path):
            return []
    with open(path, encoding="utf-8") as fh:
        text = fh.read()
    blocks: list[AnnotationBlock] = []
    for tok in lex(text):
        if tok.kind != "ANNOTATION":
            continue
        block = AnnotationBlock(str(tok.value), tok.line, tok.col)
        match = _LAYER_PROC_RE.match(block.content)
        if match:
            # (*@ procedure Name
            #       requires: P
            #       ensures: Q *)  -- a contract for a third-party procedure.
            head = block.content[: match.end()]
            blocks.append(AnnotationBlock(
                block.content[match.end():], tok.line + head.count("\n"), tok.col, target=match.group(1)
            ))
            continue
        if not _is_module_annotation(block):
            raise ParseError(
                f"{path}: only '(*@ module invariant: P *)', '(*@ global invariant: P *)', "
                "'(*@ object invariant T: P *)', '(*@ ghost field T.f: O links: .. roots: .. *)' and "
                "'(*@ procedure Name requires: P ensures: Q *)' "
                "blocks are allowed in an annotation file",
                tok.line,
                tok.col,
            )
        blocks.append(block)
    return blocks
