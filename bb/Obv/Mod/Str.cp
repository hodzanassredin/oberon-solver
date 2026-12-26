MODULE ObvStr;
(** Строки CHAR (UTF-16, только BMP) для фронтенда: динамическая строка Str
	(всегда с 0X в конце), построитель Builder, repr() в духе Python и
	декодирование UTF-8 из ObvBuf. Классы символов повторяют str.isspace,
	str.isprintable Python для BMP настолько, насколько это нужно лексеру
	и сообщениям об ошибках. *)

	IMPORT ObvBuf;

	CONST
		minCap = 32;

	TYPE
		Str* = POINTER TO ARRAY OF CHAR;
		Builder* = POINTER TO RECORD
			s: Str;
			len-: INTEGER
		END;

	VAR
		work-: LONGINT;	(** символов в новых строках (Sub) с запуска: детерминированная мера работы построения условий
			(ADR 0012 п. 54, ObvVc.WorkOver) *)

	PROCEDURE Len* (IN s: ARRAY OF CHAR): INTEGER;
		VAR n: INTEGER;
	BEGIN
		n := 0; WHILE (n < LEN(s)) & (s[n] # 0X) DO INC(n) END;
		RETURN n
	END Len;

	PROCEDURE SafeLen* (n, elemSize: INTEGER): INTEGER;
	(** длина одномерного массива для NEW в обход ошибки ядра BB64LIN (docs/findings/bb_kernel_sliver.md): блок
		tsize = (28 + n * elemSize + 23) DIV 16 * 16 = 262096 в свежем кластере оставляет 16-байтовый осколок —
		Kernel.NewBlock ASSERT 22. Такой длине добавляется 32 байта; строки и буферы кончаются 0X, лишнее не видно *)
	BEGIN
		IF (28 + n * elemSize + 23) DIV 16 * 16 = 262096 THEN RETURN n + 32 DIV elemSize END;
		RETURN n
	END SafeLen;

	PROCEDURE Charge* (n: LONGINT);
	(** к мере работы work: стоимость, которую Sub не видит (ObvSafety.GetValues: разбор и построение больших текстов SMT) *)
	BEGIN
		IF n > 0 THEN INC(work, n) END
	END Charge;

	PROCEDURE Sub* (IN s: ARRAY OF CHAR; from, n: INTEGER): Str;
	(** s[from..from+n) как новая строка. *)
		VAR r: Str; i: INTEGER;
	BEGIN
		ASSERT((from >= 0) & (n >= 0), 20);
		NEW(r, SafeLen(n + 1, 2)); INC(work, n + 16);
		FOR i := 0 TO n - 1 DO r[i] := s[from + i] END;
		r[n] := 0X;
		RETURN r
	END Sub;

	PROCEDURE New* (IN s: ARRAY OF CHAR): Str;
	BEGIN
		RETURN Sub(s, 0, Len(s))
	END New;

	PROCEDURE Eq* (a: Str; IN b: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (a # NIL) & (a^ = b)
	END Eq;

	PROCEDURE IsSpace* (ch: CHAR): BOOLEAN;
	(** str.isspace() Python. *)
	BEGIN
		RETURN (ch >= 9X) & (ch <= 0DX) OR (ch >= 1CX) & (ch <= 20X) OR (ch = 85X) OR (ch = 0A0X)
			OR (ch = 1680X) OR (ch >= 2000X) & (ch <= 200AX) OR (ch = 2028X) OR (ch = 2029X)
			OR (ch = 202FX) OR (ch = 205FX) OR (ch = 3000X)
	END IsSpace;

	PROCEDURE IsLineBreak* (ch: CHAR): BOOLEAN;
	(** Разделители str.splitlines() Python (кроме пары CR LF). *)
	BEGIN
		RETURN (ch >= 0AX) & (ch <= 0DX) OR (ch >= 1CX) & (ch <= 1EX) OR (ch = 85X) OR (ch = 2028X) OR (ch = 2029X)
	END IsLineBreak;

	PROCEDURE IsPrintable (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN ~((ch <= 1FX) OR (ch >= 7FX) & (ch <= 0A0X) OR (ch = 0ADX) OR (ch = 1680X)
			OR (ch >= 2000X) & (ch <= 200FX) OR (ch >= 2028X) & (ch <= 202FX) OR (ch >= 205FX) & (ch <= 206FX)
			OR (ch = 3000X) OR (ch >= 0D800X) & (ch <= 0F8FFX) OR (ch = 0FEFFX) OR (ch >= 0FFF9X) & (ch <= 0FFFBX)
			OR (ch >= 0FFFEX))
	END IsPrintable;

	PROCEDURE Lower* (ch: CHAR): CHAR;
	(** Нижний регистр для ASCII и кириллицы/латиницы-1 (Python .lower() на практике). *)
	BEGIN
		IF (ch >= "A") & (ch <= "Z") OR (ch >= 0C0X) & (ch <= 0DEX) & (ch # 0D7X) THEN RETURN CHR(ORD(ch) + 32)
		ELSIF (ch >= 410X) & (ch <= 42FX) THEN RETURN CHR(ORD(ch) + 32)
		ELSIF (ch >= 400X) & (ch <= 40FX) THEN RETURN CHR(ORD(ch) + 80)
		ELSE RETURN ch
		END
	END Lower;

	(* Builder *)

	PROCEDURE NewBuilder* (): Builder;
		VAR b: Builder;
	BEGIN
		NEW(b); NEW(b.s, minCap); b.len := 0; b.s[0] := 0X;
		RETURN b
	END NewBuilder;

	PROCEDURE (b: Builder) Char* (ch: CHAR), NEW;
		VAR ns: Str; i: INTEGER;
	BEGIN
		IF b.len + 2 > LEN(b.s^) THEN
			NEW(ns, SafeLen(LEN(b.s^) * 2, 2));
			FOR i := 0 TO b.len - 1 DO ns[i] := b.s[i] END;
			b.s := ns
		END;
		b.s[b.len] := ch; INC(b.len); b.s[b.len] := 0X
	END Char;

	PROCEDURE (b: Builder) Add* (IN s: ARRAY OF CHAR), NEW;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (i < LEN(s)) & (s[i] # 0X) DO b.Char(s[i]); INC(i) END
	END Add;

	PROCEDURE (b: Builder) AddStr* (s: Str), NEW;
	BEGIN
		IF s # NIL THEN b.Add(s^) END
	END AddStr;

	PROCEDURE (b: Builder) Int* (x: LONGINT), NEW;
		VAR t: ARRAY 24 OF CHAR; n: INTEGER;
	BEGIN
		IF x = MIN(LONGINT) THEN b.Add("-9223372036854775808"); RETURN END;
		IF x < 0 THEN b.Char("-"); x := -x END;
		n := 0;
		REPEAT t[n] := CHR(ORD("0") + SHORT(x MOD 10)); x := x DIV 10; INC(n) UNTIL x = 0;
		WHILE n > 0 DO DEC(n); b.Char(t[n]) END
	END Int;

	PROCEDURE (b: Builder) Hex* (x: LONGINT; lower: BOOLEAN; minDigits: INTEGER), NEW;
		VAR t: ARRAY 24 OF CHAR; n, d: INTEGER;
	BEGIN
		ASSERT(x >= 0, 20);
		n := 0;
		REPEAT
			d := SHORT(x MOD 16);
			IF d < 10 THEN t[n] := CHR(ORD("0") + d)
			ELSIF lower THEN t[n] := CHR(ORD("a") + d - 10)
			ELSE t[n] := CHR(ORD("A") + d - 10)
			END;
			x := x DIV 16; INC(n)
		UNTIL (x = 0) & (n >= minDigits);
		WHILE n > 0 DO DEC(n); b.Char(t[n]) END
	END Hex;

	PROCEDURE (b: Builder) Repr* (IN s: ARRAY OF CHAR), NEW;
	(** repr(s) Python. *)
		VAR i: INTEGER; q, ch: CHAR; hasSingle, hasDouble: BOOLEAN;
	BEGIN
		hasSingle := FALSE; hasDouble := FALSE; i := 0;
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			IF s[i] = "'" THEN hasSingle := TRUE ELSIF s[i] = '"' THEN hasDouble := TRUE END;
			INC(i)
		END;
		IF hasSingle & ~hasDouble THEN q := '"' ELSE q := "'" END;
		b.Char(q); i := 0;
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			ch := s[i];
			IF (ch = q) OR (ch = "\") THEN b.Char("\"); b.Char(ch)
			ELSIF ch = 9X THEN b.Add("\t")
			ELSIF ch = 0AX THEN b.Add("\n")
			ELSIF ch = 0DX THEN b.Add("\r")
			ELSIF IsPrintable(ch) THEN b.Char(ch)
			ELSIF ch <= 0FFX THEN b.Add("\x"); b.Hex(ORD(ch), TRUE, 2)
			ELSE b.Add("\u"); b.Hex(ORD(ch), TRUE, 4)
			END;
			INC(i)
		END;
		b.Char(q)
	END Repr;

	PROCEDURE (b: Builder) Done* (): Str, NEW;
	BEGIN
		RETURN Sub(b.s^, 0, b.len)
	END Done;

	PROCEDURE (b: Builder) Clear*, NEW;
	BEGIN
		b.len := 0; b.s[0] := 0X
	END Clear;

	PROCEDURE (b: Builder) Encode* (out: ObvBuf.Buffer), NEW;
	(** Дописать содержимое в out как UTF-8. *)
	BEGIN
		ASSERT(out # NIL, 20);
		out.AddString(b.s^)
	END Encode;

	PROCEDURE Decode* (in: ObvBuf.Buffer; universalNewlines: BOOLEAN): Str;
	(** UTF-8 -> CHAR. universalNewlines: CR LF и CR -> LF, как open().read() Python.
		Неверные последовательности и символы вне BMP дают "?". *)
		VAR b: Builder; i, c, c1, c2: INTEGER;
	BEGIN
		ASSERT(in # NIL, 20);
		b := NewBuilder(); i := 0;
		WHILE i < in.len DO
			c := ORD(in.data[i]); INC(i);
			IF c < 80H THEN
				IF universalNewlines & (c = 0DH) THEN
					IF (i < in.len) & (in.data[i] = 0AX) THEN INC(i) END;
					c := 0AH
				END;
				b.Char(CHR(c))
			ELSIF (c >= 0C0H) & (c < 0E0H) & (i < in.len) THEN
				c1 := ORD(in.data[i]) MOD 40H; INC(i);
				b.Char(CHR((c - 0C0H) * 40H + c1))
			ELSIF (c >= 0E0H) & (c < 0F0H) & (i + 1 < in.len) THEN
				c1 := ORD(in.data[i]) MOD 40H; c2 := ORD(in.data[i + 1]) MOD 40H; INC(i, 2);
				b.Char(CHR((c - 0E0H) * 1000H + c1 * 40H + c2))
			ELSE
				IF c >= 0F0H THEN INC(i, 3) END;
				b.Char("?")
			END
		END;
		RETURN b.Done()
	END Decode;

END ObvStr.
