MODULE FormalBagRun;
(* Владение во время выполнения (formal-module.md, раздел 15): при Formal.check = TRUE Bag.Add отмечает
	переданный объект в побочной таблице Formal; повторная передача — трап 120. Do и Recycle (Take возвращает объект: Formal.Fresh) — правильное использование,
	DoubleGive — ошибка (верификатор находит её статически: FormalBagBad.DoubleGive). *)

	IMPORT Console, Strings, Formal, FormalBag;

	PROCEDURE Do*;
		VAR b: FormalBag.Bag; x: FormalBag.Item; s: ARRAY 16 OF CHAR;
	BEGIN
		NEW(b); FormalBag.Fill(b); x := FormalBag.New(5); b.Add(x);
		Strings.IntToString(FormalBag.Sum(b), s); Console.WriteStr("bag sum "); Console.WriteStr(s);
		IF Formal.check THEN Console.WriteStr(" (ownership checked)") END;
		Console.WriteLn
	END Do;

	(* отдать, взять обратно (Take снимает отметку через Formal.Fresh), отдать снова — без трапа *)
	PROCEDURE Recycle*;
		VAR b: FormalBag.Bag; x: FormalBag.Item;
	BEGIN
		NEW(b); x := FormalBag.New(7);
		b.Add(x); x := b.Take(); b.Add(x);
		Console.WriteStr("give, take back, give again: ok"); Console.WriteLn
	END Recycle;

	PROCEDURE DoubleGive*;
		VAR b: FormalBag.Bag; x: FormalBag.Item;
	BEGIN
		NEW(b); x := FormalBag.New(1);
		b.Add(x); b.Add(x);	(* трап 120 при Formal.check = TRUE *)
		Console.WriteStr("double give not detected"); Console.WriteLn
	END DoubleGive;

END FormalBagRun.
