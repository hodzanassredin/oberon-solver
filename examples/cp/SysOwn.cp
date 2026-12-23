MODULE CpSysOwn;
(* ADR 0012 п. 41: SYSTEM.VAL(T, d) и SYSTEM.THISRECORD(…) на месте VAR-параметра своей процедуры, INC/DEC/INCL/EXCL
	над SYSTEM.VAL(T, d). Вызываемая получает временную переменную со свежим значением типа формального (запись — с
	неизвестным динамическим типом); после вызова d (или куча и память SYSTEM) забывается. Ни одно ASSERT(…, 60)
	ниже не должно доказываться. Idx: индекс внутри SYSTEM.VAL проверяется; Ovf: переполнение INC над временной
	проверяется (значение неизвестно — не доказывается). *)

	IMPORT SYSTEM;

	TYPE
		R = EXTENSIBLE RECORD a: INTEGER END;
		E = RECORD (R) b: INTEGER END;

	VAR g: INTEGER;

	PROCEDURE Set (VAR r: R);
	BEGIN
		r.a := 5
	END Set;

	PROCEDURE Kind (VAR r: R);
	BEGIN
		IF r IS E THEN g := 1 ELSE g := 0 END
	END Kind;

	PROCEDURE Val*;
		VAR x: LONGINT;
	BEGIN
		x := 0; Set(SYSTEM.VAL(R, x));
		ASSERT(x = 0, 60)
	END Val;

	PROCEDURE This* (adr, tag: SYSTEM.ADDRESS);
		VAR y: INTEGER;
	BEGIN
		SYSTEM.PUT(adr, 1); Set(SYSTEM.THISRECORD(adr, tag));
		SYSTEM.GET(adr, y);
		ASSERT(y = 1, 60)
	END This;

	PROCEDURE Dyn* (adr, tag: SYSTEM.ADDRESS);
	(* динамический тип записи по адресу неизвестен: ветвь r IS E не отбрасывается *)
	BEGIN
		g := 5; Kind(SYSTEM.THISRECORD(adr, tag));
		ASSERT(g = 0, 60)
	END Dyn;

	PROCEDURE Idx* (i: INTEGER);
		VAR a: ARRAY 4 OF LONGINT;
	BEGIN
		Set(SYSTEM.VAL(R, a[i]))
	END Idx;

	PROCEDURE Inc*;
		VAR x: INTEGER; s: SET; p: POINTER TO R;
	BEGIN
		x := 0; INC(SYSTEM.VAL(INTEGER, x), 0);
		ASSERT(x = 0, 60);
		s := {}; INCL(SYSTEM.VAL(SET, x), 3);
		ASSERT(x = 0, 61);
		NEW(p); p.a := 0; DEC(SYSTEM.VAL(INTEGER, p.a), 0);
		ASSERT(p.a = 0, 62)
	END Inc;

	PROCEDURE IncLoop* (n: INTEGER);
		VAR x, i: INTEGER;
	BEGIN
		x := 0; i := 0;
		WHILE i < n DO INC(SYSTEM.VAL(INTEGER, x), 0); INC(i) END;
		ASSERT(x = 0, 60)
	END IncLoop;

	PROCEDURE Ovf*;
		VAR p: POINTER TO R;
	BEGIN
		NEW(p); INC(SYSTEM.VAL(INTEGER, p), 16)
	END Ovf;

END CpSysOwn.
