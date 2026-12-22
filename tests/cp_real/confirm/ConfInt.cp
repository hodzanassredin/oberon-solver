MODULE ConfInt;
(** Драйвер подтверждения находки 7 (docs/findings/active_bb.md): IntToString из active_bb Fbsd/Mod/Gui.cp:81
	(та же строка — в Nbsd/Obsd/Lin Gui, Kernel.BInt/LInt, Files.IntToString всех платформ) — копия без правок:
	процедура закрытая, модуль платформенный. При x = MIN(LONGINT) -x = x, цикл с x DIV 10 (округление вниз)
	не доходит до 0 — трап индекса b[i]. *)

	IMPORT Console;

	PROCEDURE IntToString (x: LONGINT; OUT a: ARRAY OF CHAR);
		CONST max = 25;
		VAR b: ARRAY max OF CHAR; i, j: INTEGER; y: LONGINT;
	BEGIN
		IF x < 0 THEN x := -x; a[0] := '-'; j := 1 ELSIF x > 0 THEN j := 0 ELSE j := 1; a[0] := '0' END;
		i := 0;
		WHILE x # 0 DO y := x MOD 10; b[i] := SHORT(CHR(y + ORD('0'))); x := x DIV 10; INC(i) END;
		DEC(i); WHILE (i >= 0) & (j < max) DO a[j] := b[i]; INC(j); DEC(i) END;
		ASSERT(j < max, 20);
		a[j] := 0X; 
	END IntToString;

	PROCEDURE Ok*;
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		IntToString(MIN(LONGINT) + 1, s); Console.WriteStr(s); Console.WriteLn
	END Ok;

	PROCEDURE Min*;
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		IntToString(MIN(LONGINT), s); Console.WriteStr(s); Console.WriteLn
	END Min;

END ConfInt.
