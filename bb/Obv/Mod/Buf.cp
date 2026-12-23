MODULE ObvBuf;
(** Растущий байтовый буфер: текст SMT-LIB, обмен с процессами, JSON.
	Содержимое — байты UTF-8; за последним байтом всегда стоит 0X,
	поэтому data можно отдавать в write(2) и в JsonDom.Parse без копии. *)

	IMPORT SYSTEM;

	CONST
		minCap = 64;

	TYPE
		Bytes* = POINTER TO ARRAY OF SHORTCHAR;
		Buffer* = POINTER TO RECORD
			data-: Bytes;
			len-: INTEGER
		END;

	PROCEDURE New* (): Buffer;
		VAR b: Buffer;
	BEGIN
		NEW(b); NEW(b.data, minCap); b.len := 0; b.data[0] := 0X;
		RETURN b
	END New;

	PROCEDURE (b: Buffer) Reserve* (n: INTEGER), NEW;
	(** Места хватает ещё на n байт и завершающий 0X. *)
		VAR cap: INTEGER; nd: Bytes;
	BEGIN
		ASSERT(n >= 0, 20);
		IF b.len + n + 1 > LEN(b.data^) THEN
			cap := LEN(b.data^) * 2;
			WHILE cap < b.len + n + 1 DO cap := cap * 2 END;
			IF (28 + cap + 23) DIV 16 * 16 = 262096 THEN INC(cap, 32) END;	(* ошибка ядра BB64LIN: ObvStr.SafeLen *)
			NEW(nd, cap);
			IF b.len > 0 THEN SYSTEM.MOVE(SYSTEM.ADR(b.data[0]), SYSTEM.ADR(nd[0]), b.len) END;
			b.data := nd
		END;
		ASSERT(b.len + n + 1 <= LEN(b.data^), 60)
	END Reserve;

	PROCEDURE (b: Buffer) Clear*, NEW;
	BEGIN
		b.len := 0; b.data[0] := 0X
	END Clear;

	PROCEDURE (b: Buffer) Truncate* (n: INTEGER), NEW;
	BEGIN
		ASSERT((n >= 0) & (n <= b.len), 20);
		b.len := n; b.data[n] := 0X
	END Truncate;

	PROCEDURE (b: Buffer) AddChar* (ch: SHORTCHAR), NEW;
	BEGIN
		b.Reserve(1); b.data[b.len] := ch; INC(b.len); b.data[b.len] := 0X
	END AddChar;

	PROCEDURE (b: Buffer) AddBytes* (IN s: ARRAY OF SHORTCHAR; from, n: INTEGER), NEW;
	BEGIN
		ASSERT((from >= 0) & (n >= 0) & (from + n <= LEN(s)), 20);
		IF n > 0 THEN
			b.Reserve(n);
			SYSTEM.MOVE(SYSTEM.ADR(s[from]), SYSTEM.ADR(b.data[b.len]), n);
			INC(b.len, n); b.data[b.len] := 0X
		END
	END AddBytes;

	PROCEDURE (b: Buffer) AddAddr* (adr: SYSTEM.ADDRESS; n: INTEGER), NEW;
	(** n байт с адреса adr (буфер read(2), строка JsonDom). *)
	BEGIN
		ASSERT(n >= 0, 20);
		IF n > 0 THEN
			ASSERT(adr # 0, 21);
			b.Reserve(n);
			SYSTEM.MOVE(adr, SYSTEM.ADR(b.data[b.len]), n);
			INC(b.len, n); b.data[b.len] := 0X
		END
	END AddAddr;

	PROCEDURE (b: Buffer) AddShort* (IN s: ARRAY OF SHORTCHAR), NEW;
	(** Байты s до 0X. *)
		VAR n: INTEGER;
	BEGIN
		n := 0; WHILE (n < LEN(s)) & (s[n] # 0X) DO INC(n) END;
		b.AddBytes(s, 0, n)
	END AddShort;

	PROCEDURE (b: Buffer) AddString* (IN s: ARRAY OF CHAR), NEW;
	(** Строка s до 0X в UTF-8. *)
		VAR i, c: INTEGER;
	BEGIN
		i := 0;
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			c := ORD(s[i]);
			IF c < 80H THEN b.AddChar(SHORT(CHR(c)))
			ELSIF c < 800H THEN
				b.AddChar(SHORT(CHR(0C0H + c DIV 40H))); b.AddChar(SHORT(CHR(80H + c MOD 40H)))
			ELSE
				b.AddChar(SHORT(CHR(0E0H + c DIV 1000H)));
				b.AddChar(SHORT(CHR(80H + c DIV 40H MOD 40H))); b.AddChar(SHORT(CHR(80H + c MOD 40H)))
			END;
			INC(i)
		END
	END AddString;

	PROCEDURE (b: Buffer) AddInt* (x: LONGINT), NEW;
		VAR t: ARRAY 24 OF SHORTCHAR; n: INTEGER;
	BEGIN
		IF x = MIN(LONGINT) THEN b.AddShort("-9223372036854775808"); RETURN END;
		IF x < 0 THEN b.AddChar("-"); x := -x END;
		n := 0;
		REPEAT t[n] := SHORT(CHR(ORD("0") + SHORT(x MOD 10))); x := x DIV 10; INC(n) UNTIL x = 0;
		WHILE n > 0 DO DEC(n); b.AddChar(t[n]) END
	END AddInt;

	PROCEDURE (b: Buffer) AddLn*, NEW;
	BEGIN
		b.AddChar(0AX)
	END AddLn;

	PROCEDURE (b: Buffer) AddBuf* (src: Buffer), NEW;
	BEGIN
		ASSERT(src # NIL, 20);
		b.AddBytes(src.data^, 0, src.len)
	END AddBuf;

	PROCEDURE (b: Buffer) Find* (IN pat: ARRAY OF SHORTCHAR; from: INTEGER): INTEGER, NEW;
	(** Позиция первого вхождения pat (до 0X) начиная с from, иначе -1. *)
		VAR n, i, j: INTEGER;
	BEGIN
		ASSERT(from >= 0, 20);
		n := 0; WHILE (n < LEN(pat)) & (pat[n] # 0X) DO INC(n) END;
		IF n = 0 THEN RETURN MIN(from, b.len) END;
		i := from;
		WHILE i + n <= b.len DO
			j := 0; WHILE (j < n) & (b.data[i + j] = pat[j]) DO INC(j) END;
			IF j = n THEN RETURN i END;
			INC(i)
		END;
		RETURN -1
	END Find;

	PROCEDURE (b: Buffer) Equals* (IN s: ARRAY OF SHORTCHAR): BOOLEAN, NEW;
		VAR n: INTEGER;
	BEGIN
		n := 0; WHILE (n < LEN(s)) & (s[n] # 0X) DO INC(n) END;
		RETURN (n = b.len) & ((n = 0) OR (b.Find(s, 0) = 0))
	END Equals;

	PROCEDURE (b: Buffer) GetString* (OUT s: ARRAY OF CHAR), NEW;
	(** Содержимое, декодированное из UTF-8; не поместившееся отбрасывается,
		неверные последовательности дают "?". *)
		VAR i, j, c: INTEGER;
	BEGIN
		i := 0; j := 0;
		WHILE (i < b.len) & (j < LEN(s) - 1) DO
			c := ORD(b.data[i]); INC(i);
			IF c < 80H THEN s[j] := CHR(c)
			ELSIF (c >= 0C0H) & (c < 0E0H) & (i < b.len) THEN
				s[j] := CHR((c - 0C0H) * 40H + ORD(b.data[i]) MOD 40H); INC(i)
			ELSIF (c >= 0E0H) & (c < 0F0H) & (i + 1 < b.len) THEN
				s[j] := CHR((c - 0E0H) * 1000H + ORD(b.data[i]) MOD 40H * 40H + ORD(b.data[i + 1]) MOD 40H);
				INC(i, 2)
			ELSE s[j] := "?"
			END;
			INC(j)
		END;
		s[j] := 0X
	END GetString;

END ObvBuf.
