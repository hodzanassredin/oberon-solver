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
	[code] — заголовок без байтов, без опережающих объявлений). Контрактов нет. Существующий файл перезаписывается, только если
	он сам сгенерирован (содержит "cp_stubgen.py"). Сообщения (как stderr Python) — в RESULT. *)

	IMPORT DevCommanders, TextModels, ObvStr, ObvBuf, ObvJsonIo, ObvRun;

	CONST marker = "cp_stubgen.py";

	TYPE
		Str = ObvStr.Str;
		Toks = POINTER TO RECORD a: POINTER TO ARRAY OF Str; n: INTEGER END;
		P = POINTER TO RECORD t: Toks; i: INTEGER END;

	VAR
		bad: BOOLEAN;	(* исключение Python (IndexError, AssertionError): модуль пропускается *)
		empty: Str;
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

	PROCEDURE Tokenize (IN text: ARRAY OF CHAR; n: INTEGER): Toks;
		VAR toks: Toks; i, j, e, depth: INTEGER; c, q: CHAR;
	BEGIN
		toks := NewToks(); i := 0;
		WHILE i < n DO
			c := text[i];
			IF (c = "(") & (i + 1 < n) & (text[i + 1] = "*") THEN
				depth := 1; INC(i, 2);
				WHILE (i < n) & (depth > 0) DO
					IF (text[i] = "(") & (i + 1 < n) & (text[i + 1] = "*") THEN INC(depth); INC(i, 2)
					ELSIF (text[i] = "*") & (i + 1 < n) & (text[i + 1] = ")") THEN DEC(depth); INC(i, 2)
					ELSE INC(i)
					END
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
				Add(toks, ObvStr.Sub(text, i, j - i)); i := j
			END
		END;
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

	PROCEDURE Gen (IN text: ARRAY OF CHAR; n: INTEGER; rel: Str; OUT name: Str; OUT res: Str; deps: Toks);
	(* gen(path): текст заглушки в res, импорты (настоящие имена) в deps; bad — модуль пропускается *)
		VAR p: P; s, x, pname, tname: Str; foreign, fwd, method, exported, code, nobody, abstract, emptyAttr: BOOLEAN;
			imports: POINTER TO ARRAY OF Toks; nimp, i, depth, section: INTEGER; cur, imp, flags, recv, hdr, h, inner, body, names: Toks;
			consts, types, vars, procs: Toks; b, o: ObvStr.Builder;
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
		IF Is(Peek(p, 0), "IMPORT") THEN
			s := Next(p);
			imp := UntilSemicolon(p); AddS(imp, ",");
			cur := NewToks();
			FOR i := 0 TO imp.n - 1 DO
				IF Is(imp.a[i], ",") THEN
					IF cur.n > 0 THEN
						IF nimp = LEN(imports^) THEN bad := TRUE; RETURN END;
						imports[nimp] := cur; INC(nimp)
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
			ELSIF Is(s, "TYPE") THEN s := Next(p); section := 2
			ELSIF Is(s, "VAR") THEN s := Next(p); section := 3
			ELSIF Is(s, "PROCEDURE") THEN
				s := Next(p); section := 0;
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
				hdr := UntilSemicolon(p);
				abstract := FALSE; emptyAttr := FALSE;
				WHILE (hdr.n >= 2) & Is(hdr.a[hdr.n - 2], ",") & (Is(hdr.a[hdr.n - 1], "NEW") OR Is(hdr.a[hdr.n - 1], "ABSTRACT")
					OR Is(hdr.a[hdr.n - 1], "EMPTY") OR Is(hdr.a[hdr.n - 1], "EXTENSIBLE")) DO
					IF Is(hdr.a[hdr.n - 1], "ABSTRACT") THEN abstract := TRUE ELSIF Is(hdr.a[hdr.n - 1], "EMPTY") THEN emptyAttr := TRUE END;
					DEC(hdr.n, 2)
				END;
				code := FALSE; FOR i := 0 TO flags.n - 1 DO IF Is(flags.a[i], "code") THEN code := TRUE END END;
				nobody := fwd OR abstract OR emptyAttr OR foreign OR code;
				IF ~nobody THEN SkipBody(p, pname) END;
				IF code & exported & ~method & ~fwd THEN	(* [code]: заголовок без байтов кода; вызов — без контракта (хавок) *)
					CodeHeader(hdr)
				END;
				IF exported & ~method & ~fwd THEN
					b := ObvStr.NewBuilder(); b.Add("PROCEDURE "); b.AddStr(pname); b.Char(" ");
					h := NoFlags(hdr); Join(h, 0, h.n, " ", b); b.Char(";"); Add(procs, b.Done())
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
					Join(h, 0, h.n, " ", b); b.Char(";"); Add(procs, b.Done())
				END
			ELSIF section = 0 THEN s := Next(p)
			ELSIF section = 1 THEN
				x := Next(p);
				IF Is(Peek(p, 0), "*") OR Is(Peek(p, 0), "-") THEN s := Next(p) END;
				body := UntilSemicolon(p);
				(* и закрытые: на них ссылаются экспортные типы; TRUE/FALSE тоже (WinApi.TRUE = 1) *)
				b := ObvStr.NewBuilder(); b.AddStr(x); b.Char(" "); Join(body, 0, body.n, " ", b); b.Char(";"); Add(consts, b.Done())
			ELSIF section = 2 THEN
				x := Next(p); exported := Is(Peek(p, 0), "*") OR Is(Peek(p, 0), "-");
				IF exported THEN s := Next(p) END;
				body := UntilSemicolon(p);
				(* и закрытые: на них ссылаются экспортные типы и заголовки (WString в GLib.g_utf16_to_utf8) *)
				h := NoFlags(FilterType(body)); IF bad THEN RETURN END;
				b := ObvStr.NewBuilder(); b.AddStr(x); b.Char(" "); Join(h, 0, h.n, " ", b); b.Char(";"); Add(types, b.Done())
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
		o := ObvStr.NewBuilder();
		o.Add("DEFINITION "); o.AddStr(name); Line(o, ";");
		o.Add("  (* сгенерировано scripts/cp_stubgen.py из active_bb "); o.AddStr(rel); Line(o, "; без контрактов *)");
		IF nimp > 0 THEN
			o.Add("  IMPORT ");
			FOR i := 0 TO nimp - 1 DO
				IF i > 0 THEN o.Add(", ") END;
				Join(imports[i], 0, imports[i].n, " ", o)
			END;
			Line(o, ";")
		END;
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

	PROCEDURE Run*;
	(** ObvStubGen.Run ROOT OUTDIR RESULT Module... (или @FILE со списком имён); статус 0, 2 — неверные параметры. *)
		VAR par, text: Str; args, todo: Toks; i, j: INTEGER; msgs: ObvStr.Builder; bytes: ObvBuf.Buffer;
	BEGIN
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
			ELSE todo.a[j] := todo.a[i]; INC(j)
			END
		END;
		todo.n := j;
		msgs := ObvStr.NewBuilder();
		Generate(args.a[0]^, args.a[1]^, todo, msgs);
		bytes := ObvBuf.New(); msgs.Encode(bytes);
		IF ~ObvJsonIo.WriteFile(args.a[2]^, bytes.data^, bytes.len) THEN ObvRun.SetStatus(2) END
	END Run;

BEGIN
	empty := ObvStr.New("");
	variants[0] := "Mod64"; variants[1] := "Mod"; variants[2] := "Mod64Active"; variants[3] := "ModActive"; variants[4] := ""
END ObvStubGen.
