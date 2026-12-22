MODULE ObvJson;
(** Значения JSON с порядком ключей как у dict Python, разбор (json.loads)
	и запись, байт в байт как json.dumps(..., ensure_ascii=False) в трёх видах:
	компактный (separators=(",", ":")), по умолчанию (", ", ": ") и indent=2;
	sort_keys — по кодам символов. Глубина вложенности ограничена только
	maxDepth (кэш лемм хранит доказательства глубиной в сотни уровней, M7).
	Числа хранятся текстом: целые нормализуются (-0 -> 0), вещественные
	пишутся как прочитаны (repr(float) Python не повторяется — в кэше и
	пакетах их нет). Строки — CHAR (UTF-16): символы вне BMP — суррогатные
	пары, в UTF-8 пишутся одним символом. Порядок sort_keys для ключей вне
	BMP может отличаться от Python (суррогаты против U+E000..U+FFFF). *)

	IMPORT ObvStr, ObvBuf, ObvMap, A := ObvAst;

	CONST
		compact* = 0; spaced* = 1; indent2* = 2;	(** виды записи *)
		maxDepth = 5000;

	TYPE
		Str = ObvStr.Str;
		Builder = ObvStr.Builder;

		Value* = POINTER TO ABSTRACT RECORD END;
		Null* = POINTER TO RECORD (Value) END;
		Bool* = POINTER TO RECORD (Value) b-: BOOLEAN END;
		Num* = POINTER TO RECORD (Value)
			text-: Str;
			isInt-: BOOLEAN;	(** целое, помещается в LONGINT *)
			int-: LONGINT
		END;
		String* = POINTER TO RECORD (Value) s-: Str END;
		Arr* = POINTER TO RECORD (Value) items-: A.List END;
		Obj* = POINTER TO RECORD (Value)
			keys: A.Names;
			vals: A.List;
			index: ObvMap.Map	(* ключ -> позиция *)
		END;

		Parser = POINTER TO RECORD
			s: Str; n, i: INTEGER;
			err: Str
		END;

	(* --- конструкторы ---------------------------------------------------- *)

	PROCEDURE NewNull* (): Null;
		VAR v: Null;
	BEGIN
		NEW(v); RETURN v
	END NewNull;

	PROCEDURE NewBool* (b: BOOLEAN): Bool;
		VAR v: Bool;
	BEGIN
		NEW(v); v.b := b; RETURN v
	END NewBool;

	PROCEDURE NewInt* (x: LONGINT): Num;
		VAR v: Num; b: Builder;
	BEGIN
		NEW(v); b := ObvStr.NewBuilder(); b.Int(x); v.text := b.Done(); v.isInt := TRUE; v.int := x;
		RETURN v
	END NewInt;

	PROCEDURE NewStr* (s: Str): String;
		VAR v: String;
	BEGIN
		ASSERT(s # NIL, 20);
		NEW(v); v.s := s; RETURN v
	END NewStr;

	PROCEDURE NewString* (IN s: ARRAY OF CHAR): String;
	BEGIN
		RETURN NewStr(ObvStr.New(s))
	END NewString;

	PROCEDURE NewArr* (): Arr;
		VAR v: Arr;
	BEGIN
		NEW(v); v.items := A.NewList(); RETURN v
	END NewArr;

	PROCEDURE NewObj* (): Obj;
		VAR v: Obj;
	BEGIN
		NEW(v); v.keys := A.NewNames(); v.vals := A.NewList(); v.index := ObvMap.New();
		RETURN v
	END NewObj;

	PROCEDURE (a: Arr) Add* (x: Value), NEW;
	BEGIN
		ASSERT(x # NIL, 20);
		a.items.Add(x)
	END Add;

	PROCEDURE (a: Arr) Len* (): INTEGER, NEW;
	BEGIN
		RETURN a.items.len
	END Len;

	PROCEDURE (a: Arr) Item* (i: INTEGER): Value, NEW;
	BEGIN
		RETURN a.items.Get(i)(Value)
	END Item;

	PROCEDURE (o: Obj) Put* (IN key: ARRAY OF CHAR; x: Value), NEW;
	(** d[key] = x: существующий ключ сохраняет место. *)
		VAR i: LONGINT;
	BEGIN
		ASSERT(x # NIL, 20);
		IF o.index.GetInt(key, i) THEN o.vals.Set(SHORT(i), x)
		ELSE o.index.PutInt(key, o.keys.len); o.keys.Add(ObvStr.New(key)); o.vals.Add(x)
		END
	END Put;

	PROCEDURE (o: Obj) Get* (IN key: ARRAY OF CHAR): Value, NEW;
	(** NIL — нет ключа. *)
		VAR i: LONGINT;
	BEGIN
		IF o.index.GetInt(key, i) THEN RETURN o.vals.Get(SHORT(i))(Value) END;
		RETURN NIL
	END Get;

	PROCEDURE (o: Obj) Has* (IN key: ARRAY OF CHAR): BOOLEAN, NEW;
	BEGIN
		RETURN o.index.Has(key)
	END Has;

	PROCEDURE (o: Obj) Len* (): INTEGER, NEW;
	BEGIN
		RETURN o.keys.len
	END Len;

	PROCEDURE (o: Obj) Key* (i: INTEGER): Str, NEW;
	BEGIN
		RETURN o.keys.Get(i)
	END Key;

	PROCEDURE (o: Obj) Val* (i: INTEGER): Value, NEW;
	BEGIN
		RETURN o.vals.Get(i)(Value)
	END Val;

	PROCEDURE (o: Obj) Delete* (IN key: ARRAY OF CHAR), NEW;
	(** d.pop(key, None) *)
		VAR keys: A.Names; vals: A.List; i: INTEGER;
	BEGIN
		IF ~o.index.Has(key) THEN RETURN END;
		keys := o.keys; vals := o.vals;
		o.keys := A.NewNames(); o.vals := A.NewList(); o.index := ObvMap.New();
		FOR i := 0 TO keys.len - 1 DO
			IF keys.Get(i)^ # key THEN o.Put(keys.Get(i)^, vals.Get(i)(Value)) END
		END
	END Delete;

	PROCEDURE (o: Obj) Copy* (): Obj, NEW;
	(** dict(o): мелкая копия *)
		VAR r: Obj; i: INTEGER;
	BEGIN
		r := NewObj();
		FOR i := 0 TO o.keys.len - 1 DO r.Put(o.keys.Get(i)^, o.vals.Get(i)(Value)) END;
		RETURN r
	END Copy;

	(* --- доступ ---------------------------------------------------------- *)

	PROCEDURE AsObj* (v: Value): Obj;
	BEGIN
		IF (v # NIL) & (v IS Obj) THEN RETURN v(Obj) END;
		RETURN NIL
	END AsObj;

	PROCEDURE AsArr* (v: Value): Arr;
	BEGIN
		IF (v # NIL) & (v IS Arr) THEN RETURN v(Arr) END;
		RETURN NIL
	END AsArr;

	PROCEDURE AsStr* (v: Value): Str;
	BEGIN
		IF (v # NIL) & (v IS String) THEN RETURN v(String).s END;
		RETURN NIL
	END AsStr;

	PROCEDURE IsNull* (v: Value): BOOLEAN;
	BEGIN
		RETURN (v # NIL) & (v IS Null)
	END IsNull;

	PROCEDURE TypeName* (v: Value): Str;
	(** type(x).__name__ Python для сообщений *)
	BEGIN
		IF v = NIL THEN RETURN ObvStr.New("NoneType") END;
		WITH v: Null DO RETURN ObvStr.New("NoneType")
		| v: Bool DO RETURN ObvStr.New("bool")
		| v: Num DO IF v.isInt THEN RETURN ObvStr.New("int") ELSE RETURN ObvStr.New("float") END
		| v: String DO RETURN ObvStr.New("str")
		| v: Arr DO RETURN ObvStr.New("list")
		| v: Obj DO RETURN ObvStr.New("dict")
		END
	END TypeName;

	(* --- запись ---------------------------------------------------------- *)

	PROCEDURE Hex4 (b: Builder; c: INTEGER);
	BEGIN
		b.Add("\u"); b.Hex(c, TRUE, 4)
	END Hex4;

	PROCEDURE WriteStr* (b: Builder; IN s: ARRAY OF CHAR);
	(** строка JSON (ensure_ascii=False) *)
		VAR i: INTEGER; ch: CHAR;
	BEGIN
		b.Char('"'); i := 0;
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			ch := s[i];
			IF ch = '"' THEN b.Add('\"')
			ELSIF ch = "\" THEN b.Add("\\")
			ELSIF ch = 0AX THEN b.Add("\n")
			ELSIF ch = 0DX THEN b.Add("\r")
			ELSIF ch = 09X THEN b.Add("\t")
			ELSIF ch = 08X THEN b.Add("\b")
			ELSIF ch = 0CX THEN b.Add("\f")
			ELSIF ch < " " THEN Hex4(b, ORD(ch))
			ELSE b.Char(ch)
			END;
			INC(i)
		END;
		b.Char('"')
	END WriteStr;

	PROCEDURE SortedOrder (o: Obj): POINTER TO ARRAY OF INTEGER;
		VAR p: POINTER TO ARRAY OF INTEGER; i, j, t, n: INTEGER;
	BEGIN
		n := o.keys.len; NEW(p, n);
		FOR i := 0 TO n - 1 DO p[i] := i END;
		(* вставками: устойчиво, ключи уникальны *)
		FOR i := 1 TO n - 1 DO
			t := p[i]; j := i - 1;
			WHILE (j >= 0) & (o.keys.Get(p[j])^ > o.keys.Get(t)^) DO p[j + 1] := p[j]; DEC(j) END;
			p[j + 1] := t
		END;
		RETURN p
	END SortedOrder;

	PROCEDURE Newline (b: Builder; mode, depth: INTEGER);
		VAR i: INTEGER;
	BEGIN
		IF mode = indent2 THEN
			b.Char(0AX);
			FOR i := 1 TO depth * 2 DO b.Char(" ") END
		END
	END Newline;

	PROCEDURE Emit (v: Value; b: Builder; mode, depth: INTEGER; sort: BOOLEAN);
		VAR i, k: INTEGER; p: POINTER TO ARRAY OF INTEGER;
	BEGIN
		WITH v: Null DO b.Add("null")
		| v: Bool DO IF v.b THEN b.Add("true") ELSE b.Add("false") END
		| v: Num DO b.AddStr(v.text)
		| v: String DO WriteStr(b, v.s^)
		| v: Arr DO
			IF v.items.len = 0 THEN b.Add("[]")
			ELSE
				b.Char("[");
				FOR i := 0 TO v.items.len - 1 DO
					IF i > 0 THEN b.Char(","); IF mode = spaced THEN b.Char(" ") END END;
					Newline(b, mode, depth + 1);
					Emit(v.items.Get(i)(Value), b, mode, depth + 1, sort)
				END;
				Newline(b, mode, depth); b.Char("]")
			END
		| v: Obj DO
			IF v.keys.len = 0 THEN b.Add("{}")
			ELSE
				IF sort THEN p := SortedOrder(v) ELSE NEW(p, v.keys.len); FOR i := 0 TO v.keys.len - 1 DO p[i] := i END END;
				b.Char("{");
				FOR i := 0 TO v.keys.len - 1 DO
					k := p[i];
					IF i > 0 THEN b.Char(","); IF mode = spaced THEN b.Char(" ") END END;
					Newline(b, mode, depth + 1);
					WriteStr(b, v.keys.Get(k)^);
					IF mode = compact THEN b.Char(":") ELSE b.Add(": ") END;
					Emit(v.vals.Get(k)(Value), b, mode, depth + 1, sort)
				END;
				Newline(b, mode, depth); b.Char("}")
			END
		END
	END Emit;

	PROCEDURE Write* (v: Value; b: Builder; mode: INTEGER; sortKeys: BOOLEAN);
	(** json.dumps(v, ensure_ascii=False, sort_keys=sortKeys, ...) по виду mode *)
	BEGIN
		ASSERT(v # NIL, 20); ASSERT((mode >= compact) & (mode <= indent2), 21);
		Emit(v, b, mode, 0, sortKeys)
	END Write;

	PROCEDURE Dumps* (v: Value; mode: INTEGER; sortKeys: BOOLEAN): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); Write(v, b, mode, sortKeys);
		RETURN b.Done()
	END Dumps;

	PROCEDURE Encode* (IN s: ARRAY OF CHAR; out: ObvBuf.Buffer);
	(** UTF-8 с суррогатными парами (str.encode("utf-8")) *)
		VAR i, c, d: INTEGER;
	BEGIN
		i := 0;
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			c := ORD(s[i]); INC(i);
			IF (c >= 0D800H) & (c < 0DC00H) & (i < LEN(s)) & (ORD(s[i]) >= 0DC00H) & (ORD(s[i]) < 0E000H) THEN
				d := ORD(s[i]); INC(i);
				c := 10000H + (c - 0D800H) * 400H + (d - 0DC00H);
				out.AddChar(SHORT(CHR(0F0H + c DIV 40000H)));
				out.AddChar(SHORT(CHR(80H + c DIV 1000H MOD 40H)));
				out.AddChar(SHORT(CHR(80H + c DIV 40H MOD 40H)));
				out.AddChar(SHORT(CHR(80H + c MOD 40H)))
			ELSIF c < 80H THEN out.AddChar(SHORT(CHR(c)))
			ELSIF c < 800H THEN
				out.AddChar(SHORT(CHR(0C0H + c DIV 40H))); out.AddChar(SHORT(CHR(80H + c MOD 40H)))
			ELSE
				out.AddChar(SHORT(CHR(0E0H + c DIV 1000H)));
				out.AddChar(SHORT(CHR(80H + c DIV 40H MOD 40H))); out.AddChar(SHORT(CHR(80H + c MOD 40H)))
			END
		END
	END Encode;

	PROCEDURE Decode* (in: ObvBuf.Buffer): Str;
	(** UTF-8 -> CHAR; вне BMP — суррогатная пара; неверное — U+FFFD *)
		VAR b: Builder; i, c, n, k, x: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); i := 0;
		WHILE i < in.len DO
			c := ORD(in.data[i]); INC(i);
			IF c < 80H THEN b.Char(CHR(c))
			ELSE
				IF (c >= 0C0H) & (c < 0E0H) THEN n := 1; x := c - 0C0H
				ELSIF (c >= 0E0H) & (c < 0F0H) THEN n := 2; x := c - 0E0H
				ELSIF (c >= 0F0H) & (c < 0F8H) THEN n := 3; x := c - 0F0H
				ELSE n := -1
				END;
				IF (n < 0) OR (i + n > in.len) THEN b.Char(0FFFDX)
				ELSE
					k := 0;
					WHILE (k < n) & (ORD(in.data[i + k]) DIV 40H = 2) DO x := x * 40H + ORD(in.data[i + k]) MOD 40H; INC(k) END;
					IF k < n THEN b.Char(0FFFDX); INC(i, k)
					ELSE
						INC(i, n);
						IF x >= 10000H THEN
							x := x - 10000H; b.Char(CHR(0D800H + x DIV 400H)); b.Char(CHR(0DC00H + x MOD 400H))
						ELSE b.Char(CHR(x))
						END
					END
				END
			END
		END;
		RETURN b.Done()
	END Decode;

	PROCEDURE DumpsBytes* (v: Value; mode: INTEGER; sortKeys: BOOLEAN; out: ObvBuf.Buffer);
	BEGIN
		Encode(Dumps(v, mode, sortKeys)^, out)
	END DumpsBytes;

	(* --- разбор (json.loads) -------------------------------------------- *)

	PROCEDURE (p: Parser) Fail (IN what: ARRAY OF CHAR; pos: INTEGER), NEW;
	(* json.JSONDecodeError: "msg: line L column C (char N)" *)
		VAR b: Builder; line, col, j: INTEGER;
	BEGIN
		IF p.err # NIL THEN RETURN END;
		line := 1; col := 1;
		FOR j := 0 TO pos - 1 DO IF p.s[j] = 0AX THEN INC(line); col := 1 ELSE INC(col) END END;
		b := ObvStr.NewBuilder(); b.Add(what); b.Add(": line "); b.Int(line); b.Add(" column "); b.Int(col);
		b.Add(" (char "); b.Int(pos); b.Char(")");
		p.err := b.Done()
	END Fail;

	PROCEDURE (p: Parser) Ws, NEW;
	BEGIN
		WHILE (p.i < p.n) & ((p.s[p.i] = " ") OR (p.s[p.i] = 09X) OR (p.s[p.i] = 0AX) OR (p.s[p.i] = 0DX)) DO INC(p.i) END
	END Ws;

	PROCEDURE HexVal (ch: CHAR): INTEGER;
	BEGIN
		IF (ch >= "0") & (ch <= "9") THEN RETURN ORD(ch) - ORD("0")
		ELSIF (ch >= "a") & (ch <= "f") THEN RETURN ORD(ch) - ORD("a") + 10
		ELSIF (ch >= "A") & (ch <= "F") THEN RETURN ORD(ch) - ORD("A") + 10
		END;
		RETURN -1
	END HexVal;

	PROCEDURE (p: Parser) String (): Str, NEW;
	(* p.s[p.i] = '"' *)
		VAR b: Builder; start, j, h, x: INTEGER; ch: CHAR;
	BEGIN
		start := p.i; INC(p.i); b := ObvStr.NewBuilder();
		LOOP
			IF p.i >= p.n THEN p.Fail("Unterminated string starting at", start); RETURN NIL END;
			ch := p.s[p.i];
			IF ch = '"' THEN INC(p.i); EXIT
			ELSIF ch = "\" THEN
				IF p.i + 1 >= p.n THEN p.Fail("Unterminated string starting at", start); RETURN NIL END;
				ch := p.s[p.i + 1];
				IF ch = '"' THEN b.Char('"') ELSIF ch = "\" THEN b.Char("\") ELSIF ch = "/" THEN b.Char("/")
				ELSIF ch = "b" THEN b.Char(08X) ELSIF ch = "f" THEN b.Char(0CX) ELSIF ch = "n" THEN b.Char(0AX)
				ELSIF ch = "r" THEN b.Char(0DX) ELSIF ch = "t" THEN b.Char(09X)
				ELSIF ch = "u" THEN
					x := 0;
					FOR j := 0 TO 3 DO
						IF p.i + 2 + j < p.n THEN h := HexVal(p.s[p.i + 2 + j]) ELSE h := -1 END;
						IF h < 0 THEN p.Fail("Invalid \uXXXX escape", p.i + 1); RETURN NIL END;
						x := x * 16 + h
					END;
					b.Char(CHR(x)); INC(p.i, 4)
				ELSE p.Fail("Invalid \escape", p.i); RETURN NIL
				END;
				INC(p.i, 2)
			ELSIF ch < " " THEN p.Fail("Invalid control character at", p.i); RETURN NIL
			ELSE b.Char(ch); INC(p.i)
			END
		END;
		RETURN b.Done()
	END String;

	PROCEDURE IsDigit (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "0") & (ch <= "9")
	END IsDigit;

	PROCEDURE (p: Parser) Number (): Value, NEW;
		VAR start, j: INTEGER; isInt, neg, fits: BOOLEAN; v: Num; x: LONGINT; d: INTEGER;
	BEGIN
		start := p.i; isInt := TRUE;
		IF p.s[p.i] = "-" THEN INC(p.i) END;
		IF (p.i >= p.n) OR ~IsDigit(p.s[p.i]) THEN p.Fail("Expecting value", start); RETURN NIL END;
		IF p.s[p.i] = "0" THEN INC(p.i) ELSE WHILE (p.i < p.n) & IsDigit(p.s[p.i]) DO INC(p.i) END END;
		IF (p.i + 1 < p.n) & (p.s[p.i] = ".") & IsDigit(p.s[p.i + 1]) THEN
			isInt := FALSE; INC(p.i); WHILE (p.i < p.n) & IsDigit(p.s[p.i]) DO INC(p.i) END
		END;
		IF (p.i < p.n) & ((p.s[p.i] = "e") OR (p.s[p.i] = "E")) THEN
			j := p.i + 1;
			IF (j < p.n) & ((p.s[j] = "+") OR (p.s[j] = "-")) THEN INC(j) END;
			IF (j < p.n) & IsDigit(p.s[j]) THEN
				isInt := FALSE; p.i := j; WHILE (p.i < p.n) & IsDigit(p.s[p.i]) DO INC(p.i) END
			END
		END;
		NEW(v); v.isInt := FALSE; v.text := ObvStr.Sub(p.s^, start, p.i - start);
		IF isInt THEN
			neg := p.s[start] = "-"; j := start; IF neg THEN INC(j) END;
			x := 0; fits := TRUE;
			WHILE j < p.i DO
				d := ORD(p.s[j]) - ORD("0");
				IF x > (MAX(LONGINT) - d) DIV 10 THEN fits := FALSE END;
				IF fits THEN x := x * 10 + d END;
				INC(j)
			END;
			IF neg THEN x := -x END;
			IF fits THEN v.isInt := TRUE; v.int := x; v.text := NewInt(x).text
			END
		ELSE
			(* repr(float) для простых десятичных: 2.50 -> 2.5, без экспоненты *)
			j := 0; WHILE (v.text[j] # 0X) & (v.text[j] # "e") & (v.text[j] # "E") DO INC(j) END;
			IF v.text[j] = 0X THEN
				WHILE (j >= 2) & (v.text[j - 1] = "0") & (v.text[j - 2] # ".") DO DEC(j) END;
				v.text := ObvStr.Sub(v.text^, 0, j)
			END
		END;
		RETURN v
	END Number;

	PROCEDURE (p: Parser) Literal (IN word: ARRAY OF CHAR): BOOLEAN, NEW;
		VAR k: INTEGER;
	BEGIN
		k := 0;
		WHILE (word[k] # 0X) & (p.i + k < p.n) & (p.s[p.i + k] = word[k]) DO INC(k) END;
		IF word[k] = 0X THEN INC(p.i, k); RETURN TRUE END;
		RETURN FALSE
	END Literal;

	PROCEDURE (p: Parser) ParseValue (depth: INTEGER): Value, NEW;
		VAR ch: CHAR; o: Obj; a: Arr; key: Str; x: Value;
	BEGIN
		IF p.err # NIL THEN RETURN NIL END;
		IF depth > maxDepth THEN p.Fail("maximum nesting depth exceeded", p.i); RETURN NIL END;
		p.Ws;
		IF p.i >= p.n THEN p.Fail("Expecting value", p.i); RETURN NIL END;
		ch := p.s[p.i];
		IF ch = "{" THEN
			o := NewObj(); INC(p.i); p.Ws;
			IF (p.i < p.n) & (p.s[p.i] = "}") THEN INC(p.i); RETURN o END;
			LOOP
				p.Ws;
				IF (p.i >= p.n) OR (p.s[p.i] # '"') THEN
					p.Fail("Expecting property name enclosed in double quotes", p.i); RETURN NIL
				END;
				key := p.String(); IF key = NIL THEN RETURN NIL END;
				p.Ws;
				IF (p.i >= p.n) OR (p.s[p.i] # ":") THEN p.Fail("Expecting ':' delimiter", p.i); RETURN NIL END;
				INC(p.i);
				x := p.ParseValue(depth + 1); IF x = NIL THEN RETURN NIL END;
				o.Put(key^, x);
				p.Ws;
				IF (p.i < p.n) & (p.s[p.i] = ",") THEN INC(p.i)
				ELSIF (p.i < p.n) & (p.s[p.i] = "}") THEN INC(p.i); RETURN o
				ELSE p.Fail("Expecting ',' delimiter", p.i); RETURN NIL
				END
			END
		ELSIF ch = "[" THEN
			a := NewArr(); INC(p.i); p.Ws;
			IF (p.i < p.n) & (p.s[p.i] = "]") THEN INC(p.i); RETURN a END;
			LOOP
				x := p.ParseValue(depth + 1); IF x = NIL THEN RETURN NIL END;
				a.Add(x);
				p.Ws;
				IF (p.i < p.n) & (p.s[p.i] = ",") THEN INC(p.i)
				ELSIF (p.i < p.n) & (p.s[p.i] = "]") THEN INC(p.i); RETURN a
				ELSE p.Fail("Expecting ',' delimiter", p.i); RETURN NIL
				END
			END
		ELSIF ch = '"' THEN
			key := p.String(); IF key = NIL THEN RETURN NIL END;
			RETURN NewStr(key)
		ELSIF (ch = "-") OR IsDigit(ch) THEN RETURN p.Number()
		ELSIF p.Literal("null") THEN RETURN NewNull()
		ELSIF p.Literal("true") THEN RETURN NewBool(TRUE)
		ELSIF p.Literal("false") THEN RETURN NewBool(FALSE)
		END;
		p.Fail("Expecting value", p.i); RETURN NIL
	END ParseValue;

	PROCEDURE Parse* (IN text: ARRAY OF CHAR; OUT v: Value; OUT err: Str);
	(** json.loads(text): v = NIL и err — сообщение JSONDecodeError при ошибке *)
		VAR p: Parser;
	BEGIN
		NEW(p); p.s := ObvStr.New(text); p.n := ObvStr.Len(p.s^); p.i := 0; p.err := NIL;
		v := p.ParseValue(0);
		IF p.err = NIL THEN
			p.Ws;
			IF p.i < p.n THEN p.Fail("Extra data", p.i) END
		END;
		IF p.err # NIL THEN v := NIL END;
		err := p.err
	END Parse;

	PROCEDURE ParseBytes* (in: ObvBuf.Buffer; OUT v: Value; OUT err: Str);
	(** разбор UTF-8 (open(...).read() + json.loads) *)
	BEGIN
		Parse(Decode(in)^, v, err)
	END ParseBytes;

END ObvJson.
