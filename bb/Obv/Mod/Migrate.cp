MODULE ObvMigrate;
(** Миграция контрактов исходника (*@ ... *) -> блоки IF Formal.check THEN ... END (TASK.md 17, этап 1;
	docs/discussion/formal-module.md, раздел «o7»). Один файл .obn (o7) или .cp (--dialect=cp):

		ObvMigrate.Run SRC DEST RESULT [--dialect=cp]

	Переводится: контракт процедуры (requires/ensures/modifies/decreases/nocallback — перед PROCEDURE или между
	заголовком и BEGIN) — блок первым оператором тела; аннотация головы цикла (invariant/decreases/variant сразу
	после DO или REPEAT) — блок на её месте; module/global invariant — Formal.ModuleInv первым блоком тела модуля.
	Выражения: a -> b — Formal.Implies(a, b); old(e) — Formal.OldInt/OldBool (по типу e); result —
	Formal.ResultInt/ResultBool (по типу результата); FORALL x: D -> B в положительной позиции (вершина, правый
	операнд ->, операнд & и OR) — призрачная x' := Formal.AnyInt() (x' — новое имя, объявляется в VAR процедуры).
	В IMPORT добавляется Formal. Всё остальное (функции спецификаций function/definition/measure, леммы, инварианты
	типов, reads, EXISTS, FORALL в отрицательной позиции, old/result иного типа, аннотация в другом месте тела) —
	файл не переводится: в RESULT — список причин (строка «line: reason»), статус 3. Нет аннотаций — статус 1,
	переведён — 0 (DEST записан), неверные параметры или ошибка чтения/разбора — 2. Вердикты до и после сверяет
	scripts/migrate_formal.sh. *)

	IMPORT DevCommanders, TextModels, ObvStr, ObvBuf, ObvJsonIo, ObvRun, ObvErrors, A := ObvAst, S := ObvO7Scan,
		P := ObvO7Parse;

	CONST
		kwWords = "module invariant|global invariant|requires|ensures|variant|decreases|modifies|invariant|function|definition|measure|lemma|lean|";

	TYPE
		Str = ObvStr.Str;
		Edit = POINTER TO RECORD pos, len: INTEGER; text: Str END;
		Clause = POINTER TO RECORD kw, text: Str; line: INTEGER END;
		Ctx = POINTER TO RECORD	(* процедура *)
			pd: A.ProcDecl;	(* из разбора модуля (типы параметров и локальных); NIL — не найдена *)
			calls: A.Names;	(* вызовы Formal верхнего блока *)
			ghosts: A.Names;	(* призрачные переменные кванторов *)
			bound: A.Names;	(* связанные переменные Formal.AllInt/ExistsInt (локальные без привязки) *)
			hasVar: BOOLEAN;
			declPos, declCol: INTEGER;	(* место объявления призрачных (перед первой вложенной процедурой или телом) *)
			beginTok, noBeginTok: INTEGER;	(* лексема BEGIN; иначе RETURN/END, перед которой вставить BEGIN *)
			procCol: INTEGER
		END;

	VAR
		src: Str;
		toks: S.Tokens;
		ti: INTEGER;
		lineStart: POINTER TO ARRAY OF INTEGER;
		nLines: INTEGER;
		edits: A.List;
		problems: ObvStr.Builder;
		nProblems, nAnn: INTEGER;
		mod: A.Module;
		ids: A.Names;
		fresh: INTEGER;
		policy: A.Names;
		renFrom, renTo: ARRAY 64 OF Str; renN: INTEGER;	(* переименование связанных переменных кванторов *)
		cur: Ctx;	(* текущая процедура выражения *)
		curLine: INTEGER;
		fnNames, fnKinds: A.Names;	(* функции спецификаций файла: имя -> "1" (INTEGER) | "2" (BOOLEAN) *)
		specCtx: BOOLEAN;	(* выражение функции спецификаций или леммы: кванторы — Formal.AllInt/ExistsInt *)
		specBound, specParams: A.Names;	(* связанные переменные и параметры текущей функции спецификаций *)

	(* --- служебное ---------------------------------------------------------------------------------- *)

	PROCEDURE Problem (line: INTEGER; IN msg: ARRAY OF CHAR);
	BEGIN
		problems.Int(line); problems.Add(": "); problems.Add(msg); problems.Char(0AX); INC(nProblems)
	END Problem;

	PROCEDURE ProblemS (line: INTEGER; IN msg: ARRAY OF CHAR; s: Str);
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(msg); IF s # NIL THEN b.AddStr(s) END; Problem(line, b.Done()^)
	END ProblemS;

	PROCEDURE Tok (i: INTEGER): S.Token;
	BEGIN
		IF i >= toks.len THEN i := toks.len - 1 END;
		RETURN toks.Get(i)
	END Tok;

	PROCEDURE Kind (i: INTEGER): INTEGER;
	BEGIN
		RETURN Tok(i).kind
	END Kind;

	PROCEDURE IsId (i: INTEGER; IN s: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (Kind(i) = S.ident) & (Tok(i).s^ = s)
	END IsId;

	PROCEDURE Off (t: S.Token): INTEGER;
	BEGIN
		RETURN lineStart[t.line] + t.col - 1
	END Off;

	PROCEDURE EndOff (t: S.Token): INTEGER;
	(* конец лексемы: только для слов, знаков и аннотаций *)
	BEGIN
		IF t.kind = S.annotation THEN RETURN Off(t) + 3 + ObvStr.Len(t.s^) + 2 END;
		RETURN Off(t) + ObvStr.Len(t.s^)
	END EndOff;

	PROCEDURE AddEdit (pos, len: INTEGER; text: Str);
		VAR e: Edit;
	BEGIN
		NEW(e); e.pos := pos; e.len := len; e.text := text; edits.Add(e)
	END AddEdit;

	PROCEDURE Spaces (n: INTEGER; b: ObvStr.Builder);
	BEGIN
		WHILE n > 0 DO b.Char(" "); DEC(n) END
	END Spaces;

	PROCEDURE Indent (off: INTEGER; b: ObvStr.Builder);
	(* отступ строки, в которой off (пробелы и табуляции) *)
		VAR i: INTEGER;
	BEGIN
		i := off; WHILE (i > 0) & (src[i - 1] # 0AX) DO DEC(i) END;
		WHILE (src[i] = " ") OR (src[i] = 09X) DO b.Char(src[i]); INC(i) END
	END Indent;

	PROCEDURE LineIndent (off: INTEGER): Str;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); Indent(off, b); RETURN b.Done()
	END LineIndent;

	PROCEDURE RemoveComment (t: S.Token);
	(* удалить аннотацию; одна на своих строках — вместе со строками *)
		VAR a, z, i: INTEGER;
	BEGIN
		a := Off(t); z := EndOff(t);
		i := a; WHILE (i > 0) & ((src[i - 1] = " ") OR (src[i - 1] = 09X)) DO DEC(i) END;
		IF (i = 0) OR (src[i - 1] = 0AX) THEN
			WHILE (src[z] = " ") OR (src[z] = 09X) DO INC(z) END;
			IF src[z] = 0AX THEN AddEdit(i, z + 1 - i, ObvStr.New("")); RETURN END;
			IF src[z] = 0X THEN AddEdit(i, z - i, ObvStr.New("")); RETURN END
		END;
		AddEdit(a, EndOff(t) - a, ObvStr.New(""))
	END RemoveComment;

	(* --- предложения аннотации ------------------------------------------------------------------- *)

	PROCEDURE MatchWord (IN s: ARRAY OF CHAR; VAR i: INTEGER; IN w: ARRAY OF CHAR): BOOLEAN;
		VAR j, k: INTEGER;
	BEGIN
		j := i; k := 0;
		WHILE w[k] # 0X DO
			IF w[k] = " " THEN
				IF ~ObvStr.IsSpace(s[j]) THEN RETURN FALSE END;
				WHILE ObvStr.IsSpace(s[j]) DO INC(j) END
			ELSE
				IF ObvStr.Lower(s[j]) # w[k] THEN RETURN FALSE END;
				INC(j)
			END;
			INC(k)
		END;
		i := j; RETURN TRUE
	END MatchWord;

	PROCEDURE Strip (IN s: ARRAY OF CHAR; from, to: INTEGER): Str;
	BEGIN
		WHILE (from < to) & ObvStr.IsSpace(s[from]) DO INC(from) END;
		WHILE (to > from) & ObvStr.IsSpace(s[to - 1]) DO DEC(to) END;
		RETURN ObvStr.Sub(s, from, to - from)
	END Strip;

	PROCEDURE Head (IN s: ARRAY OF CHAR; OUT kw: ARRAY OF CHAR; OUT rest: INTEGER): BOOLEAN;
		VAR w: ARRAY 32 OF CHAR; ws: ARRAY 128 OF CHAR; i, k, n: INTEGER;
	BEGIN
		i := 0;
		IF MatchWord(s, i, "nocallback") & (s[i] = 0X) THEN kw := "nocallback"; rest := i; RETURN TRUE END;
		ws := kwWords; k := 0;
		WHILE ws[k] # 0X DO
			n := 0; WHILE ws[k] # "|" DO w[n] := ws[k]; INC(n); INC(k) END; w[n] := 0X; INC(k);
			i := 0;
			IF MatchWord(s, i, w) THEN
				WHILE ObvStr.IsSpace(s[i]) DO INC(i) END;
				IF s[i] = ":" THEN INC(i); kw := w$; rest := i; RETURN TRUE END
			END
		END;
		RETURN FALSE
	END Head;

	PROCEDURE Split (t: S.Token; out: A.List): BOOLEAN;
	(* предложения аннотации t; неизвестное слово — причина, FALSE *)
		VAR c, text, line: Str; i, start, n, idx, rest: INTEGER; kw: ARRAY 32 OF CHAR; cl: Clause; b: ObvStr.Builder;
	BEGIN
		c := t.s; n := ObvStr.Len(c^); i := 0; idx := 0; cl := NIL;
		WHILE i < n DO
			start := i; WHILE (i < n) & (c[i] # 0AX) DO INC(i) END;
			text := Strip(c^, start, i); IF i < n THEN INC(i) END;
			IF text^ # "" THEN
				IF Head(text^, kw, rest) THEN
					NEW(cl); cl.kw := ObvStr.New(kw); cl.text := Strip(text^, rest, ObvStr.Len(text^)); cl.line := t.line + idx;
					out.Add(cl)
				ELSIF cl = NIL THEN
					rest := 0; WHILE (rest < ObvStr.Len(text^)) & (text[rest] # ":") DO INC(rest) END;
					line := ObvStr.Sub(text^, 0, rest);
					ProblemS(t.line + idx, "no Formal equivalent for annotation: ", line); RETURN FALSE
				ELSE
					b := ObvStr.NewBuilder(); b.AddStr(cl.text); b.Char(" "); b.AddStr(text); cl.text := b.Done()
				END
			END;
			INC(idx)
		END;
		RETURN TRUE
	END Split;

	(* --- типы выражений ---------------------------------------------------------------------------- *)

	PROCEDURE Named (IN n: ARRAY OF CHAR): A.NamedType;
		VAR t: A.NamedType;
	BEGIN
		NEW(t); t.name := ObvStr.New(n); RETURN t
	END Named;

	PROCEDURE Resolve (t: A.TypeExpr): A.TypeExpr;
		VAR i, guard: INTEGER; td: A.TypeDecl; found: BOOLEAN;
	BEGIN
		guard := 0;
		WHILE (t # NIL) & (t IS A.NamedType) & (guard < 16) DO
			found := FALSE;
			IF mod # NIL THEN
				FOR i := 0 TO mod.types.len - 1 DO
					td := mod.types.Get(i)(A.TypeDecl);
					IF ~found & (td.name^ = t(A.NamedType).name^) THEN t := td.type; found := TRUE END
				END
			END;
			IF ~found THEN RETURN t END;
			INC(guard)
		END;
		RETURN t
	END Resolve;

	PROCEDURE VarType (n: Str): A.TypeExpr;
		VAR i: INTEGER;
	BEGIN
		IF cur.pd # NIL THEN
			FOR i := 0 TO cur.pd.params.len - 1 DO
				IF cur.pd.params.Get(i)(A.Param).name^ = n^ THEN RETURN cur.pd.params.Get(i)(A.Param).type END
			END;
			FOR i := 0 TO cur.pd.vars.len - 1 DO
				IF cur.pd.vars.Get(i)(A.VarDecl).name^ = n^ THEN RETURN cur.pd.vars.Get(i)(A.VarDecl).type END
			END
		END;
		IF mod # NIL THEN
			FOR i := 0 TO mod.vars.len - 1 DO
				IF mod.vars.Get(i)(A.VarDecl).name^ = n^ THEN RETURN mod.vars.Get(i)(A.VarDecl).type END
			END
		END;
		RETURN NIL
	END VarType;

	PROCEDURE^ TypeOf (e: A.Expr): A.TypeExpr;

	PROCEDURE CalleeName (e: A.Expr): Str;
	(* имя вызываемого: Name или Mod.Name (SYSTEM.GET в выражении спецификаций — поле) *)
		VAR b: ObvStr.Builder;
	BEGIN
		IF e IS A.Ident THEN RETURN e(A.Ident).name END;
		IF (e IS A.Field) & (e(A.Field).base IS A.Ident) THEN
			b := ObvStr.NewBuilder(); b.AddStr(e(A.Field).base(A.Ident).name); b.Char("."); b.AddStr(e(A.Field).name); RETURN b.Done()
		END;
		RETURN ObvStr.New("")
	END CalleeName;

	PROCEDURE Kind0 (t: A.TypeExpr): INTEGER;
	(* 1 — целое (INTEGER и меньше), 2 — BOOLEAN, 3 — CHAR, 0 — иное *)
	BEGIN
		t := Resolve(t);
		IF (t # NIL) & (t IS A.NamedType) THEN
			IF (t(A.NamedType).name^ = "INTEGER") OR (t(A.NamedType).name^ = "BYTE") OR (t(A.NamedType).name^ = "SHORTINT") THEN RETURN 1
			ELSIF t(A.NamedType).name^ = "BOOLEAN" THEN RETURN 2
			ELSIF t(A.NamedType).name^ = "CHAR" THEN RETURN 3
			END
		END;
		RETURN 0
	END Kind0;

	PROCEDURE ExprKind (e: A.Expr): INTEGER;
		VAR op: Str;
	BEGIN
		WITH e: A.BinOp DO
			op := e.op;
			IF (op^ = "=") OR (op^ = "#") OR (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") OR (op^ = "&")
				OR (op^ = "OR") OR (op^ = "->") OR (op^ = "IN") OR (op^ = "IS") THEN RETURN 2
			ELSIF (op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "DIV") OR (op^ = "MOD") THEN
				IF ExprKind(e.left) = 1 THEN RETURN 1 END
			END
		| e: A.UnOp DO
			IF e.op^ = "~" THEN RETURN 2 ELSIF e.op^ = "-" THEN RETURN ExprKind(e.operand) END
		| e: A.IntLit DO RETURN 1
		| e: A.BoolLit DO RETURN 2
		| e: A.QuantExpr DO RETURN 2
		| e: A.CharLit DO RETURN 3
		| e: A.OldExpr DO RETURN ExprKind(e.inner)
		| e: A.CallExpr DO
			IF (e.callee IS A.Ident) OR (e.callee IS A.Field) THEN
				op := CalleeName(e.callee);
				IF (op^ = "ITE") & (e.args.len = 3) THEN
					IF ExprKind(e.args.Get(1)(A.Expr)) # 0 THEN RETURN ExprKind(e.args.Get(1)(A.Expr)) END;
					RETURN ExprKind(e.args.Get(2)(A.Expr))
				ELSIF (op^ = "COUNT") OR (op^ = "ListLen") OR (op^ = "SYSTEM.GET") THEN RETURN 1
				ELSIF (op^ = "SYSTEM.VAL") & (e.args.len = 2) & (e.args.Get(0) IS A.Ident) THEN RETURN Kind0(Named(e.args.Get(0)(A.Ident).name^))
				ELSIF (op^ = "PERM") OR (op^ = "Reach") THEN RETURN 2
				ELSIF fnNames.Index(op^) >= 0 THEN
					IF fnKinds.Get(fnNames.Index(op^))^ = "1" THEN RETURN 1 ELSE RETURN 2 END
				END
			END;
			RETURN Kind0(TypeOf(e))
		ELSE RETURN Kind0(TypeOf(e))
		END;
		RETURN 0
	END ExprKind;

	PROCEDURE TypeOf (e: A.Expr): A.TypeExpr;
		VAR t: A.TypeExpr; at: A.ArrayType; i: INTEGER; f: A.FieldDecl; n: Str;
	BEGIN
		WITH e: A.Ident DO RETURN VarType(e.name)
		| e: A.Index DO
			t := Resolve(TypeOf(e.base));
			IF (t # NIL) & (t IS A.ArrayType) THEN
				IF t(A.ArrayType).lengths.len > 1 THEN
					NEW(at); at.lengths := A.NewList(); at.elem := t(A.ArrayType).elem;
					FOR i := 1 TO t(A.ArrayType).lengths.len - 1 DO at.lengths.Add(t(A.ArrayType).lengths.Get(i)) END;
					RETURN at
				END;
				RETURN t(A.ArrayType).elem
			END
		| e: A.Field DO
			t := Resolve(TypeOf(e.base));
			IF (t # NIL) & (t IS A.PointerType) THEN t := Resolve(t(A.PointerType).target) END;
			WHILE (t # NIL) & (t IS A.RecordType) DO
				FOR i := 0 TO t(A.RecordType).fields.len - 1 DO
					f := t(A.RecordType).fields.Get(i)(A.FieldDecl); IF f.name^ = e.name^ THEN RETURN f.type END
				END;
				IF t(A.RecordType).base # NIL THEN t := Resolve(Named(t(A.RecordType).base^)) ELSE t := NIL END
			END
		| e: A.Deref DO
			t := Resolve(TypeOf(e.base));
			IF (t # NIL) & (t IS A.PointerType) THEN RETURN t(A.PointerType).target END
		| e: A.CallExpr DO
			IF (e.callee IS A.Ident) OR (e.callee IS A.Field) THEN
				n := CalleeName(e.callee);
				IF (n^ = "LEN") OR (n^ = "ORD") OR (n^ = "ABS") OR (n^ = "FLOOR") THEN RETURN Named("INTEGER")
				ELSIF n^ = "ODD" THEN RETURN Named("BOOLEAN")
				END
			END
		ELSE
		END;
		RETURN NIL
	END TypeOf;

	(* --- выражение -> текст Formal ------------------------------------------------------------------- *)

	PROCEDURE Prec (e: A.Expr): INTEGER;
		VAR op: Str;
	BEGIN
		IF e IS A.BinOp THEN
			op := e(A.BinOp).op;
			IF (op^ = "=") OR (op^ = "#") OR (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") OR (op^ = "IN") OR (op^ = "IS") THEN RETURN 1
			ELSIF (op^ = "+") OR (op^ = "-") OR (op^ = "OR") THEN RETURN 2
			ELSIF op^ = "->" THEN RETURN 4
			ELSE RETURN 3
			END
		END;
		RETURN 4
	END Prec;

	PROCEDURE Rename (n: Str): Str;
		VAR i: INTEGER;
	BEGIN
		i := renN - 1;
		WHILE i >= 0 DO IF renFrom[i]^ = n^ THEN RETURN renTo[i] END; DEC(i) END;
		RETURN n
	END Rename;

	PROCEDURE FreshName (base: Str): Str;
		VAR b: ObvStr.Builder; n: Str;
	BEGIN
		REPEAT
			INC(fresh); b := ObvStr.NewBuilder(); b.Char("q"); b.AddStr(base); b.Int(fresh); n := b.Done()
		UNTIL ids.Index(n^) < 0;
		ids.Add(n); RETURN n
	END FreshName;

	PROCEDURE BoundName (n: Str): Str;
	(* связанная переменная AllInt/ExistsInt: локальная функции спецификаций (specBound) или процедуры (cur.bound);
		имя сохраняется, если оно не занято в файле (и не параметр функции спецификаций) *)
		VAR l: A.Names; r: Str;
	BEGIN
		IF specCtx THEN l := specBound ELSE l := cur.bound END;
		IF l.Index(n^) >= 0 THEN RETURN n END;
		IF (ids.Index(n^) >= 0) OR specCtx & (specParams.Index(n^) >= 0) THEN r := FreshName(n) ELSE r := n END;
		l.Add(r); RETURN r
	END BoundName;

	PROCEDURE^ Emit (e: A.Expr; pos: BOOLEAN; need: INTEGER; b: ObvStr.Builder);

	PROCEDURE EmitRaw (e: A.Expr; pos: BOOLEAN; b: ObvStr.Builder);
		VAR i, p, k: INTEGER; se: A.SetElem; n0: INTEGER; n: Str;
	BEGIN
		WITH e: A.IntLit DO
			IF e.value < 0 THEN b.Char("("); b.Int(e.value); b.Char(")") ELSE b.Int(e.value) END
		| e: A.BoolLit DO IF e.value THEN b.Add("TRUE") ELSE b.Add("FALSE") END
		| e: A.CharLit DO b.Char("0"); b.Hex(e.value, FALSE, 1); b.Char("X")
		| e: A.StrLit DO b.Char('"'); b.AddStr(e.value); b.Char('"')
		| e: A.RealLit DO b.AddStr(e.text)
		| e: A.NilLit DO b.Add("NIL")
		| e: A.Ident DO b.AddStr(Rename(e.name))
		| e: A.Field DO Emit(e.base, FALSE, 4, b); b.Char("."); b.AddStr(e.name)
		| e: A.Index DO Emit(e.base, FALSE, 4, b); b.Char("["); Emit(e.index, FALSE, 0, b); b.Char("]")
		| e: A.TypeGuard DO Emit(e.base, FALSE, 4, b); b.Char("("); b.AddStr(e.typeName); b.Char(")")
		| e: A.Deref DO Emit(e.base, FALSE, 4, b); b.Char("^")
		| e: A.CallExpr DO
			IF (e.callee IS A.Ident) OR (e.callee IS A.Field) THEN
				n := CalleeName(e.callee);
				IF (n^ = "ITE") & (e.args.len = 3) THEN
					k := ExprKind(e);
					IF k = 1 THEN b.Add("Formal.IteInt(") ELSIF k = 2 THEN b.Add("Formal.IteBool(")
					ELSE Problem(curLine, "ITE of a type that is not INTEGER or BOOLEAN (or the type is not known)"); b.Add("(")
					END
				ELSIF (n^ = "PERM") OR (n^ = "COUNT") THEN
					IF n^ = "PERM" THEN b.Add("Formal.Perm(") ELSE b.Add("Formal.Count(") END;
					FOR i := 0 TO e.args.len - 1 DO
						IF e.args.Get(i) IS A.OldExpr THEN Problem(curLine, "old of an array (PERM/COUNT): write a snapshot by hand") END
					END
				ELSIF n^ = "SYSTEM.GET" THEN b.Add("Formal.MemInt(")
				ELSIF (n^ = "Reach") OR (n^ = "ListLen") THEN
					Problem(curLine, "Reach/ListLen: declare a procedure with Formal.Reach(field)/Formal.ListLen(field) by hand"); b.Add("(")
				ELSE n := NIL
				END;
				IF n # NIL THEN
					FOR i := 0 TO e.args.len - 1 DO IF i > 0 THEN b.Add(", ") END; Emit(e.args.Get(i)(A.Expr), FALSE, 0, b) END;
					b.Char(")"); RETURN
				END
			END;
			Emit(e.callee, FALSE, 4, b); b.Char("(");
			FOR i := 0 TO e.args.len - 1 DO IF i > 0 THEN b.Add(", ") END; Emit(e.args.Get(i)(A.Expr), FALSE, 0, b) END;
			b.Char(")")
		| e: A.BinOp DO
			IF e.op^ = "->" THEN
				b.Add("Formal.Implies("); Emit(e.left, FALSE, 0, b); b.Add(", "); Emit(e.right, pos, 0, b); b.Char(")")
			ELSE
				p := Prec(e);
				IF (e.op^ = "&") OR (e.op^ = "OR") THEN
					Emit(e.left, pos, p, b); b.Char(" "); b.AddStr(e.op); b.Char(" "); Emit(e.right, pos, p + 1, b)
				ELSIF p = 1 THEN
					Emit(e.left, FALSE, 2, b); b.Char(" "); b.AddStr(e.op); b.Char(" "); Emit(e.right, FALSE, 2, b)
				ELSE
					Emit(e.left, FALSE, p, b); b.Char(" "); b.AddStr(e.op); b.Char(" "); Emit(e.right, FALSE, p + 1, b)
				END
			END
		| e: A.UnOp DO
			IF e.op^ = "~" THEN b.Char("~"); Emit(e.operand, FALSE, 4, b)
			ELSIF e.op^ = "-" THEN b.Add("(-"); Emit(e.operand, FALSE, 3, b); b.Char(")")
			ELSE ProblemS(curLine, "unsupported unary operator ", e.op)
			END
		| e: A.QuantExpr DO
			IF specCtx OR (e.kind^ # "forall") OR ~pos THEN	(* Formal.AllInt/ExistsInt(x, Formal.Implies(D, B)), x — локальная *)
				n0 := renN;
				FOR k := 0 TO e.vars.len - 1 DO
					IF renN < LEN(renFrom) THEN renFrom[renN] := e.vars.Get(k); renTo[renN] := BoundName(e.vars.Get(k)); INC(renN) END;
					IF e.kind^ = "forall" THEN b.Add("Formal.AllInt(") ELSE b.Add("Formal.ExistsInt(") END;
					b.AddStr(Rename(e.vars.Get(k))); b.Add(", ")
				END;
				IF (e.domain # NIL) & ~((e.domain IS A.BoolLit) & e.domain(A.BoolLit).value) THEN
					b.Add("Formal.Implies("); Emit(e.domain, FALSE, 0, b); b.Add(", "); Emit(e.body, FALSE, 0, b); b.Char(")")
				ELSE Emit(e.body, FALSE, 0, b)
				END;
				FOR k := 0 TO e.vars.len - 1 DO b.Char(")") END;
				renN := n0; RETURN
			END;
			n0 := renN;
			FOR k := 0 TO e.vars.len - 1 DO
				IF renN < LEN(renFrom) THEN
					renFrom[renN] := e.vars.Get(k); renTo[renN] := FreshName(e.vars.Get(k)); cur.ghosts.Add(renTo[renN]); INC(renN)
				END
			END;
			IF (e.domain # NIL) & ~((e.domain IS A.BoolLit) & e.domain(A.BoolLit).value) THEN
				b.Add("Formal.Implies("); Emit(e.domain, FALSE, 0, b); b.Add(", "); Emit(e.body, TRUE, 0, b); b.Char(")")
			ELSE Emit(e.body, TRUE, 0, b)
			END;
			renN := n0
		| e: A.OldExpr DO
			k := ExprKind(e.inner);
			IF k = 1 THEN b.Add("Formal.OldInt(") ELSIF k = 2 THEN b.Add("Formal.OldBool(") ELSIF k = 3 THEN b.Add("Formal.OldChar(")
			ELSE Problem(curLine, "old(e) of an expression that is not INTEGER or BOOLEAN (Formal has OldInt/OldBool only)"); b.Add("(")
			END;
			Emit(e.inner, FALSE, 0, b); b.Char(")")
		| e: A.ResultExpr DO
			k := 0; IF (cur.pd # NIL) & (cur.pd.returnType # NIL) THEN k := Kind0(cur.pd.returnType) END;
			IF k = 1 THEN b.Add("Formal.ResultInt()") ELSIF k = 2 THEN b.Add("Formal.ResultBool()")
			ELSE Problem(curLine, "result of a function that does not return INTEGER or BOOLEAN (Formal has ResultInt/ResultBool only)"); b.Add("0")
			END
		| e: A.SetLit DO
			b.Char("{");
			FOR i := 0 TO e.elements.len - 1 DO
				IF i > 0 THEN b.Add(", ") END;
				se := e.elements.Get(i)(A.SetElem); Emit(se.first, FALSE, 0, b);
				IF se.last # NIL THEN b.Add(".."); Emit(se.last, FALSE, 0, b) END
			END;
			b.Char("}")
		ELSE Problem(curLine, "expression form has no Formal equivalent")
		END
	END EmitRaw;

	PROCEDURE Emit (e: A.Expr; pos: BOOLEAN; need: INTEGER; b: ObvStr.Builder);
	BEGIN
		IF e = NIL THEN Problem(curLine, "empty expression"); RETURN END;
		IF Prec(e) < need THEN b.Char("("); EmitRaw(e, pos, b); b.Char(")") ELSE EmitRaw(e, pos, b) END
	END Emit;

	PROCEDURE ExprCall (IN fn: ARRAY OF CHAR; cl: Clause): Str;
		VAR e: A.Expr; err: ObvErrors.Error; b: ObvStr.Builder;
	BEGIN
		curLine := cl.line;
		P.ParseSpecExpression(cl.text, cl.line, e, err);
		IF err # NIL THEN ProblemS(cl.line, "cannot parse: ", cl.text); RETURN ObvStr.New("") END;
		b := ObvStr.NewBuilder(); b.Add("Formal."); b.Add(fn); b.Char("("); Emit(e, TRUE, 0, b); b.Char(")");
		RETURN b.Done()
	END ExprCall;

	(* --- функции спецификаций и леммы -> процедуры Formal.Pure / Formal.Lemma (этап 3) -------------------- *)

	PROCEDURE HeadEnd (IN t: ARRAY OF CHAR): INTEGER;
	(* "Name(...)...": позиция после парной ")" (или -1) *)
		VAR i, d: INTEGER;
	BEGIN
		i := 0; WHILE (t[i] # 0X) & (t[i] # "(") DO INC(i) END;
		IF t[i] = 0X THEN RETURN -1 END;
		d := 0;
		REPEAT IF t[i] = "(" THEN INC(d) ELSIF t[i] = ")" THEN DEC(d) END; INC(i) UNTIL (d = 0) OR (t[i] = 0X);
		IF d # 0 THEN RETURN -1 END;
		RETURN i
	END HeadEnd;

	PROCEDURE HeadName (t: Str): Str;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (t[i] # 0X) & (t[i] # "(") & (t[i] # ":") & ~ObvStr.IsSpace(t[i]) DO INC(i) END;
		RETURN ObvStr.Sub(t^, 0, i)
	END HeadName;

	PROCEDURE After (t: Str; ch: CHAR): Str;
	(* текст после головы Name(...) и знака ch; NIL — нет *)
		VAR i: INTEGER;
	BEGIN
		i := HeadEnd(t^); IF i < 0 THEN RETURN NIL END;
		WHILE ObvStr.IsSpace(t[i]) DO INC(i) END;
		IF t[i] # ch THEN RETURN NIL END;
		RETURN Strip(t^, i + 1, ObvStr.Len(t^))
	END After;

	PROCEDURE ParamNames (sig: Str): A.Names;
	(* имена параметров "Name(a, b: T; c: U)..." *)
		VAR r: A.Names; i, j, e: INTEGER; inType: BOOLEAN;
	BEGIN
		r := A.NewNames(); e := HeadEnd(sig^); IF e < 0 THEN RETURN r END;
		i := 0; WHILE sig[i] # "(" DO INC(i) END; INC(i); inType := FALSE;
		WHILE i < e - 1 DO
			IF sig[i] = ":" THEN inType := TRUE; INC(i)
			ELSIF sig[i] = ";" THEN inType := FALSE; INC(i)
			ELSIF ~inType & (("a" <= ObvStr.Lower(sig[i])) & (ObvStr.Lower(sig[i]) <= "z")) THEN
				j := i; WHILE (j < e - 1) & (ObvStr.IsSpace(sig[j]) = FALSE) & (sig[j] # ",") & (sig[j] # ":") DO INC(j) END;
				IF ObvStr.Sub(sig^, i, j - i)^ # "VAR" THEN r.Add(ObvStr.Sub(sig^, i, j - i)) END;
				i := j
			ELSE INC(i)
			END
		END;
		RETURN r
	END ParamNames;

	PROCEDURE SpecExpr (text: Str; line: INTEGER): Str;
	(* выражение функции спецификаций/леммы -> текст Formal (кванторы — AllInt/ExistsInt в specBound) *)
		VAR e: A.Expr; err: ObvErrors.Error; b: ObvStr.Builder; save: BOOLEAN;
	BEGIN
		curLine := line;
		IF text = NIL THEN Problem(line, "malformed specification function or lemma"); RETURN ObvStr.New("") END;
		P.ParseSpecExpression(text, line, e, err);
		IF err # NIL THEN ProblemS(line, "cannot parse: ", text); RETURN ObvStr.New("") END;
		save := specCtx; specCtx := TRUE; b := ObvStr.NewBuilder(); Emit(e, FALSE, 0, b); specCtx := save;
		RETURN b.Done()
	END SpecExpr;

	PROCEDURE SpecProcs (l: A.List; ind: Str): Str;
	(* предложения function/definition/measure/lemma/lean блока -> текст процедур; NIL — нет таких *)
		VAR i: INTEGER; cl: Clause; out: ObvStr.Builder; name, kind: Str; any: BOOLEAN; done: A.Names;

		PROCEDURE Find (IN kw: ARRAY OF CHAR; nm: Str): Clause;
			VAR q: INTEGER; x: Clause;
		BEGIN
			FOR q := 0 TO l.len - 1 DO
				x := l.Get(q)(Clause); IF (x.kw^ = kw) & (HeadName(x.text)^ = nm^) THEN RETURN x END
			END;
			RETURN NIL
		END Find;

		PROCEDURE Locals;
			VAR k: INTEGER;
		BEGIN
			IF specBound.len > 0 THEN
				out.AddStr(ind); out.Add("  VAR ");
				FOR k := 0 TO specBound.len - 1 DO IF k > 0 THEN out.Add(", ") END; out.AddStr(specBound.Get(k)) END;
				out.Add(": INTEGER;"); out.Char(0AX)
			END
		END Locals;

		PROCEDURE Mentions (t: Str; nm: Str): BOOLEAN;
		(* в t есть вызов nm( *)
			VAR q, k, n: INTEGER;
		BEGIN
			n := ObvStr.Len(nm^);
			FOR q := 0 TO ObvStr.Len(t^) - n - 1 DO
				IF (t[q + n] = "(") & ((q = 0) OR ~(("a" <= ObvStr.Lower(t[q - 1])) & (ObvStr.Lower(t[q - 1]) <= "z") OR ("0" <= t[q - 1]) & (t[q - 1] <= "9"))) THEN
					k := 0; WHILE (k < n) & (t[q + k] = nm[k]) DO INC(k) END;
					IF k = n THEN RETURN TRUE END
				END
			END;
			RETURN FALSE
		END Mentions;

		PROCEDURE Gen (cl: Clause);
			VAR q, j, k: INTEGER; d, x: Clause; name, def, meas, f: Str;
		BEGIN
			IF ~((cl.kw^ = "function") OR (cl.kw^ = "lemma")) THEN RETURN END;
			name := HeadName(cl.text);
			IF done.Index(name^) >= 0 THEN RETURN END;
			done.Add(name);
			IF cl.kw^ = "function" THEN
				d := Find("definition", name);
				IF d # NIL THEN
					FOR q := 0 TO l.len - 1 DO
						x := l.Get(q)(Clause);
						IF (x.kw^ = "function") & (x # cl) & Mentions(d.text, HeadName(x.text)) THEN Gen(x) END
					END
				END
			END;
			IF any THEN out.Char(0AX); out.Char(0AX); out.AddStr(ind) END;
			any := TRUE; specBound := A.NewNames(); specParams := ParamNames(cl.text);
			IF cl.kw^ = "function" THEN
				d := Find("definition", name);
				IF d = NIL THEN ProblemS(cl.line, "function without definition: ", name); def := ObvStr.New("")
				ELSE def := SpecExpr(After(d.text, "="), d.line)
				END;
				d := Find("measure", name); meas := NIL; IF d # NIL THEN meas := SpecExpr(After(d.text, "="), d.line) END;
				out.Add("PROCEDURE "); out.AddStr(cl.text); out.Char(";"); out.Char(0AX); Locals;
				out.AddStr(ind); out.Add("BEGIN"); out.Char(0AX);
				out.AddStr(ind); out.Add("  IF Formal.check THEN Formal.Pure");
				IF meas # NIL THEN out.Add("; Formal.Decreases("); out.AddStr(meas); out.Char(")") END;
				out.Add(" END"); IF P.cpDialect THEN out.Char(";") END; out.Char(0AX);
				out.AddStr(ind); out.Add("  RETURN "); out.AddStr(def); out.Char(0AX)
			ELSE
				j := HeadEnd(cl.text^);
				f := SpecExpr(After(cl.text, ":"), cl.line);
				out.Add("PROCEDURE ");
				IF j > 0 THEN out.AddStr(ObvStr.Sub(cl.text^, 0, j)) END;
				out.Char(";"); out.Char(0AX); Locals;
				out.AddStr(ind); out.Add("BEGIN"); out.Char(0AX);
				out.AddStr(ind); out.Add("  IF Formal.check THEN"); out.Char(0AX);
				out.AddStr(ind); out.Add("    Formal.Lemma;"); out.Char(0AX);
				out.AddStr(ind); out.Add("    Formal.Ensures("); out.AddStr(f); out.Char(")");
				d := Find("lean", name);
				IF d # NIL THEN
					def := Strip(d.text^, ObvStr.Len(name^), ObvStr.Len(d.text^));
					IF (def^ # "") & (def[0] = ":") THEN def := Strip(def^, 1, ObvStr.Len(def^)) END;
					FOR k := 0 TO ObvStr.Len(def^) - 1 DO IF def[k] = '"' THEN Problem(d.line, "lean tactics with a quote") END END;
					out.Char(";"); out.Char(0AX); out.AddStr(ind); out.Add('    Formal.Lean("'); out.AddStr(def); out.Add('")')
				END;
				out.Char(0AX); out.AddStr(ind); out.Add("  END"); out.Char(0AX)
			END;
			out.AddStr(ind); out.Add("END "); out.AddStr(name); out.Char(";")
		END Gen;

	BEGIN
		out := ObvStr.NewBuilder(); any := FALSE; done := A.NewNames();
		FOR i := 0 TO l.len - 1 DO	(* типы функций — до выражений (рекурсия, взаимные ссылки) *)
			cl := l.Get(i)(Clause);
			IF cl.kw^ = "function" THEN
				kind := After(cl.text, ":"); name := HeadName(cl.text);
				IF (kind # NIL) & (kind^ = "BOOLEAN") THEN fnNames.Add(name); fnKinds.Add(ObvStr.New("2"))
				ELSE fnNames.Add(name); fnKinds.Add(ObvStr.New("1"))
				END
			END
		END;
		FOR i := 0 TO l.len - 1 DO Gen(l.Get(i)(Clause)) END;
		IF ~any THEN RETURN NIL END;
		RETURN out.Done()
	END SpecProcs;

	(* --- блоки ---------------------------------------------------------------------------------------- *)

	PROCEDURE BlockText (calls: A.Names; ind: Str; IN tail: ARRAY OF CHAR): Str;
	(* IF Formal.check THEN c1; c2 END + tail; длинный — по строкам с отступом ind *)
		VAR b: ObvStr.Builder; i, n: INTEGER;
	BEGIN
		n := 0; FOR i := 0 TO calls.len - 1 DO n := n + ObvStr.Len(calls.Get(i)^) + 2 END;
		b := ObvStr.NewBuilder(); b.Add("IF Formal.check THEN");
		IF n + ObvStr.Len(ind^) + 30 <= 110 THEN
			FOR i := 0 TO calls.len - 1 DO IF i > 0 THEN b.Char(";") END; b.Char(" "); b.AddStr(calls.Get(i)) END;
			b.Add(" END")
		ELSE
			FOR i := 0 TO calls.len - 1 DO
				IF i > 0 THEN b.Char(";") END; b.Char(0AX); b.AddStr(ind); b.Add("  "); b.AddStr(calls.Get(i))
			END;
			b.Char(0AX); b.AddStr(ind); b.Add("END")
		END;
		b.Add(tail);
		RETURN b.Done()
	END BlockText;

	PROCEDURE ContractCalls (c: Ctx; t: S.Token; loop: BOOLEAN);
	(* предложения аннотации t -> вызовы Formal в c.calls (процедура) или блок на месте t (цикл) *)
		VAR l: A.List; i: INTEGER; cl: Clause; calls: A.Names; s: Str; b: ObvStr.Builder; kw: Str; ind: Str; spec: Str;
	BEGIN
		INC(nAnn);
		l := A.NewList(); IF ~Split(t, l) THEN RETURN END;
		IF loop OR (c = NIL) THEN calls := A.NewNames() ELSE calls := c.calls END;	(* c = NIL: уровень модуля (только инварианты модуля) *)
		spec := NIL; IF ~loop THEN spec := SpecProcs(l, LineIndent(Off(t))) END;
		FOR i := 0 TO l.len - 1 DO
			cl := l.Get(i)(Clause); kw := cl.kw; s := NIL;
			IF (kw^ = "definition") & ~loop & (c # NIL) & (c.pd # NIL) & (fnNames.Index(HeadName(cl.text)^) < 0) THEN
				(* явное определение функции-помощника (код процедуры): Formal.DefinitionInt/DefinitionBool *)
				specBound := c.bound; specParams := A.NewNames();
				b := ObvStr.NewBuilder();
				IF (c.pd.returnType # NIL) & (Kind0(c.pd.returnType) = 2) THEN b.Add("Formal.DefinitionBool(") ELSE b.Add("Formal.DefinitionInt(") END;
				b.AddStr(SpecExpr(After(cl.text, "="), cl.line)); b.Char(")"); s := b.Done()
			ELSIF (kw^ = "function") OR (kw^ = "definition") OR (kw^ = "measure") OR (kw^ = "lemma") OR (kw^ = "lean") THEN
				IF loop THEN ProblemS(cl.line, "clause has no Formal equivalent here: ", kw) END
			ELSIF (kw^ = "requires") & ~loop THEN s := ExprCall("Requires", cl)
			ELSIF (kw^ = "ensures") & ~loop THEN s := ExprCall("Ensures", cl)
			ELSIF (kw^ = "decreases") OR (kw^ = "variant") THEN s := ExprCall("Decreases", cl)
			ELSIF (kw^ = "invariant") & loop THEN s := ExprCall("Invariant", cl)
			ELSIF (kw^ = "modifies") & ~loop THEN
				FOR i := 0 TO ObvStr.Len(cl.text^) - 1 DO IF cl.text[i] = '"' THEN Problem(cl.line, "modifies with a quote") END END;
				b := ObvStr.NewBuilder(); b.Add('Formal.Modifies("'); b.AddStr(cl.text); b.Add('")'); s := b.Done()
			ELSIF (kw^ = "nocallback") & ~loop THEN s := ObvStr.New("Formal.NoCallback")
			ELSIF (kw^ = "module invariant") OR (kw^ = "global invariant") THEN
				s := ExprCall("ModuleInv", cl); policy.Add(s); s := NIL
			ELSIF c = NIL THEN ProblemS(cl.line, "clause at module level: ", kw)
			ELSE ProblemS(cl.line, "clause has no Formal equivalent here: ", kw)
			END;
			IF s # NIL THEN calls.Add(s) END
		END;
		IF loop & (calls.len > 0) THEN
			b := ObvStr.NewBuilder(); Indent(Off(t), b);
			IF t.col - 1 > ObvStr.Len(LineIndent(Off(t))^) THEN b.Add("  ") END;	(* после DO на той же строке *)
			ind := b.Done();
			AddEdit(Off(t), EndOff(t) - Off(t), BlockText(calls, ind, ";"))
		ELSIF spec # NIL THEN AddEdit(Off(t), EndOff(t) - Off(t), spec)
		ELSE RemoveComment(t)
		END
	END ContractCalls;

	(* --- обход лексем --------------------------------------------------------------------------------- *)

	PROCEDURE FindProc (name: Str): A.ProcDecl;
		VAR pd: A.ProcDecl;

		PROCEDURE In (l: A.List): A.ProcDecl;
			VAR k: INTEGER; r: A.ProcDecl;
		BEGIN
			FOR k := 0 TO l.len - 1 DO
				r := l.Get(k)(A.ProcDecl);
				IF (r.name^ = name^) OR (r.sourceName # NIL) & (r.sourceName^ = name^) THEN RETURN r END;
				IF r.nested # NIL THEN r := In(r.nested); IF r # NIL THEN RETURN r END END
			END;
			RETURN NIL
		END In;

	BEGIN
		IF mod = NIL THEN RETURN NIL END;
		pd := In(mod.procs);
		RETURN pd
	END FindProc;

	PROCEDURE IsProcDecl (i: INTEGER): BOOLEAN;
		VAR j, d: INTEGER;
	BEGIN
		j := i + 1;
		IF Kind(j) = S.arrow THEN RETURN TRUE END;
		IF Kind(j) = S.lbrak THEN WHILE (Kind(j) # S.rbrak) & (Kind(j) # S.eof) DO INC(j) END; INC(j) END;
		IF Kind(j) = S.ident THEN RETURN TRUE END;
		IF Kind(j) = S.lparen THEN
			d := 0;
			REPEAT
				IF Kind(j) = S.lparen THEN INC(d) ELSIF Kind(j) = S.rparen THEN DEC(d) END; INC(j)
			UNTIL (d = 0) OR (Kind(j) = S.eof);
			RETURN Kind(j) = S.ident
		END;
		RETURN FALSE
	END IsProcDecl;

	PROCEDURE SkipRecord;
	(* ti на RECORD: до парного END *)
		VAR d: INTEGER;
	BEGIN
		d := 0;
		REPEAT
			IF Kind(ti) = S.record THEN INC(d) ELSIF Kind(ti) = S.end THEN DEC(d) END; INC(ti)
		UNTIL (d = 0) OR (Kind(ti) = S.eof)
	END SkipRecord;

	PROCEDURE Stmts (c: Ctx);
	(* операторы до END текущего уровня (ti на нём) *)
		VAR stack: ARRAY 256 OF BOOLEAN; d, k: INTEGER;	(* TRUE — REPEAT *)
	BEGIN
		d := 0;
		LOOP
			k := Kind(ti);
			IF k = S.eof THEN EXIT
			ELSIF (k = S.if) OR (k = S.while) OR (k = S.for) OR (k = S.case) OR (k = S.with) OR IsId(ti, "LOOP") THEN
				IF d < LEN(stack) THEN stack[d] := FALSE END; INC(d)
			ELSIF k = S.repeat THEN IF d < LEN(stack) THEN stack[d] := TRUE END; INC(d)
			ELSIF k = S.until THEN IF d > 0 THEN DEC(d) END
			ELSIF k = S.end THEN IF d = 0 THEN EXIT END; DEC(d)
			ELSIF (d = 0) & IsId(ti, "CLOSE") THEN EXIT
			ELSIF k = S.annotation THEN
				IF (c # NIL) & (ti > 0) & ((Kind(ti - 1) = S.do) OR (Kind(ti - 1) = S.repeat)) THEN ContractCalls(c, Tok(ti), TRUE)
				ELSE INC(nAnn); Problem(Tok(ti).line, "annotation inside statements (not at the head of a loop) has no Formal equivalent")
				END
			END;
			INC(ti)
		END
	END Stmts;

	PROCEDURE^ Proc (pending: A.List);

	PROCEDURE Decls (c: Ctx);
	(* объявления до BEGIN/END/RETURN; c = NIL — модуль *)
		VAR pending: A.List; inType: BOOLEAN; k: INTEGER; t: S.Token;
	BEGIN
		pending := A.NewList(); inType := FALSE;
		LOOP
			k := Kind(ti);
			IF (k = S.eof) OR (k = S.begin) OR (k = S.end) OR (k = S.return) THEN EXIT
			ELSIF k = S.annotation THEN
				t := Tok(ti);
				IF P.IsModuleAnnotation(t.s^) THEN ContractCalls(c, t, FALSE)
				ELSIF c # NIL THEN ContractCalls(c, t, FALSE)
				ELSIF inType THEN INC(nAnn); Problem(t.line, "annotation of a type (record invariant) has no Formal equivalent in o7")
				ELSE pending.Add(t)
				END;
				INC(ti)
			ELSIF k = S.type THEN inType := TRUE; INC(ti)
			ELSIF (k = S.const) OR (k = S.var) THEN
				inType := FALSE; IF (k = S.var) & (c # NIL) THEN c.hasVar := TRUE END; INC(ti)
			ELSIF k = S.record THEN SkipRecord
			ELSIF (k = S.procedure) & IsProcDecl(ti) THEN
				inType := FALSE;
				IF (c # NIL) & (c.declPos < 0) THEN c.declPos := Off(Tok(ti)); c.declCol := Tok(ti).col END;
				Proc(pending); pending := A.NewList()
			ELSE INC(ti)
			END
		END;
		IF pending.len > 0 THEN
			INC(nAnn, pending.len);
			Problem(pending.Get(0)(S.Token).line, "annotation is not followed by a procedure")
		END;
		IF (c # NIL) & (c.declPos < 0) THEN c.declPos := Off(Tok(ti)); c.declCol := Tok(ti).col END
	END Decls;

	PROCEDURE Proc (pending: A.List);
		VAR c: Ctx; start, j, d, i, k: INTEGER; name: Str; bodyless: BOOLEAN; b: ObvStr.Builder; ind, s: Str; t: S.Token;
			save: Ctx; calls: A.Names;
	BEGIN
		start := ti; NEW(c); c.calls := A.NewNames(); c.ghosts := A.NewNames(); c.bound := A.NewNames(); c.declPos := -1;
		c.beginTok := -1; c.noBeginTok := -1; c.procCol := Tok(start).col;
		j := ti + 1; bodyless := FALSE;
		IF Kind(j) = S.arrow THEN bodyless := TRUE; INC(j) END;
		IF Kind(j) = S.lbrak THEN WHILE (Kind(j) # S.rbrak) & (Kind(j) # S.eof) DO INC(j) END; INC(j); bodyless := TRUE END;
		IF Kind(j) = S.lparen THEN	(* приёмник CP *)
			d := 0;
			REPEAT IF Kind(j) = S.lparen THEN INC(d) ELSIF Kind(j) = S.rparen THEN DEC(d) END; INC(j) UNTIL (d = 0) OR (Kind(j) = S.eof)
		END;
		name := Tok(j).s;
		d := 0;
		WHILE (Kind(j) # S.eof) & ~((d = 0) & (Kind(j) = S.semicolon)) DO
			IF Kind(j) = S.lparen THEN INC(d) ELSIF Kind(j) = S.rparen THEN DEC(d) END;
			IF (d = 0) & (IsId(j, "ABSTRACT") OR IsId(j, "EMPTY")) THEN bodyless := TRUE END;
			INC(j)
		END;
		ti := j + 1;
		c.pd := FindProc(name);
		save := cur; cur := c;
		IF bodyless THEN
			IF pending.len > 0 THEN INC(nAnn); Problem(pending.Get(0)(S.Token).line, "contract of a procedure without body (forward, ABSTRACT, EMPTY, code)") END;
			cur := save; RETURN
		END;
		FOR i := 0 TO pending.len - 1 DO ContractCalls(c, pending.Get(i)(S.Token), FALSE) END;
		Decls(c);
		IF Kind(ti) = S.begin THEN c.beginTok := ti; INC(ti); Stmts(c)
		ELSE c.noBeginTok := ti; Stmts(c)
		END;
		(* ti на END процедуры *)
		IF Kind(ti) = S.end THEN INC(ti) END;
		IF Kind(ti) = S.ident THEN INC(ti) END;
		IF (c.ghosts.len > 0) OR (c.calls.len > 0) THEN
			IF (c.ghosts.len > 0) OR (c.bound.len > 0) THEN
				b := ObvStr.NewBuilder(); IF c.hasVar THEN b.Add("  ") ELSE b.Add("VAR ") END;
				FOR i := 0 TO c.ghosts.len - 1 DO IF i > 0 THEN b.Add(", ") END; b.AddStr(c.ghosts.Get(i)) END;
				FOR i := 0 TO c.bound.len - 1 DO IF (i > 0) OR (c.ghosts.len > 0) THEN b.Add(", ") END; b.AddStr(c.bound.Get(i)) END;
				b.Add(": INTEGER;"); b.Char(0AX); s := LineIndent(c.declPos); b.AddStr(s);
				(* вставка в начало строки лексемы declPos (отступ строки сохраняется) *)
				AddEdit(c.declPos, 0, b.Done());
				calls := A.NewNames();	(* привязки — в начало блока *)
				FOR i := 0 TO c.ghosts.len - 1 DO
					b := ObvStr.NewBuilder(); b.AddStr(c.ghosts.Get(i)); b.Add(" := Formal.AnyInt()"); calls.Add(b.Done())
				END;
				FOR i := 0 TO c.calls.len - 1 DO calls.Add(c.calls.Get(i)) END;
				c.calls := calls
			END;
			IF c.beginTok >= 0 THEN
				t := Tok(c.beginTok + 1);
				IF (t.line > Tok(c.beginTok).line) & (t.kind # S.end) THEN ind := LineIndent(Off(t))
				ELSE b := ObvStr.NewBuilder(); Indent(Off(Tok(c.beginTok)), b); b.Add("  "); ind := b.Done()
				END;
				(* CP: ведущие ASSERT(c, n) — предусловия по соглашению BlackBox: блок после них, иначе они перестают быть
					ведущими *)
				k := c.beginTok;
				IF P.cpDialect THEN
					WHILE IsId(k + 1, "ASSERT") & (Kind(k + 2) = S.lparen) DO
						j := k + 2; d := 0;
						REPEAT IF Kind(j) = S.lparen THEN INC(d) ELSIF Kind(j) = S.rparen THEN DEC(d) END; INC(j) UNTIL (d = 0) OR (Kind(j) = S.eof);
						k := j - 1; IF Kind(j) = S.semicolon THEN k := j END
					END
				END;
				b := ObvStr.NewBuilder(); b.Char(0AX); b.AddStr(ind); b.AddStr(BlockText(c.calls, ind, ";"));
				IF (k # c.beginTok) & (Kind(k) # S.semicolon) THEN b := ObvStr.NewBuilder(); b.Char(";"); b.Char(0AX); b.AddStr(ind); b.AddStr(BlockText(c.calls, ind, "")) END;
				AddEdit(EndOff(Tok(k)), 0, b.Done())
			ELSE
				t := Tok(c.noBeginTok);
				ind := LineIndent(Off(t));
				b := ObvStr.NewBuilder(); b.Add("BEGIN"); b.Char(0AX); b.AddStr(ind); b.Add("  ");
				b.AddStr(BlockText(c.calls, ind, "")); b.Char(0AX); Spaces(t.col - 1, b);
				AddEdit(Off(t), 0, b.Done())
			END
		END;
		cur := save
	END Proc;

	PROCEDURE Module (): BOOLEAN;
		VAR modCtx: Ctx; b: ObvStr.Builder; t: S.Token; ind: Str; i: INTEGER; hasFormal: BOOLEAN; impTok: INTEGER;
	BEGIN
		ti := 0;
		IF Kind(0) # S.module THEN RETURN FALSE END;
		ti := 3;	(* MODULE Name ; *)
		hasFormal := FALSE; impTok := -1;
		IF Kind(ti) = S.import THEN
			impTok := ti;
			i := ti; WHILE (Kind(i) # S.semicolon) & (Kind(i) # S.eof) DO IF IsId(i, "Formal") THEN hasFormal := TRUE END; INC(i) END
		END;
		NEW(modCtx); modCtx.calls := A.NewNames(); modCtx.ghosts := A.NewNames(); modCtx.bound := A.NewNames(); modCtx.declPos := 0;
		cur := modCtx;
		Decls(NIL);
		IF Kind(ti) = S.begin THEN modCtx.beginTok := ti; INC(ti); Stmts(modCtx) ELSE modCtx.beginTok := -1; modCtx.noBeginTok := ti END;
		IF modCtx.ghosts.len > 0 THEN Problem(1, "FORALL in a module invariant has no Formal equivalent") END;
		IF hasFormal THEN Problem(1, "module already imports Formal") END;
		IF (nProblems = 0) & (edits.len > 0) OR (policy.len > 0) THEN
			IF policy.len > 0 THEN
				IF modCtx.beginTok >= 0 THEN
					t := Tok(modCtx.beginTok + 1);
					IF (t.line > Tok(modCtx.beginTok).line) & (t.kind # S.end) THEN ind := LineIndent(Off(t)) ELSE ind := ObvStr.New("  ") END;
					b := ObvStr.NewBuilder(); b.Char(0AX); b.AddStr(ind); b.AddStr(BlockText(policy, ind, ";"));
					AddEdit(EndOff(Tok(modCtx.beginTok)), 0, b.Done())
				ELSE
					t := Tok(modCtx.noBeginTok); ind := ObvStr.New("  ");
					b := ObvStr.NewBuilder(); b.Add("BEGIN"); b.Char(0AX); b.AddStr(ind); b.AddStr(BlockText(policy, ind, "")); b.Char(0AX);
					AddEdit(Off(t), 0, b.Done())
				END
			END;
			IF impTok >= 0 THEN AddEdit(EndOff(Tok(impTok)), 0, ObvStr.New(" Formal,"))
			ELSE AddEdit(EndOff(Tok(2)), 0, ObvStr.New(" IMPORT Formal;"))
			END
		END;
		RETURN TRUE
	END Module;

	(* --- вход ------------------------------------------------------------------------------------------ *)

	PROCEDURE Apply (): Str;
		VAR b: ObvStr.Builder; i, k, pos, n: INTEGER; e, x: Edit; done: POINTER TO ARRAY OF BOOLEAN; best: INTEGER;
	BEGIN
		(* правки по возрастанию позиции (при равной — в порядке добавления) *)
		n := edits.len; NEW(done, n + 1);
		b := ObvStr.NewBuilder(); pos := 0;
		FOR k := 0 TO n - 1 DO
			best := -1;
			FOR i := 0 TO n - 1 DO
				IF ~done[i] THEN
					x := edits.Get(i)(Edit);
					IF (best < 0) OR (x.pos < edits.Get(best)(Edit).pos) THEN best := i END
				END
			END;
			done[best] := TRUE; e := edits.Get(best)(Edit);
			WHILE pos < e.pos DO b.Char(src[pos]); INC(pos) END;
			b.AddStr(e.text);
			IF e.pos + e.len > pos THEN pos := e.pos + e.len END
		END;
		WHILE src[pos] # 0X DO b.Char(src[pos]); INC(pos) END;
		RETURN b.Done()
	END Apply;

	PROCEDURE MigrateText* (text: Str; cp: BOOLEAN; OUT out: Str; OUT status: INTEGER; OUT msgs: Str);
	(** status: 0 — переведён (out), 1 — нечего переводить, 3 — не переводится (msgs — причины), 2 — ошибка разбора *)
		VAR err: ObvErrors.Error; i, ln: INTEGER; t: S.Token; b: ObvStr.Builder;
	BEGIN
		out := NIL; src := text; problems := ObvStr.NewBuilder(); nProblems := 0; nAnn := 0; edits := A.NewList();
		policy := A.NewNames(); renN := 0; fresh := 0; ids := A.NewNames();
		fnNames := A.NewNames(); fnKinds := A.NewNames(); specCtx := FALSE; specBound := A.NewNames(); specParams := A.NewNames();
		(* начала строк *)
		nLines := 1; FOR i := 0 TO ObvStr.Len(src^) - 1 DO IF src[i] = 0AX THEN INC(nLines) END END;
		NEW(lineStart, nLines + 2); lineStart[1] := 0; ln := 1;
		FOR i := 0 TO ObvStr.Len(src^) - 1 DO IF src[i] = 0AX THEN INC(ln); lineStart[ln] := i + 1 END END;
		P.cpDialect := cp; mod := NIL;
		P.ParseModule(src, mod, err);
		IF err # NIL THEN mod := NIL; b := ObvStr.NewBuilder(); b.Add("parse error: "); ObvErrors.Format(err, b); msgs := b.Done(); status := 2; RETURN END;
		S.cp := cp; S.Lex(src, 0, toks, err);
		IF err # NIL THEN msgs := ObvStr.New("lex error"); status := 2; RETURN END;
		FOR i := 0 TO toks.len - 1 DO t := toks.Get(i); IF t.kind = S.ident THEN IF ids.Index(t.s^) < 0 THEN ids.Add(t.s) END END END;
		IF ~Module() THEN msgs := ObvStr.New("not a module"); status := 2; RETURN END;
		IF nAnn = 0 THEN status := 1; msgs := ObvStr.New("no annotations"); RETURN END;
		IF nProblems > 0 THEN status := 3; msgs := problems.Done(); RETURN END;
		out := Apply(); status := 0; msgs := ObvStr.New("")
	END MigrateText;

	PROCEDURE SourceErr* (text: Str; IN path: ARRAY OF CHAR; cp: BOOLEAN): ObvErrors.Error;
	(** этап 3 TASK.md 17: (*@ ... *) в исходнике .obn/.cp (не .def/.ann) — ошибка разбора на первом таком комментарии
		(NIL — нет); вызывающий (verify/check) завершает с кодом 2. Исключение — входы тестов внутреннего формата
		(флаг --internal-format) *)
		VAR n, i, k: INTEGER; err: ObvErrors.Error; tk: S.Tokens; t, first: S.Token; b: ObvStr.Builder;
	BEGIN
		n := ObvStr.Len(path);
		IF ~((n > 4) & (ObvStr.Sub(path, n - 4, 4)^ = ".obn") OR (n > 3) & (ObvStr.Sub(path, n - 3, 3)^ = ".cp")) THEN RETURN NIL END;
		S.cp := cp; S.Lex(text, 0, tk, err);
		IF err # NIL THEN RETURN NIL END;
		k := 0; first := NIL;
		FOR i := 0 TO tk.len - 1 DO t := tk.Get(i); IF t.kind = S.annotation THEN INC(k); IF first = NIL THEN first := t END END END;
		IF k = 0 THEN RETURN NIL END;
		b := ObvStr.NewBuilder(); b.Int(k);
		b.Add(" contract comment(s) (*@ ... *) in a source file: write contracts with Formal (IF Formal.check THEN ... END;");
		b.Add(" convert with bin/obv migrate-formal FILE); (*@ *) is only the internal format of .def stubs and .ann layers (TASK.md 17)");
		RETURN ObvErrors.New(ObvErrors.parse, b.Done(), first.line, first.col)
	END SourceErr;

	PROCEDURE SourceError* (text: Str; IN path: ARRAY OF CHAR; cp: BOOLEAN): Str;
	(** то же текстом «L:C: error: ...» (NIL — нет) *)
		VAR e: ObvErrors.Error; b: ObvStr.Builder;
	BEGIN
		e := SourceErr(text, path, cp);
		IF e = NIL THEN RETURN NIL END;
		b := ObvStr.NewBuilder(); b.Int(e.line); b.Char(":"); b.Int(e.col); b.Add(": error: "); b.AddStr(e.msg);
		RETURN b.Done()
	END SourceError;

	PROCEDURE GetPar (): Str;
		VAR p: DevCommanders.Par; rd: TextModels.Reader; b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); p := DevCommanders.par;
		IF p # NIL THEN
			DevCommanders.par := NIL;
			rd := p.text.NewReader(NIL); rd.SetPos(p.beg); rd.Read;
			WHILE (~rd.eot) & (rd.Pos() <= p.end) DO b.Char(rd.char); rd.Read END
		END;
		RETURN b.Done()
	END GetPar;

	PROCEDURE Run*;
	(** ObvMigrate.Run SRC DEST RESULT [--dialect=cp] *)
		VAR par, text, out, msgs: Str; args: A.Names; i, j, n, status: INTEGER; raw: ObvBuf.Buffer; b: ObvStr.Builder; cp: BOOLEAN;
	BEGIN
		par := GetPar(); args := A.NewNames(); n := ObvStr.Len(par^); i := 0;
		WHILE i < n DO
			IF par[i] <= " " THEN INC(i)
			ELSE j := i; WHILE (j < n) & (par[j] > " ") DO INC(j) END; args.Add(ObvStr.Sub(par^, i, j - i)); i := j
			END
		END;
		IF args.len < 3 THEN ObvRun.SetStatus(2); RETURN END;
		cp := (args.len > 3) & (args.Get(3)^ = "--dialect=cp");
		raw := ObvBuf.New();
		IF ~ObvJsonIo.ReadFile(args.Get(0)^, raw) THEN ObvRun.SetStatus(2); RETURN END;
		text := ObvStr.Decode(raw, TRUE);
		MigrateText(text, cp, out, status, msgs);
		IF status = 0 THEN
			raw := ObvBuf.New(); b := ObvStr.NewBuilder(); b.AddStr(out); b.Encode(raw);
			IF ~ObvJsonIo.WriteFile(args.Get(1)^, raw.data^, raw.len) THEN ObvRun.SetStatus(2); RETURN END
		END;
		raw := ObvBuf.New(); b := ObvStr.NewBuilder(); b.AddStr(msgs); b.Encode(raw);
		IF ~ObvJsonIo.WriteFile(args.Get(2)^, raw.data^, raw.len) THEN ObvRun.SetStatus(2); RETURN END;
		ObvRun.SetStatus(status)
	END Run;

END ObvMigrate.
