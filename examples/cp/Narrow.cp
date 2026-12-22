MODULE CpNarrow;
(* Сужение CP (ADR 0012 п. 15): BYTE/SHORTINT хранят младшие биты, CHAR 16-битный.
	Inc, Pos, Sh: перенос при сужении — находка режима безопасности; Pos: постусловие ложно (127 + 1 = -128).
	Ch: tab[ORD(c)] при LEN(tab) = 256 — вне границ для c >= 100X. Rng: вход BYTE в -128..127 — доказано.
	Halt: HALT — проверка ASSERT(FALSE). Bits: BITS(i) — SET. *)

	VAR tab: ARRAY 256 OF INTEGER;

	PROCEDURE Inc* (b: BYTE): BYTE;
	BEGIN
		b := b + 1;
		RETURN b
	END Inc;

	PROCEDURE Pos* (b: BYTE): BOOLEAN;
	BEGIN
		ASSERT(b = 127, 20);
		INC(b);
		ASSERT(b > 0, 60);
		RETURN TRUE
	END Pos;

	PROCEDURE Sh* (x: INTEGER): SHORTINT;
	BEGIN
		RETURN SHORT(x)
	END Sh;

	PROCEDURE ShC* (c: CHAR): SHORTCHAR;
	BEGIN
		RETURN SHORT(c)
	END ShC;

	PROCEDURE Ch* (c: CHAR): INTEGER;
	BEGIN
		RETURN tab[ORD(c)]
	END Ch;

	PROCEDURE Rng* (b: BYTE): INTEGER;
		VAR a: ARRAY 256 OF INTEGER;
	BEGIN
		a[b + 128] := 0;
		RETURN a[b + 128]
	END Rng;

	PROCEDURE Halt* (x: INTEGER);
	BEGIN
		IF x < 0 THEN HALT(100) END
	END Halt;

	PROCEDURE Bits* (x: INTEGER): BOOLEAN;
	BEGIN
		RETURN 3 IN BITS(x)
	END Bits;

END CpNarrow.
