MODULE CasHashRound;
(** Срез CasHash для гейта (ADR 0012): помощники как есть, один раунд Compress, начало Of.
	Исходник — tests/cp_real/CasHash.cp; ниже его исходное описание.

	SHA-256 (FIPS 180-4) и имя блока хранилища Cas.

	Id — 32 байта хеша. Слова — INTEGER (32 бита на i386 и amd64).
	Сложение INTEGER в BlackBox не проверяет переполнение и отбрасывает
	старшие биты — это и есть сложение по модулю 2^32; повороты и сдвиги —
	SYSTEM.ROT и SYSTEM.LSH над 32-битным словом. Векторы NIST в
	Cas_devHash проверяют это на обеих платформах. *)

	IMPORT SYSTEM;

	CONST
		size* = 32;	(* байт в Id *)
		mod32 = 100000000L;	(* 2^32 *)

	TYPE
		Id* = ARRAY size OF BYTE;

	VAR
		k: ARRAY 64 OF INTEGER;
		hexDigit: ARRAY 17 OF CHAR;

	PROCEDURE Fold (x: LONGINT): INTEGER;
	(* x по модулю 2^32 как INTEGER со знаком *)
	BEGIN
		x := x MOD mod32;
		IF x >= 80000000L THEN DEC(x, mod32) END;
		RETURN SHORT(x)
	END Fold;

	PROCEDURE U (x: INTEGER): LONGINT;
	(* слово без знака *)
	BEGIN
		RETURN LONG(x) MOD mod32
	END U;

	PROCEDURE Rotr (x: INTEGER; n: INTEGER): INTEGER;
	(* ROT для INTEGER — машинный поворот 32-битного слова и на i386, и на amd64 *)
	BEGIN
		RETURN SYSTEM.ROT(x, -n)
	END Rotr;

	PROCEDURE Shr (x: INTEGER; n: INTEGER): INTEGER;
	BEGIN
		RETURN SYSTEM.LSH(x, -n)
	END Shr;

	PROCEDURE Xor3 (a, b, c: INTEGER): INTEGER;
	BEGIN
		RETURN SYSTEM.VAL(INTEGER, SYSTEM.VAL(SET, a) / SYSTEM.VAL(SET, b) / SYSTEM.VAL(SET, c))
	END Xor3;
	PROCEDURE Round (VAR h: ARRAY OF INTEGER; ki, wi: INTEGER);
	(* один раунд из Compress (строки 69-78 CasHash.cp): k[i] -> ki, w[i] -> wi *)
		VAR a, b, c, d, e, f, g, hh, t1, t2: INTEGER;
			se, sa: SET;
	BEGIN
		ASSERT(LEN(h) >= 8, 20);
		a := h[0]; b := h[1]; c := h[2]; d := h[3]; e := h[4]; f := h[5]; g := h[6]; hh := h[7];
		se := SYSTEM.VAL(SET, e);
		t1 := hh + Xor3(Rotr(e, 6), Rotr(e, 11), Rotr(e, 25))
			+ SYSTEM.VAL(INTEGER, (se * SYSTEM.VAL(SET, f)) / ((-se) * SYSTEM.VAL(SET, g)))
			+ ki + wi;
		sa := SYSTEM.VAL(SET, a);
		t2 := Xor3(Rotr(a, 2), Rotr(a, 13), Rotr(a, 22))
			+ SYSTEM.VAL(INTEGER, (sa * SYSTEM.VAL(SET, b)) / (sa * SYSTEM.VAL(SET, c))
				/ (SYSTEM.VAL(SET, b) * SYSTEM.VAL(SET, c)));
		hh := g; g := f; f := e; e := d + t1;
		d := c; c := b; b := a; a := t1 + t2;
		h[0] := a; h[1] := b; h[2] := c; h[3] := d; h[4] := e; h[5] := f; h[6] := g; h[7] := hh
	END Round;

	PROCEDURE Start (IN data: ARRAY OF BYTE; beg, len: INTEGER; VAR h: ARRAY OF INTEGER; OUT bits: LONGINT);
	(* начало Of (строки 101-104 CasHash.cp, h — 8 слов): ошибка №2 (beg + len переносится) и Fold с MIN(LONGINT) *)
	BEGIN
		ASSERT((beg >= 0) & (len >= 0), 20); ASSERT(beg + len <= LEN(data), 21); ASSERT(LEN(h) >= 8, 22);
		h[0] := 6A09E667H; h[1] := Fold(0BB67AE85L); h[2] := 3C6EF372H; h[3] := Fold(0A54FF53AL);
		h[4] := 510E527FH; h[5] := Fold(09B05688CL); h[6] := 1F83D9ABH; h[7] := 5BE0CD19H;
		bits := LONG(len) * 8
	END Start;

END CasHashRound.
