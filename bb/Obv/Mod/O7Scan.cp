MODULE ObvO7Scan;
(** Лексер подмножества Oberon-07 (lexer.py). Комментарии пропускаются,
	кроме (*@ ... *): они дают лексему annotation с текстом между «(*@» и «*)».
	Lex разбирает весь текст сразу, как lex() Python; первая ошибка — в err. *)

	IMPORT ObvStr, ObvErrors;

	CONST
		(* виды лексем; имена — как Token.kind Python, см. KindName *)
		eof* = 0; ident* = 1; int* = 2; real* = 3; char* = 4; string* = 5; annotation* = 6;
		firstKw = 10;
		array* = 10; begin* = 11; by* = 12; case* = 13; const* = 14; div* = 15; do* = 16;
		else* = 17; elsif* = 18; end* = 19; exists* = 20; false* = 21; forall* = 22; for* = 23;
		if* = 24; import* = 25; in* = 26; is* = 27; mod* = 28; module* = 29; nil* = 30; of* = 31;
		or* = 32; pointer* = 33; procedure* = 34; record* = 35; repeat* = 36; return* = 37;
		then* = 38; to* = 39; true* = 40; type* = 41; until* = 42; var* = 43; while* = 44; with* = 45;
		lastKw = 45;
		becomes* = 50; leq* = 51; geq* = 52; implies* = 53; upto* = 54;	(* := <= >= -> .. *)
		firstOne = 55;
		plus* = 55; minus* = 56; times* = 57; slash* = 58; eql* = 59; neq* = 60; lss* = 61; gtr* = 62;
		lparen* = 63; rparen* = 64; lbrak* = 65; rbrak* = 66; comma* = 67; semicolon* = 68;
		colon* = 69; period* = 70; arrow* = 71; and* = 72; bar* = 73; not* = 74; lbrace* = 75; rbrace* = 76;
		dollar* = 77;	(** только --dialect cp: s$ *)
		nKinds* = 78;
		nOne = 22;

	TYPE
		Token* = POINTER TO RECORD
			kind*: INTEGER;
			s*: ObvStr.Str;	(** текст: имя, ключевое слово, знак, строка, аннотация, REAL; у eof — "" *)
			ival*: LONGINT;	(** значение int и char *)
			line*, col*: INTEGER
		END;

		Tokens* = POINTER TO RECORD
			len-: INTEGER;
			a: POINTER TO ARRAY OF Token
		END;

		Lexer = RECORD
			src: ObvStr.Str;
			n, i, line, col: INTEGER;
			err: ObvErrors.Error
		END;

	VAR
		cp*: BOOLEAN;	(** Component Pascal: строки '...', $, шестнадцатеричные литералы с суффиксом L *)
		names: ARRAY nKinds OF ARRAY 12 OF CHAR;
		oneChars: ARRAY nOne + 1 OF CHAR;	(* однознаковые лексемы firstOne.. по порядку *)

	PROCEDURE KindName* (k: INTEGER; OUT s: ARRAY OF CHAR);
	BEGIN
		ASSERT((k >= 0) & (k < nKinds), 20);
		s := names[k]$
	END KindName;

	PROCEDURE (t: Tokens) Get* (i: INTEGER): Token, NEW;
	BEGIN
		ASSERT((i >= 0) & (i < t.len), 20);
		RETURN t.a[i]
	END Get;

	PROCEDURE (t: Tokens) Add (tok: Token), NEW;
		VAR na: POINTER TO ARRAY OF Token; i: INTEGER;
	BEGIN
		IF t.len = LEN(t.a^) THEN
			NEW(na, 2 * t.len);
			FOR i := 0 TO t.len - 1 DO na[i] := t.a[i] END;
			t.a := na
		END;
		t.a[t.len] := tok; INC(t.len)
	END Add;

	PROCEDURE ValueRepr* (t: Token; b: ObvStr.Builder);
	(** repr(token.value) Python. *)
	BEGIN
		IF (t.kind = int) OR (t.kind = char) THEN b.Int(t.ival) ELSE b.Repr(t.s^) END
	END ValueRepr;

	PROCEDURE KindRepr* (k: INTEGER; b: ObvStr.Builder);
	BEGIN
		b.Repr(names[k])
	END KindRepr;

	(* символы *)

	PROCEDURE IsLetter (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "a") & (ch <= "z") OR (ch >= "A") & (ch <= "Z") OR (ch = "_")
	END IsLetter;

	PROCEDURE IsDigit (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "0") & (ch <= "9")
	END IsDigit;

	PROCEDURE IsAlnum (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN IsLetter(ch) OR IsDigit(ch)
	END IsAlnum;

	PROCEDURE IsHex (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN IsDigit(ch) OR (ch >= "a") & (ch <= "f") OR (ch >= "A") & (ch <= "F")
	END IsHex;

	PROCEDURE HexVal (ch: CHAR): INTEGER;
	BEGIN
		IF IsDigit(ch) THEN RETURN ORD(ch) - ORD("0")
		ELSIF ch >= "a" THEN RETURN ORD(ch) - ORD("a") + 10
		ELSE RETURN ORD(ch) - ORD("A") + 10
		END
	END HexVal;

	PROCEDURE (VAR L: Lexer) Peek (k: INTEGER): CHAR, NEW;
	BEGIN
		IF L.i + k < L.n THEN RETURN L.src[L.i + k] ELSE RETURN 0X END
	END Peek;

	PROCEDURE (VAR L: Lexer) Starts (a, b: CHAR): BOOLEAN, NEW;
	BEGIN
		RETURN (L.i + 1 < L.n) & (L.src[L.i] = a) & (L.src[L.i + 1] = b)
	END Starts;

	PROCEDURE (VAR L: Lexer) Advance (): CHAR, NEW;
		VAR ch: CHAR;
	BEGIN
		ch := L.src[L.i]; INC(L.i);
		IF ch = 0AX THEN INC(L.line); L.col := 1 ELSE INC(L.col) END;
		RETURN ch
	END Advance;

	PROCEDURE (VAR L: Lexer) Skip (k: INTEGER), NEW;
		VAR ch: CHAR;
	BEGIN
		WHILE k > 0 DO ch := L.Advance(); DEC(k) END
	END Skip;

	PROCEDURE (VAR L: Lexer) Fail (b: ObvStr.Builder; line, col: INTEGER), NEW;
	BEGIN
		IF L.err = NIL THEN L.err := ObvErrors.New(ObvErrors.lexer, b.Done(), line, col) END
	END Fail;

	PROCEDURE (VAR L: Lexer) FailS (IN msg: ARRAY OF CHAR; line, col: INTEGER), NEW;
	BEGIN
		IF L.err = NIL THEN L.err := ObvErrors.NewS(ObvErrors.lexer, msg, line, col) END
	END FailS;

	PROCEDURE NewTok (kind: INTEGER; s: ObvStr.Str; line, col: INTEGER): Token;
		VAR t: Token;
	BEGIN
		NEW(t); t.kind := kind; t.s := s; t.ival := 0; t.line := line; t.col := col;
		RETURN t
	END NewTok;

	PROCEDURE (VAR L: Lexer) SkipComment, NEW;
		VAR line, col, depth: INTEGER;
	BEGIN
		line := L.line; col := L.col;
		L.Skip(2); depth := 1;
		WHILE (depth > 0) & (L.err = NIL) DO
			IF L.i >= L.n THEN L.FailS("unterminated comment", line, col)
			ELSIF L.Starts("(", "*") THEN INC(depth); L.Skip(2)
			ELSIF L.Starts("*", ")") THEN DEC(depth); L.Skip(2)
			ELSE L.Skip(1)
			END
		END
	END SkipComment;

	PROCEDURE (VAR L: Lexer) Annotation (): Token, NEW;
		VAR line, col, from: INTEGER;
	BEGIN
		line := L.line; col := L.col;
		L.Skip(3); from := L.i;
		LOOP
			IF L.i >= L.n THEN L.FailS("unterminated annotation comment", line, col); RETURN NIL END;
			IF L.Starts("*", ")") THEN EXIT END;
			L.Skip(1)
		END;
		L.Skip(2);
		RETURN NewTok(annotation, ObvStr.Sub(L.src^, from, L.i - 2 - from), line, col)
	END Annotation;

	PROCEDURE (VAR L: Lexer) Number (): Token, NEW;
		VAR line, col, from, n, k, nd: INTEGER; b: ObvStr.Builder; word: ObvStr.Str; allDigits, ok: BOOLEAN;
			v: LONGINT; last: CHAR; t: Token;
	BEGIN
		line := L.line; col := L.col; from := L.i;
		IF cp THEN
			(* DevCPS: цифры и A..F, затем одна буква-суффикс (H, X, L); 16THEN — число 16 и THEN *)
			WHILE (L.i < L.n) & (IsDigit(L.Peek(0)) OR (L.Peek(0) >= "A") & (L.Peek(0) <= "F")) DO L.Skip(1) END;
			IF (L.i < L.n) & ((L.Peek(0) = "H") OR (L.Peek(0) = "X") OR (L.Peek(0) = "L")) THEN L.Skip(1) END
		ELSE
			WHILE (L.i < L.n) & IsAlnum(L.Peek(0)) DO L.Skip(1) END
		END;
		n := L.i - from; word := ObvStr.Sub(L.src^, from, n);
		allDigits := TRUE; k := 0;
		WHILE k < n DO IF ~IsDigit(word[k]) THEN allDigits := FALSE END; INC(k) END;
		IF (L.Peek(0) = ".") & (L.Peek(1) # ".") & allDigits THEN
			(* REAL: digits "." {digit} [("E" | "D") ["+" | "-"] digits] *)
			b := ObvStr.NewBuilder(); b.AddStr(word); b.Char(L.Advance());
			WHILE (L.i < L.n) & IsDigit(L.Peek(0)) DO b.Char(L.Advance()) END;
			IF ((L.Peek(0) = "E") OR (L.Peek(0) = "D"))
				& (IsDigit(L.Peek(1)) OR ((L.Peek(1) = "+") OR (L.Peek(1) = "-")) & IsDigit(L.Peek(2))) THEN
				b.Char("E"); L.Skip(1);
				IF (L.Peek(0) = "+") OR (L.Peek(0) = "-") THEN b.Char(L.Advance()) END;
				WHILE (L.i < L.n) & IsDigit(L.Peek(0)) DO b.Char(L.Advance()) END
			END;
			RETURN NewTok(real, b.Done(), line, col)
		END;
		last := word[n - 1];
		b := ObvStr.NewBuilder();
		IF cp & ((last = "H") OR (last = "L")) & IsDigit(word[0]) THEN
			(* DevCPS: H — не более 8 значащих цифр, 32-битное дополнение до двух (8F1BBCDCH < 0);
				L — не более 16, 64-битное (0FFFFFFFFFFFFFFFFL = -1) *)
			ok := n > 1; v := 0; k := 0; nd := 0;
			WHILE k < n - 1 DO
				IF ~IsHex(word[k]) THEN ok := FALSE
				ELSIF ok & ((nd > 0) OR (word[k] # "0")) THEN
					INC(nd);
					IF (last = "H") & (nd > 8) OR (nd > 16) THEN
						b.Add("integer literal "); b.Repr(word^); b.Add(" is too large");
						L.Fail(b, line, col); RETURN NIL
					END;
					v := v * 16 + HexVal(word[k])	(* LONGINT переносится без трапа, как в DevCPS *)
				END;
				INC(k)
			END;
			IF ~ok THEN b.Add("invalid hexadecimal literal "); b.Repr(word^); L.Fail(b, line, col); RETURN NIL END;
			IF (last = "H") & (v > 7FFFFFFFH) THEN v := v - 100000000L END
		ELSIF (last = "X") OR (last = "H") OR (last = "h") OR cp & (last = "L") & IsDigit(word[0]) THEN
			ok := n > 1; v := 0; k := 0;
			WHILE k < n - 1 DO
				IF ~IsHex(word[k]) THEN ok := FALSE
				ELSIF ok THEN
					IF v > (MAX(LONGINT) - 15) DIV 16 THEN
						b.Add("integer literal "); b.Repr(word^); b.Add(" is too large");
						L.Fail(b, line, col); RETURN NIL
					END;
					v := v * 16 + HexVal(word[k])
				END;
				INC(k)
			END;
			IF last = "X" THEN
				IF ~ok THEN b.Add("invalid character literal "); b.Repr(word^); L.Fail(b, line, col); RETURN NIL END;
				IF (v > 255) & ~cp OR (v > 65535) THEN
					b.Add("character literal "); b.Repr(word^);
					IF cp THEN b.Add(" is out of range 0X..0FFFFX") ELSE b.Add(" is out of range 0X..0FFX") END;
					L.Fail(b, line, col); RETURN NIL
				END;
				t := NewTok(char, word, line, col); t.ival := v; RETURN t
			END;
			IF ~ok THEN b.Add("invalid hexadecimal literal "); b.Repr(word^); L.Fail(b, line, col); RETURN NIL END
		ELSIF allDigits THEN
			v := 0; k := 0;
			WHILE k < n DO
				IF v > (MAX(LONGINT) - (ORD(word[k]) - ORD("0"))) DIV 10 THEN	(* MAX(LONGINT) = 9223372036854775807 — допустим *)
					b.Add("integer literal "); b.Repr(word^); b.Add(" is too large");
					L.Fail(b, line, col); RETURN NIL
				END;
				v := v * 10 + ORD(word[k]) - ORD("0"); INC(k)
			END
		ELSE
			b.Add("invalid numeric literal "); b.Repr(word^); L.Fail(b, line, col); RETURN NIL
		END;
		t := NewTok(int, word, line, col); t.ival := v;
		RETURN t
	END Number;

	PROCEDURE Keyword (IN w: ARRAY OF CHAR): INTEGER;
		VAR k: INTEGER;
	BEGIN
		k := firstKw; WHILE (k <= lastKw) & (names[k] # w) DO INC(k) END;
		IF k > lastKw THEN k := ident END;
		RETURN k
	END Keyword;

	PROCEDURE (VAR L: Lexer) Identifier (): Token, NEW;
		VAR line, col, from: INTEGER; word: ObvStr.Str;
	BEGIN
		line := L.line; col := L.col; from := L.i;
		WHILE (L.i < L.n) & IsAlnum(L.Peek(0)) DO L.Skip(1) END;
		word := ObvStr.Sub(L.src^, from, L.i - from);
		RETURN NewTok(Keyword(word^), word, line, col)
	END Identifier;

	PROCEDURE (VAR L: Lexer) String (): Token, NEW;
		VAR line, col, from: INTEGER; q: CHAR;
	BEGIN
		line := L.line; col := L.col; q := L.Peek(0);
		L.Skip(1); from := L.i;
		WHILE (L.i < L.n) & (L.Peek(0) # q) DO
			IF L.Advance() = 0AX THEN L.FailS("unterminated string literal", line, col); RETURN NIL END
		END;
		IF L.i >= L.n THEN L.FailS("unterminated string literal", line, col); RETURN NIL END;
		L.Skip(1);
		RETURN NewTok(string, ObvStr.Sub(L.src^, from, L.i - 1 - from), line, col)
	END String;

	PROCEDURE Lex* (src: ObvStr.Str; lineOffset: INTEGER; OUT toks: Tokens; OUT err: ObvErrors.Error);
	(** Лексемы src (до 0X), в конце — eof. При ошибке toks = NIL. *)
		VAR L: Lexer; ch: CHAR; k, line, col: INTEGER; b: ObvStr.Builder; t: Token; cs: ARRAY 2 OF CHAR;
	BEGIN
		ASSERT(src # NIL, 20);
		L.src := src; L.n := ObvStr.Len(src^); L.i := 0; L.line := 1 + lineOffset; L.col := 1; L.err := NIL;
		NEW(toks); NEW(toks.a, 64); toks.len := 0;
		WHILE (L.i < L.n) & (L.err = NIL) DO
			ch := L.Peek(0); t := NIL;
			IF ObvStr.IsSpace(ch) THEN L.Skip(1)
			ELSIF L.Starts("(", "*") & (L.Peek(2) = "@") THEN t := L.Annotation()
			ELSIF L.Starts("(", "*") THEN L.SkipComment
			ELSIF IsLetter(ch) THEN t := L.Identifier()
			ELSIF IsDigit(ch) THEN t := L.Number()
			ELSIF (ch = '"') OR cp & (ch = "'") THEN t := L.String()
			ELSIF cp & (ch = "$") THEN t := NewTok(dollar, ObvStr.New("$"), L.line, L.col); L.Skip(1)
			ELSE
				line := L.line; col := L.col;
				IF L.Starts(":", "=") THEN k := becomes
				ELSIF L.Starts("<", "=") THEN k := leq
				ELSIF L.Starts(">", "=") THEN k := geq
				ELSIF L.Starts("-", ">") THEN k := implies
				ELSIF L.Starts(".", ".") THEN k := upto
				ELSE
					k := 0; WHILE (k < nOne) & (oneChars[k] # ch) DO INC(k) END;
					IF k < nOne THEN k := firstOne + k ELSE k := -1 END
				END;
				IF k < 0 THEN
					b := ObvStr.NewBuilder(); cs[0] := ch; cs[1] := 0X;
					b.Add("unexpected character "); b.Repr(cs);
					L.Fail(b, line, col)
				ELSE
					t := NewTok(k, ObvStr.New(names[k]), line, col);
					IF k < firstOne THEN L.Skip(2) ELSE L.Skip(1) END
				END
			END;
			IF t # NIL THEN
				toks.Add(t);
				(* CP: после END Имя. модуля текст не читается (BlackBox хранит там документацию, примеры команд) *)
				IF cp & (t.kind = period) & (toks.len >= 5) & (toks.a[toks.len - 2].kind = ident) & (toks.a[toks.len - 3].kind = end)
					& ((toks.a[0].kind = module) OR (toks.a[0].s^ = "DEFINITION")) & (toks.a[1].s^ = toks.a[toks.len - 2].s^) THEN
					L.i := L.n
				END
			END
		END;
		err := L.err;
		IF err # NIL THEN toks := NIL
		ELSE toks.Add(NewTok(eof, ObvStr.New(""), L.line, L.col))
		END
	END Lex;

	PROCEDURE Init;
		VAR k: INTEGER;
	BEGIN
		FOR k := 0 TO nKinds - 1 DO names[k] := "" END;
		names[eof] := "EOF"; names[ident] := "IDENT"; names[int] := "INT"; names[real] := "REAL";
		names[char] := "CHAR"; names[string] := "STRING"; names[annotation] := "ANNOTATION";
		names[array] := "ARRAY"; names[begin] := "BEGIN"; names[by] := "BY"; names[case] := "CASE";
		names[const] := "CONST"; names[div] := "DIV"; names[do] := "DO"; names[else] := "ELSE";
		names[elsif] := "ELSIF"; names[end] := "END"; names[exists] := "EXISTS"; names[false] := "FALSE";
		names[forall] := "FORALL"; names[for] := "FOR"; names[if] := "IF"; names[import] := "IMPORT";
		names[in] := "IN"; names[is] := "IS"; names[mod] := "MOD"; names[module] := "MODULE";
		names[nil] := "NIL"; names[of] := "OF"; names[or] := "OR"; names[pointer] := "POINTER";
		names[procedure] := "PROCEDURE"; names[record] := "RECORD"; names[repeat] := "REPEAT";
		names[return] := "RETURN"; names[then] := "THEN"; names[to] := "TO"; names[true] := "TRUE";
		names[type] := "TYPE"; names[until] := "UNTIL"; names[var] := "VAR"; names[while] := "WHILE";
		names[with] := "WITH"; names[dollar] := "$";
		names[becomes] := ":="; names[leq] := "<="; names[geq] := ">="; names[implies] := "->"; names[upto] := "..";
		oneChars := "+-*/=#<>()[],;:.^&|~{}";
		FOR k := 0 TO nOne - 1 DO names[firstOne + k][0] := oneChars[k]; names[firstOne + k][1] := 0X END
	END Init;

BEGIN
	Init
END ObvO7Scan.
