MODULE ObvPrinter;
(** Печать AST в исходный текст Oberon-07 (printer.py), байт в байт как
	Python: выражения в полных скобках, обычные комментарии теряются,
	блоки (*@ ... *) печатаются как есть. Ошибки — как у Python:
	old/result вне спецификаций (вид verifier, без позиции) и неподдержанные
	узлы (вид internal, TypeError Python; текст без repr узла). *)

	IMPORT ObvStr, ObvErrors, A := ObvAst;

	TYPE
		Printer = POINTER TO RECORD
			b: ObvStr.Builder;
			err: ObvErrors.Error
		END;

	VAR
		cpDialect*: BOOLEAN;	(** --dialect cp: печатать множества-литералы (контракты CP через --pure) *)

	PROCEDURE (p: Printer) Fail (kind: INTEGER; IN msg: ARRAY OF CHAR), NEW;
	BEGIN
		IF p.err = NIL THEN p.err := ObvErrors.NewS(kind, msg, 0, 0) END
	END Fail;

	PROCEDURE (p: Printer) Ln, NEW;
	BEGIN
		p.b.Char(0AX)
	END Ln;

	PROCEDURE (p: Printer) Expr (e: A.Expr), NEW;
		VAR i: INTEGER;
	BEGIN
		IF p.err # NIL THEN RETURN END;
		WITH e: A.IntLit DO
			IF e.value < 0 THEN p.b.Char("("); p.b.Int(e.value); p.b.Char(")") ELSE p.b.Int(e.value) END
		| e: A.BoolLit DO
			IF e.value THEN p.b.Add("TRUE") ELSE p.b.Add("FALSE") END
		| e: A.CharLit DO
			p.b.Char("0"); p.b.Hex(e.value, FALSE, 1); p.b.Char("X")
		| e: A.StrLit DO
			p.b.Char('"'); p.b.AddStr(e.value); p.b.Char('"')
		| e: A.Ident DO
			p.b.AddStr(e.name)
		| e: A.NilLit DO
			p.b.Add("NIL")
		| e: A.Field DO
			p.Expr(e.base); p.b.Char("."); p.b.AddStr(e.name)
		| e: A.Index DO
			p.Expr(e.base); p.b.Char("["); p.Expr(e.index); p.b.Char("]")
		| e: A.TypeGuard DO
			p.Expr(e.base); p.b.Char("("); p.b.AddStr(e.typeName); p.b.Char(")")
		| e: A.Deref DO
			p.Expr(e.base); p.b.Char("^")
		| e: A.CallExpr DO
			p.Expr(e.callee); p.b.Char("(");
			FOR i := 0 TO e.args.len - 1 DO
				IF i > 0 THEN p.b.Add(", ") END;
				p.Expr(e.args.Get(i)(A.Expr))
			END;
			p.b.Char(")")
		| e: A.BinOp DO
			IF e.op^ = "->" THEN
				p.b.Add("(~("); p.Expr(e.left); p.b.Add(") OR ("); p.Expr(e.right); p.b.Add("))")
			ELSE
				p.b.Char("("); p.Expr(e.left); p.b.Char(" "); p.b.AddStr(e.op); p.b.Char(" "); p.Expr(e.right); p.b.Char(")")
			END
		| e: A.UnOp DO
			IF e.op^ = "$" THEN p.Expr(e.operand); p.b.Char("$")	(* CP s$: постфикс, операнд — обозначение *)
			ELSE p.b.Char("("); p.b.AddStr(e.op); p.b.Char("("); p.Expr(e.operand); p.b.Add("))")
			END
		| e: A.QuantExpr DO
			p.b.Char("(");
			IF e.kind^ = "forall" THEN p.b.Add("FORALL ") ELSE p.b.Add("EXISTS ") END;
			FOR i := 0 TO e.vars.len - 1 DO
				IF i > 0 THEN p.b.Add(", ") END;
				p.b.AddStr(e.vars.Get(i))
			END;
			p.b.Add(": "); p.Expr(e.domain); p.b.Add(" -> "); p.Expr(e.body); p.b.Char(")")
		| e: A.OldExpr DO
			p.Fail(ObvErrors.verifier, "old is only allowed in specification annotations")
		| e: A.ResultExpr DO
			p.Fail(ObvErrors.verifier, "result is only allowed in specification annotations")
		| e: A.SetLit DO
			IF ~cpDialect THEN p.Fail(ObvErrors.internal, "cannot print expression"); RETURN END;
			p.b.Char("{");
			FOR i := 0 TO e.elements.len - 1 DO
				IF i > 0 THEN p.b.Add(", ") END;
				p.Expr(e.elements.Get(i)(A.SetElem).first);
				IF e.elements.Get(i)(A.SetElem).last # NIL THEN p.b.Add(".."); p.Expr(e.elements.Get(i)(A.SetElem).last) END
			END;
			p.b.Char("}")
		ELSE
			p.Fail(ObvErrors.internal, "cannot print expression")
		END
	END Expr;

	PROCEDURE^ (p: Printer) Type (t: A.TypeExpr), NEW;

	PROCEDURE (p: Printer) Params (params: A.List), NEW;
	(* «[VAR ]name: T» через «; » *)
		VAR i: INTEGER; par: A.Param;
	BEGIN
		FOR i := 0 TO params.len - 1 DO
			IF i > 0 THEN p.b.Add("; ") END;
			par := params.Get(i)(A.Param);
			IF par.byVar THEN p.b.Add("VAR ") END;
			p.b.AddStr(par.name); p.b.Add(": "); p.Type(par.type)
		END
	END Params;

	PROCEDURE (p: Printer) Type (t: A.TypeExpr), NEW;
		VAR i: INTEGER; f: A.FieldDecl; open: BOOLEAN;
	BEGIN
		IF p.err # NIL THEN RETURN END;
		WITH t: A.NamedType DO
			p.b.AddStr(t.name)
		| t: A.PointerType DO
			p.b.Add("POINTER TO "); p.Type(t.target)
		| t: A.RecordType DO
			p.b.Add("RECORD");
			IF t.base # NIL THEN p.b.Add(" ("); p.b.AddStr(t.base); p.b.Char(")") END;
			FOR i := 0 TO t.fields.len - 1 DO
				f := t.fields.Get(i)(A.FieldDecl);
				p.Ln; p.b.Add("  "); p.b.AddStr(f.name);
				IF f.exported THEN p.b.Char("*") END;
				p.b.Add(": "); p.Type(f.type);
				IF i < t.fields.len - 1 THEN p.b.Char(";") END	(* FieldListSequence: «;» разделяет *)
			END;
			p.Ln; p.b.Add("END")
		| t: A.ProcType DO
			p.b.Add("PROCEDURE");
			IF (t.params.len > 0) OR (t.returnType # NIL) THEN p.b.Add(" ("); p.Params(t.params); p.b.Char(")") END;
			IF t.returnType # NIL THEN p.b.Add(": "); p.Type(t.returnType) END
		| t: A.ArrayType DO
			open := FALSE;
			FOR i := 0 TO t.lengths.len - 1 DO IF t.lengths.Get(i) = NIL THEN open := TRUE END END;
			IF open THEN p.b.Add("ARRAY OF ")
			ELSE
				p.b.Add("ARRAY ");
				FOR i := 0 TO t.lengths.len - 1 DO
					IF i > 0 THEN p.b.Add(", ") END;
					p.Expr(t.lengths.Get(i)(A.Expr))
				END;
				p.b.Add(" OF ")
			END;
			p.Type(t.elem)
		ELSE
			p.Fail(ObvErrors.internal, "cannot print type expression")
		END
	END Type;

	PROCEDURE (p: Printer) LoopAnnotation (la: A.LoopAnnotation; IN indent: ARRAY OF CHAR), NEW;
		VAR i, n: INTEGER;
	BEGIN
		IF la = NIL THEN RETURN END;
		n := 0;
		IF la.variant # NIL THEN
			p.b.Add(indent); p.b.Add("(*@ decreases: "); p.Expr(la.variant); INC(n)
		END;
		FOR i := 0 TO la.invariants.len - 1 DO
			IF n = 0 THEN p.b.Add(indent); p.b.Add("(*@ ")
			ELSE p.Ln; p.b.Add(indent); p.b.Add("    ")
			END;
			p.b.Add("invariant: "); p.Expr(la.invariants.Get(i)(A.Expr)); INC(n)
		END;
		IF n > 0 THEN p.b.Add(" *)"); p.Ln END
	END LoopAnnotation;

	PROCEDURE^ (p: Printer) Stmt (s: A.Stmt; IN indent: ARRAY OF CHAR), NEW;

	PROCEDURE (p: Printer) Stmts (l: A.List; IN indent: ARRAY OF CHAR), NEW;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO p.Stmt(l.Get(i)(A.Stmt), indent) END
	END Stmts;

	PROCEDURE (p: Printer) Stmt (s: A.Stmt; IN indent: ARRAY OF CHAR), NEW;
		VAR i, j: INTEGER; br: A.IfBranch; cb: A.CaseBranch; lab: A.CaseLabel;
			in2, in4: ARRAY 256 OF CHAR;
	BEGIN
		IF p.err # NIL THEN RETURN END;
		in2 := indent + "  "; in4 := indent + "    ";
		WITH s: A.Assign DO
			p.b.Add(indent); p.Expr(s.target); p.b.Add(" := "); p.Expr(s.value); p.b.Char(";"); p.Ln
		| s: A.CallStmt DO
			p.b.Add(indent); p.Expr(s.callee);
			IF s.args.len > 0 THEN
				p.b.Char("(");
				FOR i := 0 TO s.args.len - 1 DO
					IF i > 0 THEN p.b.Add(", ") END;
					p.Expr(s.args.Get(i)(A.Expr))
				END;
				p.b.Char(")")
			END;
			p.b.Char(";"); p.Ln
		| s: A.Assert DO
			p.b.Add(indent); p.b.Add("ASSERT("); p.Expr(s.cond); p.b.Char(")");
			IF (s.tag # NIL) & (s.tag[0] # 0X) THEN p.b.Add(" (*@ "); p.b.AddStr(s.tag); p.b.Add(" *)") END;
			p.b.Char(";"); p.Ln
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(i)(A.IfBranch);
				p.b.Add(indent);
				IF i = 0 THEN p.b.Add("IF ") ELSE p.b.Add("ELSIF ") END;
				p.Expr(br.cond); p.b.Add(" THEN"); p.Ln;
				p.Stmts(br.body, in2)
			END;
			IF s.elseBody.len > 0 THEN p.b.Add(indent); p.b.Add("ELSE"); p.Ln; p.Stmts(s.elseBody, in2) END;
			p.b.Add(indent); p.b.Add("END;"); p.Ln
		| s: A.While DO
			p.b.Add(indent); p.b.Add("WHILE "); p.Expr(s.cond); p.b.Add(" DO"); p.Ln;
			p.LoopAnnotation(s.loopAnnotation, in2);
			p.Stmts(s.body, in2);
			p.b.Add(indent); p.b.Add("END;"); p.Ln
		| s: A.Case DO
			p.b.Add(indent); p.b.Add("CASE "); p.Expr(s.expr); p.b.Add(" OF"); p.Ln;
			FOR i := 0 TO s.branches.len - 1 DO
				cb := s.branches.Get(i)(A.CaseBranch);
				p.b.Add(in2);
				IF i > 0 THEN p.b.Add("| ") END;
				FOR j := 0 TO cb.labels.len - 1 DO
					IF j > 0 THEN p.b.Add(", ") END;
					lab := cb.labels.Get(j)(A.CaseLabel);
					p.Expr(lab.start);
					IF lab.end # NIL THEN p.b.Add(".."); p.Expr(lab.end) END
				END;
				p.b.Char(":"); p.Ln;
				p.Stmts(cb.body, in4)
			END;
			IF s.hasElse THEN p.b.Add(indent); p.b.Add("ELSE"); p.Ln; p.Stmts(s.elseBody, in2) END;
			p.b.Add(indent); p.b.Add("END;"); p.Ln
		| s: A.For DO
			p.b.Add(indent); p.b.Add("FOR "); p.b.AddStr(s.var.name); p.b.Add(" := "); p.Expr(s.start);
			p.b.Add(" TO "); p.Expr(s.end);
			IF s.step # NIL THEN p.b.Add(" BY "); p.Expr(s.step) END;
			p.b.Add(" DO"); p.Ln;
			p.LoopAnnotation(s.loopAnnotation, in2);
			p.Stmts(s.body, in2);
			p.b.Add(indent); p.b.Add("END;"); p.Ln
		| s: A.Repeat DO
			p.b.Add(indent); p.b.Add("REPEAT"); p.Ln;
			p.LoopAnnotation(s.loopAnnotation, in2);
			p.Stmts(s.body, in2);
			p.b.Add(indent); p.b.Add("UNTIL "); p.Expr(s.cond); p.b.Char(";"); p.Ln
		| s: A.Return DO
			p.Fail(ObvErrors.internal, "RETURN may only appear at the end of a function body")
		ELSE
			p.Fail(ObvErrors.internal, "cannot print statement")
		END
	END Stmt;

	PROCEDURE (p: Printer) Annotations (l: A.List; IN indent: ARRAY OF CHAR), NEW;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			p.b.Add(indent); p.b.Add("(*@"); p.b.AddStr(l.Get(i)(A.Annotation).content); p.b.Add("*)"); p.Ln
		END
	END Annotations;

	PROCEDURE (p: Printer) Decls (consts, types, vars: A.List), NEW;
		VAR i: INTEGER; c: A.ConstDecl; t: A.TypeDecl; v: A.VarDecl;
	BEGIN
		IF consts.len > 0 THEN
			p.b.Add("CONST"); p.Ln;
			FOR i := 0 TO consts.len - 1 DO
				c := consts.Get(i)(A.ConstDecl);
				p.b.Add("  "); p.b.AddStr(c.name); IF c.exported THEN p.b.Char("*") END;
				p.b.Add(" = "); p.Expr(c.expr); p.b.Char(";"); p.Ln
			END
		END;
		IF types.len > 0 THEN
			p.b.Add("TYPE"); p.Ln;
			FOR i := 0 TO types.len - 1 DO
				t := types.Get(i)(A.TypeDecl);
				p.Annotations(t.annotations, "  ");
				p.b.Add("  "); p.b.AddStr(t.name); IF t.exported THEN p.b.Char("*") END;
				p.b.Add(" = "); p.Type(t.type); p.b.Char(";"); p.Ln
			END
		END;
		IF vars.len > 0 THEN
			p.b.Add("VAR"); p.Ln;
			FOR i := 0 TO vars.len - 1 DO
				v := vars.Get(i)(A.VarDecl);
				p.b.Add("  "); p.b.AddStr(v.name); IF v.exported THEN p.b.Char("*") END;
				p.b.Add(": "); p.Type(v.type); p.b.Char(";"); p.Ln
			END
		END
	END Decls;

	PROCEDURE (p: Printer) Proc (pr: A.ProcDecl), NEW;
		VAR body: A.List; ret: A.Return;
	BEGIN
		p.Annotations(pr.annotations, "");
		p.b.Add("PROCEDURE "); p.b.AddStr(pr.name);
		IF pr.exported THEN p.b.Char("*") END;
		IF pr.params.len > 0 THEN p.b.Char("("); p.Params(pr.params); p.b.Char(")") END;
		IF pr.returnType # NIL THEN p.b.Add(": "); p.Type(pr.returnType) END;
		p.b.Char(";"); p.Ln;
		p.Decls(pr.consts, pr.types, pr.vars);
		body := pr.body.Copy(); ret := NIL;
		IF (body.len > 0) & (body.Get(body.len - 1) IS A.Return) THEN ret := body.Pop()(A.Return) END;
		IF body.len > 0 THEN p.b.Add("BEGIN"); p.Ln; p.Stmts(body, "  ") END;
		IF ret # NIL THEN p.b.Add("  RETURN "); p.Expr(ret.value); p.Ln END;
		p.b.Add("END "); p.b.AddStr(pr.name); p.b.Char(";"); p.Ln
	END Proc;

	PROCEDURE New (out: ObvStr.Builder): Printer;
		VAR p: Printer;
	BEGIN
		ASSERT(out # NIL, 20);
		NEW(p); p.b := out; p.err := NIL;
		RETURN p
	END New;

	PROCEDURE ExprToSource* (e: A.Expr; out: ObvStr.Builder; OUT err: ObvErrors.Error);
	(** expr_to_source: дописать в out. *)
		VAR p: Printer;
	BEGIN
		p := New(out); p.Expr(e); err := p.err
	END ExprToSource;

	PROCEDURE TypeToSource* (t: A.TypeExpr; out: ObvStr.Builder; OUT err: ObvErrors.Error);
	(** type_to_source. *)
		VAR p: Printer;
	BEGIN
		p := New(out); p.Type(t); err := p.err
	END TypeToSource;

	PROCEDURE ModuleToSource* (m: A.Module; out: ObvStr.Builder; OUT err: ObvErrors.Error);
	(** module_to_source: дописать в out текст модуля (с LF в конце). При ошибке
		содержимое out не определено. *)
		VAR p: Printer; i: INTEGER;
	BEGIN
		ASSERT(m # NIL, 20);
		p := New(out);
		p.b.Add("MODULE "); p.b.AddStr(m.name); p.b.Char(";"); p.Ln;
		FOR i := 0 TO m.imports.len - 1 DO p.b.Add("IMPORT "); p.b.AddStr(m.imports.Get(i)); p.b.Char(";"); p.Ln END;
		p.Annotations(m.annotations, "");
		p.Decls(m.consts, m.types, m.vars);
		FOR i := 0 TO m.procs.len - 1 DO p.Proc(m.procs.Get(i)(A.ProcDecl)) END;
		p.b.Add("BEGIN"); p.Ln;
		p.Stmts(m.body, "  ");
		p.b.Add("END "); p.b.AddStr(m.name); p.b.Char("."); p.Ln;
		err := p.err
	END ModuleToSource;

END ObvPrinter.
