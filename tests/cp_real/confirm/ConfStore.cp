MODULE ConfStore;
(** Драйвер подтверждения находки CasStore (docs/findings/active_bb.md) в мире BlackBox (.work/bb):
	scripts/cp_confirm.sh копирует tests/cp_real/CasStore.cp и CasHash.cp в .work/bb/Cas/Mod. *)

	IMPORT Console, Strings, CasHash, CasStore;

	PROCEDURE Int (IN label: ARRAY OF CHAR; x: INTEGER);
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		Strings.IntToString(x, s); Console.WriteStr(label); Console.WriteStr(s); Console.WriteLn
	END Int;

	(** Mem.Put: INC(m.bytes, len) без проверки — после 2^31 байт разных блоков счётчик bytes
		(«их общий размер») переносится в отрицательное. Два блока по 1 100 000 000 байт (≈ 3,3 ГБ памяти). *)
	PROCEDURE BytesWrap*;
		CONST n = 1100000000;
		VAR d: POINTER TO ARRAY OF BYTE; m: CasStore.Mem; id: CasHash.Id; res: INTEGER;
	BEGIN
		NEW(d, n); m := CasStore.NewMem();
		m.Put(d, n, id, res); Int("after block 1: bytes = ", m.bytes);
		d[0] := 1;
		m.Put(d, n, id, res); Int("after block 2: blocks = ", m.blocks); Int("after block 2: bytes = ", m.bytes)
	END BytesWrap;

	(** ValidRef принимает имя без 0X (ветка i = LEN(name)), а CasRef копирует его как строку: r.name := name$ читает
		за концом name до первого 0X в соседней памяти (BlackBox не проверяет границу источника $). Имя "abc" в
		ARRAY 3 OF CHAR, за ним в записи — поле tail "XYZ": сохранённая ссылка называется не "abc".
		Контроль RefOk — то же имя с 0X (ARRAY 4). *)
	PROCEDURE Name (IN label, s: ARRAY OF CHAR);
	BEGIN
		Console.WriteStr(label); Console.WriteStr(s); Console.WriteLn
	END Name;

	PROCEDURE RefNoZero*;
		VAR r: RECORD a: ARRAY 3 OF CHAR; tail: ARRAY 4 OF CHAR END; m: CasStore.Mem; o, n, id: CasHash.Id; res: INTEGER;
	BEGIN
		r.a[0] := "a"; r.a[1] := "b"; r.a[2] := "c"; r.tail := "XYZ";
		IF CasStore.ValidRef(r.a) THEN Name("ValidRef: ", "TRUE") ELSE Name("ValidRef: ", "FALSE") END;
		Int("LEN(name$) = ", LEN(r.a$));
		m := CasStore.NewMem(); CasHash.Clear(o); n := o; n[0] := 7;
		IF m.CasRef(r.a, o, n, res) THEN Name("CasRef: ", "TRUE") END;
		m.GetRef("abc", id, res); Int("GetRef(abc) id[0] = ", id[0])
	END RefNoZero;

	PROCEDURE RefOk*;
		VAR a: ARRAY 4 OF CHAR; m: CasStore.Mem; o, n, id: CasHash.Id; res: INTEGER;
	BEGIN
		a := "abc";
		m := CasStore.NewMem(); CasHash.Clear(o); n := o; n[0] := 7;
		IF m.CasRef(a, o, n, res) THEN Name("CasRef: ", "TRUE") END;
		m.GetRef("abc", id, res); Int("GetRef(abc) id[0] = ", id[0])
	END RefOk;

END ConfStore.
