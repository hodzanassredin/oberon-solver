MODULE ObvStubGen;
(** Заглушки DEFINITION из исходников Component Pascal (active_bb), docs/findings/active_bb.md, ADR 0012 п. 21.
	Порт scripts/cp_stubgen.py (legacy) на CP: вывод байт в байт тот же.

		bin/obv stubgen ROOT OUTDIR Module...	(* и всё, что они импортируют (транзитивно) *)
		ObvStubGen.Run ROOT OUTDIR RESULT Module... | @FILE	(* FILE — имена модулей через пробелы/строки *)

	ROOT — дерево BlackBox (только чтение). Модуль ищется по правилу BlackBox: первое слово имени —
	подсистема (TextModels -> Text/Mod/Models.cp), имя из одного слова — System; варианты Mod64, затем Mod
	(ModActive/Mod64Active — если в Mod нет). Заглушка: CONST (все, и TRUE/FALSE модуля), TYPE (все — на закрытые
	ссылаются экспортные заголовки; поля записей без метки экспорта выброшены; флаг [union] остаётся — ADR 0012
	п. 34), экспортные VAR, заголовки процедур (методы — псевдопроцедуры T_M(приёмник; …),
	[code] — заголовок без байтов, без опережающих объявлений). Существующий файл перезаписывается, только если
	он сам сгенерирован (содержит "cp_stubgen.py"). Сообщения (как stderr Python) — в RESULT.
	Контракты из исходника — ADR 0012 п. 58 (ниже, «контракты из исходника»): тогда вывод расходится с cp_stubgen.py. *)

	IMPORT DevCommanders, TextModels, ObvStr, ObvBuf, ObvJsonIo, ObvRun, ObvO7Parse, ObvErrors, A := ObvAst, F := ObvFormal, ObvModInv;

	CONST marker = "cp_stubgen.py";

	TYPE
		Str = ObvStr.Str;
		Toks = POINTER TO RECORD a: POINTER TO ARRAY OF Str; n: INTEGER END;
		P = POINTER TO RECORD t: Toks; i: INTEGER END;
		GOracle = POINTER TO RECORD (ObvModInv.Oracle)	(* InferredInvariants *)
			m: A.Module;
			procs: A.List	(* of A.ProcDecl: все процедуры модуля, вложенные тоже *)
		END;

	VAR
		bad: BOOLEAN;	(* исключение Python (IndexError, AssertionError): модуль пропускается *)
		empty: Str;
		(* лексемы основного списка: строка исходника; аннотации (*@ ... *) — сбоку: текст, номер лексемы, за которой
			стоит аннотация (toks.n в момент чтения), строка *)
		tline: POINTER TO ARRAY OF INTEGER;
		anns: Toks; annIdx, annLine: POINTER TO ARRAY OF INTEGER;
		lnPos, lnCur: INTEGER;
		annUsed: POINTER TO ARRAY OF INTEGER;	(* 0 — свободна, 1 — отнесена/отброшена *)
		ncontracts: INTEGER;
		privFields: Toks;	(* закрытые поля записей модуля: в заглушке их нет — условие с ними не переносится *)
		privHit: Str;	(* последнее закрытое поле, из-за которого условие не перенесено; NIL — нет *)	(* перенесено контрактов в текущую заглушку *)
		(* контракты Formal (IF Formal.check THEN ... END) текущего модуля: ObvFormal при разборе исходника *)
		fcar: A.List;	(* of F.Carried; NIL — модуль не импортирует Formal или разбор не удался *)
		ferr: Str;	(* ошибка разбора (тогда контракты Formal не переносятся) *)
		fmod: Str;	(* имя модуля: префикс функций спецификаций в заглушке *)
		fal: Str;	(* псевдоним импорта Formal *)
		ftypes: A.Names;	(* процедуры-контракты процедурных типов (F.typeSpecs) *)
		pureOk, pureDone: Toks;	(* функции Formal.Pure, которые можно перенести; уже выписанные в заглушку *)
		annDir: ARRAY 1024 OF CHAR;	(* --annotations=DIR: слой аннотаций DIR/<Модуль>.ann (formal-module.md, раздел 19); "" — нет *)
		ghostWant: A.Names;	(* закрытые поля из контрактов Formal модуля с машиной состояний (F.States): в заглушку — поле f-
			и (*@ ghost field T.f: spec *) (TASK.md 16: протокол между модулями) *)
		ghostAnn: Toks;	(* выписанные аннотации ghost field *)
		curType: Str;	(* тип, разбираемый FilterType (секция TYPE) *)
		expVars: Toks;	(* экспортные переменные модуля: контракты над ними переносятся (клиент видит их в заглушке) *)
		variants: ARRAY 5, 16 OF CHAR;	(* порядок вариантов каталога (--order=); пустая строка — конец *)

	(* --- списки лексем --------------------------------------------------- *)

	PROCEDURE NewToks (): Toks;
		VAR t: Toks;
	BEGIN
		NEW(t); NEW(t.a, 16); t.n := 0;
		RETURN t
	END NewToks;

	PROCEDURE Add (t: Toks; s: Str);
		VAR na: POINTER TO ARRAY OF Str; i: INTEGER;
	BEGIN
		IF t.n = LEN(t.a^) THEN
			NEW(na, 2 * t.n); FOR i := 0 TO t.n - 1 DO na[i] := t.a[i] END; t.a := na
		END;
		t.a[t.n] := s; INC(t.n)
	END Add;

	PROCEDURE AddS (t: Toks; IN s: ARRAY OF CHAR);
	BEGIN
		Add(t, ObvStr.New(s))
	END AddS;

	PROCEDURE AddAll (t, u: Toks);
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO u.n - 1 DO Add(t, u.a[i]) END
	END AddAll;

	PROCEDURE At (t: Toks; i: INTEGER): Str;
	(* toks[i] Python: вне списка — IndexError (bad) *)
	BEGIN
		IF (i < 0) OR (i >= t.n) THEN bad := TRUE; RETURN empty END;
		RETURN t.a[i]
	END At;

	PROCEDURE Is (s: Str; IN w: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN s^ = w
	END Is;

	PROCEDURE Join (t: Toks; from, to: INTEGER; IN sep: ARRAY OF CHAR; b: ObvStr.Builder);
	(* sep.join(t[from:to]) *)
		VAR i: INTEGER;
	BEGIN
		FOR i := from TO to - 1 DO
			IF i > from THEN b.Add(sep) END;
			b.AddStr(t.a[i])
		END
	END Join;

	PROCEDURE Letter (s: Str): BOOLEAN;
	(* re.match(r"[A-Za-z_]", s) *)
	BEGIN
		RETURN (s[0] >= "A") & (s[0] <= "Z") OR (s[0] >= "a") & (s[0] <= "z") OR (s[0] = "_")
	END Letter;

	(* --- лексер ----------------------------------------------------------- *)

	PROCEDURE IsDigit (c: CHAR): BOOLEAN;
	BEGIN
		RETURN (c >= "0") & (c <= "9")
	END IsDigit;

	PROCEDURE IsAlpha (c: CHAR): BOOLEAN;
	BEGIN
		RETURN (c >= "A") & (c <= "Z") OR (c >= "a") & (c <= "z") OR (c = "_")
	END IsAlpha;

	PROCEDURE IsHex (c: CHAR): BOOLEAN;
	BEGIN
		RETURN IsDigit(c) OR (c >= "A") & (c <= "F") OR (c >= "a") & (c <= "f")
	END IsHex;

	PROCEDURE LineAt (IN text: ARRAY OF CHAR; off: INTEGER): INTEGER;
	(* номер строки (с 1) смещения off; смещения не убывают *)
	BEGIN
		WHILE lnPos < off DO IF text[lnPos] = 0AX THEN INC(lnCur) END; INC(lnPos) END;
		RETURN lnCur
	END LineAt;

	PROCEDURE PutInt (VAR a: POINTER TO ARRAY OF INTEGER; k, v: INTEGER);
		VAR na: POINTER TO ARRAY OF INTEGER; i: INTEGER;
	BEGIN
		IF k >= LEN(a^) THEN
			NEW(na, 2 * k + 16); FOR i := 0 TO LEN(a^) - 1 DO na[i] := a[i] END; a := na
		END;
		a[k] := v
	END PutInt;

	PROCEDURE Tokenize (IN text: ARRAY OF CHAR; n: INTEGER): Toks;
		VAR toks: Toks; i, j, e, depth, start: INTEGER; c, q: CHAR;
	BEGIN
		toks := NewToks(); i := 0;
		NEW(tline, 64); anns := NewToks(); NEW(annIdx, 16); NEW(annLine, 16); lnPos := 0; lnCur := 1; ncontracts := 0; privFields := NewToks(); privHit := NIL;
		WHILE i < n DO
			c := text[i];
			IF (c = "(") & (i + 1 < n) & (text[i + 1] = "*") THEN
				start := i; depth := 1; INC(i, 2);
				WHILE (i < n) & (depth > 0) DO
					IF (text[i] = "(") & (i + 1 < n) & (text[i + 1] = "*") THEN INC(depth); INC(i, 2)
					ELSIF (text[i] = "*") & (i + 1 < n) & (text[i + 1] = ")") THEN DEC(depth); INC(i, 2)
					ELSE INC(i)
					END
				END;
				IF (start + 2 < n) & (text[start + 2] = "@") THEN
					PutInt(annIdx, anns.n, toks.n); PutInt(annLine, anns.n, LineAt(text, start));
					Add(anns, ObvStr.Sub(text, start, i - start))
				END
			ELSIF ObvStr.IsSpace(c) THEN
				WHILE (i < n) & ObvStr.IsSpace(text[i]) DO INC(i) END
			ELSE
				j := i;
				IF (c = 22X) OR (c = "'") THEN
					q := c; j := i + 1;
					WHILE (j < n) & (text[j] # q) DO INC(j) END;
					IF j < n THEN j := j + 1 ELSE j := i + 1 END	(* без пары — одиночный знак *)
				ELSIF IsAlpha(c) THEN
					j := i + 1; WHILE (j < n) & (IsAlpha(text[j]) OR IsDigit(text[j])) DO INC(j) END
				ELSIF IsDigit(c) THEN
					j := i + 1; WHILE (j < n) & IsHex(text[j]) DO INC(j) END;
					IF (j < n) & (text[j] = ".") & ~((j + 1 < n) & (text[j + 1] = ".")) THEN
						INC(j); WHILE (j < n) & IsDigit(text[j]) DO INC(j) END;
						IF (j < n) & ((text[j] = "E") OR (text[j] = "e") OR (text[j] = "D") OR (text[j] = "d")) THEN
							e := j + 1;
							IF (e < n) & ((text[e] = "+") OR (text[e] = "-")) THEN INC(e) END;
							IF (e < n) & IsDigit(text[e]) THEN
								WHILE (e < n) & IsDigit(text[e]) DO INC(e) END;
								j := e
							END
						END
					ELSIF (j < n) & ((text[j] = "H") OR (text[j] = "X") OR (text[j] = "L") OR (text[j] = "R")) THEN INC(j)
					END
				ELSIF (i + 1 < n) & ((c = ":") OR (c = "<") OR (c = ">")) & (text[i + 1] = "=")
					OR (c = ".") & (i + 1 < n) & (text[i + 1] = ".") THEN
					j := i + 2
				ELSE j := i + 1
				END;
				PutInt(tline, toks.n, LineAt(text, i));
				Add(toks, ObvStr.Sub(text, i, j - i)); i := j
			END
		END;
		NEW(annUsed, anns.n + 1); FOR j := 0 TO anns.n DO annUsed[j] := 0 END;
		RETURN toks
	END Tokenize;

	(* --- разбор ----------------------------------------------------------- *)

	PROCEDURE Peek (p: P; k: INTEGER): Str;
	BEGIN
		IF p.i + k < p.t.n THEN RETURN p.t.a[p.i + k] END;
		RETURN empty
	END Peek;

	PROCEDURE Next (p: P): Str;
		VAR s: Str;
	BEGIN
		s := Peek(p, 0); INC(p.i);
		RETURN s
	END Next;

	PROCEDURE AtEnd (p: P): BOOLEAN;
	(* Python здесь зациклился бы (next() в конце даёт ""); здесь — ошибка *)
	BEGIN
		IF p.i >= p.t.n THEN bad := TRUE END;
		RETURN bad
	END AtEnd;

	PROCEDURE UntilSemicolon (p: P): Toks;
	(* лексемы до ';' на нулевой глубине (RECORD..END, скобки) *)
		VAR out: Toks; depth: INTEGER; s: Str;
	BEGIN
		out := NewToks(); depth := 0;
		WHILE Peek(p, 0)^ # "" DO
			s := Peek(p, 0);
			IF (depth = 0) & Is(s, ";") THEN s := Next(p); RETURN out END;
			IF Is(s, "(") OR Is(s, "[") OR Is(s, "{") OR Is(s, "RECORD") THEN INC(depth)
			ELSIF Is(s, ")") OR Is(s, "]") OR Is(s, "}") OR Is(s, "END") THEN DEC(depth)
			END;
			Add(out, Next(p))
		END;
		RETURN out
	END UntilSemicolon;

	PROCEDURE^ Index (t: Toks; s: Str): INTEGER;

	PROCEDURE FilterType (toks: Toks): Toks;
	(* поля записей без метки экспорта выбрасываются *)
		VAR out, ft, names: Toks; i, depth: INTEGER; s: Str; b: ObvStr.Builder;
	BEGIN
		out := NewToks(); i := 0;
		WHILE ~bad & (i < toks.n) DO
			s := toks.a[i];
			IF Is(s, "RECORD") THEN
				Add(out, s); INC(i);
				IF (i < toks.n) & Is(toks.a[i], "[") THEN	(* флаг записи [untagged], [union], ["{GUID}"] *)
					WHILE ~bad & ~Is(At(toks, i), "]") & ~bad DO Add(out, toks.a[i]); INC(i) END;
					IF bad THEN RETURN out END;
					Add(out, toks.a[i]); INC(i)
				END;
				IF (i < toks.n) & Is(toks.a[i], "(") THEN
					WHILE ~bad & ~Is(At(toks, i), ")") & ~bad DO Add(out, toks.a[i]); INC(i) END;
					IF bad THEN RETURN out END;
					Add(out, toks.a[i]); INC(i)
				END;
				WHILE ~bad & (i < toks.n) & ~Is(toks.a[i], "END") DO
					IF Is(toks.a[i], ";") THEN INC(i)
					ELSE
						names := NewToks();
						WHILE ~bad & ~Is(At(toks, i), ":") & ~bad DO
							IF Letter(toks.a[i]) & (i + 1 < toks.n) & (Is(toks.a[i + 1], "*") OR Is(toks.a[i + 1], "-")) THEN
								b := ObvStr.NewBuilder(); b.AddStr(toks.a[i]); b.AddStr(toks.a[i + 1]); Add(names, b.Done())
							ELSIF Letter(toks.a[i]) & (ghostWant # NIL) & (ghostWant.Index(toks.a[i]^) >= 0) & (curType # NIL) THEN
								b := ObvStr.NewBuilder(); b.AddStr(toks.a[i]); b.Char("-"); Add(names, b.Done());
								b := ObvStr.NewBuilder(); b.Add("  (*@ ghost field "); b.AddStr(curType); b.Char("."); b.AddStr(toks.a[i]); b.Add(": spec *)");
								IF Index(ghostAnn, b.Done()) < 0 THEN Add(ghostAnn, b.Done()) END
							ELSIF Letter(toks.a[i]) & (privFields # NIL) & (Index(privFields, toks.a[i]) < 0) THEN Add(privFields, toks.a[i])
							END;
							INC(i)
						END;
						IF bad THEN RETURN out END;
						INC(i);
						ft := NewToks(); depth := 0;
						WHILE (i < toks.n) & ~((depth = 0) & (Is(toks.a[i], ";") OR Is(toks.a[i], "END"))) DO
							s := toks.a[i];
							IF Is(s, "(") OR Is(s, "[") OR Is(s, "RECORD") THEN INC(depth)
							ELSIF Is(s, ")") OR Is(s, "]") OR Is(s, "END") THEN DEC(depth)
							END;
							Add(ft, s); INC(i)
						END;
						IF names.n > 0 THEN
							b := ObvStr.NewBuilder(); Join(names, 0, names.n, ", ", b);
							Add(out, b.Done()); AddS(out, ":"); AddAll(out, FilterType(ft)); AddS(out, ";")
						END
					END
				END;
				AddS(out, "END"); INC(i)
			ELSE Add(out, s); INC(i)
			END
		END;
		RETURN out
	END FilterType;

	PROCEDURE NoFlags (toks: Toks): Toks;
	(* системные флаги [ccall], [nil], [untagged], ["имя"] выбрасываются *)
		VAR out: Toks; i: INTEGER;
	BEGIN
		out := NewToks(); i := 0;
		WHILE i < toks.n DO
			IF Is(toks.a[i], "[") & (i + 2 < toks.n) & Is(toks.a[i + 2], "]") & ~IsDigit(toks.a[i + 1][0])
				& ~Is(toks.a[i + 1], "union") THEN INC(i, 3)	(* [union] остаётся: перекрытие полей, запись без полей (ObvO7Parse) *)
			ELSE Add(out, toks.a[i]); INC(i)
			END
		END;
		RETURN out
	END NoFlags;

	PROCEDURE SkipBody (p: P; name: Str);
		VAR s: Str;
	BEGIN
		WHILE Peek(p, 0)^ # "" DO
			IF Is(Peek(p, 0), "END") & (Peek(p, 1)^ = name^) & Is(Peek(p, 2), ";") THEN INC(p.i, 3); RETURN END;
			s := Next(p)
		END
	END SkipBody;

	PROCEDURE CodeHeader (hdr: Toks);
	(* PROCEDURE [code] P* (…): T 0FAH, …; — в hdr остаются (…) и «: T» *)
		VAR i, depth: INTEGER;
	BEGIN
		i := 0;
		IF (hdr.n > 0) & Is(hdr.a[0], "(") THEN
			depth := 0;
			LOOP
				IF i >= hdr.n THEN EXIT END;
				IF Is(hdr.a[i], "(") THEN INC(depth) ELSIF Is(hdr.a[i], ")") THEN DEC(depth); IF depth = 0 THEN INC(i); EXIT END END;
				INC(i)
			END
		END;
		IF (i < hdr.n) & Is(hdr.a[i], ":") THEN
			INC(i, 2);
			IF (i + 1 < hdr.n) & Is(hdr.a[i], ".") THEN INC(i, 2) END
		END;
		IF i < hdr.n THEN hdr.n := i END
	END CodeHeader;

	PROCEDURE Line (b: ObvStr.Builder; IN s: ARRAY OF CHAR);
	BEGIN
		b.Add(s); b.Char(0AX)
	END Line;

	(* --- контракты из исходника (ADR 0012 п. 58) ---------------------------
		Аннотации (*@ ... *) переносятся туда, куда их относит разбор исходника (ObvO7Parse): перед PROCEDURE
		и между заголовком и BEGIN (кроме вложенных процедур) — к процедуре; в секции TYPE перед именем — к типу;
		модульные (module/global/object invariant, ghost field) — в начало заглушки. ASSERT с кодом 20..59 в начале
		тела — requires, 60..99 в конце — ensures (роли ObvRolesCP), если условие говорит только о параметрах,
		константах, типах и стандартных функциях. Импортированный контракт вызывающий принимает на веру:
		он верен, только если сам модуль проверен (bin/obv verify). Каждый перенесённый контракт помечен
		строкой исходника. *)

	PROCEDURE IntsFlag (VAR a: POINTER TO ARRAY OF INTEGER; k: INTEGER): INTEGER;
	BEGIN
		IF k >= LEN(a^) THEN RETURN 0 END;
		RETURN a[k]
	END IntsFlag;

	PROCEDURE Builtin (s: Str): BOOLEAN;
	BEGIN
		RETURN Is(s, "LEN") OR Is(s, "DISJOINT") OR Is(s, "PACKED") OR Is(s, "ABS") OR Is(s, "ODD") OR Is(s, "ORD") OR Is(s, "CHR") OR Is(s, "MIN")
			OR Is(s, "MAX") OR Is(s, "ENTIER") OR Is(s, "SHORT") OR Is(s, "LONG") OR Is(s, "ASH") OR Is(s, "CAP")
			OR Is(s, "BITS") OR Is(s, "SIZE") OR Is(s, "OR") OR Is(s, "DIV") OR Is(s, "MOD") OR Is(s, "IN") OR Is(s, "IS")
			OR Is(s, "NIL") OR Is(s, "TRUE") OR Is(s, "FALSE") OR Is(s, "INF")
	END Builtin;

	PROCEDURE Index (t: Toks; s: Str): INTEGER;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO t.n - 1 DO IF t.a[i]^ = s^ THEN RETURN i END END;
		RETURN -1
	END Index;

	PROCEDURE Params (h: Toks; names, modes: Toks);
	(* имена и режимы ("", VAR, IN, OUT) формальных параметров заголовка h = ( ... ) ... *)
		VAR i, depth: INTEGER; mode: Str;
	BEGIN
		IF (h.n = 0) OR ~Is(h.a[0], "(") THEN RETURN END;
		i := 1;
		WHILE (i < h.n) & ~Is(h.a[i], ")") DO
			mode := empty;
			IF Is(h.a[i], "VAR") OR Is(h.a[i], "IN") OR Is(h.a[i], "OUT") THEN mode := h.a[i]; INC(i) END;
			WHILE (i < h.n) & ~Is(h.a[i], ":") DO
				IF Is(h.a[i], "[") THEN WHILE (i < h.n) & ~Is(h.a[i], "]") DO INC(i) END
				ELSIF Letter(h.a[i]) THEN Add(names, h.a[i]); Add(modes, mode)
				END;
				INC(i)
			END;
			INC(i); depth := 0;
			WHILE (i < h.n) & ~((depth = 0) & (Is(h.a[i], ";") OR Is(h.a[i], ")"))) DO
				IF Is(h.a[i], "(") OR Is(h.a[i], "RECORD") THEN INC(depth)
				ELSIF Is(h.a[i], ")") OR Is(h.a[i], "END") THEN DEC(depth)
				END;
				INC(i)
			END;
			IF (i < h.n) & Is(h.a[i], ";") THEN INC(i) END
		END
	END Params;

	PROCEDURE AssertAt (t: Toks; j, lim: INTEGER; OUT cf, ct, code, after: INTEGER): BOOLEAN;
	(* ASSERT ( cond , code ) с началом j: условие t[cf..ct), код — десятичный литерал *)
		VAR i, depth, comma, k: INTEGER; s: Str;
	BEGIN
		cf := 0; ct := 0; code := -1; after := 0;
		IF (j + 1 >= lim) OR ~Is(t.a[j], "ASSERT") OR ~Is(t.a[j + 1], "(") THEN RETURN FALSE END;
		i := j + 1; depth := 0; comma := -1;
		LOOP
			IF i >= lim THEN RETURN FALSE END;
			s := t.a[i];
			IF Is(s, "(") OR Is(s, "[") OR Is(s, "{") THEN INC(depth)
			ELSIF Is(s, ")") OR Is(s, "]") OR Is(s, "}") THEN DEC(depth); IF depth = 0 THEN EXIT END
			ELSIF (depth = 1) & Is(s, ",") THEN comma := i
			END;
			INC(i)
		END;
		IF (comma < 0) OR (i # comma + 2) THEN RETURN FALSE END;
		s := t.a[comma + 1]; code := 0; k := 0;
		WHILE s[k] # 0X DO
			IF ~IsDigit(s[k]) OR (k > 6) THEN code := -1; RETURN FALSE END;
			code := code * 10 + ORD(s[k]) - ORD("0"); INC(k)
		END;
		cf := j + 2; ct := comma; after := i + 1;
		RETURN TRUE
	END AssertAt;

	PROCEDURE StmtStart (s: Str): BOOLEAN;
	BEGIN
		RETURN Is(s, ";") OR Is(s, "BEGIN") OR Is(s, "THEN") OR Is(s, "ELSE") OR Is(s, "DO") OR Is(s, "REPEAT")
			OR Is(s, "|") OR Is(s, "LOOP") OR Is(s, ":")
	END StmtStart;

	PROCEDURE Modified (t: Toks; name: Str; from, to: INTEGER): BOOLEAN;
	(* параметр-значение может измениться в теле t[from..to): присваивание (имя в начале оператора) или
		фактический параметр (возможно, VAR) *)
		VAR i: INTEGER;
	BEGIN
		FOR i := from TO to - 1 DO
			IF (t.a[i]^ = name^) & (i > 0) & ~Is(t.a[i - 1], ".") THEN
				IF StmtStart(t.a[i - 1]) THEN RETURN TRUE END;
				IF (Is(t.a[i - 1], "(") OR Is(t.a[i - 1], ",")) & (i + 1 < to) & (Is(t.a[i + 1], ")") OR Is(t.a[i + 1], ",")) THEN
					RETURN TRUE
				END
			END
		END;
		RETURN FALSE
	END Modified;

	PROCEDURE CondOk (t: Toks; cf, ct: INTEGER; post: BOOLEAN; names, modes, aliases, cnames, tnames: Toks;
		bf, bt: INTEGER): BOOLEAN;
	(* условие говорит только о параметрах (requires: не OUT; ensures: параметр-значение не меняется в теле),
		константах, типах, стандартных функциях и константах/типах импортированных модулей *)
		VAR i, k: INTEGER; s: Str;
	BEGIN
		i := cf;
		WHILE i < ct DO
			s := t.a[i];
			(* не выражается в заглушке: вызов метода (v.Domain()); проверка типа p IS T / p IS M.T переносится — загрузчик
				разрешает имя типа в контексте заглушки (ObvSemCore.FoldIs), T и M — среди tnames/aliases ниже *)
			IF Is(s, "(") & (i >= cf + 2) & Letter(t.a[i - 1]) & Is(t.a[i - 2], ".") THEN RETURN FALSE END;
			IF Letter(s) & (i > cf) & Is(t.a[i - 1], ".") & (Index(privFields, s) >= 0) THEN privHit := s; RETURN FALSE END;
			IF Letter(s) & ~((i > cf) & Is(t.a[i - 1], ".")) THEN
				k := Index(names, s);
				IF k >= 0 THEN
					IF ~post & Is(modes.a[k], "OUT") & ~((i >= cf + 2) & Is(t.a[i - 1], "(") & Is(t.a[i - 2], "LEN")) THEN
						RETURN FALSE	(* OUT на входе не определён; LEN(s) — определён *)
					END;
					IF post & Is(modes.a[k], "") & Modified(t, s, bf, bt) THEN RETURN FALSE END;
					IF (i + 1 < ct) & Is(t.a[i + 1], "(") THEN RETURN FALSE END	(* вызов процедурной переменной *)
				ELSIF Builtin(s) OR (Index(cnames, s) >= 0) OR (Index(tnames, s) >= 0) THEN
				ELSIF (Index(aliases, s) >= 0) & ~Is(s, "SYSTEM") & (i + 2 < ct) & Is(t.a[i + 1], ".")
					& ((i + 3 >= ct) OR ~Is(t.a[i + 3], "(")) THEN
					INC(i, 2)
				ELSE RETURN FALSE
				END
			END;
			INC(i)
		END;
		RETURN TRUE
	END CondOk;

	PROCEDURE Note (o: ObvStr.Builder; rel: Str; line: INTEGER; IN what: ARRAY OF CHAR);
	BEGIN
		o.Char(0AX); o.Add("    (* "); o.AddStr(rel); o.Char(":"); o.Int(line); o.Add(what); o.Add(" *)")
	END Note;

	PROCEDURE AssertContract (t: Toks; j, cf, ct, code: INTEGER; post: BOOLEAN; names, modes, aliases, cnames, tnames: Toks;
		bf, bt: INTEGER; rel: Str; o: ObvStr.Builder);
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(": ASSERT code "); b.Int(code);
		privHit := NIL;
		IF CondOk(t, cf, ct, post, names, modes, aliases, cnames, tnames, bf, bt) THEN
			Note(o, rel, IntsFlag(tline, j), b.Done()^);
			o.Char(0AX); o.Add("    (*@ ");
			IF post THEN o.Add("ensures: ") ELSE o.Add("requires: ") END;
			Join(t, cf, ct, " ", o); o.Add(" *)"); INC(ncontracts)
		ELSE
			IF privHit # NIL THEN b.Add(" not carried: private field "); b.AddStr(privHit)
			ELSE b.Add(" not carried: mentions state other than parameters/constants")
			END;
			Note(o, rel, IntsFlag(tline, j), b.Done()^)
		END
	END AssertContract;

	PROCEDURE PrivInText (IN s: ARRAY OF CHAR): Str;
	(* первое закрытое поле записи модуля в тексте аннотации (селектор .f после имени, ')' , ']' или '^'); NIL — нет *)
		VAR i, j: INTEGER; c: CHAR; b: ObvStr.Builder; f: Str;
	BEGIN
		i := 1;
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			c := s[i - 1];
			IF (s[i] = ".") & ((c >= "a") & (c <= "z") OR (c >= "A") & (c <= "Z") OR (c >= "0") & (c <= "9") OR (c = "_")
				OR (c = ")") OR (c = "]") OR (c = "^")) THEN
				j := i + 1; b := ObvStr.NewBuilder();
				WHILE (j < LEN(s)) & ((s[j] >= "a") & (s[j] <= "z") OR (s[j] >= "A") & (s[j] <= "Z") OR (s[j] >= "0") & (s[j] <= "9")
					OR (s[j] = "_")) DO b.Char(s[j]); INC(j) END;
				f := b.Done();
				IF (f[0] # 0X) & (Index(privFields, f) >= 0) THEN RETURN f END
			END;
			INC(i)
		END;
		RETURN NIL
	END PrivInText;

	PROCEDURE CarryAnn (k: INTEGER; rel: Str; o: ObvStr.Builder; IN indent: ARRAY OF CHAR);
	(* аннотация anns[k] с пометкой строки исходника; с закрытым полем записи — только заметка (в заглушке поля нет) *)
		VAR f: Str;
	BEGIN
		f := PrivInText(anns.a[k]^);
		IF f # NIL THEN
			o.Char(0AX); o.Add(indent); o.Add("(* "); o.AddStr(rel); o.Char(":"); o.Int(annLine[k]); o.Add(" not carried: private field ");
			o.AddStr(f); o.Add(" *)"); annUsed[k] := 1; RETURN
		END;
		o.Char(0AX); o.Add(indent); o.Add("(* "); o.AddStr(rel); o.Char(":"); o.Int(annLine[k]); o.Add(" *)");
		o.Char(0AX); o.Add(indent); o.AddStr(anns.a[k]); annUsed[k] := 1; INC(ncontracts)
	END CarryAnn;

	PROCEDURE AnnModule (k: INTEGER): BOOLEAN;
		VAR s: Str;
	BEGIN
		s := ObvStr.Sub(anns.a[k]^, 3, ObvStr.Len(anns.a[k]^) - 5);
		RETURN ObvO7Parse.IsModuleAnnotation(s^)
	END AnnModule;

	PROCEDURE ProcContracts (t: Toks; pstart, hdrEnd, bodyEnd: INTEGER; hasBody, carry: BOOLEAN; names, modes,
		aliases, cnames, tnames: Toks; rel: Str; o: ObvStr.Builder);
	(* контракты процедуры в o (строки после заголовка): аннотации до PROCEDURE и между заголовком и BEGIN,
		ASSERT-пред/постусловия; carry = FALSE — аннотации только помечаются использованными *)
		VAR k, i, begin, nf, ne, j, cf, ct, code, after, tail, rlast, nret, depth: INTEGER;
			nstart, nend: POINTER TO ARRAY OF INTEGER; inNested, ok: BOOLEAN; posts: Toks; pb: ObvStr.Builder; nm: Str;
	BEGIN
		(* до PROCEDURE: модульные — в начало заглушки, прочие — процедуре *)
		FOR k := 0 TO anns.n - 1 DO
			IF (annUsed[k] = 0) & (annIdx[k] <= pstart) THEN
				IF AnnModule(k) THEN	(* остаётся до конца модуля *)
				ELSIF carry THEN CarryAnn(k, rel, o, "    ")
				ELSE annUsed[k] := 1
				END
			END
		END;
		(* вложенные процедуры и BEGIN *)
		NEW(nstart, 8); NEW(nend, 8); nf := 0; begin := bodyEnd; i := hdrEnd;
		IF hasBody THEN
			WHILE i < bodyEnd DO
				IF Is(t.a[i], "BEGIN") THEN begin := i; i := bodyEnd
				ELSIF Is(t.a[i], "PROCEDURE") THEN
					PutInt(nstart, nf, i); INC(i);
					WHILE (i < bodyEnd) & Is(t.a[i], "[") DO WHILE (i < bodyEnd) & ~Is(t.a[i], "]") DO INC(i) END; INC(i) END;
					IF (i < bodyEnd) & Is(t.a[i], "^") THEN
						WHILE (i < bodyEnd) & ~Is(t.a[i], ";") DO INC(i) END; INC(i)
					ELSIF i < bodyEnd THEN
						nm := t.a[i];
						WHILE (i + 2 < bodyEnd) & ~(Is(t.a[i], "END") & (t.a[i + 1]^ = nm^) & Is(t.a[i + 2], ";")) DO INC(i) END;
						INC(i, 3)
					END;
					PutInt(nend, nf, i); INC(nf)
				ELSE INC(i)
				END
			END
		END;
		(* между заголовком и BEGIN (для процедур без тела — сразу за заголовком) *)
		FOR k := 0 TO anns.n - 1 DO
			IF (annUsed[k] = 0) & (annIdx[k] >= hdrEnd) & (annIdx[k] <= begin) THEN
				inNested := FALSE;
				FOR j := 0 TO nf - 1 DO IF (annIdx[k] > nstart[j]) & (annIdx[k] < nend[j]) THEN inNested := TRUE END END;
				IF ~inNested THEN
					IF carry THEN CarryAnn(k, rel, o, "    ") ELSE annUsed[k] := 1 END
				END
			END
		END;
		IF ~hasBody OR (begin >= bodyEnd) OR ~carry THEN RETURN END;
		(* ведущие ASSERT 20..59 *)
		j := begin + 1;
		WHILE AssertAt(t, j, bodyEnd, cf, ct, code, after) & (code >= 20) & (code <= 59) DO
			AssertContract(t, j, cf, ct, code, FALSE, names, modes, aliases, cnames, tnames, begin + 1, bodyEnd, rel, o);
			IF (after < bodyEnd) & Is(t.a[after], ";") THEN j := after + 1 ELSE j := bodyEnd END
		END;
		(* замыкающие ASSERT 60..99: только без досрочного RETURN (ObvCpLower снимает их роль) *)
		nret := 0; rlast := -1;
		FOR i := begin + 1 TO bodyEnd - 1 DO IF Is(t.a[i], "RETURN") THEN INC(nret); rlast := i END END;
		tail := bodyEnd; ok := TRUE;
		IF nret > 1 THEN ok := FALSE
		ELSIF nret = 1 THEN
			FOR i := rlast + 1 TO bodyEnd - 1 DO
				IF Is(t.a[i], "END") OR Is(t.a[i], ";") & (i # bodyEnd - 1) THEN ok := FALSE END
			END;
			tail := rlast
		END;
		IF ~ok THEN
			FOR i := begin + 1 TO bodyEnd - 1 DO
				IF AssertAt(t, i, bodyEnd, cf, ct, code, after) & (code >= 60) & (code <= 99) THEN ok := TRUE END
			END;
			IF ok THEN Note(o, rel, IntsFlag(tline, begin), ": postcondition ASSERTs not carried: early RETURN") END;
			RETURN
		END;
		posts := NewToks(); pb := ObvStr.NewBuilder();
		k := tail - 1; IF (k > begin) & Is(t.a[k], ";") THEN DEC(k) END;
		LOOP
			IF (k <= begin + 2) OR ~Is(t.a[k], ")") THEN EXIT END;
			i := k; depth := 0;
			LOOP
				IF i <= begin THEN EXIT END;
				IF Is(t.a[i], ")") OR Is(t.a[i], "]") OR Is(t.a[i], "}") THEN INC(depth)
				ELSIF Is(t.a[i], "(") OR Is(t.a[i], "[") OR Is(t.a[i], "{") THEN DEC(depth); IF depth = 0 THEN EXIT END
				END;
				DEC(i)
			END;
			j := i - 1;
			IF (j <= begin) OR ~(Is(t.a[j - 1], ";") OR Is(t.a[j - 1], "BEGIN")) THEN EXIT END;
			IF ~AssertAt(t, j, tail, cf, ct, code, after) OR (after # k + 1) OR (code < 60) OR (code > 99) THEN EXIT END;
			pb := ObvStr.NewBuilder();
			AssertContract(t, j, cf, ct, code, TRUE, names, modes, aliases, cnames, tnames, begin + 1, bodyEnd, rel, pb);
			Add(posts, pb.Done());
			IF Is(t.a[j - 1], "BEGIN") THEN EXIT END;
			k := j - 2
		END;
		FOR i := posts.n - 1 TO 0 BY -1 DO o.AddStr(posts.a[i]) END
	END ProcContracts;

	(* --- контракты Formal (docs/discussion/formal-module.md) ---------------
		Модуль, импортирующий Formal, разбирается ObvO7Parse (CP): ObvFormal превращает блоки IF Formal.check в
		requires/ensures экспортных процедур и в функции спецификаций (Formal.Pure). Предложение переносится в
		заглушку как (*@ requires/ensures: ... *) по той же политике, что ASSERT: только параметры (requires — не OUT;
		ensures — параметр-значение не меняется в теле), константы, типы, стандартные функции, константы/типы
		импортированных модулей, переменные кванторов, result, old и функции Formal.Pure, которые сами переносимы
		(определение и мера — только параметры, стандартные функции и такие же функции; без констант: в модуле
		клиента их имена другие). Функции выписываются в заглушку как function:/definition:/measure: с префиксом
		«Модуль_» (клиент собирает их в свою таблицу функций спецификаций, ObvStubs.specHook; совпадение имени — ошибка). *)

	PROCEDURE FormalParse (IN text: ARRAY OF CHAR; n: INTEGER);
		VAR m: A.Module; err: ObvErrors.Error; saved: BOOLEAN; b: ObvStr.Builder;
	BEGIN
		fcar := NIL; ferr := NIL;
		saved := ObvO7Parse.cpDialect; ObvO7Parse.cpDialect := TRUE;
		ObvO7Parse.ParseModule(ObvStr.Sub(text, 0, n), m, err);
		ObvO7Parse.cpDialect := saved;
		IF err # NIL THEN
			b := ObvStr.NewBuilder(); b.Add("Formal contracts not carried: cannot parse the module ("); b.AddStr(err.msg);
			b.Add(", line "); b.Int(err.line); b.Char(")"); ferr := b.Done()
		ELSE fcar := F.carried; ftypes := F.typeSpecs
		END
	END FormalParse;

	PROCEDURE^ ReadText (IN path: ARRAY OF CHAR; OUT text: Str): BOOLEAN;

	PROCEDURE LayerCarry (IN text: ARRAY OF CHAR; n: INTEGER; name: Str): A.List;
	(* слой аннотаций модуля name (--annotations=DIR): видимые клиентам конъюнкты инварианта и requires/ensures
		процедур — записи F.Carried (ObvO7Parse.LayerPolicy), как от политики Formal; NIL — слоя нет *)
		VAR m: A.Module; err: ObvErrors.Error; saved: BOOLEAN; b: ObvStr.Builder; lt: Str; blocks, extra, car: A.List;
	BEGIN
		IF annDir = "" THEN RETURN NIL END;
		b := ObvStr.NewBuilder(); b.Add(annDir); IF annDir[ObvStr.Len(annDir) - 1] # "/" THEN b.Char("/") END;
		b.AddStr(name); b.Add(".ann");
		IF ~ReadText(b.Done()^, lt) THEN RETURN NIL END;
		ObvO7Parse.AnnotationLayer(lt, b.Done()^, blocks, err);
		IF err = NIL THEN
			saved := ObvO7Parse.cpDialect; ObvO7Parse.cpDialect := TRUE;
			ObvO7Parse.ParseModule(ObvStr.Sub(text, 0, n), m, err);
			ObvO7Parse.cpDialect := saved;
			IF err = NIL THEN ObvO7Parse.LayerPolicy(m, blocks, b.Done()^, extra, car, err) END
		END;
		IF err # NIL THEN
			b := ObvStr.NewBuilder(); b.Add("annotation layer not carried: "); b.AddStr(err.msg);
			b.Add(", line "); b.Int(err.line); ferr := b.Done(); RETURN NIL
		END;
		RETURN car
	END LayerCarry;

	PROCEDURE LayerNote (o: ObvStr.Builder; line: INTEGER; IN what: ARRAY OF CHAR);
	BEGIN
		o.Char(0AX); o.Add("    (* "); o.AddStr(fmod); o.Add(".ann:"); o.Int(line); o.Add(what); o.Add(" *)")
	END LayerNote;

	PROCEDURE FModified (t: Toks; name: Str; from, to: INTEGER): BOOLEAN;
	(* Modified без блоков IF Formal.check THEN ... END: в них только вызовы Formal, экземпляры лемм (параметры лемм —
		не VAR) и присваивания призрачным локальным (ObvFormal проверяет), параметр они не меняют *)
		VAR i, j: INTEGER;
	BEGIN
		i := from;
		WHILE i < to DO
			IF Is(t.a[i], "IF") & (i + 4 < to) & (fal # NIL) & (t.a[i + 1]^ = fal^) & Is(t.a[i + 2], ".") & Is(t.a[i + 3], "check")
				& Is(t.a[i + 4], "THEN") THEN
				j := i + 5; WHILE (j < to) & ~Is(t.a[j], "END") DO INC(j) END;
				i := j
			ELSE
				IF (t.a[i]^ = name^) & (i > 0) & ~Is(t.a[i - 1], ".") THEN	(* как Modified, но b.f := e / b[i] := e / b^ := e
						меняют не параметр, а объект: параметр — только b := e *)
					IF StmtStart(t.a[i - 1]) & (i + 1 < to) & Is(t.a[i + 1], ":=") THEN RETURN TRUE END;
					IF (Is(t.a[i - 1], "(") OR Is(t.a[i - 1], ",")) & (i + 1 < to) & (Is(t.a[i + 1], ")") OR Is(t.a[i + 1], ",")) THEN
						RETURN TRUE
					END
				END;
				INC(i)
			END
		END;
		RETURN FALSE
	END FModified;

	PROCEDURE^ FOk (e: A.Expr; post, consts: BOOLEAN; bound: A.Names; names, modes, aliases, cnames, tnames, pures, used, t: Toks;
		bf, bt: INTEGER): BOOLEAN;

	PROCEDURE FOkList (l: A.List; post, consts: BOOLEAN; bound: A.Names; names, modes, aliases, cnames, tnames, pures, used, t: Toks;
		bf, bt: INTEGER): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			IF ~FOk(l.Get(i)(A.Expr), post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt) THEN RETURN FALSE END
		END;
		RETURN TRUE
	END FOkList;

	PROCEDURE FOk (e: A.Expr; post, consts: BOOLEAN; bound: A.Names; names, modes, aliases, cnames, tnames, pures, used, t: Toks;
		bf, bt: INTEGER): BOOLEAN;
	(* выражение контракта (или определения функции, consts = FALSE) говорит только о разрешённом; used — вызванные Pure *)
		VAR k, i, dot: INTEGER; n: Str; nb: A.Names; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN TRUE END;
		WITH e: A.Ident DO
			n := e.name;
			IF bound.Index(n^) >= 0 THEN RETURN TRUE END;
			dot := -1; i := 0; WHILE n[i] # 0X DO IF n[i] = "." THEN dot := i END; INC(i) END;
			IF dot >= 0 THEN
				RETURN consts & (Index(aliases, ObvStr.Sub(n^, 0, dot)) >= 0) & (ObvStr.Sub(n^, 0, dot)^ # "SYSTEM")
			END;
			k := Index(names, n);
			IF k >= 0 THEN
				IF ~post & Is(modes.a[k], "OUT") THEN RETURN FALSE END;
				IF post & Is(modes.a[k], "") & (t # NIL) & FModified(t, n, bf, bt) THEN RETURN FALSE END;
				RETURN TRUE
			END;
			RETURN Builtin(n) & ~Is(n, "INF") OR consts & ((Index(cnames, n) >= 0) OR (Index(tnames, n) >= 0)
				OR (expVars # NIL) & (Index(expVars, n) >= 0))
		| e: A.CallExpr DO
			IF ~(e.callee IS A.Ident) THEN RETURN FALSE END;
			n := e.callee(A.Ident).name;
			IF Index(pures, n) >= 0 THEN IF Index(used, n) < 0 THEN Add(used, n) END
			ELSIF Is(n, "LEN") & (e.args.len >= 1) & (e.args.Get(0) IS A.Ident) & (Index(names, e.args.Get(0)(A.Ident).name) >= 0) THEN
				RETURN (e.args.len = 1) OR FOk(e.args.Get(1)(A.Expr), post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
			ELSIF ~(Is(n, "ITE") OR Builtin(n) & ~Is(n, "SIZE")) OR (Index(names, n) >= 0) OR (bound.Index(n^) >= 0) THEN RETURN FALSE
			END;
			RETURN FOkList(e.args, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
		| e: A.Field DO
			IF Index(privFields, e.name) >= 0 THEN privHit := e.name; RETURN FALSE END;
			RETURN FOk(e.base, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
		| e: A.Index DO
			RETURN FOk(e.base, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
				& FOk(e.index, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
		| e: A.Deref DO RETURN FOk(e.base, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
		| e: A.TypeGuard DO RETURN FOk(e.base, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
		| e: A.BinOp DO
			RETURN FOk(e.left, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
				& FOk(e.right, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
		| e: A.UnOp DO RETURN FOk(e.operand, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
		| e: A.OldExpr DO RETURN FOk(e.inner, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
		| e: A.ResultExpr DO RETURN post
		| e: A.QuantExpr DO
			nb := A.NewNames(); FOR i := 0 TO bound.len - 1 DO nb.Add(bound.Get(i)) END;
			FOR i := 0 TO e.vars.len - 1 DO nb.Add(e.vars.Get(i)) END;
			RETURN FOk(e.domain, post, consts, nb, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
				& FOk(e.body, post, consts, nb, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem);
				IF ~FOk(se.first, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt)
					OR ~FOk(se.last, post, consts, bound, names, modes, aliases, cnames, tnames, pures, used, t, bf, bt) THEN RETURN FALSE
				END
			END;
			RETURN TRUE
		ELSE RETURN (e IS A.IntLit) OR (e IS A.BoolLit) OR (e IS A.CharLit) OR (e IS A.RealLit) OR (e IS A.NilLit)
		END
	END FOk;

	PROCEDURE FindPure (n: Str): F.Carried;
		VAR i: INTEGER; r: F.Carried;
	BEGIN
		FOR i := 0 TO fcar.len - 1 DO
			r := fcar.Get(i)(F.Carried); IF Is(r.kw, "pure") & (r.proc^ = n^) THEN RETURN r END
		END;
		RETURN NIL
	END FindPure;

	PROCEDURE PureUses (r: F.Carried; pures, used: Toks): BOOLEAN;
	(* определение и мера функции r — только её параметры, стандартные функции и функции из pures *)
		VAR i: INTEGER; bound: A.Names; none: Toks;
	BEGIN
		bound := A.NewNames(); FOR i := 0 TO r.params.len - 1 DO bound.Add(r.params.Get(i)) END;
		none := NewToks();
		RETURN FOkList(r.exprs, FALSE, FALSE, bound, none, none, none, none, none, pures, used, NIL, 0, 0)
	END PureUses;

	PROCEDURE PureTable;
	(* pureOk: функции Pure, переносимые транзитивно (наибольшая неподвижная точка) *)
		VAR i: INTEGER; r: F.Carried; changed: BOOLEAN; next, used: Toks;
	BEGIN
		pureOk := NewToks(); pureDone := NewToks();
		IF fcar = NIL THEN RETURN END;
		FOR i := 0 TO fcar.len - 1 DO r := fcar.Get(i)(F.Carried); IF Is(r.kw, "pure") THEN Add(pureOk, r.proc) END END;
		REPEAT
			changed := FALSE; next := NewToks();
			FOR i := 0 TO pureOk.n - 1 DO
				used := NewToks();
				IF PureUses(FindPure(pureOk.a[i]), pureOk, used) THEN Add(next, pureOk.a[i]) ELSE changed := TRUE END
			END;
			pureOk := next
		UNTIL ~changed
	END PureTable;

	PROCEDURE Renamed (s: Str): Str;
	(* имена функций Pure (не после ".") -> Модуль_имя *)
		VAR b: ObvStr.Builder; i, j: INTEGER; w: Str;
	BEGIN
		b := ObvStr.NewBuilder(); i := 0;
		WHILE s[i] # 0X DO
			IF IsAlpha(s[i]) THEN
				j := i; WHILE IsAlpha(s[j]) OR IsDigit(s[j]) DO INC(j) END;
				w := ObvStr.Sub(s^, i, j - i);
				IF (Index(pureOk, w) >= 0) & ~((i > 0) & (s[i - 1] = ".")) THEN b.AddStr(fmod); b.Char("_") END;
				b.AddStr(w); i := j
			ELSE b.Char(s[i]); INC(i)
			END
		END;
		RETURN b.Done()
	END Renamed;

	PROCEDURE EmitPure (n: Str; rel: Str; o: ObvStr.Builder);
	(* функция n и те, что она вызывает (раньше неё), — в заглушку, один раз *)
		VAR r: F.Carried; used: Toks; i: INTEGER; b: ObvStr.Builder;
	BEGIN
		IF Index(pureDone, n) >= 0 THEN RETURN END;
		Add(pureDone, n);
		r := FindPure(n); used := NewToks();
		IF PureUses(r, pureOk, used) THEN END;
		FOR i := 0 TO used.n - 1 DO EmitPure(used.a[i], rel, o) END;
		b := ObvStr.NewBuilder(); b.Add(": Formal.Pure "); b.AddStr(n);
		Note(o, rel, r.line, b.Done()^);
		FOR i := 0 TO r.ann.len - 1 DO
			o.Char(0AX); o.Add("    (*@ "); o.AddStr(Renamed(r.ann.Get(i)(A.Annotation).content)); o.Add(" *)")
		END;
		INC(ncontracts)
	END EmitPure;

	PROCEDURE FormalContracts (t: Toks; pname: Str; bf, bt: INTEGER; names, modes, aliases, cnames, tnames: Toks; rel: Str;
		o: ObvStr.Builder);
	(* контракты Formal экспортной процедуры pname *)
		VAR i, k: INTEGER; r: F.Carried; used, none: Toks; b: ObvStr.Builder; post: BOOLEAN; bound: A.Names; c0: Str;
	BEGIN
		IF fcar = NIL THEN RETURN END;
		FOR i := 0 TO fcar.len - 1 DO
			r := fcar.Get(i)(F.Carried);
			IF (r.proc^ = pname^) & (Is(r.kw, "modifies") OR Is(r.kw, "modifies default")) THEN
				(* рамка: переносится как есть (её проверяет верификатор модуля-источника; клиент берёт из неё переменные
					заглушки, кучу и память, закрытые переменные опускает — ObvSema.StubFrame) *)
				IF r.kw^ = "modifies default" THEN Note(o, rel, r.line, ": Formal.DefaultModifies") ELSE Note(o, rel, r.line, ": Formal.Modifies") END;
				o.Char(0AX); o.Add("    (*@ "); o.AddStr(r.ann.Get(0)(A.Annotation).content); o.Add(" *)");
				INC(ncontracts)
			ELSIF (r.proc^ = pname^) & Is(r.kw, "nocallback") THEN	(* не зовёт обратно: проверил модуль-источник (раздел 17) *)
				Note(o, rel, r.line, ": Formal.NoCallback");
				o.Char(0AX); o.Add("    (*@ nocallback *)");
				INC(ncontracts)
			ELSIF (r.proc^ = pname^) & Is(r.kw, "lemma") THEN
				(* экспортная лемма (открытая задача 6): формула — только параметры, стандартные функции и переносимые Pure;
					в заглушке lemma: Модуль_Имя(...): формула (доказана модулем-источником; клиент предполагает её и зовёт
					экземпляр L.Имя(args)); тактики Lean не переносятся *)
				used := NewToks(); bound := A.NewNames(); FOR k := 0 TO r.params.len - 1 DO bound.Add(r.params.Get(k)) END;
				none := NewToks(); c0 := r.ann.Get(0)(A.Annotation).content;
				IF FOkList(r.exprs, FALSE, FALSE, bound, none, none, none, none, none, pureOk, used, NIL, 0, 0)
					& (ObvStr.Len(c0^) > 7) & (ObvStr.Sub(c0^, 0, 7)^ = "lemma: ") THEN
					FOR k := 0 TO used.n - 1 DO EmitPure(used.a[k], rel, o) END;
					Note(o, rel, r.line, ": Formal.Lemma");
					o.Char(0AX); o.Add("    (*@ lemma: "); o.AddStr(fmod); o.Char("_");
					o.AddStr(Renamed(ObvStr.Sub(c0^, 7, ObvStr.Len(c0^) - 7))); o.Add(" *)");
					INC(ncontracts)
				ELSE Note(o, rel, r.line, ": Formal.Lemma not carried: mentions something other than its parameters or carried specification functions")
				END
			ELSIF (r.proc^ = pname^) & (Is(r.kw, "requires") OR Is(r.kw, "ensures")) THEN
				post := Is(r.kw, "ensures"); used := NewToks();
				b := ObvStr.NewBuilder(); IF post THEN b.Add(": Formal.Ensures") ELSE b.Add(": Formal.Requires") END;
				privHit := NIL;
				IF FOk(r.exprs.Get(0)(A.Expr), post, TRUE, A.NewNames(), names, modes, aliases, cnames, tnames, pureOk, used, t, bf, bt) THEN
					FOR k := 0 TO used.n - 1 DO EmitPure(used.a[k], rel, o) END;
					IF r.layer THEN LayerNote(o, r.line, ": annotation layer") ELSE Note(o, rel, r.line, b.Done()^) END;
					o.Char(0AX); o.Add("    (*@ "); o.AddStr(Renamed(r.ann.Get(0)(A.Annotation).content)); o.Add(" *)");
					INC(ncontracts)
				ELSE
					IF privHit # NIL THEN b.Add(" not carried: private field "); b.AddStr(privHit)
					ELSE b.Add(" not carried: mentions state other than parameters/constants or a specification function that is not carried")
					END;
					IF r.layer THEN LayerNote(o, r.line, " (annotation layer): clause not carried") ELSE Note(o, rel, r.line, b.Done()^) END
				END
			END
		END
	END FormalContracts;

	PROCEDURE SpecClauses (spec: Str; aliases, cnames, tnames: Toks; rel: Str; o: ObvStr.Builder);
	(* предложения процедуры-контракта spec (Formal.Contract): контракт процедурного типа или метода в заглушке;
		политика FOk, имена — параметры процедуры-контракта *)
		VAR i, k: INTEGER; r: F.Carried; used, names, modes: Toks; b: ObvStr.Builder; post: BOOLEAN;
	BEGIN
		IF fcar = NIL THEN RETURN END;
		FOR i := 0 TO fcar.len - 1 DO
			r := fcar.Get(i)(F.Carried);
			IF (r.proc^ = spec^) & Is(r.kw, "modifies") THEN	(* рамка метода: как FormalContracts (у открытого клиент её не берёт) *)
				Note(o, rel, r.line, ": Formal.Modifies");
				o.Char(0AX); o.Add("    (*@ "); o.AddStr(r.ann.Get(0)(A.Annotation).content); o.Add(" *)");
				INC(ncontracts)
			ELSIF (r.proc^ = spec^) & ~Is(r.kw, "pure") & (r.exprs.len > 0) THEN
				post := Is(r.kw, "ensures"); used := NewToks(); names := NewToks(); modes := NewToks();
				FOR k := 0 TO r.params.len - 1 DO Add(names, r.params.Get(k)) END;
				FOR k := 0 TO r.modes.len - 1 DO Add(modes, r.modes.Get(k)) END;
				b := ObvStr.NewBuilder(); IF post THEN b.Add(": Formal.Ensures") ELSE b.Add(": Formal.Requires") END;
				b.Add(" ("); b.AddStr(spec); b.Char(")");
				privHit := NIL;
				IF FOk(r.exprs.Get(0)(A.Expr), post, TRUE, A.NewNames(), names, modes, aliases, cnames, tnames, pureOk, used, NIL, 0, 0) THEN
					FOR k := 0 TO used.n - 1 DO EmitPure(used.a[k], rel, o) END;
					Note(o, rel, r.line, b.Done()^);
					o.Char(0AX); o.Add("    (*@ "); o.AddStr(Renamed(r.ann.Get(0)(A.Annotation).content)); o.Add(" *)");
					INC(ncontracts)
				ELSE
					IF privHit # NIL THEN b.Add(" not carried: private field "); b.AddStr(privHit)
					ELSE b.Add(" not carried: mentions state other than parameters/constants or a specification function that is not carried")
					END;
					Note(o, rel, r.line, b.Done()^)
				END
			END
		END
	END SpecClauses;

	PROCEDURE SpecName (t, m: Str; contract: BOOLEAN): Str;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.AddStr(t); b.Char("_"); b.AddStr(m); IF contract THEN b.Add("_Contract") END; RETURN b.Done()
	END SpecName;

	PROCEDURE HasCarried (n: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF fcar = NIL THEN RETURN FALSE END;
		FOR i := 0 TO fcar.len - 1 DO IF fcar.Get(i)(F.Carried).proc^ = n^ THEN RETURN TRUE END END;
		RETURN FALSE
	END HasCarried;

	PROCEDURE OwnershipPolicy (o: ObvStr.Builder);
	(* политика владения модуля (Formal.Linear/Owner в BEGIN, TASK.md 13.10), выведенные передачи параметров и
		функции с линейным результатом — аннотациями модульного уровня (*@ ownership: ... *): их читает ObvFormal
		клиента (formal-module.md, раздел 15) *)
		VAR i: INTEGER; r: F.Carried;
	BEGIN
		IF fcar = NIL THEN RETURN END;
		FOR i := 0 TO fcar.len - 1 DO
			r := fcar.Get(i)(F.Carried);
			IF Is(r.kw, "linear") OR Is(r.kw, "owner") THEN
				o.Add("  (*@ ownership: "); o.AddStr(r.ann.Get(0)(A.Annotation).content); Line(o, " *)")
			ELSIF Is(r.kw, "machine") OR Is(r.kw, "machine-side") OR Is(r.kw, "machine-step") OR Is(r.kw, "machine-init") OR Is(r.kw, "machine-inv")
				OR Is(r.kw, "machine-state") THEN	(* машина состояний (TASK.md 16, state-machines.md): ObvFormal клиента — ScanPolicy *)
				o.Add("  (*@ "); o.AddStr(r.kw); o.Add(": "); o.AddStr(r.ann.Get(0)(A.Annotation).content); Line(o, " *)")
			ELSIF Is(r.kw, "range") THEN	(* диапазон типа (Formal.Range, TASK.md 13.11): ObvFormal клиента — ScanPolicy *)
				o.Add("  (*@ range: "); o.AddStr(r.ann.Get(0)(A.Annotation).content); Line(o, " *)")
			ELSIF Is(r.kw, "range-struct") THEN	(* структурный тип с диапазонной компонентой: начальные значения у клиента (13.11) *)
				o.Add("  (*@ range-struct: "); o.AddStr(r.ann.Get(0)(A.Annotation).content); Line(o, " *)")
			ELSIF Is(r.kw, "range-field") THEN	(* поле/элемент экспортного типа с диапазонным типом: факт и проверка у клиента (13.11) *)
				o.Add("  (*@ range-field: "); o.AddStr(r.ann.Get(0)(A.Annotation).content); Line(o, " *)")
			ELSIF Is(r.kw, "exported invariant") THEN	(* инвариант модуля, видимый клиентам (formal-module.md, раздел 18): ObvStubs *)
				o.Add("  (*@ exported invariant: "); o.AddStr(r.ann.Get(0)(A.Annotation).content); Line(o, " *)");
				IF r.params.len > 0 THEN o.Add("  (*@ exported trusted: "); o.AddStr(r.params.Get(0)); Line(o, " *)") END
			ELSIF Is(r.kw, "takes") OR Is(r.kw, "gives") OR Is(r.kw, "shared") OR Is(r.kw, "borrows") THEN
				o.Add("  (*@ ownership: "); o.AddStr(r.kw); o.Char(" "); o.AddStr(r.params.Get(0)); Line(o, " *)")
			END
		END
	END OwnershipPolicy;

	PROCEDURE^ FieldNames (e: A.Expr; out: A.Names);

	PROCEDURE FieldNamesL (l: A.List; out: A.Names);
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO IF (l.Get(i) # NIL) & (l.Get(i) IS A.Expr) THEN FieldNames(l.Get(i)(A.Expr), out) END END
	END FieldNamesL;

	PROCEDURE FieldNames (e: A.Expr; out: A.Names);
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.Field DO IF out.Index(e.name^) < 0 THEN out.Add(e.name) END; FieldNames(e.base, out)
		| e: A.CallExpr DO FieldNames(e.callee, out); FieldNamesL(e.args, out)
		| e: A.Index DO FieldNames(e.base, out); FieldNames(e.index, out)
		| e: A.Deref DO FieldNames(e.base, out)
		| e: A.TypeGuard DO FieldNames(e.base, out)
		| e: A.BinOp DO FieldNames(e.left, out); FieldNames(e.right, out)
		| e: A.UnOp DO FieldNames(e.operand, out)
		| e: A.OldExpr DO FieldNames(e.inner, out)
		| e: A.QuantExpr DO FieldNames(e.domain, out); FieldNames(e.body, out)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO FieldNames(e.elements.Get(i)(A.SetElem).first, out); FieldNames(e.elements.Get(i)(A.SetElem).last, out) END
		ELSE
		END
	END FieldNames;

	PROCEDURE GhostWanted;
	(* модуль с машиной состояний (F.States -> carried "machine"): поля из requires/ensures Formal — кандидаты в призрачные поля заглушки *)
		VAR i: INTEGER; r: F.Carried; has: BOOLEAN;
	BEGIN
		ghostWant := A.NewNames(); has := FALSE;
		IF fcar = NIL THEN RETURN END;
		FOR i := 0 TO fcar.len - 1 DO IF Is(fcar.Get(i)(F.Carried).kw, "machine") THEN has := TRUE END END;
		IF ~has THEN RETURN END;
		FOR i := 0 TO fcar.len - 1 DO
			r := fcar.Get(i)(F.Carried);
			IF Is(r.kw, "requires") OR Is(r.kw, "ensures") THEN FieldNamesL(r.exprs, ghostWant) END
		END
	END GhostWanted;

	(* --- выводимые инварианты модуля для клиентов (ObvModInv; sweep_2026-12-26.md, раздел 7) ------------------- *)

	PROCEDURE (o: GOracle) TypeKind (t: A.TypeExpr; depth: INTEGER): INTEGER, NEW;
		VAR i: INTEGER; td: A.TypeDecl; n: Str;
	BEGIN
		IF (t = NIL) OR (depth > 8) THEN RETURN ObvModInv.none END;
		WITH t: A.PointerType DO RETURN ObvModInv.ptr
		| t: A.ProcType DO RETURN ObvModInv.proc
		| t: A.NamedType DO
			n := t.name;
			IF Is(n, "INTEGER") OR Is(n, "LONGINT") OR Is(n, "SHORTINT") OR Is(n, "BYTE") THEN RETURN ObvModInv.int END;
			FOR i := 0 TO o.m.types.len - 1 DO
				td := o.m.types.Get(i)(A.TypeDecl);
				IF td.name^ = n^ THEN RETURN o.TypeKind(td.type, depth + 1) END
			END
		ELSE
		END;
		RETURN ObvModInv.none
	END TypeKind;

	PROCEDURE (o: GOracle) Kind* (name: Str): INTEGER;
		VAR i: INTEGER; vd: A.VarDecl;
	BEGIN
		FOR i := 0 TO o.m.vars.len - 1 DO
			vd := o.m.vars.Get(i)(A.VarDecl); IF vd.name^ = name^ THEN RETURN o.TypeKind(vd.type, 0) END
		END;
		RETURN ObvModInv.none
	END Kind;

	PROCEDURE (o: GOracle) IsVar (n: Str): BOOLEAN, NEW;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO o.m.vars.len - 1 DO IF o.m.vars.Get(i)(A.VarDecl).name^ = n^ THEN RETURN TRUE END END;
		RETURN FALSE
	END IsVar;

	PROCEDURE (o: GOracle) ProcOf (e: A.Expr): A.ProcDecl, NEW;
	(* единственная процедура модуля с этим именем (не переменная); иначе NIL *)
		VAR i: INTEGER; r, pd: A.ProcDecl;
	BEGIN
		IF ~(e IS A.Ident) OR o.IsVar(e(A.Ident).name) THEN RETURN NIL END;
		r := NIL;
		FOR i := 0 TO o.procs.len - 1 DO
			pd := o.procs.Get(i)(A.ProcDecl);
			IF pd.name^ = e(A.Ident).name^ THEN IF r # NIL THEN RETURN NIL END; r := pd END
		END;
		RETURN r
	END ProcOf;

	PROCEDURE (o: GOracle) ByRef* (callee: A.Expr; i: INTEGER): BOOLEAN;
		VAR pd: A.ProcDecl; prm: A.Param;
	BEGIN
		pd := o.ProcOf(callee);
		IF (pd = NIL) OR (pd.method # NIL) OR (i >= pd.params.len) THEN RETURN TRUE END;
		prm := pd.params.Get(i)(A.Param);
		RETURN prm.byVar & ~prm.inMode
	END ByRef;

	PROCEDURE (o: GOracle) ProcConst* (e: A.Expr): BOOLEAN;
	BEGIN
		RETURN o.ProcOf(e) # NIL
	END ProcConst;

	PROCEDURE (o: GOracle) ConstInt* (e: A.Expr; OUT val: LONGINT): BOOLEAN;
		VAR i: INTEGER; cd: A.ConstDecl;
	BEGIN
		val := 0;
		IF e IS A.IntLit THEN val := e(A.IntLit).value; RETURN TRUE
		ELSIF (e IS A.UnOp) & (e(A.UnOp).op^ = "-") & ~(e(A.UnOp).operand IS A.UnOp) & o.ConstInt(e(A.UnOp).operand, val) THEN
			val := -val; RETURN TRUE
		ELSIF (e IS A.Ident) & ~o.IsVar(e(A.Ident).name) THEN
			FOR i := 0 TO o.m.consts.len - 1 DO
				cd := o.m.consts.Get(i)(A.ConstDecl);
				IF (cd.name^ = e(A.Ident).name^) & (cd.expr IS A.IntLit) THEN val := cd.expr(A.IntLit).value; RETURN TRUE END
			END
		END;
		RETURN FALSE
	END ConstInt;

	PROCEDURE CollectBodies (l: A.List; up: A.Names; bodies, procs: A.List);
	(* процедуры l и вложенные; затенение — параметры, локальные, константы, типы и вложенные процедуры объемлющих *)
		VAR i, j: INTEGER; pd: A.ProcDecl; sh: A.Names; bd: ObvModInv.Body;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO
			pd := l.Get(i)(A.ProcDecl); procs.Add(pd);
			sh := A.NewNames(); FOR j := 0 TO up.len - 1 DO sh.Add(up.Get(j)) END;
			FOR j := 0 TO pd.params.len - 1 DO sh.Add(pd.params.Get(j)(A.Param).name) END;
			IF pd.vars # NIL THEN FOR j := 0 TO pd.vars.len - 1 DO sh.Add(pd.vars.Get(j)(A.VarDecl).name) END END;
			IF pd.consts # NIL THEN FOR j := 0 TO pd.consts.len - 1 DO sh.Add(pd.consts.Get(j)(A.ConstDecl).name) END END;
			IF pd.nested # NIL THEN FOR j := 0 TO pd.nested.len - 1 DO sh.Add(pd.nested.Get(j)(A.ProcDecl).name) END END;
			IF pd.body # NIL THEN NEW(bd); bd.stmts := pd.body; bd.shadow := sh; bodies.Add(bd) END;
			CollectBodies(pd.nested, sh, bodies, procs)
		END
	END CollectBodies;

	PROCEDURE InferredInvariants (IN text: ARRAY OF CHAR; n: INTEGER; o: ObvStr.Builder);
	(* переменные x- (экспорт только для чтения) с выводимым инвариантом — (*@ exported invariant: P *): клиент
		предполагает P при чтении (formal-module.md, раздел 18). P следует из текста модуля (каждая запись сохраняет P,
		начальный отрезок тела без вызовов), а не из его проверки, — без exported trusted *)
		VAR m: A.Module; err: ObvErrors.Error; saved: BOOLEAN; cands: A.Names; i: INTEGER; vd: A.VarDecl; g: GOracle;
			bodies, invs: A.List; inv: ObvModInv.Inv; bd: ObvModInv.Body;
	BEGIN
		saved := ObvO7Parse.cpDialect; ObvO7Parse.cpDialect := TRUE;
		ObvO7Parse.ParseModule(ObvStr.Sub(text, 0, n), m, err);
		ObvO7Parse.cpDialect := saved;
		IF (err # NIL) OR (m = NIL) OR (m.vars = NIL) THEN RETURN END;
		cands := A.NewNames();
		FOR i := 0 TO m.vars.len - 1 DO
			vd := m.vars.Get(i)(A.VarDecl); IF vd.exported & ~vd.writable THEN cands.Add(vd.name) END
		END;
		IF cands.len = 0 THEN RETURN END;
		NEW(g); g.m := m; g.procs := A.NewList(); bodies := A.NewList();
		CollectBodies(m.procs, A.NewNames(), bodies, g.procs);
		IF m.close # NIL THEN NEW(bd); bd.stmts := m.close; bd.shadow := NIL; bodies.Add(bd) END;
		invs := ObvModInv.Infer(cands, m.body, bodies, g);
		FOR i := 0 TO invs.len - 1 DO
			inv := invs.Get(i)(ObvModInv.Inv);
			o.Add("  (*@ exported invariant: "); o.AddStr(ObvModInv.Text(inv)); Line(o, " *)")
		END
	END InferredInvariants;

	PROCEDURE Gen (IN text: ARRAY OF CHAR; n: INTEGER; rel: Str; OUT name: Str; OUT res: Str; deps: Toks);
	(* gen(path): текст заглушки в res, импорты (настоящие имена) в deps; bad — модуль пропускается *)
		VAR p: P; s, x, pname, tname: Str; foreign, fwd, method, exported, code, nobody, abstract, emptyAttr, openM: BOOLEAN;
			imports: POINTER TO ARRAY OF Toks; nimp, i, depth, section: INTEGER; cur, imp, flags, recv, hdr, h, inner, body, names: Toks;
			consts, types, vars, procs, mkinds: Toks; b, o: ObvStr.Builder; lcar: A.List;
			aliases, cnames, tnames, pnames, pmodes: Toks; pstart, hdrEnd, bodyEnd, typeKw, k, falias: INTEGER; cb: ObvStr.Builder;
	BEGIN
		bad := FALSE; name := empty; res := NIL;
		NEW(p); p.t := Tokenize(text, n); p.i := 0;
		IF ~Is(Next(p), "MODULE") THEN bad := TRUE; RETURN END;
		name := Next(p);
		foreign := Is(Peek(p, 0), "[");
		REPEAT s := Next(p) UNTIL Is(s, ";") OR AtEnd(p);
		IF bad THEN RETURN END;
		NEW(imports, 64); nimp := 0;
		consts := NewToks(); types := NewToks(); vars := NewToks(); procs := NewToks(); mkinds := NewToks();
		aliases := NewToks(); cnames := NewToks(); tnames := NewToks(); typeKw := -1;
		IF Is(Peek(p, 0), "IMPORT") THEN
			s := Next(p);
			imp := UntilSemicolon(p); AddS(imp, ",");
			cur := NewToks();
			FOR i := 0 TO imp.n - 1 DO
				IF Is(imp.a[i], ",") THEN
					IF cur.n > 0 THEN
						IF nimp = LEN(imports^) THEN bad := TRUE; RETURN END;
						imports[nimp] := cur; INC(nimp); Add(aliases, cur.a[0])
					END;
					cur := NewToks()
				ELSE Add(cur, imp.a[i])
				END
			END
		END;
		fcar := NIL; ferr := NIL; fmod := name; falias := -1; ftypes := NIL; fal := NIL;
		FOR i := 0 TO nimp - 1 DO IF Is(imports[i].a[imports[i].n - 1], "Formal") THEN falias := i END END;
		IF falias >= 0 THEN	(* Tokenize выше уже прочитал аннотации; разбор не трогает лексемы p.t *)
			fal := imports[falias].a[0]; FormalParse(text, n)
		END;
		lcar := LayerCarry(text, n, name);	(* повторный разбор: F.Reset даёт новый список, fcar прежний *)
		IF lcar # NIL THEN IF fcar = NIL THEN fcar := A.NewList() END; fcar.AddAll(lcar) END;
		IF (falias >= 0) OR (lcar # NIL) THEN PureTable END;
		GhostWanted; ghostAnn := NewToks(); curType := NIL; expVars := NewToks();
		section := 0;	(* 0 — None, 1 CONST, 2 TYPE, 3 VAR *)
		WHILE ~bad & ~(Is(Peek(p, 0), "") OR Is(Peek(p, 0), "BEGIN") OR Is(Peek(p, 0), "CLOSE"))
			& ~(Is(Peek(p, 0), "END") & (Peek(p, 1)^ = name^)) DO
			s := Peek(p, 0);
			IF Is(s, "CONST") THEN s := Next(p); section := 1
			ELSIF Is(s, "TYPE") THEN typeKw := p.i; s := Next(p); section := 2
			ELSIF Is(s, "VAR") THEN s := Next(p); section := 3
			ELSIF Is(s, "PROCEDURE") THEN
				pstart := p.i; s := Next(p); section := 0;
				flags := NewToks();
				WHILE ~bad & Is(Peek(p, 0), "[") DO
					REPEAT x := Next(p); Add(flags, x) UNTIL Is(x, "]") OR AtEnd(p)
				END;
				IF bad THEN RETURN END;
				fwd := Is(Peek(p, 0), "^");
				IF fwd THEN s := Next(p) END;
				method := Is(Peek(p, 0), "(");
				recv := NewToks();
				IF method THEN
					depth := 0;
					LOOP
						x := Next(p); Add(recv, x);
						IF Is(x, "(") THEN INC(depth)
						ELSIF Is(x, ")") THEN DEC(depth); IF depth = 0 THEN EXIT END
						END;
						IF AtEnd(p) THEN RETURN END
					END
				END;
				pname := Next(p);
				exported := Is(Peek(p, 0), "*") OR Is(Peek(p, 0), "-");
				IF exported THEN s := Next(p) END;
				hdr := UntilSemicolon(p); hdrEnd := p.i;
				pnames := NewToks(); pmodes := NewToks();
				IF method THEN Params(recv, pnames, pmodes) END;
				Params(hdr, pnames, pmodes);
				abstract := FALSE; emptyAttr := FALSE; openM := FALSE;
				WHILE (hdr.n >= 2) & Is(hdr.a[hdr.n - 2], ",") & (Is(hdr.a[hdr.n - 1], "NEW") OR Is(hdr.a[hdr.n - 1], "ABSTRACT")
					OR Is(hdr.a[hdr.n - 1], "EMPTY") OR Is(hdr.a[hdr.n - 1], "EXTENSIBLE")) DO
					IF Is(hdr.a[hdr.n - 1], "ABSTRACT") THEN abstract := TRUE ELSIF Is(hdr.a[hdr.n - 1], "EMPTY") THEN emptyAttr := TRUE END;
					IF ~Is(hdr.a[hdr.n - 1], "NEW") THEN openM := TRUE END;
					DEC(hdr.n, 2)
				END;
				code := FALSE; FOR i := 0 TO flags.n - 1 DO IF Is(flags.a[i], "code") THEN code := TRUE END END;
				nobody := fwd OR abstract OR emptyAttr OR foreign OR code;
				bodyEnd := hdrEnd;
				IF ~nobody THEN
					SkipBody(p, pname);
					IF (p.i >= 3) & (p.i <= p.t.n) & Is(p.t.a[p.i - 3], "END") THEN bodyEnd := p.i - 3 ELSE bodyEnd := p.t.n END
				END;
				cb := ObvStr.NewBuilder();
				IF fwd OR abstract OR emptyAttr THEN	(* разбор исходника их отбрасывает (вместе с аннотациями перед ними) *)
					ProcContracts(p.t, pstart, hdrEnd + 1, hdrEnd, FALSE, FALSE, pnames, pmodes, aliases, cnames, tnames, rel, cb)
				ELSE
					ProcContracts(p.t, pstart, hdrEnd, bodyEnd, ~nobody, exported, pnames, pmodes, aliases, cnames, tnames, rel, cb);
					IF exported & ~method & ~nobody THEN
						FormalContracts(p.t, pname, hdrEnd, bodyEnd, pnames, pmodes, aliases, cnames, tnames, rel, cb)
					END
				END;
				FOR k := 0 TO anns.n - 1 DO	(* аннотации тела (циклы, проверки) — не контракты *)
					IF (annUsed[k] = 0) & (annIdx[k] < p.i) & ~AnnModule(k) THEN annUsed[k] := 1 END
				END;
				IF code & exported & ~method & ~fwd THEN	(* [code]: заголовок без байтов кода; вызов — без контракта (хавок) *)
					CodeHeader(hdr)
				END;
				IF exported & ~method & ~fwd THEN
					b := ObvStr.NewBuilder(); b.Add("PROCEDURE "); b.AddStr(pname); b.Char(" ");
					h := NoFlags(hdr); Join(h, 0, h.n, " ", b); b.Char(";"); b.AddStr(cb.Done()); Add(procs, b.Done())
				ELSIF exported & method & ~fwd THEN
					(* метод T.M — псевдопроцедура T_M(приёмник; …): тип результата для ObvVc.MethodResultType *)
					inner := NewToks(); FOR i := 1 TO recv.n - 2 DO Add(inner, recv.a[i]) END;
					tname := At(inner, inner.n - 1); IF bad THEN RETURN END;
					hdr := NoFlags(hdr); h := NewToks();
					IF (hdr.n > 0) & Is(hdr.a[0], "(") THEN
						IF Is(At(hdr, 1), ")") THEN AddS(h, "("); AddAll(h, inner)
						ELSE AddS(h, "("); AddAll(h, inner); AddS(h, ";")
						END;
						IF bad THEN RETURN END;
						FOR i := 1 TO hdr.n - 1 DO Add(h, hdr.a[i]) END
					ELSE AddS(h, "("); AddAll(h, inner); AddS(h, ")"); AddAll(h, hdr)
					END;
					(* контракт метода (Formal): спецификация T_M_Contract или собственный контракт метода — для чтения;
						вызовы методов импортных типов клиент по нему пока не проверяет (docs/discussion/formal-module.md, раздел 11) *)
					IF HasCarried(SpecName(tname, pname, TRUE)) THEN SpecClauses(SpecName(tname, pname, TRUE), aliases, cnames, tnames, rel, cb)
					ELSIF ~nobody & (fcar # NIL) THEN SpecClauses(SpecName(tname, pname, FALSE), aliases, cnames, tnames, rel, cb)
					END;
					b := ObvStr.NewBuilder(); b.Add("PROCEDURE "); b.AddStr(tname); b.Char("_"); b.AddStr(pname); b.Char(" ");
					Join(h, 0, h.n, " ", b); b.Char(";"); b.AddStr(cb.Done()); Add(procs, b.Done());
					(* вид привязки метода для клиента (ObvSema.ResolveImportedMethods): open — ABSTRACT/EMPTY/EXTENSIBLE
						(вызов по спецификации с полной рамкой), closed — NEW или окончательное переопределение *)
					b := ObvStr.NewBuilder(); b.Add("  (*@ method: "); IF openM THEN b.Add("open ") ELSE b.Add("closed ") END;
					b.AddStr(tname); b.Char("_"); b.AddStr(pname); b.Add(" *)"); Add(mkinds, b.Done())
				END
			ELSIF section = 0 THEN s := Next(p)
			ELSIF section = 1 THEN
				x := Next(p); Add(cnames, x);
				IF Is(Peek(p, 0), "*") OR Is(Peek(p, 0), "-") THEN s := Next(p) END;
				body := UntilSemicolon(p);
				(* и закрытые: на них ссылаются экспортные типы; TRUE/FALSE тоже (WinApi.TRUE = 1) *)
				b := ObvStr.NewBuilder(); b.AddStr(x); b.Char(" "); Join(body, 0, body.n, " ", b); b.Char(";"); Add(consts, b.Done())
			ELSIF section = 2 THEN
				cb := ObvStr.NewBuilder();
				FOR k := 0 TO anns.n - 1 DO	(* (*@ ... *) после TYPE перед именем — к типу *)
					IF (annUsed[k] = 0) & (annIdx[k] > typeKw) & (annIdx[k] <= p.i) THEN CarryAnn(k, rel, cb, "    ") END
				END;
				x := Next(p);
				IF ftypes # NIL THEN	(* контракт процедурного типа x — процедура-контракт x_Contract (Formal.Contract) *)
					b := ObvStr.NewBuilder(); b.AddStr(x); b.Add("_Contract");
					IF ftypes.Index(b.Done()^) >= 0 THEN SpecClauses(b.Done(), aliases, cnames, tnames, rel, cb) END
				END;
				Add(tnames, x); exported := Is(Peek(p, 0), "*") OR Is(Peek(p, 0), "-");
				IF exported THEN s := Next(p) END;
				body := UntilSemicolon(p);
				(* и закрытые: на них ссылаются экспортные типы и заголовки (WString в GLib.g_utf16_to_utf8) *)
				curType := x; h := NoFlags(FilterType(body)); curType := NIL; IF bad THEN RETURN END;
				b := ObvStr.NewBuilder();
				IF cb.len > 0 THEN b.AddStr(ObvStr.Sub(cb.Done()^, 5, cb.len - 5)); b.Char(0AX); b.Add("    ") END;
				b.AddStr(x); b.Char(" "); Join(h, 0, h.n, " ", b); b.Char(";"); Add(types, b.Done())
			ELSE
				names := NewToks();
				WHILE ~bad & ~Is(Peek(p, 0), ":") DO
					IF AtEnd(p) THEN RETURN END;
					x := Next(p);
					IF Letter(x) & (Is(Peek(p, 0), "*") OR Is(Peek(p, 0), "-")) THEN Add(names, x); Add(expVars, x) END;
					IF Is(x, "[") THEN
						REPEAT s := Next(p) UNTIL Is(s, "]") OR AtEnd(p);
						IF bad THEN RETURN END
					END
				END;
				s := Next(p);
				body := UntilSemicolon(p);
				IF names.n > 0 THEN
					h := NoFlags(FilterType(body)); IF bad THEN RETURN END;
					b := ObvStr.NewBuilder(); Join(names, 0, names.n, ", ", b); b.Add(": "); Join(h, 0, h.n, " ", b); b.Char(";");
					Add(vars, b.Done())
				END
			END
		END;
		IF bad THEN RETURN END;
		FOR i := 0 TO nimp - 1 DO IF i # falias THEN Add(deps, imports[i].a[imports[i].n - 1]) END END;
		cb := ObvStr.NewBuilder();
		FOR k := 0 TO anns.n - 1 DO	(* модульные аннотации — в начало заглушки *)
			IF (annUsed[k] = 0) & AnnModule(k) THEN CarryAnn(k, rel, cb, "  ") END
		END;
		o := ObvStr.NewBuilder();
		o.Add("DEFINITION "); o.AddStr(name); Line(o, ";");
		o.Add("  (* сгенерировано scripts/cp_stubgen.py из active_bb "); o.AddStr(rel);
		IF ncontracts = 0 THEN Line(o, "; без контрактов *)")
		ELSE	(* ObvStubGen: контракты из исходника; вызывающий принимает их на веру — модуль должен быть проверен сам *)
			Line(o, "; контракты из исходника (аннотации и ASSERT): верны, только если этот модуль проверен *)")
		END;
		IF ferr # NIL THEN o.Add("  (* "); o.AddStr(ferr); Line(o, " *)") END;
		IF (nimp > 1) OR (nimp = 1) & (falias < 0) THEN	(* Formal — только в контрактах, они уже переведены *)
			o.Add("  IMPORT "); k := 0;
			FOR i := 0 TO nimp - 1 DO
				IF i # falias THEN
					IF k > 0 THEN o.Add(", ") END;
					Join(imports[i], 0, imports[i].n, " ", o); INC(k)
				END
			END;
			Line(o, ";")
		END;
		IF cb.len > 0 THEN o.AddStr(ObvStr.Sub(cb.Done()^, 1, cb.len - 1)); o.Char(0AX) END;
		OwnershipPolicy(o);
		InferredInvariants(text, n, o);
		FOR i := 0 TO ghostAnn.n - 1 DO Line(o, ghostAnn.a[i]^) END;
		FOR i := 0 TO mkinds.n - 1 DO Line(o, mkinds.a[i]^) END;
		IF consts.n > 0 THEN Line(o, "  CONST"); FOR i := 0 TO consts.n - 1 DO o.Add("    "); o.AddStr(consts.a[i]); o.Char(0AX) END END;
		IF types.n > 0 THEN Line(o, "  TYPE"); FOR i := 0 TO types.n - 1 DO o.Add("    "); o.AddStr(types.a[i]); o.Char(0AX) END END;
		IF vars.n > 0 THEN Line(o, "  VAR"); FOR i := 0 TO vars.n - 1 DO o.Add("    "); o.AddStr(vars.a[i]); o.Char(0AX) END END;
		FOR i := 0 TO procs.n - 1 DO o.Add("  "); o.AddStr(procs.a[i]); o.Char(0AX) END;
		o.Add("END "); o.AddStr(name); Line(o, ".");
		res := o.Done()
	END Gen;

	(* --- поиск исходника -------------------------------------------------- *)

	PROCEDURE ReadText (IN path: ARRAY OF CHAR; OUT text: Str): BOOLEAN;
		VAR raw: ObvBuf.Buffer;
	BEGIN
		raw := ObvBuf.New(); text := NIL;
		IF ~ObvJsonIo.ReadFile(path, raw) THEN RETURN FALSE END;
		text := ObvStr.Decode(raw, TRUE);
		RETURN TRUE
	END ReadText;

	PROCEDURE FindSource (IN root, name: ARRAY OF CHAR; OUT rel, text: Str): BOOLEAN;
	(* find_source: слова имени [A-Z][a-z0-9_]* — префиксы подсистемы, затем System *)
		VAR words: Toks; i, j, k, v, len: INTEGER; sub, rest: ObvStr.Builder; path: ObvStr.Builder; c: CHAR;
	BEGIN
		(* плоский корень исходников (verify --src-root): ROOT/Name.cp — расхождение с cp_stubgen.py *)
		path := ObvStr.NewBuilder(); path.Add(name); path.Add(".cp"); rel := path.Done();
		path := ObvStr.NewBuilder(); path.Add(root); path.Char("/"); path.AddStr(rel);
		IF ReadText(path.Done()^, text) THEN RETURN TRUE END;
		words := NewToks(); i := 0; len := ObvStr.Len(name);
		WHILE i < len DO
			c := name[i];
			IF (c >= "A") & (c <= "Z") THEN
				j := i + 1;
				WHILE (j < len) & ((name[j] >= "a") & (name[j] <= "z") OR IsDigit(name[j]) OR (name[j] = "_")) DO INC(j) END;
				Add(words, ObvStr.Sub(name, i, j - i)); i := j
			ELSE INC(i)
			END
		END;
		IF words.n = 0 THEN j := 1 ELSE j := words.n END;
		FOR k := 1 TO j DO	(* k = words.n — кандидат ("System", name) *)
			sub := ObvStr.NewBuilder(); rest := ObvStr.NewBuilder();
			IF k < words.n THEN
				Join(words, 0, k, "", sub);
				IF sub.len < len THEN rest.AddStr(ObvStr.Sub(name, sub.len, len - sub.len)) END
			ELSE sub.Add("System"); rest.Add(name)
			END;
			v := 0;
			WHILE (v < LEN(variants)) & (variants[v] # "") DO
				path := ObvStr.NewBuilder(); path.AddStr(sub.Done()); path.Char("/"); path.Add(variants[v]); path.Char("/");
				path.AddStr(rest.Done()); path.Add(".cp");
				rel := path.Done();
				path := ObvStr.NewBuilder(); path.Add(root); path.Char("/"); path.AddStr(rel);
				IF ReadText(path.Done()^, text) THEN RETURN TRUE END;
				INC(v)
			END
		END;
		rel := NIL; text := NIL;
		RETURN FALSE
	END FindSource;

	PROCEDURE Contains (IN t, sub: ARRAY OF CHAR): BOOLEAN;
		VAR i, j, n, m: INTEGER;
	BEGIN
		n := ObvStr.Len(t); m := ObvStr.Len(sub);
		FOR i := 0 TO n - m DO
			j := 0; WHILE (j < m) & (t[i + j] = sub[j]) DO INC(j) END;
			IF j = m THEN RETURN TRUE END
		END;
		RETURN FALSE
	END Contains;

	PROCEDURE Generate* (IN root, out: ARRAY OF CHAR; todo: Toks; msgs: ObvStr.Builder);
	(** __main__: todo — стек имён (берётся с конца), заглушки всех импортов транзитивно. *)
		VAR done, missing, deps: Toks; m, rel, text, name, res, old: Str; i, j, k: INTEGER; seen: BOOLEAN;
			dst, o: ObvStr.Builder; bytes: ObvBuf.Buffer; ok: BOOLEAN;
	BEGIN
		done := NewToks(); missing := NewToks();
		WHILE todo.n > 0 DO
			m := todo.a[todo.n - 1]; DEC(todo.n);
			seen := Is(m, "SYSTEM"); i := 0;
			WHILE ~seen & (i < done.n) DO IF done.a[i]^ = m^ THEN seen := TRUE END; INC(i) END;
			IF ~seen THEN
				Add(done, m);
				IF ~FindSource(root, m^, rel, text) THEN Add(missing, m)
				ELSE
					deps := NewToks();
					Gen(text^, ObvStr.Len(text^), rel, name, res, deps);
					IF bad OR (res = NIL) THEN
						msgs.Add("stubgen: "); msgs.AddStr(m); msgs.Add(": "); Line(msgs, "cannot parse source")
					ELSE
						dst := ObvStr.NewBuilder(); dst.Add(out); dst.Char("/"); dst.AddStr(m); dst.Add(".def");
						IF ~ReadText(dst.Done()^, old) OR Contains(old^, marker) THEN
							bytes := ObvBuf.New(); o := ObvStr.NewBuilder(); o.AddStr(res); o.Encode(bytes);
							ok := ObvJsonIo.WriteFile(dst.Done()^, bytes.data^, bytes.len);
							IF ~ok THEN msgs.Add("stubgen: cannot write "); msgs.AddStr(dst.Done()); msgs.Char(0AX) END
						END;
						AddAll(todo, deps)
					END
				END
			END
		END;
		IF missing.n > 0 THEN
			FOR i := 1 TO missing.n - 1 DO	(* sorted() *)
				k := i; m := missing.a[i];
				WHILE (k > 0) & (missing.a[k - 1]^ > m^) DO missing.a[k] := missing.a[k - 1]; DEC(k) END;
				missing.a[k] := m
			END;
			msgs.Add("stubgen: no source: "); Join(missing, 0, missing.n, " ", msgs); msgs.Char(0AX)
		END
	END Generate;

	(* --- команда ---------------------------------------------------------- *)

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

	PROCEDURE Words (IN s: ARRAY OF CHAR; out: Toks);
		VAR i, j, n: INTEGER;
	BEGIN
		i := 0; n := ObvStr.Len(s);
		WHILE i < n DO
			IF s[i] <= " " THEN INC(i)
			ELSE j := i; WHILE (j < n) & (s[j] > " ") DO INC(j) END; Add(out, ObvStr.Sub(s, i, j - i)); i := j
			END
		END
	END Words;

	PROCEDURE SetOrder (IN s: ARRAY OF CHAR);
		VAR i, v, k: INTEGER;
	BEGIN
		i := 8; v := 0; k := 0;
		WHILE (s[i] # 0X) & (v < LEN(variants)) DO
			IF s[i] = "," THEN variants[v][k] := 0X; INC(v); k := 0
			ELSIF k < LEN(variants[0]) - 1 THEN variants[v][k] := s[i]; INC(k)
			END;
			INC(i)
		END;
		IF v < LEN(variants) THEN variants[v][k] := 0X; INC(v) END;
		WHILE v < LEN(variants) DO variants[v] := ""; INC(v) END
	END SetOrder;

	PROCEDURE ImportsOf (text: Str; out: Toks);
	(* настоящие имена модулей из IMPORT исходника text *)
		VAR t: Toks; i: INTEGER;
	BEGIN
		t := Tokenize(text^, ObvStr.Len(text^)); i := 0;
		WHILE (i < t.n) & ~Is(t.a[i], "IMPORT") & ~Is(t.a[i], "CONST") & ~Is(t.a[i], "TYPE") & ~Is(t.a[i], "VAR")
			& ~Is(t.a[i], "PROCEDURE") & ~Is(t.a[i], "BEGIN") DO INC(i) END;
		IF (i < t.n) & Is(t.a[i], "IMPORT") THEN
			INC(i);
			WHILE (i < t.n) & ~Is(t.a[i], ";") DO
				IF Letter(t.a[i]) & ((i + 1 >= t.n) OR Is(t.a[i + 1], ",") OR Is(t.a[i + 1], ";")) & ~Is(t.a[i], "SYSTEM") THEN
					Add(out, t.a[i])
				END;
				INC(i)
			END
		END
	END ImportsOf;

	PROCEDURE Run*;
	(** ObvStubGen.Run ROOT OUTDIR RESULT Module... (или @FILE со списком имён); статус 0, 2 — неверные параметры. *)
		VAR par, text: Str; args, todo, imps: Toks; i, j: INTEGER; msgs: ObvStr.Builder; bytes: ObvBuf.Buffer;
	BEGIN
		imps := NewToks(); annDir := "";
		par := GetPar(); args := NewToks(); Words(par^, args);
		IF args.n < 3 THEN ObvRun.SetStatus(2); RETURN END;
		todo := NewToks();
		FOR i := 3 TO args.n - 1 DO
			IF args.a[i][0] = "@" THEN
				IF ~ReadText(ObvStr.Sub(args.a[i], 1, ObvStr.Len(args.a[i]^) - 1)^, text) THEN ObvRun.SetStatus(2); RETURN END;
				Words(text^, todo)
			ELSE Add(todo, args.a[i])
			END
		END;
		j := 0;
		FOR i := 0 TO todo.n - 1 DO
			IF (ObvStr.Len(todo.a[i]^) > 8) & (ObvStr.Sub(todo.a[i]^, 0, 8)^ = "--order=") THEN	(* --order=Mod,Mod64,ModActive,Mod64Active: порядок вариантов *)
				SetOrder(todo.a[i]^)
			ELSIF (ObvStr.Len(todo.a[i]^) > 14) & (ObvStr.Sub(todo.a[i]^, 0, 14)^ = "--annotations=") THEN	(* слой аннотаций (раздел 19) *)
				annDir := ObvStr.Sub(todo.a[i]^, 14, ObvStr.Len(todo.a[i]^) - 14)$
			ELSIF (ObvStr.Len(todo.a[i]^) > 13) & (ObvStr.Sub(todo.a[i]^, 0, 13)^ = "--imports-of=") THEN
				(* --imports-of=FILE: модули из IMPORT файла FILE (verify --src-root) *)
				IF ReadText(ObvStr.Sub(todo.a[i]^, 13, ObvStr.Len(todo.a[i]^) - 13)^, text) THEN ImportsOf(text, imps) END
			ELSE todo.a[j] := todo.a[i]; INC(j)
			END
		END;
		todo.n := j; AddAll(todo, imps);
		msgs := ObvStr.NewBuilder();
		Generate(args.a[0]^, args.a[1]^, todo, msgs);
		bytes := ObvBuf.New(); msgs.Encode(bytes);
		IF ~ObvJsonIo.WriteFile(args.a[2]^, bytes.data^, bytes.len) THEN ObvRun.SetStatus(2) END
	END Run;

BEGIN
	empty := ObvStr.New("");
	variants[0] := "Mod64"; variants[1] := "Mod"; variants[2] := "Mod64Active"; variants[3] := "ModActive"; variants[4] := ""
END ObvStubGen.
