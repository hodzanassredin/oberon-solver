MODULE FormalPixelsRun;
(* Диапазоны во время выполнения (formal-module.md, раздел 16): при Formal.check = TRUE политика FormalPixels
	(Formal.Range в BEGIN) заносит диапазоны в таблицу Formal, Formal.InRange в Avg проверяет вход и результат.
	Do — правильное использование, Out — аргумент вне Byte: трап 122 (верификатор находит такую ошибку статически:
	FormalPixelsBad.BadArg). *)

	IMPORT Console, Strings, Formal, FormalPixels;

	PROCEDURE Do*;
		VAR s: ARRAY 16 OF CHAR;
	BEGIN
		FormalPixels.Clear; FormalPixels.Put(3, 200);
		Strings.IntToString(FormalPixels.Avg(FormalPixels.Get(3), 100), s);
		Console.WriteStr("avg "); Console.WriteStr(s);
		IF Formal.check THEN Console.WriteStr(" (ranges checked)") END;
		Console.WriteLn
	END Do;

	PROCEDURE Out*;
		VAR s: ARRAY 16 OF CHAR;
	BEGIN
		Strings.IntToString(FormalPixels.Avg(300, 0), s);	(* трап 122 при Formal.check = TRUE *)
		Console.WriteStr("out of range not detected "); Console.WriteStr(s); Console.WriteLn
	END Out;

END FormalPixelsRun.
