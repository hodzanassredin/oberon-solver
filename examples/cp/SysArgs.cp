MODULE CpSysArgs;
(* ADR 0012 п. 35: фактический VAR-параметр импортной процедуры (или вызова через процедурную переменную), что не
	обозначение: NIL (флаг [nil] внешней библиотеки) — писать некуда; SYSTEM.VAL(T, x) — пишет x (хавок всего x);
	SYSTEM.THISRECORD(adr, tag) — пишет память по адресу (хавок кучи и памяти SYSTEM). Mem, Buf (п. 39): внешний
	вызов без контракта забывает память SYSTEM и переменные, чей адрес брался SYSTEM.ADR. Ни одно из ASSERT(…, 60)
	ниже не должно доказываться: вызов мог изменить значение. Index: индекс внутри SYSTEM.VAL проверяется. *)

	IMPORT SYSTEM, L := CpSysLib;

	TYPE
		Node = POINTER TO RECORD f: INTEGER END;
		Reader = PROCEDURE (VAR r: L.Rec): INTEGER;

	VAR rd*: Reader;

	PROCEDURE Nil* (): INTEGER;
	BEGIN
		RETURN L.Time(NIL)
	END Nil;

	PROCEDURE Val*;
		VAR x: LONGINT; r: INTEGER;
	BEGIN
		x := 0; r := L.Read(SYSTEM.VAL(L.Rec, x));
		ASSERT(x = 0, 60)
	END Val;

	PROCEDURE ValLoop* (n: INTEGER);
		VAR x: LONGINT; i, r: INTEGER;
	BEGIN
		x := 0; i := 0;
		WHILE i < n DO r := L.Read(SYSTEM.VAL(L.Rec, x)); INC(i) END;
		ASSERT(x = 0, 60)
	END ValLoop;

	PROCEDURE Index* (i: INTEGER);
		VAR a: ARRAY 4 OF LONGINT; r: INTEGER;
	BEGIN
		r := L.Read(SYSTEM.VAL(L.Rec, a[i]))
	END Index;

	PROCEDURE This* (p: Node; adr, tag: SYSTEM.ADDRESS);
		VAR r, y: INTEGER;
	BEGIN
		IF p = NIL THEN RETURN END;
		p.f := 0; SYSTEM.PUT(adr, 1);
		r := L.Read(SYSTEM.THISRECORD(adr, tag));
		SYSTEM.GET(adr, y);
		ASSERT(y = 1, 60);
		ASSERT(p.f = 0, 61)
	END This;

	PROCEDURE Mem* (adr: SYSTEM.ADDRESS);
	(* внешний вызов без контракта может писать память по любому адресу (буфер через SYSTEM.ADR): память SYSTEM
		забывается — раньше ASSERT ниже «доказывался» *)
		VAR t, r, y: INTEGER;
	BEGIN
		SYSTEM.PUT(adr, 1); t := 0;
		r := L.Time(t);
		SYSTEM.GET(adr, y);
		ASSERT(y = 1, 60)
	END Mem;

	PROCEDURE Buf* (): INTEGER;
	(* адрес x уходит внешнему коду (SYSTEM.ADR): следующий вызов без контракта может писать x — раньше
		ASSERT ниже «доказывался»; так же в цикле *)
		VAR x: INTEGER; adr: SYSTEM.ADDRESS; t, r, i: INTEGER;
	BEGIN
		x := 0; adr := SYSTEM.ADR(x); t := 0;
		r := L.Time(t);
		ASSERT(x = 0, 60);
		i := 0; x := 0;
		WHILE i < r DO t := L.Time(t); INC(i) END;
		ASSERT(x = 0, 61);
		RETURN r
	END Buf;

	PROCEDURE Ind*;
		VAR x: LONGINT; r: INTEGER;
	BEGIN
		x := 0;
		IF rd # NIL THEN r := rd(SYSTEM.VAL(L.Rec, x)) END;
		ASSERT(x = 0, 60)
	END Ind;

END CpSysArgs.
