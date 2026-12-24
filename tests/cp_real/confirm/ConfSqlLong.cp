MODULE ConfSqlLong;
(** Драйвер подтверждения: SqlDB.LongToString (active_bb Sql/Mod/DB.cp:245–256, процедура скрыта — ниже
	дословная копия, вставленная scripts/cp_confirm.sh из active_bb). Зовётся из AddItem (DB.cp:311) для
	значения Dialog.Currency в SQL-операторе. При x = MIN(LONGINT) -x остаётся отрицательным; x DIV 10
	округляется вниз и застревает на -1, цикл REPEAT пишет d[j] за конец ARRAY 24 — TRAP индекса.
	Ok: x = -12345, scale = 2 — «-123.45». Min: x = MIN(LONGINT) — трап. *)

	IMPORT Console;

	PROCEDURE LongToString (x: LONGINT; scale: INTEGER; OUT s: ARRAY OF CHAR);
		VAR d: ARRAY 24 OF CHAR; i, j: INTEGER;
	BEGIN
		i := 0; j := 0;
		IF x < 0 THEN s[0] := "-"; i := 1; x := -x END;
		REPEAT d[j] := CHR(x MOD 10 + ORD("0")); INC(j); x := x DIV 10 UNTIL x = 0;
		WHILE j <= scale DO d[j] := "0"; INC(j) END;
		WHILE j > scale DO DEC(j); s[i] := d[j]; INC(i) END;
		IF j > 0 THEN s[i] := "."; INC(i) END;
		WHILE j > 0 DO DEC(j); s[i] := d[j]; INC(i) END;
		s[i] := 0X
	END LongToString;

	PROCEDURE Run (x: LONGINT);
		VAR s: ARRAY 64 OF CHAR;
	BEGIN
		LongToString(x, 2, s); Console.WriteStr(s); Console.WriteLn
	END Run;

	PROCEDURE Ok*; BEGIN Run(-12345) END Ok;
	PROCEDURE Min*; BEGIN Run(MIN(LONGINT)) END Min;

END ConfSqlLong.
