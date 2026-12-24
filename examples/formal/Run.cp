MODULE FormalRun;
(* Драйвер для scripts/formal_compile.sh: вызывает процедуры примеров; при Formal.check = TRUE контракты
	проверяются во время выполнения (трап — нарушение). *)

	IMPORT Console, Strings, Formal, FormalSortPerm, FormalConstructs;

	PROCEDURE Int (x: INTEGER);
		VAR s: ARRAY 16 OF CHAR;
	BEGIN
		Strings.IntToString(x, s); Console.WriteStr(s); Console.WriteStr(" ")
	END Int;

	PROCEDURE Do*;
		VAR a: FormalSortPerm.Vec; i, n, s: INTEGER; z: ARRAY 5 OF INTEGER;
	BEGIN
		n := 10;
		FOR i := 0 TO n - 1 DO a[i] := (i * 7 + 3) MOD 10 - 4 END;
		FormalSortPerm.Sort(a, n);
		FOR i := 0 TO n - 1 DO Int(a[i]) END;
		Console.WriteLn;
		i := 41; FormalConstructs.Inc(i); n := 5; FormalConstructs.CountDown(n, s);
		FormalConstructs.Fill(z, 5, 7);
		Int(FormalConstructs.Max(i, s)); Int(z[4]); Int(FormalConstructs.SumTo(10));
		IF Formal.check THEN Console.WriteStr(" (contracts checked)") END;
		Console.WriteLn
	END Do;

END FormalRun.
