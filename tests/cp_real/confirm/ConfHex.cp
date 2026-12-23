MODULE ConfHex;
(** Семантика литералов DevCPS, на которой стоит ObvO7Scan (ADR 0012 п. 27): 8F1BBCDCH — INTEGER со значением
	8F1BBCDCH - 2^32 < 0 (не LONGINT 2400959708), 0FFFFFFFFFFFFFFFFL = -1. До исправления верификатор считал
	a + 8F1BBCDCH без переполнения (сумма в LONGINT) и ASSERT(f < 0) после f := 8F1BBCDCH — ложным. *)

	IMPORT Console, Strings;

	PROCEDURE Int (x: LONGINT);
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		Strings.IntToString(x, s); Console.WriteStr(s)
	END Int;

	PROCEDURE Show*;
		VAR f: INTEGER; l: LONGINT;
	BEGIN
		f := 8F1BBCDCH; l := 0FFFFFFFFFFFFFFFFL;
		Console.WriteStr("8F1BBCDCH = "); Int(f); Console.WriteStr(", SIZE = "); Int(SIZE(INTEGER));
		Console.WriteStr(", 0FFFFFFFFFFFFFFFFL = "); Int(l); Console.WriteLn
	END Show;

	PROCEDURE Wrap*;
	(** a + 8F1BBCDCH при a = MIN(INTEGER): сумма INTEGER переносится (BlackBox не трапит), результат > 0 *)
		VAR a, f: INTEGER;
	BEGIN
		a := MIN(INTEGER); f := a + 8F1BBCDCH;
		Console.WriteStr("MIN(INTEGER) + 8F1BBCDCH = "); Int(f); Console.WriteLn;
		ASSERT(f < 0, 60)
	END Wrap;

END ConfHex.
