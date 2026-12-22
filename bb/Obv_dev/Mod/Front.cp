MODULE Obv_devFront;
(** Тесты фронтенда M2: ObvStr, ObvO7Scan, ObvRoles, ObvO7Parse, ObvPrinter.
	Сверка с Python на всех примерах — tests/test_bb.py (эталоны
	tests/golden/print); здесь — отдельные свойства на коротких текстах. *)

	IMPORT UnitAssert, ObvStr, ObvErrors, ObvBuf, A := ObvAst, S := ObvO7Scan, ObvRoles, P := ObvO7Parse,
		ObvPrinter, ObvCli;

	CONST lf = 0AX;

	PROCEDURE Str (IN s: ARRAY OF CHAR): ObvStr.Str;
	BEGIN
		RETURN ObvStr.New(s)
	END Str;

	PROCEDURE ErrText (e: ObvErrors.Error; OUT s: ARRAY OF CHAR);
		VAR b: ObvStr.Builder;
	BEGIN
		IF e = NIL THEN s := "" ELSE b := ObvStr.NewBuilder(); ObvErrors.Format(e, b); s := b.Done()^$ END
	END ErrText;

	PROCEDURE Print (IN src: ARRAY OF CHAR; OUT s: ARRAY OF CHAR);
		VAR b: ObvStr.Builder; st: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); st := ObvCli.PrintSource(Str(src), b); s := b.Done()^$
	END Print;

	PROCEDURE TestRepr*;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Repr("it's"); b.Char(" "); b.Repr("a'" + '"b'); b.Char(" "); b.Repr("x" + lf + 9X + "\");
		UnitAssert.EqualStr('"it' + "'s" + '"' + " 'a\'" + '"b' + "' 'x\n\t\\'", b.Done()^, "repr как в Python")
	END TestRepr;

	PROCEDURE TestDecodeUtf8*;
		VAR raw: ObvBuf.Buffer; s: ObvStr.Str;
	BEGIN
		raw := ObvBuf.New(); raw.AddString("Лемма"); raw.AddChar(0DX); raw.AddChar(0AX); raw.AddChar(0DX); raw.AddShort("x");
		s := ObvStr.Decode(raw, TRUE);
		UnitAssert.EqualStr("Лемма" + lf + lf + "x", s, "UTF-8 и универсальные переводы строк")
	END TestDecodeUtf8;

	PROCEDURE TestScanTokens*;
		VAR t: S.Tokens; e: ObvErrors.Error; tok: S.Token;
	BEGIN
		S.Lex(Str("x:=0FFH (* c (* n *) *) 41X 1.5D-3 (*@ ens *) a..b"), 0, t, e);
		UnitAssert.True(e = NIL, "без ошибок");
		UnitAssert.EqualInt(10, t.len, "лексемы + EOF");
		tok := t.Get(1); UnitAssert.EqualInt(S.becomes, tok.kind, ":=");
		tok := t.Get(2); UnitAssert.True((tok.kind = S.int) & (tok.ival = 255), "0FFH");
		tok := t.Get(3); UnitAssert.True((tok.kind = S.char) & (tok.ival = 41H), "41X");
		tok := t.Get(4); UnitAssert.True((tok.kind = S.real) & (tok.s^ = "1.5E-3"), "REAL: D -> E");
		tok := t.Get(5); UnitAssert.True((tok.kind = S.annotation) & (tok.s^ = " ens ") & (tok.col = 36), "аннотация");
		tok := t.Get(7); UnitAssert.EqualInt(S.upto, tok.kind, "..");
		tok := t.Get(9); UnitAssert.EqualInt(S.eof, tok.kind, "EOF")
	END TestScanTokens;

	PROCEDURE TestScanErrors*;
		VAR t: S.Tokens; e: ObvErrors.Error; s: ARRAY 256 OF CHAR;
	BEGIN
		S.Lex(Str("a" + lf + "  100X"), 0, t, e); ErrText(e, s);
		UnitAssert.EqualStr("2:3: error: character literal '100X' is out of range 0X..0FFX", s, "100X");
		UnitAssert.True(t = NIL, "нет лексем при ошибке");
		S.Lex(Str("(* x"), 4, t, e); ErrText(e, s);
		UnitAssert.EqualStr("5:1: error: unterminated comment", s, "смещение строк");
		UnitAssert.EqualInt(ObvErrors.lexer, e.kind, "вид lexer")
	END TestScanErrors;

	PROCEDURE TestNormalizeTag*;
		VAR tag: ObvStr.Str; e: ObvErrors.Error; s: ARRAY 256 OF CHAR;
	BEGIN
		ObvRoles.NormalizeTag("  Loop   Invariant ", 1, 1, tag, e);
		UnitAssert.EqualStr("loop invariant", tag^, "схлопывание и регистр");
		ObvRoles.NormalizeTag("requires #2", 1, 1, tag, e); UnitAssert.EqualStr("requires #2", tag^, "requires #2");
		ObvRoles.NormalizeTag("ensures# 12", 1, 1, tag, e); UnitAssert.EqualStr("ensures #12", tag^, "ensures# 12");
		ObvRoles.NormalizeTag("ensures", 1, 1, tag, e); UnitAssert.EqualStr("ensures", tag^, "ensures");
		ObvRoles.NormalizeTag("precondition", 1, 1, tag, e); UnitAssert.True((tag = NIL) & (e # NIL), "неизвестный тег");
		ObvRoles.NormalizeTag("check #1", 3, 4, tag, e); ErrText(e, s);
		UnitAssert.EqualStr("3:4: error: tag 'check' takes no number", s, "check без номера");
		UnitAssert.EqualInt(ObvRoles.postcondition, ObvRoles.TagRole("ensures #2"), "TagRole")
	END TestNormalizeTag;

	PROCEDURE TestParseShape*;
		VAR m: A.Module; e: ObvErrors.Error; pr: A.ProcDecl; w: A.While; asg: A.Assign; bin: A.BinOp; as: A.Assert;
	BEGIN
		P.ParseModule(Str(
			"MODULE M; IMPORT O := Out, SYSTEM;" + lf +
			"PROCEDURE P*(n: INTEGER; VAR i: INTEGER);" + lf +
			"BEGIN i := 0;" + lf +
			"  WHILE i < n DO (*@ decreases: n - i" + lf + "invariant: 0 <= i <= n *)" + lf +
			"    i := i + 1; ASSERT(i > 0) (*@ check *)" + lf +
			"  END" + lf +
			"END P;" + lf + "END M."), m, e);
		UnitAssert.True(e = NIL, "разобран");
		UnitAssert.EqualInt(2, m.imports.len, "импорты");
		UnitAssert.EqualStr("Out", m.importReals.Get(0)^, "import_map O -> Out");
		pr := m.procs.Get(0)(A.ProcDecl);
		UnitAssert.True(pr.exported & (pr.params.len = 2) & pr.params.Get(1)(A.Param).byVar, "заголовок");
		w := pr.body.Get(1)(A.While);
		UnitAssert.NotNil(w.loopAnnotation, "аннотация цикла");
		UnitAssert.True(w.loopAnnotation.variant IS A.BinOp, "decreases");
		UnitAssert.EqualInt(4, w.loopAnnotation.variantLine, "строка decreases");
		UnitAssert.EqualInt(1, w.loopAnnotation.invariants.len, "invariant");
		bin := w.loopAnnotation.invariants.Get(0)(A.BinOp);
		UnitAssert.EqualStr("&", bin.op^, "цепочка сравнений -> &");
		UnitAssert.EqualInt(5, bin.line, "строка invariant");
		asg := w.body.Get(0)(A.Assign);
		UnitAssert.EqualInt(6, asg.line, "позиция присваивания");
		as := w.body.Get(1)(A.Assert);
		UnitAssert.EqualStr("check", as.tag^, "тег ASSERT")
	END TestParseShape;

	PROCEDURE TestModuleAnnotations*;
		VAR m: A.Module; e: ObvErrors.Error;
	BEGIN
		P.ParseModule(Str(
			"MODULE M;" + lf +
			"TYPE (*@ object invariant R: r.x >= 0 *) (*@ invariant: Inv *) R = RECORD x: INTEGER END;" + lf +
			"(*@ module invariant: TRUE *)" + lf +
			"(*@ requires: TRUE *)" + lf +
			"PROCEDURE Q; END Q;" + lf + "END M."), m, e);
		UnitAssert.True(e = NIL, "разобран");
		UnitAssert.EqualInt(2, m.annotations.len, "модульные блоки");
		UnitAssert.EqualInt(1, m.types.Get(0)(A.TypeDecl).annotations.len, "на типе остался invariant");
		UnitAssert.EqualInt(1, m.procs.Get(0)(A.ProcDecl).annotations.len, "контракт процедуры");
		UnitAssert.True(P.IsModuleAnnotation(" Ghost  Field T.f: O"), "ghost field");
		UnitAssert.True(~P.IsModuleAnnotation("object invariant: P"), "object invariant без имени")
	END TestModuleAnnotations;

	PROCEDURE TestParseErrors*;
		VAR m: A.Module; e: ObvErrors.Error; s: ARRAY 512 OF CHAR;
	BEGIN
		P.ParseModule(Str("MODULE M;" + lf + "VAR x: INTEGER" + lf + "BEGIN END M."), m, e); ErrText(e, s);
		UnitAssert.EqualStr("3:1: error: expected ';', found 'BEGIN' ('BEGIN')", s, "expect");
		UnitAssert.True(m = NIL, "нет модуля при ошибке");
		P.ParseModule(Str("MODULE M; BEGIN IF TRUE THEN x := 1 y := 2 END END M."), m, e); ErrText(e, s);
		UnitAssert.EqualStr("1:37: error: expected ';' or ['ELSE', 'ELSIF', 'END']", s, "терминаторы");
		P.ParseModule(Str("MODULE M; PROCEDURE F(): INTEGER; BEGIN END F; END M."), m, e); ErrText(e, s);
		UnitAssert.EqualStr("1:41: error: function procedure 'F' must end with 'RETURN expression' immediately before END", s, "RETURN")
	END TestParseErrors;

	PROCEDURE TestSpecParsers*;
		VAR e: ObvErrors.Error; x: A.Expr; name: ObvStr.Str; params: A.List; ret: A.TypeExpr; args: A.Names;
			b: ObvStr.Builder; s: ARRAY 256 OF CHAR;
	BEGIN
		P.ParseSpecExpression(Str("FORALL k: 0 <= k < n -> old(a[k]) = result"), 7, x, e);
		UnitAssert.True((e = NIL) & (x IS A.QuantExpr) & (x.line = 7), "квантор");
		P.ParseSpecSignature(Str("Sum(a: ARRAY OF INTEGER; n: INTEGER): INTEGER"), 1, name, params, ret, e);
		UnitAssert.True((e = NIL) & (name^ = "Sum") & (params.len = 2) & (ret IS A.NamedType), "сигнатура");
		P.ParseSpecDefinition(Str("Sum(a, n) = n + 1"), 1, name, args, x, e);
		UnitAssert.True((e = NIL) & (args.len = 2) & (x IS A.BinOp), "определение");
		P.ParseSpecExpression(Str("a b"), 3, x, e); ErrText(e, s);
		UnitAssert.EqualStr("3:3: error: unexpected token 'IDENT' in annotation expression", s, "хвост");
		b := ObvStr.NewBuilder();
		P.ParseSpecExpression(Str("p -> q"), 1, x, e); ObvPrinter.ExprToSource(x, b, e);
		UnitAssert.EqualStr("(~(p) OR (q))", b.Done()^, "печать импликации")
	END TestSpecParsers;

	PROCEDURE TestAnnotationLayer*;
		VAR l: A.List; e: ObvErrors.Error; a: A.Annotation; s: ARRAY 512 OF CHAR;
	BEGIN
		P.AnnotationLayer(Str(
			"(* any text *)" + lf + "(*@ module invariant: n >= 0 *)" + lf +
			"(*@ procedure Out.Int" + lf + "  requires: TRUE *)"), "lay.ann", l, e);
		UnitAssert.True(e = NIL, "слой разобран");
		UnitAssert.EqualInt(2, l.len, "два блока");
		a := l.Get(1)(A.Annotation);
		UnitAssert.EqualStr("Out.Int", a.target^, "target");
		UnitAssert.EqualStr("  requires: TRUE ", a.content^, "текст после заголовка");
		UnitAssert.EqualInt(4, a.line, "строка сдвинута");
		P.AnnotationLayer(Str("(*@ requires: TRUE *)"), "lay.ann", l, e); ErrText(e, s);
		UnitAssert.True(e # NIL, "чужой блок запрещён");
		s[24] := 0X; UnitAssert.EqualStr("1:1: error: lay.ann: onl", s, "сообщение с путём")
	END TestAnnotationLayer;

	PROCEDURE TestInterface*;
		VAR m: A.Module; e: ObvErrors.Error; pr: A.ProcDecl;
	BEGIN
		P.ParseInterface(Str("DEFINITION D;" + lf + "PROCEDURE P(x: INTEGER)" + lf + "(*@ requires: x > 0 *)" + lf + "END D."), m, e);
		UnitAssert.True((e = NIL) & m.isDefinition, "DEFINITION");
		pr := m.procs.Get(0)(A.ProcDecl);
		UnitAssert.True(pr.exported & pr.headingOnly & (pr.annotations.len = 1), "заголовок с контрактом");
		P.ParseInterface(Str("MODULE E; IMPORT Out; PROCEDURE Q*(VAR x: INTEGER); (*@ ensures: x = 0 *) VAR y: INTEGER;"
			+ " BEGIN x := 0; Out.Int(x, 0) END Q; BEGIN Q(z) END E."), m, e);
		UnitAssert.True((e = NIL) & ~m.isDefinition & (m.body.len = 0), "тело модуля пропущено");
		pr := m.procs.Get(0)(A.ProcDecl);
		UnitAssert.True(pr.headingOnly & (pr.body.len = 0) & (pr.annotations.len = 1), "тело процедуры пропущено")
	END TestInterface;

	PROCEDURE TestPrintRoundTrip*;
		VAR once, twice: ARRAY 4096 OF CHAR;
	BEGIN
		Print("MODULE M; TYPE R = RECORD a, b*: INTEGER; p: POINTER TO R END; F = PROCEDURE (x: INTEGER): BOOLEAN;"
			+ " VAR v: ARRAY 3, 4 OF CHAR;"
			+ " PROCEDURE P(VAR r: R; s: ARRAY OF CHAR): INTEGER; VAR i: INTEGER;"
			+ " BEGIN CASE i OF 0, 2..3: i := -i | 4: REPEAT DEC(i) UNTIL i < 0 END;"
			+ " FOR i := 0 TO 9 BY 2 DO r.p^.a := ORD(s[i]) END; v[1, 2] := 41X"
			+ " RETURN i END P; BEGIN END M.", once);
		Print(once, twice);
		UnitAssert.EqualStr(once, twice, "печать устойчива к повторному разбору");
		UnitAssert.True(once[0] = "M", "напечатан модуль, а не ошибка")
	END TestPrintRoundTrip;

	PROCEDURE TestPrintErrors*;
		VAR s: ARRAY 256 OF CHAR;
	BEGIN
		Print("MODULE M; BEGIN ASSERT(old(x) = x) END M.", s);
		UnitAssert.EqualStr("error: old is only allowed in specification annotations" + lf, s, "old в коде");
		Print("MODULE M; BEGIN s := {1} END M.", s);
		UnitAssert.EqualStr("error: cannot print expression" + lf, s, "SET не печатается")
	END TestPrintErrors;

END Obv_devFront.
