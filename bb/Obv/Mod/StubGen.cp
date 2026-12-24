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

	IMPORT DevCommanders, TextModels, ObvStr, ObvBuf, ObvJsonIo, ObvRun, ObvO7Parse;

	CONST marker = "cp_stubgen.py";

	TYPE
		Str = ObvStr.Str;
		Toks = POINTER TO RECORD a: POINTER TO ARRAY OF Str; n: INTEGER END;
		P = POINTER TO RECORD t: Toks; i: INTEGER END;

	VAR
		bad: BOOLEAN;	(* исключение Python (IndexError, AssertionError): модуль пропускается *)
		empty: Str;
		(* лексемы основного списка: строка исходника; аннотации (*@ ... *) — сбоку: текст, номер лексемы, за которой
			стоит аннотация (toks.n в момент чтения), строка *)
		tline: POINTER TO ARRAY OF INTEGER;
		anns: Toks; annIdx, annLine: POINTER TO ARRAY OF INTEGER;
		lnPos, lnCur: INTEGER;
		annUsed: POINTER TO ARRAY OF INTEGER;	(* 0 — свободна, 1 — отнесена/отброшена *)
		ncontracts: INTEGER;	(* перенесено контрактов в текущую заглушку *)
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
		NEW(tline, 64); anns := NewToks(); NEW(annIdx, 16); NEW(annLine, 16); lnPos := 0; lnCur := 1; ncontracts := 0;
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
		RETURN Is(s, "LEN") OR Is(s, "ABS") OR Is(s, "ODD") OR Is(s, "ORD") OR Is(s, "CHR") OR Is(s, "MIN")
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
		IF CondOk(t, cf, ct, post, names, modes, aliases, cnames, tnames, bf, bt) THEN
			Note(o, rel, IntsFlag(tline, j), b.Done()^);
			o.Char(0AX); o.Add("    (*@ ");
			IF post THEN o.Add("ensures: ") ELSE o.Add("requires: ") END;
			Join(t, cf, ct, " ", o); o.Add(" *)"); INC(ncontracts)
		ELSE
			b.Add(" not carried: mentions state other than parameters/constants");
			Note(o, rel, IntsFlag(tline, j), b.Done()^)
		END
	END AssertContract;

	PROCEDURE CarryAnn (k: INTEGER; rel: Str; o: ObvStr.Builder; IN indent: ARRAY OF CHAR);
	(* аннотация anns[k] с пометкой строки исходника *)
	BEGIN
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

	PROCEDURE Gen (IN text: ARRAY OF CHAR; n: INTEGER; rel: Str; OUT name: Str; OUT res: Str; deps: Toks);
	(* gen(path): текст заглушки в res, импорты (настоящие имена) в deps; bad — модуль пропускается *)
		VAR p: P; s, x, pname, tname: Str; foreign, fwd, method, exported, code, nobody, abstract, emptyAttr: BOOLEAN;
			imports: POINTER TO ARRAY OF Toks; nimp, i, depth, section: INTEGER; cur, imp, flags, recv, hdr, h, inner, body, names: Toks;
			consts, types, vars, procs: Toks; b, o: ObvStr.Builder;
			aliases, cnames, tnames, pnames, pmodes: Toks; pstart, hdrEnd, bodyEnd, typeKw, k: INTEGER; cb: ObvStr.Builder;
	BEGIN
		bad := FALSE; name := empty; res := NIL;
		NEW(p); p.t := Tokenize(text, n); p.i := 0;
		IF ~Is(Next(p), "MODULE") THEN bad := TRUE; RETURN END;
		name := Next(p);
		foreign := Is(Peek(p, 0), "[");
		REPEAT s := Next(p) UNTIL Is(s, ";") OR AtEnd(p);
		IF bad THEN RETURN END;
		NEW(imports, 64); nimp := 0;
		consts := NewToks(); types := NewToks(); vars := NewToks(); procs := NewToks();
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
				abstract := FALSE; emptyAttr := FALSE;
				WHILE (hdr.n >= 2) & Is(hdr.a[hdr.n - 2], ",") & (Is(hdr.a[hdr.n - 1], "NEW") OR Is(hdr.a[hdr.n - 1], "ABSTRACT")
					OR Is(hdr.a[hdr.n - 1], "EMPTY") OR Is(hdr.a[hdr.n - 1], "EXTENSIBLE")) DO
					IF Is(hdr.a[hdr.n - 1], "ABSTRACT") THEN abstract := TRUE ELSIF Is(hdr.a[hdr.n - 1], "EMPTY") THEN emptyAttr := TRUE END;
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
					ProcContracts(p.t, pstart, hdrEnd, bodyEnd, ~nobody, exported, pnames, pmodes, aliases, cnames, tnames, rel, cb)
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
					b := ObvStr.NewBuilder(); b.Add("PROCEDURE "); b.AddStr(tname); b.Char("_"); b.AddStr(pname); b.Char(" ");
					Join(h, 0, h.n, " ", b); b.Char(";"); b.AddStr(cb.Done()); Add(procs, b.Done())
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
				x := Next(p); Add(tnames, x); exported := Is(Peek(p, 0), "*") OR Is(Peek(p, 0), "-");
				IF exported THEN s := Next(p) END;
				body := UntilSemicolon(p);
				(* и закрытые: на них ссылаются экспортные типы и заголовки (WString в GLib.g_utf16_to_utf8) *)
				h := NoFlags(FilterType(body)); IF bad THEN RETURN END;
				b := ObvStr.NewBuilder();
				IF cb.len > 0 THEN b.AddStr(ObvStr.Sub(cb.Done()^, 5, cb.len - 5)); b.Char(0AX); b.Add("    ") END;
				b.AddStr(x); b.Char(" "); Join(h, 0, h.n, " ", b); b.Char(";"); Add(types, b.Done())
			ELSE
				names := NewToks();
				WHILE ~bad & ~Is(Peek(p, 0), ":") DO
					IF AtEnd(p) THEN RETURN END;
					x := Next(p);
					IF Letter(x) & (Is(Peek(p, 0), "*") OR Is(Peek(p, 0), "-")) THEN Add(names, x) END;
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
		FOR i := 0 TO nimp - 1 DO Add(deps, imports[i].a[imports[i].n - 1]) END;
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
		IF nimp > 0 THEN
			o.Add("  IMPORT ");
			FOR i := 0 TO nimp - 1 DO
				IF i > 0 THEN o.Add(", ") END;
				Join(imports[i], 0, imports[i].n, " ", o)
			END;
			Line(o, ";")
		END;
		IF cb.len > 0 THEN o.AddStr(ObvStr.Sub(cb.Done()^, 1, cb.len - 1)); o.Char(0AX) END;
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
		imps := NewToks();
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
