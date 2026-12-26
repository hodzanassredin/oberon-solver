MODULE ObvO7Parse;
(** Рекурсивный спуск для подмножества Oberon-07 (parser.py), включая
	аннотации (*@ ... *): контракты, теги ASSERT, аннотации головы цикла,
	модульные инварианты, выражения спецификаций и слой аннотаций.
	Исключений нет: первая ошибка запоминается в p.err, после неё Peek
	всегда отдаёт eof, и все циклы разбора завершаются. Тексты сообщений
	повторяют Python посимвольно (repr лексем — ObvStr.Builder.Repr). *)

	IMPORT ObvStr, ObvErrors, A := ObvAst, S := ObvO7Scan, ObvRoles, ObvCpLower, ObvFormal;

	CONST
		(* наборы терминаторов parse_stmt_list *)
		tEnd = 0; tEndReturn = 1; tIf = 2; tCase = 3; tUntil = 4; tWhile = 5;

	VAR
		cpDialect*: BOOLEAN;	(** --dialect cp (M8, ADR 0011): ASSERT(c, n) и режимы IN/OUT формальных параметров *)

	TYPE
		Str = ObvStr.Str;
		Token = S.Token;

		Clause = POINTER TO RECORD	(* предложение аннотации головы цикла *)
			isDecreases: BOOLEAN;
			body: Str;
			line: INTEGER
		END;

		Parser = POINTER TO RECORD
			toks: S.Tokens;
			i: INTEGER;
			spec, interface, isDef: BOOLEAN;
			aliases, mapAlias, mapReal: A.Names;
			leftover: A.List;
			methNames, methTypes, methKinds: A.Names;	(* --dialect cp: методы модуля (имя, тип приёмника) *)
			absHeads: A.List;	(* --dialect cp: заголовки ABSTRACT-методов (ObvCpLower.LinkContracts: спецификация без контракта) *)
			skipProc: BOOLEAN;
			sysAlias: Str;	(* --dialect cp: IMPORT S := SYSTEM — S *)	(* --dialect cp: ABSTRACT или опережающее объявление — не в модуль *)
			err: ObvErrors.Error
		END;

	(* --- лексемы ---------------------------------------------------------- *)

	PROCEDURE NewParser (toks: S.Tokens; spec, interface: BOOLEAN): Parser;
		VAR p: Parser;
	BEGIN
		NEW(p); p.toks := toks; p.i := 0; p.spec := spec; p.interface := interface; p.isDef := FALSE;
		p.aliases := A.NewNames(); p.mapAlias := A.NewNames(); p.mapReal := A.NewNames();
		p.leftover := A.NewList(); p.err := NIL;
		p.methNames := A.NewNames(); p.methTypes := A.NewNames(); p.methKinds := A.NewNames(); p.absHeads := A.NewList(); p.skipProc := FALSE; p.sysAlias := NIL;
		RETURN p
	END NewParser;

	PROCEDURE (p: Parser) Ok (): BOOLEAN, NEW;
	BEGIN
		RETURN p.err = NIL
	END Ok;

	PROCEDURE (p: Parser) Peek (k: INTEGER): Token, NEW;
		VAR j: INTEGER;
	BEGIN
		j := p.i + k;
		IF (p.err # NIL) OR (j >= p.toks.len) THEN j := p.toks.len - 1 END;
		RETURN p.toks.Get(j)
	END Peek;

	PROCEDURE (p: Parser) At (k: INTEGER): BOOLEAN, NEW;
	BEGIN
		RETURN p.Peek(0).kind = k
	END At;

	PROCEDURE (p: Parser) AtIdent (IN v: ARRAY OF CHAR): BOOLEAN, NEW;
		VAR t: Token;
	BEGIN
		t := p.Peek(0);
		RETURN (t.kind = S.ident) & (t.s^ = v)
	END AtIdent;

	PROCEDURE (p: Parser) Advance (): Token, NEW;
		VAR t: Token;
	BEGIN
		t := p.Peek(0);
		IF (t.kind # S.eof) & (p.err = NIL) THEN INC(p.i) END;
		RETURN t
	END Advance;

	PROCEDURE (p: Parser) Skip, NEW;
		VAR t: Token;
	BEGIN
		t := p.Advance()
	END Skip;

	PROCEDURE (p: Parser) Accept (k: INTEGER): BOOLEAN, NEW;
	BEGIN
		IF p.At(k) THEN p.Skip; RETURN TRUE END;
		RETURN FALSE
	END Accept;

	PROCEDURE (p: Parser) Opt (k: INTEGER), NEW;
		VAR b: BOOLEAN;
	BEGIN
		b := p.Accept(k)
	END Opt;

	PROCEDURE (p: Parser) Fail (b: ObvStr.Builder; line, col: INTEGER), NEW;
	BEGIN
		IF p.err = NIL THEN p.err := ObvErrors.New(ObvErrors.parse, b.Done(), line, col) END
	END Fail;

	PROCEDURE (p: Parser) FailS (IN msg: ARRAY OF CHAR; line, col: INTEGER), NEW;
	BEGIN
		IF p.err = NIL THEN p.err := ObvErrors.NewS(ObvErrors.parse, msg, line, col) END
	END FailS;

	PROCEDURE (p: Parser) Error (IN msg: ARRAY OF CHAR), NEW;
		VAR t: Token;
	BEGIN
		t := p.Peek(0); p.FailS(msg, t.line, t.col)
	END Error;

	PROCEDURE (p: Parser) ErrorB (b: ObvStr.Builder), NEW;
		VAR t: Token;
	BEGIN
		t := p.Peek(0); p.Fail(b, t.line, t.col)
	END ErrorB;

	PROCEDURE Found (b: ObvStr.Builder; t: Token);
	(* «found 'KIND' (value)» *)
	BEGIN
		b.Add("found "); S.KindRepr(t.kind, b); b.Add(" ("); S.ValueRepr(t, b); b.Char(")")
	END Found;

	PROCEDURE (p: Parser) Expect (k: INTEGER): Token, NEW;
		VAR t: Token; b: ObvStr.Builder;
	BEGIN
		t := p.Peek(0);
		IF t.kind # k THEN
			b := ObvStr.NewBuilder(); b.Add("expected "); S.KindRepr(k, b); b.Add(", "); Found(b, t);
			p.Fail(b, t.line, t.col);
			RETURN t
		END;
		RETURN p.Advance()
	END Expect;

	PROCEDURE (p: Parser) Need (k: INTEGER), NEW;
		VAR t: Token;
	BEGIN
		t := p.Expect(k)
	END Need;

	PROCEDURE (p: Parser) ExpectIdent (): Token, NEW;
		VAR t: Token; b: ObvStr.Builder;
	BEGIN
		t := p.Peek(0);
		IF t.kind # S.ident THEN
			b := ObvStr.NewBuilder(); b.Add("expected identifier, "); Found(b, t);
			p.Fail(b, t.line, t.col);
			RETURN t
		END;
		RETURN p.Advance()
	END ExpectIdent;

	PROCEDURE (p: Parser) ExpectName (): Token, NEW;
	(* имя после "M." и имя константы заглушки: TRUE/FALSE/NIL тоже (WinApi.TRUE = 1 — константа модуля, ADR 0012 п. 34) *)
		VAR t: Token;
	BEGIN
		t := p.Peek(0);
		IF (t.kind = S.true) OR (t.kind = S.false) OR (t.kind = S.nil) THEN
			t := p.Advance();
			IF t.kind = S.true THEN t.s := ObvStr.New("TRUE") ELSIF t.kind = S.false THEN t.s := ObvStr.New("FALSE")
			ELSE t.s := ObvStr.New("NIL")
			END;
			RETURN t
		END;
		RETURN p.ExpectIdent()
	END ExpectName;

	PROCEDURE KindStr (k: INTEGER): Str;
		VAR s: ARRAY 16 OF CHAR;
	BEGIN
		S.KindName(k, s); RETURN ObvStr.New(s)
	END KindStr;

	(* --- разбор текста аннотаций (регулярные выражения parser.py) --------- *)

	PROCEDURE SkipWs (IN s: ARRAY OF CHAR; VAR i: INTEGER): BOOLEAN;
	(* \s*; TRUE, если пропущен хотя бы один символ *)
		VAR j: INTEGER;
	BEGIN
		j := i; WHILE ObvStr.IsSpace(s[i]) DO INC(i) END;
		RETURN i > j
	END SkipWs;

	PROCEDURE Ws (IN s: ARRAY OF CHAR; VAR i: INTEGER);
	BEGIN
		WHILE ObvStr.IsSpace(s[i]) DO INC(i) END
	END Ws;

	PROCEDURE Word (IN s: ARRAY OF CHAR; VAR i: INTEGER; IN w: ARRAY OF CHAR): BOOLEAN;
	(* w без учёта регистра (w в нижнем регистре); i сдвигается только при успехе *)
		VAR k: INTEGER;
	BEGIN
		k := 0; WHILE (w[k] # 0X) & (ObvStr.Lower(s[i + k]) = w[k]) DO INC(k) END;
		IF w[k] = 0X THEN INC(i, k); RETURN TRUE END;
		RETURN FALSE
	END Word;

	PROCEDURE IsLetterCh (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "a") & (ch <= "z") OR (ch >= "A") & (ch <= "Z")
	END IsLetterCh;

	PROCEDURE Name (IN s: ARRAY OF CHAR; VAR i: INTEGER): BOOLEAN;
	(* [A-Za-z][A-Za-z0-9_]* *)
	BEGIN
		IF ~IsLetterCh(s[i]) THEN RETURN FALSE END;
		INC(i);
		WHILE IsLetterCh(s[i]) OR (s[i] >= "0") & (s[i] <= "9") OR (s[i] = "_") DO INC(i) END;
		RETURN TRUE
	END Name;

	PROCEDURE IsModuleAnnotation* (IN c: ARRAY OF CHAR): BOOLEAN;
	(** _is_module_annotation: \s*((module|global)\s+invariant | object\s+invariant\s+Name
		| (ghost|init)\s+field\s+Name.Name)\s*: без учёта регистра. *)
		VAR i: INTEGER; ok: BOOLEAN;
	BEGIN
		i := 0; Ws(c, i);
		IF Word(c, i, "module") OR Word(c, i, "global") THEN
			ok := SkipWs(c, i) & Word(c, i, "invariant")
		ELSIF Word(c, i, "object") THEN
			ok := SkipWs(c, i) & Word(c, i, "invariant") & SkipWs(c, i) & Name(c, i)
		ELSIF Word(c, i, "packed") THEN	(* packed object invariant T: P (TASK.md 16) *)
			ok := SkipWs(c, i) & Word(c, i, "object") & SkipWs(c, i) & Word(c, i, "invariant") & SkipWs(c, i) & Name(c, i)
		ELSIF Word(c, i, "ownership") THEN ok := TRUE	(* политика владения в заглушке (ObvStubGen, TASK.md 13.10) *)
		ELSIF Word(c, i, "range") THEN	(* диапазон типа / структурный тип с диапазонной компонентой в заглушке (ObvStubGen, TASK.md 13.11) *)
			ok := TRUE; IF c[i] = "-" THEN INC(i); ok := Word(c, i, "struct") OR Word(c, i, "field") END
		ELSIF Word(c, i, "exported") THEN ok := SkipWs(c, i) & (Word(c, i, "invariant") OR Word(c, i, "trusted"))	(* инвариант, видимый клиентам, в заглушке (ObvStubGen, formal-module.md, раздел 18) *)
		ELSIF Word(c, i, "trusted") THEN ok := SkipWs(c, i) & (Word(c, i, "reason") OR Word(c, i, "global") & SkipWs(c, i) & Word(c, i, "invariant"))	(* инвариант модуля на доверии (Formal.ModuleInvTrusted, раздел 18) *)
		ELSIF Word(c, i, "machine") THEN	(* машина состояний и сторона диалога в заглушке (ObvStubGen, TASK.md 16, state-machines.md) *)
			ok := TRUE; IF c[i] = "-" THEN INC(i); ok := Word(c, i, "side") OR Word(c, i, "step") OR Word(c, i, "init") OR Word(c, i, "inv") OR Word(c, i, "state") END
		ELSIF Word(c, i, "method") THEN ok := TRUE	(* вид привязки метода в заглушке (ObvStubGen, ObvStubs.methods) *)
		ELSIF Word(c, i, "ghost") OR Word(c, i, "init") THEN	(* init field T.f: W1, W2 — поле f- пишет лишь инициализация (ObvStubs.initFields) *)
			ok := SkipWs(c, i) & Word(c, i, "field") & SkipWs(c, i) & Name(c, i);
			IF ok THEN ok := c[i] = "."; INC(i); ok := ok & Name(c, i) END
		ELSE ok := FALSE
		END;
		IF ok THEN Ws(c, i); ok := c[i] = ":" END;
		RETURN ok
	END IsModuleAnnotation;

	PROCEDURE Strip (IN s: ARRAY OF CHAR; from, to: INTEGER): Str;
	(* s[from:to].strip() *)
	BEGIN
		WHILE (from < to) & ObvStr.IsSpace(s[from]) DO INC(from) END;
		WHILE (to > from) & ObvStr.IsSpace(s[to - 1]) DO DEC(to) END;
		RETURN ObvStr.Sub(s, from, to - from)
	END Strip;

	(* --- выражения спецификаций (classmethods Parser) ------------------- *)

	PROCEDURE^ (p: Parser) Expression (): A.Expr, NEW;
	PROCEDURE^ (p: Parser) RelationExpression (): A.Expr, NEW;
	PROCEDURE^ (p: Parser) Type (): A.TypeExpr, NEW;
	PROCEDURE^ (p: Parser) Formals (oberonParams: BOOLEAN): A.List, NEW;

	PROCEDURE (p: Parser) Trailing (IN what: ARRAY OF CHAR), NEW;
		VAR t: Token; b: ObvStr.Builder;
	BEGIN
		IF p.Ok() & ~p.At(S.eof) THEN
			t := p.Peek(0);
			b := ObvStr.NewBuilder(); b.Add("unexpected token "); S.KindRepr(t.kind, b); b.Add(" in "); b.Add(what);
			p.Fail(b, t.line, t.col)
		END
	END Trailing;

	PROCEDURE SpecParser (text: Str; line: INTEGER; OUT p: Parser; OUT err: ObvErrors.Error);
		VAR toks: S.Tokens;
	BEGIN
		p := NIL;
		S.Lex(text, line - 1, toks, err);
		IF err = NIL THEN p := NewParser(toks, TRUE, FALSE) END
	END SpecParser;

	PROCEDURE ParseSpecExpression* (text: Str; line: INTEGER; OUT e: A.Expr; OUT err: ObvErrors.Error);
	(** parse_spec_expression: выражение аннотации с номерами строк от line. *)
		VAR p: Parser;
	BEGIN
		e := NIL; SpecParser(text, line, p, err);
		IF err = NIL THEN
			e := p.Expression(); p.Trailing("annotation expression");
			err := p.err; IF err # NIL THEN e := NIL END
		END
	END ParseSpecExpression;

	PROCEDURE ParseSpecSignature* (text: Str; line: INTEGER; OUT name: Str; OUT params: A.List; OUT ret: A.TypeExpr;
		OUT err: ObvErrors.Error);
	(** parse_spec_signature: Name(param: Type; ...): ReturnType. *)
		VAR p: Parser;
	BEGIN
		name := NIL; params := NIL; ret := NIL; SpecParser(text, line, p, err);
		IF err = NIL THEN
			name := p.ExpectIdent().s;
			IF p.At(S.lparen) THEN params := p.Formals(FALSE) ELSE params := A.NewList() END;
			p.Need(S.colon);
			ret := p.Type();
			p.Trailing("specification signature");
			err := p.err
		END
	END ParseSpecSignature;

	PROCEDURE ParseSpecDefinition* (text: Str; line: INTEGER; OUT name: Str; OUT args: A.Names; OUT body: A.Expr;
		OUT err: ObvErrors.Error);
	(** parse_spec_definition: Name(a, b) = expr. *)
		VAR p: Parser;
	BEGIN
		name := NIL; args := A.NewNames(); body := NIL; SpecParser(text, line, p, err);
		IF err = NIL THEN
			name := p.ExpectIdent().s;
			IF p.Accept(S.lparen) THEN
				IF ~p.At(S.rparen) THEN
					args.Add(p.ExpectIdent().s);
					WHILE p.Ok() & p.Accept(S.comma) DO args.Add(p.ExpectIdent().s) END
				END;
				p.Need(S.rparen)
			END;
			p.Need(S.eql);
			body := p.Expression();
			p.Trailing("specification definition");
			err := p.err
		END
	END ParseSpecDefinition;

	PROCEDURE ParseSpecLemma* (text: Str; line: INTEGER; OUT name: Str; OUT params: A.List; OUT body: A.Expr;
		OUT err: ObvErrors.Error);
	(** lemma: Name(param: Type; ...): формула (10.1). *)
		VAR p: Parser;
	BEGIN
		name := NIL; params := NIL; body := NIL; SpecParser(text, line, p, err);
		IF err = NIL THEN
			name := p.ExpectIdent().s;
			IF p.At(S.lparen) THEN params := p.Formals(FALSE) ELSE params := A.NewList() END;
			p.Need(S.colon);
			body := p.Expression();
			p.Trailing("lemma");
			err := p.err
		END
	END ParseSpecLemma;

	(* --- идентификаторы ------------------------------------------------- *)

	PROCEDURE (p: Parser) Qualident (): Token, NEW;
	(* [alias "."] ident: квалифицированное имя — одна лексема alias.ident *)
		VAR t, n, r: Token; b: ObvStr.Builder;
	BEGIN
		t := p.ExpectIdent();
		IF p.Ok() & (p.aliases.Index(t.s^) >= 0) & p.At(S.period) & (p.Peek(1).kind = S.ident) THEN
			p.Skip; n := p.ExpectIdent();
			b := ObvStr.NewBuilder(); b.AddStr(t.s); b.Char("."); b.AddStr(n.s);
			NEW(r); r^ := t^; r.s := b.Done();
			RETURN r
		END;
		RETURN t
	END Qualident;

	PROCEDURE (p: Parser) AnnotationBlock (t: Token): A.Annotation, NEW;
	BEGIN
		RETURN A.NewAnnotation(t.s, t.line, t.col)
	END AnnotationBlock;

	(* --- типы ------------------------------------------------------------- *)

	PROCEDURE (p: Parser) Type (): A.TypeExpr, NEW;
		VAR t, n: Token; named: A.NamedType; pt: A.ProcType; at: A.ArrayType; rt: A.RecordType; ptr: A.PointerType;
			fd: A.FieldDecl; names: A.List; ft: A.TypeExpr; i: INTEGER; b: ObvStr.Builder; union: BOOLEAN;
	BEGIN
		t := p.Peek(0);
		IF cpDialect & p.At(S.ident) & (p.Peek(1).kind = S.record)
			& (p.AtIdent("ABSTRACT") OR p.AtIdent("EXTENSIBLE") OR p.AtIdent("LIMITED")) THEN
			p.Skip; t := p.Peek(0)	(* атрибут записи CP: разбирается и не влияет на проверку *)
		END;
		IF cpDialect & p.At(S.lbrak) THEN	(* системный флаг [untagged] и т. п. *)
			WHILE p.Ok() & ~p.At(S.rbrak) DO p.Skip END; p.Need(S.rbrak); t := p.Peek(0)
		END;
		IF cpDialect & p.At(S.ident) & (p.Peek(1).kind = S.period) & (p.Peek(2).kind = S.ident)
			& ((t.s^ = "SYSTEM") OR (p.sysAlias # NIL) & (t.s^ = p.sysAlias^)) THEN
			(* SYSTEM.ADDRESS, SYSTEM.PTR: тип модуля SYSTEM — имя "SYSTEM.X" *)
			p.Skip; p.Skip; n := p.ExpectIdent(); NEW(named); named.name := ObvStr.New("SYSTEM."); A.SetPos(named, t.line, t.col);
			b := ObvStr.NewBuilder(); b.Add("SYSTEM."); b.AddStr(n.s); named.name := b.Done();
			RETURN named
		ELSIF p.At(S.ident) THEN
			n := p.Qualident(); NEW(named); named.name := n.s; A.SetPos(named, t.line, t.col);
			RETURN named
		ELSIF p.At(S.procedure) THEN
			p.Skip; NEW(pt); A.SetPos(pt, t.line, t.col); pt.params := A.NewList(); pt.returnType := NIL;
			IF cpDialect & p.At(S.lbrak) THEN	(* PROCEDURE [ccall] (…) *)
				WHILE p.Ok() & ~p.At(S.rbrak) DO p.Skip END; p.Need(S.rbrak)
			END;
			IF p.At(S.lparen) THEN pt.params := p.Formals(FALSE) END;
			IF p.Accept(S.colon) THEN pt.returnType := p.Type() END;
			RETURN pt
		ELSIF p.At(S.array) THEN
			p.Skip; NEW(at); A.SetPos(at, t.line, t.col); at.lengths := A.NewList();
			IF cpDialect & p.At(S.lbrak) THEN	(* ARRAY [untagged] … *)
				WHILE p.Ok() & ~p.At(S.rbrak) DO p.Skip END; p.Need(S.rbrak)
			END;
			IF p.At(S.of) THEN at.lengths.Add(NIL)
			ELSE
				at.lengths.Add(p.Expression());
				WHILE p.Ok() & p.Accept(S.comma) DO at.lengths.Add(p.Expression()) END
			END;
			p.Need(S.of);
			at.elem := p.Type();
			RETURN at
		ELSIF p.At(S.record) THEN
			p.Skip; NEW(rt); A.SetPos(rt, t.line, t.col); rt.fields := A.NewList(); rt.base := NIL;
			union := FALSE;
			IF cpDialect & p.At(S.lbrak) THEN	(* RECORD [untagged], [align8], ["{GUID}"] *)
				WHILE p.Ok() & ~p.At(S.rbrak) DO
					IF p.AtIdent("union") THEN union := TRUE END;
					p.Skip
				END;
				p.Need(S.rbrak)
			END;
			IF union & ~p.isDef THEN	(* поля перекрываются в памяти: модель отдельных полей была бы нечестной *)
				p.Error("RECORD [union] is not supported (overlapping fields)"); RETURN rt
			END;
			IF p.Accept(S.lparen) THEN rt.base := p.Qualident().s; p.Need(S.rparen) END;
			WHILE p.Ok() & ~p.At(S.end) DO
				IF p.Accept(S.semicolon) THEN (* дальше *)
				ELSIF ~p.At(S.ident) THEN p.Error("expected record field declaration or END")
				ELSE
					names := A.NewList();
					REPEAT
						n := p.ExpectIdent();
						NEW(fd); fd.name := n.s; A.SetPos(fd, n.line, n.col); fd.exported := p.Accept(S.times);
						fd.readOnly := FALSE; IF cpDialect & ~fd.exported THEN fd.exported := p.Accept(S.minus); fd.readOnly := fd.exported END;
						names.Add(fd)
					UNTIL ~p.Ok() OR ~p.Accept(S.comma);
					p.Need(S.colon);
					ft := p.Type();
					FOR i := 0 TO names.len - 1 DO
						fd := names.Get(i)(A.FieldDecl); fd.type := ft; rt.fields.Add(fd)
					END;
					IF ~p.Accept(S.semicolon) & ~p.At(S.end) THEN p.Error("expected ';' or END after record field") END
				END
			END;
			p.Need(S.end);
			IF union THEN rt.fields := A.NewList() END;	(* заглушка: [union] — запись без полей (п. 34) *)
			RETURN rt
		ELSIF p.At(S.pointer) THEN
			p.Skip;
			IF cpDialect & p.At(S.lbrak) THEN	(* POINTER [untagged] TO *)
				WHILE p.Ok() & ~p.At(S.rbrak) DO p.Skip END; p.Need(S.rbrak)
			END;
			p.Need(S.to); NEW(ptr); A.SetPos(ptr, t.line, t.col);
			ptr.target := p.Type();
			RETURN ptr
		END;
		b := ObvStr.NewBuilder(); b.Add("expected a type, found "); S.KindRepr(t.kind, b);
		p.ErrorB(b);
		RETURN NIL
	END Type;

	PROCEDURE (p: Parser) CheckFormalType (texpr: A.TypeExpr; t: Token), NEW;
	(* Oberon-07 FormalType = {ARRAY OF} qualident *)
		VAR i: INTEGER; b: ObvStr.Builder;
	BEGIN
		WHILE (texpr # NIL) & (texpr IS A.ArrayType) DO
			FOR i := 0 TO texpr(A.ArrayType).lengths.len - 1 DO
				IF texpr(A.ArrayType).lengths.Get(i) # NIL THEN
					b := ObvStr.NewBuilder();
					b.Add("anonymous fixed-size array type in a parameter list is not Oberon-07 ");
					b.Add("(FormalType = {ARRAY OF} qualident); declare a named type, e.g. ");
					b.Add("TYPE Vec = ARRAY 4 OF INTEGER, and use it for the parameter");
					p.Fail(b, t.line, t.col); RETURN
				END
			END;
			texpr := texpr(A.ArrayType).elem
		END;
		IF (texpr # NIL) & ((texpr IS A.RecordType) OR ~cpDialect & ((texpr IS A.PointerType) OR (texpr IS A.ProcType))) THEN
			b := ObvStr.NewBuilder();
			b.Add("anonymous RECORD/POINTER type in a parameter list is not Oberon-07; declare a named type");
			p.Fail(b, t.line, t.col)
		END
	END CheckFormalType;

	PROCEDURE (p: Parser) Formals (oberonParams: BOOLEAN): A.List, NEW;
		VAR params, names: A.List; byVar, inMode: BOOLEAN; t, n: Token; texpr: A.TypeExpr; i: INTEGER; par: A.Param;
	BEGIN
		params := A.NewList();
		p.Need(S.lparen);
		WHILE p.Ok() & ~p.At(S.rparen) DO
			IF ~p.Accept(S.semicolon) THEN
				byVar := p.Accept(S.var); inMode := FALSE;
				IF ~byVar & cpDialect THEN
					(* CP: OUT — параметр по ссылке (как VAR); IN — только для чтения, компилятор CP запрещает
						запись, поэтому для верификатора это параметр-значение (допущение: нет псевдонимов с
						изменяемыми глобальными, ADR 0011) *)
					IF p.Accept(S.in) THEN byVar := FALSE; inMode := TRUE
					ELSIF p.AtIdent("OUT") & ((p.Peek(1).kind = S.ident) OR (p.Peek(1).kind = S.lbrak)) THEN t := p.Advance(); byVar := TRUE
					END
				END;
				IF cpDialect & p.At(S.lbrak) THEN	(* флаг параметра [nil], [iid] *)
					WHILE p.Ok() & ~p.At(S.rbrak) DO p.Skip END; p.Need(S.rbrak)
				END;
				names := A.NewList();
				REPEAT n := p.ExpectIdent(); p.Opt(S.times); names.Add(n) UNTIL ~p.Ok() OR ~p.Accept(S.comma);
				p.Need(S.colon);
				t := p.Peek(0);
				texpr := p.Type();
				IF oberonParams & ~cpDialect THEN p.CheckFormalType(texpr, t) END;	(* CP: ARRAY n OF T в параметре допустим *)
				FOR i := 0 TO names.len - 1 DO
					n := names.Get(i)(Token);
					NEW(par); par.name := n.s; par.type := texpr; par.byVar := byVar; par.inMode := inMode; A.SetPos(par, n.line, n.col);
					params.Add(par)
				END;
				IF ~p.Accept(S.semicolon) & ~p.At(S.rparen) THEN p.Error("expected ';' or ')' after formal parameter") END
			END
		END;
		p.Need(S.rparen);
		RETURN params
	END Formals;

	(* --- выражения ------------------------------------------------------ *)

	PROCEDURE^ (p: Parser) Designator (): A.Expr, NEW;
	PROCEDURE^ (p: Parser) Factor (): A.Expr, NEW;

	PROCEDURE (p: Parser) Actuals (): A.List, NEW;
		VAR args: A.List;
	BEGIN
		args := A.NewList();
		p.Need(S.lparen);
		IF ~p.At(S.rparen) THEN
			args.Add(p.Expression());
			WHILE p.Ok() & p.Accept(S.comma) DO args.Add(p.Expression()) END
		END;
		p.Need(S.rparen);
		RETURN args
	END Actuals;

	PROCEDURE (p: Parser) AtTypeGuard (): BOOLEAN, NEW;
	(* ( qualident ) и затем селектор — охрана типа *)
		VAR k, nk: INTEGER;
	BEGIN
		k := 1;
		IF p.Peek(k).kind # S.ident THEN RETURN FALSE END;
		INC(k);
		IF (p.Peek(k).kind = S.period) & (p.Peek(k + 1).kind = S.ident) THEN
			(* (a.b) — охрана только если a — модуль импорта; иначе это аргумент вызова: F(s.x)^ *)
			IF p.aliases.Index(p.Peek(1).s^) < 0 THEN RETURN FALSE END;
			INC(k, 2)
		END;
		IF p.Peek(k).kind # S.rparen THEN RETURN FALSE END;
		nk := p.Peek(k + 1).kind;
		RETURN (nk = S.period) OR (nk = S.lbrak) OR (nk = S.arrow)
	END AtTypeGuard;

	PROCEDURE (p: Parser) Selectors (e: A.Expr): A.Expr, NEW;
		VAR t, n: Token; f: A.Field; ix: A.Index; d: A.Deref; g: A.TypeGuard;
	BEGIN
		LOOP
			IF ~p.Ok() THEN EXIT END;
			IF p.At(S.period) THEN
				t := p.Advance(); n := p.ExpectName();
				NEW(f); f.base := e; f.name := n.s; A.SetPos(f, t.line, t.col); e := f
			ELSIF p.At(S.lbrak) THEN
				t := p.Advance();
				NEW(ix); ix.base := e; ix.index := p.Expression(); A.SetPos(ix, t.line, t.col); e := ix;
				WHILE p.Ok() & p.At(S.comma) DO	(* a[i, j] = a[i][j] *)
					p.Skip;
					NEW(ix); ix.base := e; ix.index := p.Expression(); A.SetPos(ix, t.line, t.col); e := ix
				END;
				p.Need(S.rbrak)
			ELSIF p.At(S.arrow) THEN
				t := p.Advance(); NEW(d); d.base := e; A.SetPos(d, t.line, t.col); e := d
			ELSIF cpDialect & p.At(S.dollar) THEN	(* s$ — строка до 0X (ObvVc.EvalStrCopy): UnOp "$" *)
				t := p.Advance(); e := A.NewUnOp(ObvStr.New("$"), e, t.line, t.col)
			ELSIF p.At(S.lparen) & p.AtTypeGuard() THEN
				t := p.Advance(); n := p.Qualident(); p.Need(S.rparen);
				NEW(g); g.base := e; g.typeName := n.s; A.SetPos(g, t.line, t.col); e := g
			ELSE EXIT
			END
		END;
		RETURN e
	END Selectors;

	PROCEDURE (p: Parser) Designator (): A.Expr, NEW;
		VAR t: Token;
	BEGIN
		t := p.Qualident();
		IF (p.sysAlias # NIL) & (t.s^ = p.sysAlias^) THEN t.s := ObvStr.New("SYSTEM") END;
		RETURN p.Selectors(A.NewIdent(t.s, t.line, t.col))
	END Designator;

	PROCEDURE (p: Parser) AtResultGuard (): BOOLEAN, NEW;
	(* p.At(lparen) после вызова: ( ident ) или ( alias.ident ) *)
	BEGIN
		IF p.Peek(1).kind # S.ident THEN RETURN FALSE END;
		IF p.Peek(2).kind = S.rparen THEN RETURN TRUE END;
		RETURN (p.Peek(2).kind = S.period) & (p.Peek(3).kind = S.ident) & (p.Peek(4).kind = S.rparen)
			& (p.aliases.Index(p.Peek(1).s^) >= 0)
	END AtResultGuard;

	PROCEDURE (p: Parser) CallOrDesignator (): A.Expr, NEW;
		VAR e: A.Expr; c: A.CallExpr; t, n: Token; g: A.TypeGuard;
	BEGIN
		e := p.Designator();
		IF p.At(S.lparen) THEN
			NEW(c); c.callee := e; c.args := p.Actuals(); A.SetPos(c, e.line, e.col); e := c;
			e := p.Selectors(e);
			WHILE cpDialect & p.Ok() & p.At(S.lparen) DO	(* CP: a.B().C(x) *)
				IF p.AtResultGuard() THEN	(* F(x)(T): охрана типа результата функции, не вызов процедурного значения *)
					t := p.Advance(); n := p.Qualident(); p.Need(S.rparen);
					NEW(g); g.base := e; g.typeName := n.s; A.SetPos(g, t.line, t.col); e := p.Selectors(g)
				ELSE
					NEW(c); c.callee := e; c.args := p.Actuals(); A.SetPos(c, e.line, e.col); e := p.Selectors(c)
				END
			END
		END;
		RETURN p.Selectors(e)
	END CallOrDesignator;

	PROCEDURE (p: Parser) OldOperand (): A.Expr, NEW;
		VAR e: A.Expr;
	BEGIN
		IF p.At(S.lparen) THEN
			p.Skip; e := p.Expression(); p.Need(S.rparen);
			RETURN e
		END;
		RETURN p.CallOrDesignator()
	END OldOperand;

	PROCEDURE (p: Parser) CallThenSelector (): BOOLEAN, NEW;
	(* p.At(lparen): за парными скобками следует селектор . [ ^ или ещё ( *)
		VAR k, depth, kind: INTEGER;
	BEGIN
		k := 0; depth := 0;
		REPEAT
			kind := p.Peek(k).kind;
			IF kind = S.lparen THEN INC(depth) ELSIF kind = S.rparen THEN DEC(depth) ELSIF kind = S.eof THEN RETURN FALSE END;
			INC(k)
		UNTIL depth = 0;
		kind := p.Peek(k).kind;
		RETURN (kind = S.period) OR (kind = S.lbrak) OR (kind = S.arrow) OR (kind = S.lparen)
	END CallThenSelector;

	PROCEDURE (p: Parser) Factor (): A.Expr, NEW;
		VAR t, st: Token; il: A.IntLit; bl: A.BoolLit; q: A.QuantExpr; old: A.OldExpr; res: A.ResultExpr;
			e: A.Expr; nl: A.NilLit; rl: A.RealLit; sl: A.SetLit; se: A.SetElem; cl: A.CharLit; str: A.StrLit;
			b: ObvStr.Builder;
	BEGIN
		t := p.Peek(0);
		IF p.At(S.int) THEN
			p.Skip; NEW(il); il.value := t.ival; A.SetPos(il, t.line, t.col); RETURN il
		ELSIF p.At(S.true) OR p.At(S.false) THEN
			p.Skip; NEW(bl); bl.value := t.kind = S.true; A.SetPos(bl, t.line, t.col); RETURN bl
		ELSIF p.spec & (p.At(S.forall) OR p.At(S.exists)) THEN
			st := p.Advance(); NEW(q); A.SetPos(q, st.line, st.col);
			IF st.kind = S.forall THEN q.kind := ObvStr.New("forall") ELSE q.kind := ObvStr.New("exists") END;
			q.vars := A.NewNames(); q.vars.Add(p.ExpectIdent().s);
			WHILE p.Ok() & p.Accept(S.comma) DO q.vars.Add(p.ExpectIdent().s) END;
			p.Need(S.colon);
			q.domain := p.RelationExpression();
			p.Need(S.implies);
			q.body := p.Expression();
			RETURN q
		ELSIF p.At(S.ident) THEN
			IF p.spec & (t.s^ = "old") THEN
				p.Skip; NEW(old); A.SetPos(old, t.line, t.col); old.inner := p.OldOperand(); RETURN old
			ELSIF p.spec & (t.s^ = "result") THEN
				p.Skip; NEW(res); A.SetPos(res, t.line, t.col); RETURN p.Selectors(res)
			END;
			RETURN p.CallOrDesignator()
		ELSIF p.At(S.lparen) THEN
			p.Skip; e := p.Expression(); p.Need(S.rparen); RETURN e
		ELSIF p.At(S.not) THEN
			p.Skip; e := p.Factor(); RETURN A.NewUnOp(KindStr(S.not), e, t.line, t.col)
		ELSIF p.At(S.nil) THEN
			p.Skip; NEW(nl); A.SetPos(nl, t.line, t.col); RETURN nl
		ELSIF p.At(S.real) THEN
			p.Skip; NEW(rl); rl.text := t.s; A.SetPos(rl, t.line, t.col); RETURN rl
		ELSIF p.At(S.lbrace) THEN
			p.Skip; NEW(sl); sl.elements := A.NewList(); A.SetPos(sl, t.line, t.col);
			IF ~p.At(S.rbrace) THEN
				REPEAT
					NEW(se); se.first := p.Expression(); se.last := NIL;
					IF p.Accept(S.upto) THEN se.last := p.Expression() END;
					sl.elements.Add(se)
				UNTIL ~p.Ok() OR ~p.Accept(S.comma)
			END;
			p.Need(S.rbrace);
			RETURN sl
		ELSIF p.At(S.char) THEN
			p.Skip; NEW(cl); cl.value := SHORT(t.ival); A.SetPos(cl, t.line, t.col); RETURN cl
		ELSIF p.At(S.string) THEN
			p.Skip; NEW(str); str.value := t.s; A.SetPos(str, t.line, t.col); RETURN str
		END;
		b := ObvStr.NewBuilder(); b.Add("expected an expression, found "); S.KindRepr(t.kind, b);
		p.ErrorB(b);
		RETURN NIL
	END Factor;

	PROCEDURE (p: Parser) Term (): A.Expr, NEW;
		VAR e: A.Expr; t: Token; k: INTEGER;
	BEGIN
		e := p.Factor();
		LOOP
			k := p.Peek(0).kind;
			IF ~p.Ok() OR ~((k = S.times) OR (k = S.slash) OR (k = S.div) OR (k = S.mod) OR (k = S.and)) THEN EXIT END;
			t := p.Advance();
			e := A.NewBinOp(KindStr(t.kind), e, p.Factor(), t.line, t.col)
		END;
		RETURN e
	END Term;

	PROCEDURE (p: Parser) SimpleExpression (): A.Expr, NEW;
		VAR e: A.Expr; t, sign: Token; k: INTEGER;
	BEGIN
		sign := NIL; k := p.Peek(0).kind;
		IF (k = S.plus) OR (k = S.minus) THEN sign := p.Advance() END;
		e := p.Term();
		IF (sign # NIL) & (sign.kind = S.minus) THEN e := A.NewUnOp(KindStr(S.minus), e, sign.line, sign.col) END;
		LOOP
			k := p.Peek(0).kind;
			IF ~p.Ok() OR ~((k = S.plus) OR (k = S.minus) OR (k = S.or)) THEN EXIT END;
			t := p.Advance();
			e := A.NewBinOp(KindStr(t.kind), e, p.Term(), t.line, t.col)
		END;
		RETURN e
	END SimpleExpression;

	PROCEDURE IsRelation (k: INTEGER): BOOLEAN;
	BEGIN
		RETURN (k = S.eql) OR (k = S.neq) OR (k = S.lss) OR (k = S.leq) OR (k = S.gtr) OR (k = S.geq)
			OR (k = S.in) OR (k = S.is)
	END IsRelation;

	PROCEDURE (p: Parser) RelationExpression (): A.Expr, NEW;
	(* в спецификациях цепочка a < b <= c = (a < b) & (b <= c) *)
		VAR left, right: A.Expr; result, cmp: A.BinOp; t: Token;
	BEGIN
		left := p.SimpleExpression();
		IF ~IsRelation(p.Peek(0).kind) THEN RETURN left END;
		IF ~p.spec THEN
			t := p.Advance(); right := p.SimpleExpression();
			RETURN A.NewBinOp(KindStr(t.kind), left, right, t.line, t.col)
		END;
		result := NIL;
		WHILE p.Ok() & IsRelation(p.Peek(0).kind) DO
			t := p.Advance(); right := p.SimpleExpression();
			cmp := A.NewBinOp(KindStr(t.kind), left, right, t.line, t.col);
			IF result = NIL THEN result := cmp
			ELSE result := A.NewBinOp(KindStr(S.and), result, cmp, result.line, result.col)
			END;
			left := right
		END;
		RETURN result
	END RelationExpression;

	PROCEDURE (p: Parser) Expression (): A.Expr, NEW;
		VAR left: A.Expr; t: Token;
	BEGIN
		left := p.RelationExpression();
		IF p.Ok() & p.At(S.implies) THEN
			t := p.Advance();
			IF ~p.spec THEN p.FailS("implication '->' is only available in annotations", t.line, t.col) END;
			RETURN A.NewBinOp(KindStr(S.implies), left, p.Expression(), t.line, t.col)
		END;
		RETURN left
	END Expression;

	(* --- аннотации в теле -------------------------------------------- *)

	PROCEDURE (p: Parser) AnnotationError (t: Token), NEW;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		b.Add("annotation (*@ ... *) is not attached to anything here; inside a body ");
		b.Add("annotations are allowed only as an ASSERT role tag 'ASSERT(c) (*@ check *)' ");
		b.Add("or as a loop-head annotation right after 'WHILE c DO' / 'REPEAT' ");
		b.Add("('(*@ decreases: V  invariant: P *)')");
		p.Fail(b, t.line, t.col)
	END AnnotationError;

	PROCEDURE (p: Parser) LoopAnnotationText (t: Token; la: A.LoopAnnotation), NEW;
	(* _split_loop_clauses + разбор: строки текста — предложения decreases:/invariant: *)
		VAR s, raw, tail: Str; n, pos, e, next, line, i: INTEGER; isDec, match: BOOLEAN;
			clauses: A.List; c: Clause; b: ObvStr.Builder; expr: A.Expr; err: ObvErrors.Error;
	BEGIN
		s := t.s; n := ObvStr.Len(s^); pos := 0; line := t.line; clauses := A.NewList(); c := NIL;
		WHILE (pos < n) & p.Ok() DO
			e := pos; WHILE (e < n) & ~ObvStr.IsLineBreak(s[e]) DO INC(e) END;
			next := e + 1; IF (e + 1 < n) & (s[e] = 0DX) & (s[e + 1] = 0AX) THEN next := e + 2 END;
			raw := ObvStr.Sub(s^, pos, e - pos);
			IF ObvStr.Len(Strip(raw^, 0, e - pos)^) > 0 THEN
				(* ^\s*(decreases|invariant)\s*:\s*(.+)$ без учёта регистра, хвост может быть пустым *)
				i := 0; Ws(raw^, i); match := FALSE;
				IF Word(raw^, i, "decreases") THEN isDec := TRUE; match := TRUE
				ELSIF Word(raw^, i, "invariant") THEN isDec := FALSE; match := TRUE
				END;
				IF match THEN Ws(raw^, i); match := raw[i] = ":"; INC(i) END;
				IF match THEN
					NEW(c); c.isDecreases := isDec; c.line := line; c.body := Strip(raw^, i, e - pos); clauses.Add(c)
				ELSIF c # NIL THEN
					b := ObvStr.NewBuilder(); b.AddStr(c.body); b.Char(" "); b.AddStr(Strip(raw^, 0, e - pos));
					tail := b.Done(); c.body := Strip(tail^, 0, ObvStr.Len(tail^))
				ELSE
					b := ObvStr.NewBuilder();
					b.Add("loop-head annotation must consist of 'decreases: V' and/or 'invariant: P' clauses");
					p.Fail(b, line, t.col)
				END
			END;
			pos := next; INC(line)
		END;
		i := 0;
		WHILE (i < clauses.len) & p.Ok() DO
			c := clauses.Get(i)(Clause);
			IF c.body[0] = 0X THEN
				b := ObvStr.NewBuilder(); b.Add("empty ");
				IF c.isDecreases THEN b.Add("decreases") ELSE b.Add("invariant") END;
				b.Add(" clause"); p.Fail(b, c.line, t.col)
			END;
			INC(i)
		END;
		i := 0;
		WHILE (i < clauses.len) & p.Ok() DO
			c := clauses.Get(i)(Clause);
			ParseSpecExpression(c.body, c.line, expr, err);
			IF err # NIL THEN p.err := err
			ELSIF c.isDecreases THEN
				IF la.variant # NIL THEN p.FailS("loop has more than one decreases clause", c.line, t.col)
				ELSE la.variant := expr; la.variantLine := c.line; la.variantCol := t.col
				END
			ELSE la.invariants.Add(expr)
			END;
			INC(i)
		END
	END LoopAnnotationText;

	PROCEDURE (p: Parser) LoopAnnotation (): A.LoopAnnotation, NEW;
		VAR la: A.LoopAnnotation;
	BEGIN
		IF ~p.At(S.annotation) THEN RETURN NIL END;
		NEW(la); la.variant := NIL; la.invariants := A.NewList();
		WHILE p.Ok() & p.At(S.annotation) DO p.LoopAnnotationText(p.Advance(), la) END;
		RETURN la
	END LoopAnnotation;

	(* --- операторы ------------------------------------------------------ *)

	PROCEDURE^ (p: Parser) Statement (): A.Stmt, NEW;

	PROCEDURE IsTerm (set, k: INTEGER): BOOLEAN;
	BEGIN
		CASE set OF
		| tEnd: RETURN k = S.end
		| tEndReturn: RETURN (k = S.end) OR (k = S.return)
		| tIf: RETURN (k = S.elsif) OR (k = S.else) OR (k = S.end)
		| tCase: RETURN (k = S.bar) OR (k = S.else) OR (k = S.end)
		| tUntil: RETURN k = S.until
		| tWhile: RETURN (k = S.elsif) OR (k = S.end)
		END
	END IsTerm;

	PROCEDURE (p: Parser) StmtList (set: INTEGER): A.List, NEW;
		VAR l: A.List; b: ObvStr.Builder;
	BEGIN
		l := A.NewList();
		WHILE p.Ok() & ~IsTerm(set, p.Peek(0).kind) & ~(cpDialect & (set = tEnd) & p.AtIdent("CLOSE")) DO
			IF p.At(S.annotation) THEN p.AnnotationError(p.Peek(0)) END;
			IF p.Accept(S.semicolon) THEN (* пусто *)
			ELSIF p.Ok() THEN
				l.Add(p.Statement());
				IF ~p.Accept(S.semicolon) & ~IsTerm(set, p.Peek(0).kind) & ~(cpDialect & p.At(S.return))
					& ~(cpDialect & (set = tEnd) & p.AtIdent("CLOSE")) THEN
					b := ObvStr.NewBuilder(); b.Add("expected ';' or ");
					CASE set OF
					| tEnd: b.Add("['END']")
					| tEndReturn: b.Add("['END', 'RETURN']")
					| tIf: b.Add("['ELSE', 'ELSIF', 'END']")
					| tCase: b.Add("['ELSE', 'END', '|']")
					| tUntil: b.Add("['UNTIL']")
					| tWhile: b.Add("['ELSIF', 'END']")
					END;
					p.ErrorB(b)
				END
			END
		END;
		RETURN l
	END StmtList;

	PROCEDURE (p: Parser) If (): A.Stmt, NEW;
		VAR s: A.If; t: Token; br: A.IfBranch;
	BEGIN
		t := p.Expect(S.if); NEW(s); A.SetPos(s, t.line, t.col); s.branches := A.NewList();
		NEW(br); br.cond := p.Expression(); p.Need(S.then); br.body := p.StmtList(tIf); s.branches.Add(br);
		WHILE p.Ok() & p.Accept(S.elsif) DO
			NEW(br); br.cond := p.Expression(); p.Need(S.then); br.body := p.StmtList(tIf); s.branches.Add(br)
		END;
		IF p.Accept(S.else) THEN s.elseBody := p.StmtList(tEnd) ELSE s.elseBody := A.NewList() END;
		p.Need(S.end);
		RETURN s
	END If;

	PROCEDURE (p: Parser) While (): A.Stmt, NEW;
	(* Oberon-07: WHILE g1 DO s1 ELSIF g2 DO s2 ... END (цикл Дейкстры) сводится к
		WHILE g1 OR g2 ... DO IF g1 THEN s1 ELSIF g2 THEN s2 ... END END.
		Охраны разбираются повторно из тех же лексем (свежие узлы); охраны Oberon-07 —
		выражения, их повторное вычисление равносильно (вызовы функций в охранах
		проверяет Sema так же, как в любом WHILE). *)
		VAR s: A.While; t: Token; ifs: A.If; br: A.IfBranch; starts: POINTER TO ARRAY OF INTEGER;
			n, i, save: INTEGER; nst: POINTER TO ARRAY OF INTEGER; cond: A.Expr; nb: A.List;
	BEGIN
		t := p.Expect(S.while); NEW(s); A.SetPos(s, t.line, t.col);
		NEW(starts, 4); n := 0;
		starts[0] := p.i; n := 1;
		s.cond := p.Expression(); p.Need(S.do);
		s.loopAnnotation := p.LoopAnnotation();
		s.body := p.StmtList(tWhile);
		IF p.Ok() & p.At(S.elsif) THEN
			NEW(ifs); A.SetPos(ifs, t.line, t.col); ifs.branches := A.NewList(); ifs.elseBody := A.NewList();
			NEW(br); br.body := s.body; ifs.branches.Add(br);
			WHILE p.Ok() & p.Accept(S.elsif) DO
				IF n = LEN(starts^) THEN
					NEW(nst, 2 * n); FOR i := 0 TO n - 1 DO nst[i] := starts[i] END; starts := nst
				END;
				starts[n] := p.i; INC(n);
				NEW(br); cond := p.Expression(); p.Need(S.do); br.body := p.StmtList(tWhile); ifs.branches.Add(br);
				s.cond := A.NewBinOp(KindStr(S.or), s.cond, cond, t.line, t.col)
			END;
			p.Need(S.end);
			IF p.Ok() THEN
				save := p.i;
				FOR i := 0 TO n - 1 DO
					p.i := starts[i]; ifs.branches.Get(i)(A.IfBranch).cond := p.Expression()
				END;
				p.i := save
			END;
			s.body := A.NewList();
			(* блоки Formal в начале первой ветви — голова цикла (Invariant/Decreases), до IF *)
			br := ifs.branches.Get(0)(A.IfBranch);
			IF p.mapAlias # NIL THEN ObvFormal.SetImports(p.mapAlias, p.mapReal) END;
			WHILE (br.body.len > 0) & ObvFormal.IsBlock(br.body.Get(0)) DO
				s.body.Add(br.body.Get(0)); cond := NIL;
				nb := A.NewList(); FOR i := 1 TO br.body.len - 1 DO nb.Add(br.body.Get(i)) END; br.body := nb
			END;
			s.body.Add(ifs)
		ELSE p.Need(S.end)
		END;
		RETURN s
	END While;

	PROCEDURE (p: Parser) Case (): A.Stmt, NEW;
		VAR s: A.Case; t: Token; br: A.CaseBranch; lab: A.CaseLabel; b: ObvStr.Builder;
	BEGIN
		t := p.Expect(S.case); NEW(s); A.SetPos(s, t.line, t.col); s.branches := A.NewList();
		s.expr := p.Expression(); p.Need(S.of);
		WHILE p.Ok() & ~p.At(S.else) & ~p.At(S.end) & ~p.At(S.eof) DO
			WHILE p.Accept(S.bar) DO END;
			IF p.At(S.else) OR p.At(S.end) OR p.At(S.eof) THEN (* выход по условию цикла *)
			ELSE
				NEW(br); br.labels := A.NewList(); A.SetPos(br, t.line, t.col);
				REPEAT
					NEW(lab); lab.start := p.Expression(); lab.end := NIL;
					IF p.Accept(S.upto) THEN lab.end := p.Expression() END;
					br.labels.Add(lab)
				UNTIL ~p.Ok() OR ~p.Accept(S.comma);
				p.Need(S.colon);
				br.body := p.StmtList(tCase);
				s.branches.Add(br)
			END
		END;
		IF cpDialect & p.Accept(S.else) THEN
			s.hasElse := TRUE; s.elseBody := p.StmtList(tEnd); p.Need(S.end);
			RETURN s
		END;
		IF p.At(S.else) THEN
			b := ObvStr.NewBuilder();
			b.Add("CASE with ELSE is not Oberon-07 (OBNC rejects it: CaseStatement = ");
			b.Add("CASE expression OF case {'|' case} END); cover every value with labels, ");
			b.Add("or test the remaining values with an IF around the CASE");
			p.ErrorB(b)
		END;
		s.hasElse := FALSE; s.elseBody := A.NewList();
		p.Need(S.end);
		RETURN s
	END Case;

	PROCEDURE (p: Parser) For (): A.Stmt, NEW;
		VAR s: A.For; t, v: Token; b: ObvStr.Builder;
	BEGIN
		t := p.Expect(S.for); NEW(s); A.SetPos(s, t.line, t.col);
		IF ~p.At(S.ident) THEN p.Error("FOR expects a control variable") END;
		v := p.Advance(); s.var := A.NewIdent(v.s, v.line, v.col);
		p.Need(S.becomes); s.start := p.Expression();
		p.Need(S.to); s.end := p.Expression();
		s.step := NIL;
		IF p.Accept(S.by) THEN s.step := p.Expression() END;
		p.Need(S.do);
		v := p.Peek(0);
		s.loopAnnotation := p.LoopAnnotation();	(* только invariant: — инварианты головы FOR (TASK.md 10.9) *)
		IF p.Ok() & (s.loopAnnotation # NIL) & (s.loopAnnotation.variant # NIL) THEN
			b := ObvStr.NewBuilder();
			b.Add("FOR loops terminate by construction and get their range invariant ");
			b.Add("automatically; a FOR loop-head annotation may contain only 'invariant:' clauses");
			p.Fail(b, v.line, v.col)
		END;
		s.body := p.StmtList(tEnd); p.Need(S.end);
		RETURN s
	END For;

	PROCEDURE (p: Parser) Repeat (): A.Stmt, NEW;
		VAR s: A.Repeat; t: Token;
	BEGIN
		t := p.Expect(S.repeat); NEW(s); A.SetPos(s, t.line, t.col);
		s.loopAnnotation := p.LoopAnnotation();
		s.body := p.StmtList(tUntil); p.Need(S.until);
		s.cond := p.Expression();
		RETURN s
	END Repeat;

	PROCEDURE (p: Parser) Statement (): A.Stmt, NEW;
		VAR t, n: Token; as: A.Assert; old: BOOLEAN; b: ObvStr.Builder; d: A.Expr; asg: A.Assign; cs: A.CallStmt;
			err: ObvErrors.Error; ret: A.Return; k: INTEGER; lp: A.Loop; ex: A.Exit; w: A.With; wb: A.WithBranch;
			ce: A.CallExpr; x: A.Expr; bl: A.BoolLit;
	BEGIN
		IF p.At(S.if) THEN RETURN p.If()
		ELSIF p.At(S.while) THEN RETURN p.While()
		ELSIF p.At(S.case) THEN RETURN p.Case()
		ELSIF p.At(S.for) THEN RETURN p.For()
		ELSIF p.At(S.repeat) THEN RETURN p.Repeat()
		ELSIF cpDialect & p.At(S.return) THEN
			t := p.Advance(); NEW(ret); A.SetPos(ret, t.line, t.col); ret.value := NIL;
			k := p.Peek(0).kind;
			IF ~((k = S.semicolon) OR (k = S.end) OR (k = S.else) OR (k = S.elsif) OR (k = S.bar) OR (k = S.until)) THEN
				ret.value := p.Expression()
			END;
			RETURN ret
		ELSIF cpDialect & p.AtIdent("LOOP") THEN
			t := p.Advance(); NEW(lp); A.SetPos(lp, t.line, t.col); lp.body := p.StmtList(tEnd); p.Need(S.end);
			RETURN lp
		ELSIF cpDialect & p.AtIdent("EXIT") THEN
			t := p.Advance(); NEW(ex); A.SetPos(ex, t.line, t.col);
			RETURN ex
		ELSIF cpDialect & p.At(S.with) THEN
			t := p.Advance(); NEW(w); A.SetPos(w, t.line, t.col); w.branches := A.NewList(); w.elseBody := A.NewList();
			w.hasElse := FALSE;
			REPEAT
				IF p.At(S.bar) THEN p.Skip END;
				NEW(wb); n := p.Qualident(); wb.var := A.NewIdent(n.s, n.line, n.col);	(* и M.v: переменная импорта *)
				p.Need(S.colon); wb.typeName := p.Qualident().s; p.Need(S.do);
				wb.body := p.StmtList(tCase); w.branches.Add(wb)
			UNTIL ~p.Ok() OR ~p.At(S.bar);
			IF p.Accept(S.else) THEN w.hasElse := TRUE; w.elseBody := p.StmtList(tEnd) END;
			p.Need(S.end);
			RETURN w
		ELSIF p.At(S.return) THEN
			b := ObvStr.NewBuilder();
			b.Add("RETURN is only allowed once, at the very end of a function procedure body ");
			b.Add("(Oberon-07: ProcedureBody = ... [BEGIN StatementSequence] [RETURN expression] END); ");
			b.Add("use a result variable instead of an early return");
			p.ErrorB(b); RETURN NIL
		ELSIF p.At(S.with) THEN p.Error("statement 'WITH' is not supported in the prototype"); RETURN NIL
		ELSIF cpDialect & p.AtIdent("HALT") & (p.Peek(1).kind = S.lparen) THEN
			(* HALT(n): трап всегда — проверка ASSERT(FALSE) *)
			t := p.Advance(); p.Need(S.lparen); x := p.Expression(); p.Need(S.rparen);
			NEW(as); A.SetPos(as, t.line, t.col); as.trap := NIL; as.tag := ObvStr.New("check");
			NEW(bl); bl.value := FALSE; A.SetPos(bl, t.line, t.col); as.cond := bl;
			RETURN as
		ELSIF p.AtIdent("ASSERT") THEN
			t := p.Advance(); p.Need(S.lparen);
			NEW(as); A.SetPos(as, t.line, t.col); as.trap := NIL; as.tag := NIL;
			(* CP: в ASSERT нет синтаксиса спецификаций — old, result — обычные имена *)
			old := p.spec; p.spec := ~cpDialect; as.cond := p.Expression(); p.spec := old;
			IF p.Ok() & p.At(S.comma) & cpDialect THEN
				t := p.Advance(); as.trap := p.Expression()
			ELSIF p.Ok() & p.At(S.comma) THEN
				b := ObvStr.NewBuilder();
				b.Add("Oberon-07 ASSERT takes exactly one argument; the trap code is not ");
				b.Add("used for roles: leading ASSERTs of a loop body are loop invariants, ");
				b.Add("other ASSERTs are checks, and a tag 'ASSERT(c) (*@ check *)' / ");
				b.Add("'(*@ loop invariant *)' can state the role explicitly");
				p.ErrorB(b)
			END;
			p.Need(S.rparen);
			IF p.Ok() & p.At(S.annotation) THEN
				t := p.Advance();
				ObvRoles.NormalizeTag(t.s^, t.line, t.col, as.tag, err);
				IF err # NIL THEN p.err := err END
			END;
			RETURN as
		ELSIF p.At(S.ident) THEN
			d := p.Designator();
			WHILE cpDialect & p.Ok() & p.At(S.lparen) & (p.CallThenSelector()) DO
				(* CP: вызов внутри обозначения — a.B().C(x), f(x).g := … (метод на результате) *)
				NEW(ce); ce.callee := d; ce.args := p.Actuals(); A.SetPos(ce, d.line, d.col);
				d := p.Selectors(ce)
			END;
			IF p.Accept(S.becomes) THEN
				NEW(asg); asg.target := d; asg.value := p.Expression(); A.SetPos(asg, d.line, d.col); RETURN asg
			END;
			NEW(cs); cs.callee := d; A.SetPos(cs, d.line, d.col);
			IF p.At(S.lparen) THEN cs.args := p.Actuals() ELSE cs.args := A.NewList() END;
			RETURN cs
		END;
		p.Error("expected a statement");
		RETURN NIL
	END Statement;

	(* --- объявления ------------------------------------------------------ *)

	PROCEDURE (p: Parser) ConstSection (out: A.List), NEW;
		VAR n: Token; c: A.ConstDecl;
	BEGIN
		p.Need(S.const);
		WHILE p.Ok() & (p.At(S.ident) OR p.isDef & (p.At(S.true) OR p.At(S.false) OR p.At(S.nil))) DO
			n := p.ExpectName(); NEW(c); c.name := n.s; A.SetPos(c, n.line, n.col);
			c.exported := p.Accept(S.times);
			p.Need(S.eql); c.expr := p.Expression(); p.Need(S.semicolon);
			out.Add(c)
		END
	END ConstSection;

	PROCEDURE (p: Parser) TypeSection (out: A.List), NEW;
	(* хвостовые аннотации секции — в p.leftover *)
		VAR n: Token; td: A.TypeDecl; pending: A.List;
	BEGIN
		p.Need(S.type); pending := A.NewList();
		WHILE p.Ok() & (p.At(S.ident) OR p.At(S.annotation)) DO
			IF p.At(S.annotation) THEN pending.Add(p.AnnotationBlock(p.Advance()))
			ELSE
				n := p.ExpectIdent(); NEW(td); td.name := n.s; A.SetPos(td, n.line, n.col);
				td.exported := p.Accept(S.times);
				p.Need(S.eql); td.type := p.Type(); p.Need(S.semicolon);
				td.annotations := pending; pending := A.NewList();
				out.Add(td)
			END
		END;
		p.leftover := pending
	END TypeSection;

	PROCEDURE (p: Parser) VarSection (out: A.List), NEW;
		VAR n: Token; names: A.List; v: A.VarDecl; texpr: A.TypeExpr; i: INTEGER;
	BEGIN
		p.Need(S.var);
		WHILE p.Ok() & p.At(S.ident) DO
			names := A.NewList();
			REPEAT
				n := p.ExpectIdent(); NEW(v); v.name := n.s; A.SetPos(v, n.line, n.col);
				v.exported := p.Accept(S.times); v.writable := v.exported & cpDialect;	(* Oberon-07: экспорт переменной — только для чтения *)
				IF cpDialect & ~v.exported THEN v.exported := p.Accept(S.minus) END;	(* CP: экспорт только для чтения *)
				names.Add(v)
			UNTIL ~p.Ok() OR ~p.Accept(S.comma);
			p.Need(S.colon); texpr := p.Type(); p.Need(S.semicolon);
			FOR i := 0 TO names.len - 1 DO v := names.Get(i)(A.VarDecl); v.type := texpr; out.Add(v) END
		END
	END VarSection;

	PROCEDURE (p: Parser) SkipToEndName (name: Str), NEW;
	(* режим интерфейса: пропустить лексемы до END name (не включая) *)
		VAR b: ObvStr.Builder; t: Token;
	BEGIN
		WHILE p.Ok() & ~p.At(S.eof) DO
			t := p.Peek(1);
			IF p.At(S.end) & (t.kind = S.ident) & (t.s^ = name^) THEN RETURN END;
			p.Skip
		END;
		b := ObvStr.NewBuilder(); b.Add("missing 'END "); b.AddStr(name); b.Char("'"); p.ErrorB(b)
	END SkipToEndName;

	PROCEDURE NewReturn (value: A.Expr; t: Token): A.Return;
		VAR r: A.Return;
	BEGIN
		NEW(r); r.value := value; A.SetPos(r, t.line, t.col);
		RETURN r
	END NewReturn;

	PROCEDURE^ (p: Parser) Procedure (pending: A.List): A.ProcDecl, NEW;

	PROCEDURE (p: Parser) CpProcedure (pending: A.List; start: Token): A.ProcDecl, NEW;
	(* --dialect cp: приёмник (метод T_M с приёмником первым параметром), атрибуты NEW/ABSTRACT/EMPTY/
		EXTENSIBLE, опережающее объявление PROCEDURE^, RETURN/LOOP/EXIT/WITH в теле (ObvCpLower) *)
		VAR pr: A.ProcDecl; name, en, rn, attr: Token; b: ObvStr.Builder; recv: A.Param; rbyVar, fwd, abstract: BOOLEAN;
			body, params: A.List; rtype: Str; nt: A.NamedType; msg: Str; line, col: INTEGER; isNew, open: BOOLEAN;
			nl: A.NilLit; code: A.IntLit; asr: A.Assert; isCode: BOOLEAN;
	BEGIN
		recv := NIL; fwd := FALSE; abstract := FALSE; rtype := NIL; attr := NIL; isCode := FALSE;
		IF p.Accept(S.arrow) THEN fwd := TRUE END;
		IF p.At(S.lbrak) THEN
			(* [code] или старое [1]: кодовая процедура — байты машинного кода вместо тела *)
			isCode := cpDialect & ((p.Peek(1).kind = S.ident) & (p.Peek(1).s^ = "code") OR (p.Peek(1).kind = S.int) & (p.Peek(1).ival = 1))
				& (p.Peek(2).kind = S.rbrak);
			WHILE p.Ok() & ~p.At(S.rbrak) DO p.Skip END; p.Need(S.rbrak)
		END;
		IF p.Accept(S.lparen) THEN
			rbyVar := p.Accept(S.var);
			IF ~rbyVar & p.Accept(S.in) THEN rbyVar := TRUE END;	(* VAR/IN — приёмник-запись, иначе указатель *)
			rn := p.ExpectIdent(); p.Need(S.colon);
			en := p.ExpectIdent(); rtype := en.s; p.Need(S.rparen);
			NEW(nt); nt.name := en.s; A.SetPos(nt, en.line, en.col);
			NEW(recv); recv.name := rn.s; recv.type := nt; recv.byVar := rbyVar; A.SetPos(recv, rn.line, rn.col)
		END;
		name := p.ExpectIdent();
		NEW(pr); A.SetPos(pr, start.line, start.col);
		IF recv # NIL THEN
			b := ObvStr.NewBuilder(); b.AddStr(rtype); b.Char("_"); b.AddStr(name.s); pr.name := b.Done()
		ELSE pr.name := name.s
		END;
		pr.exported := p.Accept(S.times) OR p.Accept(S.minus);
		IF p.At(S.lbrak) THEN WHILE p.Ok() & ~p.At(S.rbrak) DO p.Skip END; p.Need(S.rbrak) END;	(* имя ["dll", "символ"] *)
		IF p.At(S.lparen) THEN pr.params := p.Formals(TRUE) ELSE pr.params := A.NewList() END;
		IF recv # NIL THEN params := A.NewList(); params.Add(recv); params.AddAll(pr.params); pr.params := params END;
		pr.returnType := NIL;
		IF p.Accept(S.colon) THEN pr.returnType := p.Type() END;
		isNew := FALSE; open := FALSE;
		WHILE p.Ok() & p.Accept(S.comma) DO
			attr := p.ExpectIdent();
			IF attr.s^ = "ABSTRACT" THEN abstract := TRUE; open := TRUE
			ELSIF (attr.s^ = "EMPTY") OR (attr.s^ = "EXTENSIBLE") THEN open := TRUE
			ELSIF attr.s^ = "NEW" THEN isNew := TRUE
			END
		END;
		IF isCode THEN	(* байты кода: список констант до ';' *)
			WHILE p.Ok() & ~p.At(S.semicolon) & ~p.At(S.eof) DO p.Skip END
		END;
		IF p.isDef THEN p.Opt(S.semicolon) ELSE p.Need(S.semicolon) END;
		pr.annotations := pending.Copy();
		pr.consts := A.NewList(); pr.types := A.NewList(); pr.vars := A.NewList(); pr.body := A.NewList();
		pr.nested := A.NewList(); pr.headingOnly := FALSE; pr.isCode := isCode;
		IF isCode & ~p.isDef THEN pr.headingOnly := TRUE; RETURN pr END;
		IF p.isDef THEN
			WHILE p.Ok() & p.At(S.annotation) DO pr.annotations.Add(p.AnnotationBlock(p.Advance())) END;
			pr.exported := TRUE; pr.headingOnly := TRUE; RETURN pr
		END;
		(* методы для статической привязки (ObvCpLower.ResolveMethods): x.M -> T_M только для единственного
			объявления M в модуле, причём NEW и не EXTENSIBLE/ABSTRACT/EMPTY — метод вводится в T и не
			переопределяется нигде, так что вызов x.M любого получателя с методом M этого модуля — T_M.
			Закрытое переопределение ("final") — только для приёмника самого метода; открытый — никогда. *)
		IF (recv # NIL) & ~fwd THEN
			p.methNames.Add(name.s); p.methTypes.Add(rtype);
			IF open THEN p.methKinds.Add(ObvStr.New("open"))
			ELSIF isNew THEN p.methKinds.Add(ObvStr.New("new"))
			ELSE p.methKinds.Add(ObvStr.New("final"))
			END
		END;
		IF fwd OR abstract OR (attr # NIL) & (attr.s^ = "EMPTY") THEN
			p.skipProc := fwd OR abstract;
			IF abstract & ~fwd & (recv # NIL) THEN p.absHeads.Add(pr) END;
			RETURN pr
		END;
		IF p.interface THEN
			p.SkipToEndName(name.s); p.Need(S.end); en := p.ExpectIdent(); p.Opt(S.semicolon);
			pr.headingOnly := TRUE;
			RETURN pr
		END;
		WHILE p.Ok() & ~p.At(S.begin) & ~p.At(S.end) & ~p.At(S.eof) DO
			IF p.At(S.annotation) THEN pr.annotations.Add(p.AnnotationBlock(p.Advance()))
			ELSIF p.At(S.const) THEN p.ConstSection(pr.consts)
			ELSIF p.At(S.type) THEN p.TypeSection(pr.types); pr.annotations.AddAll(p.leftover)
			ELSIF p.At(S.var) THEN p.VarSection(pr.vars)
			ELSIF p.At(S.procedure) THEN
				pr.nested.Add(p.Procedure(A.NewList()));
				IF p.skipProc THEN p.skipProc := FALSE; IF pr.nested.Pop() = NIL THEN END END
			ELSE
				b := ObvStr.NewBuilder(); b.Add("unexpected token "); S.KindRepr(p.Peek(0).kind, b);
				b.Add(" in procedure declarations"); p.ErrorB(b)
			END
		END;
		body := A.NewList();
		IF p.Accept(S.begin) THEN body := p.StmtList(tEnd) END;
		p.Need(S.end);
		en := p.ExpectIdent();
		IF p.Ok() & (en.s^ # name.s^) THEN
			b := ObvStr.NewBuilder(); b.Add("procedure END name "); b.Repr(en.s^);
			b.Add(" does not match "); b.Repr(name.s^); p.Fail(b, en.line, en.col)
		END;
		p.Opt(S.semicolon);
		IF p.Ok() & (recv # NIL) & ~rbyVar THEN
			(* приёмник-указатель не NIL: вызов x.M с x = NIL трапит в точке вызова (до тела). Предусловие с кодом 20:
				в теле — допущение, у вызывающего T_M(x, ...) — обязательство *)
			NEW(nl); A.SetPos(nl, recv.line, recv.col);
			NEW(code); code.value := 20; A.SetPos(code, recv.line, recv.col);
			NEW(asr); asr.cond := A.NewBinOp(ObvStr.New("#"), A.NewIdent(recv.name, recv.line, recv.col), nl, recv.line, recv.col);
			asr.trap := code; A.SetPos(asr, recv.line, recv.col);
			params := A.NewList(); params.Add(asr); params.AddAll(body); body := params
		END;
		IF p.Ok() THEN	(* внутренний DSL контрактов: блоки IF Formal.check (ObvFormal) *)
			ObvFormal.SetImports(p.mapAlias, p.mapReal); ObvFormal.Proc(pr, body, TRUE);
			IF ObvFormal.err # NIL THEN p.FailS(ObvFormal.err^, ObvFormal.errLine, ObvFormal.errCol) END
		END;
		IF p.Ok() THEN
			ObvCpLower.LowerProc(pr, body, msg, line, col);
			IF msg # NIL THEN p.FailS(msg^, line, col) END
		END;
		RETURN pr
	END CpProcedure;

	PROCEDURE (p: Parser) Procedure (pending: A.List): A.ProcDecl, NEW;
		VAR pr: A.ProcDecl; start, name, rt, en: Token; b: ObvStr.Builder;
	BEGIN
		start := p.Expect(S.procedure);
		IF cpDialect THEN RETURN p.CpProcedure(pending, start) END;
		IF p.At(S.lparen) THEN
			b := ObvStr.NewBuilder();
			b.Add("type-bound procedures (PROCEDURE (r: T) Name) are Oberon-2, not Oberon-07; ");
			b.Add("write an ordinary procedure PROCEDURE Name(VAR r: T) and link it to the type ");
			b.Add("with (*@ invariant: Name *) before the TYPE declaration");
			p.ErrorB(b)
		END;
		name := p.ExpectIdent();
		NEW(pr); pr.name := name.s; A.SetPos(pr, start.line, start.col);
		pr.exported := p.Accept(S.times);
		IF p.At(S.lparen) THEN pr.params := p.Formals(TRUE) ELSE pr.params := A.NewList() END;
		pr.returnType := NIL;
		IF p.Accept(S.colon) THEN pr.returnType := p.Type() END;
		IF p.isDef THEN p.Opt(S.semicolon) ELSE p.Need(S.semicolon) END;
		pr.annotations := pending.Copy();
		pr.consts := A.NewList(); pr.types := A.NewList(); pr.vars := A.NewList(); pr.body := A.NewList();
		pr.nested := A.NewList(); pr.headingOnly := FALSE;
		IF p.isDef OR p.interface THEN
			WHILE p.Ok() & p.At(S.annotation) DO pr.annotations.Add(p.AnnotationBlock(p.Advance())) END
		END;
		IF p.isDef THEN
			pr.exported := TRUE; pr.headingOnly := TRUE;
			RETURN pr
		END;
		IF p.interface THEN
			p.SkipToEndName(name.s); p.Need(S.end); en := p.ExpectIdent(); p.Opt(S.semicolon);
			pr.headingOnly := TRUE;
			RETURN pr
		END;
		WHILE p.Ok() & ~p.At(S.begin) & ~p.At(S.end) & ~p.At(S.return) & ~p.At(S.eof) DO
			IF p.At(S.annotation) THEN pr.annotations.Add(p.AnnotationBlock(p.Advance()))
			ELSIF p.At(S.const) THEN p.ConstSection(pr.consts)
			ELSIF p.At(S.type) THEN p.TypeSection(pr.types); pr.annotations.AddAll(p.leftover)
			ELSIF p.At(S.var) THEN p.VarSection(pr.vars)
			ELSIF p.At(S.procedure) THEN pr.nested.Add(p.Procedure(A.NewList()))
			ELSIF p.At(S.import) THEN p.Error("IMPORT inside a procedure is not supported")
			ELSE
				b := ObvStr.NewBuilder(); b.Add("unexpected token "); S.KindRepr(p.Peek(0).kind, b);
				b.Add(" in procedure declarations"); p.ErrorB(b)
			END
		END;
		IF p.Accept(S.begin) THEN pr.body := p.StmtList(tEndReturn) END;
		IF p.Ok() & p.At(S.return) THEN
			rt := p.Advance();
			IF pr.returnType = NIL THEN
				b := ObvStr.NewBuilder(); b.Add("proper procedure "); b.Repr(name.s^);
				b.Add(" must not contain RETURN (Oberon-07: only function procedures have a single final RETURN)");
				p.Fail(b, rt.line, rt.col)
			ELSE
				pr.body.Add(NewReturn(p.Expression(), rt))
			END
		ELSIF p.Ok() & (pr.returnType # NIL) THEN
			b := ObvStr.NewBuilder(); b.Add("function procedure "); b.Repr(name.s^);
			b.Add(" must end with 'RETURN expression' immediately before END");
			p.ErrorB(b)
		END;
		p.Need(S.end);
		en := p.ExpectIdent();
		IF p.Ok() & (en.s^ # name.s^) THEN
			b := ObvStr.NewBuilder(); b.Add("procedure END name "); b.Repr(en.s^);
			b.Add(" does not match "); b.Repr(name.s^); p.Fail(b, en.line, en.col)
		END;
		p.Opt(S.semicolon);
		IF p.Ok() THEN	(* внутренний DSL контрактов и в o7 (TASK.md 15): блоки IF Formal.check (ObvFormal, examples/formal/Formal.obn) *)
			ObvFormal.SetImports(p.mapAlias, p.mapReal); ObvFormal.Proc(pr, pr.body, TRUE);
			IF ObvFormal.err # NIL THEN p.FailS(ObvFormal.err^, ObvFormal.errLine, ObvFormal.errCol) END
		END;
		RETURN pr
	END Procedure;

	PROCEDURE (p: Parser) Import (imports: A.Names), NEW;
	(* IMPORT [A :=] M, ...; в imports — псевдонимы *)
		VAR first, real: Str;
	BEGIN
		p.Need(S.import);
		REPEAT
			first := p.ExpectIdent().s; real := first;
			IF p.Accept(S.becomes) THEN real := p.ExpectIdent().s END;
			IF cpDialect & (real^ = "SYSTEM") & (first^ # "SYSTEM") THEN p.sysAlias := first; first := real END;
			imports.Add(first);
			IF p.mapAlias.Index(first^) < 0 THEN p.mapAlias.Add(first); p.mapReal.Add(real)
			ELSE p.mapReal.Set(p.mapAlias.Index(first^), real)
			END;
			IF (first^ # "SYSTEM") & (p.aliases.Index(first^) < 0) THEN p.aliases.Add(first) END
		UNTIL ~p.Ok() OR ~p.Accept(S.comma);
		p.Need(S.semicolon)
	END Import;

	PROCEDURE MoveModuleAnnotations (from, to: A.List);
	(* блоки модульного уровня из from переносятся в to *)
		VAR keep: A.List; i: INTEGER; a: A.Annotation;
	BEGIN
		keep := A.NewList();
		FOR i := 0 TO from.len - 1 DO
			a := from.Get(i)(A.Annotation);
			IF IsModuleAnnotation(a.content^) THEN to.Add(a) ELSE keep.Add(a) END
		END;
		from.Clear; from.AddAll(keep)
	END MoveModuleAnnotations;

	PROCEDURE (p: Parser) Module (): A.Module, NEW;
		VAR m: A.Module; start, name, en: Token; pending, section: A.List; i: INTEGER; b: ObvStr.Builder;
			x: ANYPTR; msg: Str; line, col: INTEGER;
	BEGIN
		IF p.AtIdent("DEFINITION") THEN start := p.Advance(); p.isDef := TRUE; p.interface := TRUE
		ELSE start := p.Expect(S.module)
		END;
		name := p.ExpectIdent(); p.Need(S.semicolon);
		NEW(m); m.name := name.s; A.SetPos(m, start.line, start.col);
		ObvFormal.Reset;
		m.imports := A.NewNames(); m.consts := A.NewList(); m.types := A.NewList(); m.vars := A.NewList();
		m.procs := A.NewList(); m.body := A.NewList(); m.annotations := A.NewList();
		pending := A.NewList();
		WHILE p.Ok() & ~p.At(S.begin) & ~p.At(S.end) & ~p.At(S.eof) & ~(cpDialect & p.AtIdent("CLOSE")) DO
			IF p.At(S.annotation) THEN pending.Add(p.AnnotationBlock(p.Advance()))
			ELSIF p.At(S.import) THEN p.Import(m.imports)
			ELSIF p.At(S.const) THEN p.ConstSection(m.consts)
			ELSIF p.At(S.type) THEN
				section := A.NewList(); p.TypeSection(section);
				FOR i := 0 TO section.len - 1 DO
					(* (*@ object invariant T: P *) на объявлении типа — модульного уровня *)
					MoveModuleAnnotations(section.Get(i)(A.TypeDecl).annotations, m.annotations)
				END;
				m.types.AddAll(section); pending.AddAll(p.leftover)
			ELSIF p.At(S.var) THEN p.VarSection(m.vars)
			ELSIF p.At(S.procedure) THEN
				MoveModuleAnnotations(pending, m.annotations);
				m.procs.Add(p.Procedure(pending)); pending := A.NewList();
				IF p.skipProc THEN p.skipProc := FALSE; x := m.procs.Pop() END
			ELSE
				b := ObvStr.NewBuilder(); b.Add("unexpected token "); S.KindRepr(p.Peek(0).kind, b);
				b.Add(" in module declarations"); p.ErrorB(b)
			END
		END;
		MoveModuleAnnotations(pending, m.annotations);
		IF p.interface & p.At(S.begin) THEN p.SkipToEndName(name.s)
		ELSIF p.Accept(S.begin) THEN m.body := p.StmtList(tEnd)
		END;
		IF cpDialect & p.Ok() THEN
			IF p.AtIdent("CLOSE") THEN p.Skip; m.close := p.StmtList(tEnd) END;	(* CLOSE: при выгрузке модуля, не проверяется (ObvModInv видит записи) *)
			ObvCpLower.LowerBody(m.vars, m.body, m.body, msg, line, col);
			IF msg # NIL THEN p.FailS(msg^, line, col) END
		END;
		p.Need(S.end);
		en := p.ExpectIdent();
		IF p.Ok() & (en.s^ # name.s^) THEN
			b := ObvStr.NewBuilder(); b.Add("module END name "); b.Repr(en.s^);
			b.Add(" does not match "); b.Repr(name.s^); p.Fail(b, en.line, en.col)
		END;
		p.Need(S.period);
		IF p.Ok() & ~p.At(S.eof) & ~cpDialect THEN p.Error("unexpected token after module end") END;	(* CP: текст после END M. не читается *)
		m.importAliases := p.mapAlias; m.importReals := p.mapReal; m.isDefinition := p.isDef;
		IF p.Ok() & (cpDialect OR ~p.isDef & (p.mapReal.Index("Formal") >= 0)) THEN	(* o7: только модуль с IMPORT Formal (TASK.md 15) *)
			ObvFormal.Finish(m); IF ObvFormal.err # NIL THEN p.FailS(ObvFormal.err^, ObvFormal.errLine, ObvFormal.errCol) END
		END;
		IF p.Ok() & ~cpDialect & ~p.isDef & (p.mapReal.Index("Formal") < 0) THEN	(* o7-клиент: диапазоны заглушек (13.11) *)
			ObvFormal.O7Client(m); IF ObvFormal.err # NIL THEN p.FailS(ObvFormal.err^, ObvFormal.errLine, ObvFormal.errCol) END
		END;
		IF cpDialect & p.Ok() THEN
			ObvCpLower.LinkContracts(m, p.methNames, p.methTypes, p.methKinds, p.absHeads, msg, line, col);
			IF msg # NIL THEN p.FailS(msg^, line, col) END
		END;
		IF ~cpDialect & p.Ok() THEN ObvCpLower.LowerTypeCase(m) END;	(* o7: CASE по типам -> IF/IS с охраной *)
		IF cpDialect & p.Ok() THEN ObvCpLower.LowerCom(m); ObvCpLower.ResolveMethods(m, p.methNames, p.methTypes, p.methKinds); ObvCpLower.ExpandPredicates(m) END;
		RETURN m
	END Module;

	(* --- вход ------------------------------------------------------------ *)

	PROCEDURE Parse (src: Str; interface: BOOLEAN; OUT m: A.Module; OUT err: ObvErrors.Error);
		VAR toks: S.Tokens; p: Parser;
	BEGIN
		ASSERT(src # NIL, 20);
		m := NIL;
		S.cp := cpDialect;
		S.Lex(src, 0, toks, err);
		IF err = NIL THEN
			p := NewParser(toks, FALSE, interface);
			m := p.Module(); err := p.err;
			IF err # NIL THEN m := NIL END
		END;
		ASSERT((m = NIL) # (err = NIL), 60)
	END Parse;

	PROCEDURE ParseModule* (src: Str; OUT m: A.Module; OUT err: ObvErrors.Error);
	(** parse_module. *)
	BEGIN
		Parse(src, FALSE, m, err)
	END ParseModule;

	PROCEDURE ParseInterface* (src: Str; OUT m: A.Module; OUT err: ObvErrors.Error);
	(** parse_interface: DEFINITION или MODULE без тел процедур и модуля. *)
	BEGIN
		Parse(src, TRUE, m, err)
	END ParseInterface;

	PROCEDURE CaseSensitive (IN c: ARRAY OF CHAR; from: INTEGER; IN w: ARRAY OF CHAR): BOOLEAN;
		VAR k: INTEGER;
	BEGIN
		k := 0; WHILE (w[k] # 0X) & (c[from + k] = w[k]) DO INC(k) END;
		RETURN w[k] = 0X
	END CaseSensitive;

	PROCEDURE LayerProc (IN c: ARRAY OF CHAR; OUT end: INTEGER; OUT target: Str): BOOLEAN;
	(* _LAYER_PROC_RE: \s*procedure\s+(Name(?:\.Name)?)\s*(?:\n|$); end — конец совпадения *)
		VAR i, from, lastNl, n: INTEGER; ok: BOOLEAN;
	BEGIN
		end := 0; target := NIL;
		i := 0; Ws(c, i);
		IF ~CaseSensitive(c, i, "procedure") THEN RETURN FALSE END;
		INC(i, 9);
		IF ~SkipWs(c, i) THEN RETURN FALSE END;
		from := i;
		IF ~Name(c, i) THEN RETURN FALSE END;
		IF (c[i] = ".") & IsLetterCh(c[i + 1]) THEN INC(i); ok := Name(c, i) END;
		target := ObvStr.Sub(c, from, i - from);
		lastNl := -1;
		WHILE ObvStr.IsSpace(c[i]) DO IF c[i] = 0AX THEN lastNl := i END; INC(i) END;
		n := ObvStr.Len(c);
		IF i = n THEN end := n; RETURN TRUE END;	(* \s* до конца, затем $ *)
		IF lastNl >= 0 THEN end := lastNl + 1; RETURN TRUE END;
		RETURN FALSE
	END LayerProc;

	PROCEDURE AnnotationLayer* (text: Str; IN path: ARRAY OF CHAR; OUT blocks: A.List; OUT err: ObvErrors.Error);
	(** load_annotation_layer по тексту файла (выбор файла в каталоге — дело CLI):
		блоки модульного уровня и (*@ procedure Name requires: .. *); прочий текст пропускается. *)
		VAR toks: S.Tokens; i, k, end, nl: INTEGER; t: Token; a: A.Annotation; target: Str; b: ObvStr.Builder;
	BEGIN
		blocks := A.NewList();
		S.Lex(text, 0, toks, err);
		IF err # NIL THEN RETURN END;
		FOR i := 0 TO toks.len - 1 DO
			t := toks.Get(i);
			IF (t.kind = S.annotation) & (err = NIL) THEN
				IF LayerProc(t.s^, end, target) THEN
					nl := 0; FOR k := 0 TO end - 1 DO IF t.s[k] = 0AX THEN INC(nl) END END;
					a := A.NewAnnotation(ObvStr.Sub(t.s^, end, ObvStr.Len(t.s^) - end), t.line + nl, t.col);
					a.target := target; blocks.Add(a)
				ELSIF IsModuleAnnotation(t.s^) THEN blocks.Add(A.NewAnnotation(t.s, t.line, t.col))
				ELSE
					b := ObvStr.NewBuilder(); b.Add(path);
					b.Add(": only '(*@ module invariant: P *)', '(*@ global invariant: P *)', ");
					b.Add("'(*@ object invariant T: P *)', '(*@ ghost field T.f: O links: .. roots: .. *)' and ");
					b.Add("'(*@ procedure Name requires: P ensures: Q *)' blocks are allowed in an annotation file");
					err := ObvErrors.New(ObvErrors.parse, b.Done(), t.line, t.col)
				END
			END
		END
	END AnnotationLayer;

	PROCEDURE LayerPolicy* (m: A.Module; blocks: A.List; IN path: ARRAY OF CHAR; OUT extra, carried: A.List;
		OUT err: ObvErrors.Error);
	(** политика модуля из слоя аннотаций (formal-module.md, раздел 19) — то же, что F.ModuleInv/F.ModuleInvTrusted
		и F.Requires/F.Ensures: для (*@ global invariant: P *) и (*@ trusted global invariant: P *) + (*@ trusted reason: R *)
		конъюнкты P, видимые клиентам, — в extra как (*@ exported invariant: .. *) (их добавляют к аннотациям модуля)
		и в carried (ObvFormal.Carried "exported invariant", причина доверия в params) для ObvStubGen; предложения
		requires/ensures блоков (*@ procedure Name ... *) — в carried ("requires"/"ensures", layer). x* в инварианте,
		trusted без причины и написанные руками exported invariant/trusted — ошибка. *)
		VAR i, j, k: INTEGER; a, nx: A.Annotation; c: Str; e: A.Expr; vis: A.List; bad, reason: Str; trusted: BOOLEAN;
			r: ObvFormal.Carried; b: ObvStr.Builder;

		PROCEDURE Fail (IN msg: ARRAY OF CHAR; x: Str; line, col: INTEGER);
		BEGIN
			b := ObvStr.NewBuilder(); b.Add(path); b.Add(": "); b.Add(msg); IF x # NIL THEN b.AddStr(x) END;
			err := ObvErrors.New(ObvErrors.parse, b.Done(), line, col)
		END Fail;

		PROCEDURE Has (IN s, sub: ARRAY OF CHAR): BOOLEAN;
			VAR i, k: INTEGER;
		BEGIN
			i := 0;
			WHILE s[i] # 0X DO
				k := 0; WHILE (sub[k] # 0X) & (s[i + k] = sub[k]) DO INC(k) END;
				IF sub[k] = 0X THEN RETURN TRUE END;
				INC(i)
			END;
			RETURN FALSE
		END Has;

		PROCEDURE NewCarried (proc: Str; IN kw: ARRAY OF CHAR; line: INTEGER): ObvFormal.Carried;
			VAR r: ObvFormal.Carried;
		BEGIN
			NEW(r); r.proc := proc; r.kw := ObvStr.New(kw); r.ann := A.NewList(); r.exprs := A.NewList();
			r.params := A.NewNames(); r.modes := A.NewNames(); r.line := line; r.layer := TRUE; carried.Add(r); RETURN r
		END NewCarried;

		PROCEDURE Key (IN c: ARRAY OF CHAR; j: INTEGER; OUT kw: INTEGER; OUT after: INTEGER): BOOLEAN;
		(* предложение процедуры с позиции j: 1 requires, 2 ensures, 0 прочее (modifies, decreases, nocallback ...) *)
			VAR q: INTEGER;
		BEGIN
			IF (j > 0) & (IsLetterCh(c[j - 1]) OR (c[j - 1] >= "0") & (c[j - 1] <= "9") OR (c[j - 1] = "_")) THEN RETURN FALSE END;
			q := j; kw := -1;
			IF Word(c, q, "requires") THEN kw := 1 ELSIF Word(c, q, "ensures") THEN kw := 2
			ELSIF Word(c, q, "modifies") OR Word(c, q, "decreases") OR Word(c, q, "nocallback") OR Word(c, q, "returns") THEN kw := 0
			END;
			IF kw < 0 THEN RETURN FALSE END;
			Ws(c, q); IF (c[q] # ":") & (kw # 0) THEN RETURN FALSE END;
			IF c[q] = ":" THEN INC(q) END;
			after := q; RETURN TRUE
		END Key;

		PROCEDURE Clauses (a: A.Annotation);
			VAR c: Str; j, q, kw, after, kw2, after2, n: INTEGER; t: Str; e: A.Expr; r: ObvFormal.Carried; bb: ObvStr.Builder;
		BEGIN
			c := a.content; n := ObvStr.Len(c^); j := 0;
			IF Has(a.target^, ".") THEN RETURN END;	(* методы: контракт только для верификатора модуля *)
			WHILE (j < n) & (err = NIL) DO
				IF Key(c^, j, kw, after) THEN
					q := after; WHILE (q < n) & ~Key(c^, q, kw2, after2) DO INC(q) END;
					IF kw > 0 THEN
						t := Strip(c^, after, q);
						ParseSpecExpression(t, a.line, e, err);
						IF err = NIL THEN
							IF kw = 1 THEN r := NewCarried(a.target, "requires", a.line) ELSE r := NewCarried(a.target, "ensures", a.line) END;
							bb := ObvStr.NewBuilder(); bb.AddStr(r.kw); bb.Add(": "); bb.AddStr(ObvFormal.ExprText(e));
							r.ann.Add(A.NewAnnotation(bb.Done(), a.line, a.col)); r.exprs.Add(e)
						END
					END;
					j := q
				ELSE INC(j)
				END
			END
		END Clauses;

	BEGIN
		extra := A.NewList(); carried := A.NewList(); err := NIL;
		FOR i := 0 TO blocks.len - 1 DO
			IF err # NIL THEN RETURN END;
			a := blocks.Get(i)(A.Annotation); c := a.content;
			IF a.target # NIL THEN Clauses(a)
			ELSE
				j := 0; Ws(c^, j); trusted := FALSE;
				IF Word(c^, j, "exported") THEN
					Fail("'exported invariant' and 'exported trusted' are derived from the global invariant; do not write them in an annotation file", NIL, a.line, a.col)
				ELSIF Word(c^, j, "trusted") & SkipWs(c^, j) & Word(c^, j, "reason") THEN
					k := i - 1; nx := NIL; IF k >= 0 THEN nx := blocks.Get(k)(A.Annotation) END;
					IF (nx = NIL) OR (nx.target # NIL) OR ~Has(nx.content^, "trusted global invariant") THEN
						Fail("'trusted reason: ...' must follow '(*@ trusted global invariant: P *)'", NIL, a.line, a.col)
					END
				ELSE
					j := 0; Ws(c^, j);
					IF Word(c^, j, "trusted") THEN trusted := TRUE; IF ~SkipWs(c^, j) THEN j := -1 END END;
					IF (j >= 0) & Word(c^, j, "global") & SkipWs(c^, j) & Word(c^, j, "invariant") THEN
						Ws(c^, j); IF c[j] = ":" THEN INC(j) END;
						ParseSpecExpression(Strip(c^, j, ObvStr.Len(c^)), a.line, e, err);
						IF err # NIL THEN RETURN END;
						b := ObvStr.NewBuilder(); IF trusted THEN b.Add("trusted ") END;	(* текст как у политики Formal (ClauseText) *)
						b.Add("global invariant: "); b.AddStr(ObvFormal.ExprText(e)); a.content := b.Done();
						reason := NIL;
						IF trusted THEN
							IF i + 1 < blocks.len THEN nx := blocks.Get(i + 1)(A.Annotation) ELSE nx := NIL END;
							k := 0;
							IF (nx # NIL) & (nx.target = NIL) THEN
								Ws(nx.content^, k);
								IF Word(nx.content^, k, "trusted") & SkipWs(nx.content^, k) & Word(nx.content^, k, "reason") THEN
									Ws(nx.content^, k); IF nx.content[k] = ":" THEN INC(k) END;
									reason := Strip(nx.content^, k, ObvStr.Len(nx.content^))
								END
							END;
							IF (reason = NIL) OR (reason^ = "") THEN
								Fail("'trusted global invariant' needs a reason: the next block must be '(*@ trusted reason: ... *)'", NIL, a.line, a.col);
								RETURN
							END
						END;
						vis := A.NewList(); bad := ObvFormal.LayerInvariant(m, e, vis);
						IF bad # NIL THEN
							b := ObvStr.NewBuilder(); b.AddStr(bad);
							b.Add(" is exported writable (x*): other modules may break the invariant; export it read-only (x-)");
							Fail("global invariant: ", b.Done(), a.line, a.col); RETURN
						END;
						FOR k := 0 TO vis.len - 1 DO
							b := ObvStr.NewBuilder(); b.Add("exported invariant: "); b.AddStr(ObvFormal.ExprText(vis.Get(k)(A.Expr)));
							extra.Add(A.NewAnnotation(b.Done(), a.line, a.col));
							r := NewCarried(ObvStr.New(""), "exported invariant", a.line); r.exprs.Add(vis.Get(k));
							r.ann.Add(A.NewAnnotation(ObvFormal.ExprText(vis.Get(k)(A.Expr)), a.line, a.col));
							IF reason # NIL THEN r.params.Add(reason) END
						END
					END
				END
			END
		END
	END LayerPolicy;

	PROCEDURE SpecExprHook (text: Str; line: INTEGER): A.Expr;
	(* для ObvFormal: выражения машин заглушек ((*@ machine-step: ... *), TASK.md 16.4) *)
		VAR e: A.Expr; err: ObvErrors.Error;
	BEGIN
		ParseSpecExpression(text, line, e, err); IF err # NIL THEN e := NIL END;
		RETURN e
	END SpecExprHook;

BEGIN
	ObvFormal.specExpr := SpecExprHook
END ObvO7Parse.
