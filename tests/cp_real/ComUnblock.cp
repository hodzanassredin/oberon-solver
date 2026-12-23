MODULE CpComUnblock;
(* ADR 0012 п. 47–50 (разблокировка active_bb, прогон 5). Все FAIL ниже обязательны: значение, которое модель не
	знает, не должно давать доказательства. Valid: VALID(x) — неизвестный BOOLEAN (обе ветви достижимы).
	Id: a = COM.ID(T) и COM.ID(T) = COM.ID(U) — неизвестны. Query: COM.QUERY пишет int (хавок) и даёт неизвестный
	результат. Copy: p^ := q$ — проверки NIL и длины, содержимое после копии неизвестно. RecCopy: p^ := a массива
	записей — проверка длины, содержимое неизвестно. Guard: охрана s(T) на месте VAR-параметра — проверка типа.
	Константы: SHORT(REAL) — значение SHORTREAL; SIZE записи в неиспользуемой константе — константа без значения. *)

	IMPORT COM;

	CONST
		third = SHORT(1 / 3);
		recSize = SIZE(R);	(* не используется: раскладка записей не моделируется *)

	TYPE
		R = RECORD a, b: INTEGER END;
		IFoo = POINTER TO ABSTRACT RECORD (COM.IUnknown) END;
		Base = EXTENSIBLE RECORD x: INTEGER END;
		Ext = RECORD (Base) y: INTEGER END;
		Str = POINTER TO ARRAY OF CHAR;
		Recs = POINTER TO ARRAY OF R;

	VAR
		arr: ARRAY 3 OF INTEGER;

	PROCEDURE Valid* (VAR [nil] f: INTEGER);
	BEGIN
		IF VALID(f) THEN arr[5] := 0 END;
		IF ~VALID(f) THEN arr[6] := 0 END
	END Valid;

	PROCEDURE Id* (IN iid: COM.GUID);
	BEGIN
		IF iid = COM.ID(IFoo) THEN arr[5] := 0 END;
		IF iid # COM.ID(COM.IUnknown) THEN arr[6] := 0 END;
		IF COM.ID(IFoo) = COM.ID(COM.IUnknown) THEN arr[7] := 0 END
	END Id;

	PROCEDURE Query* (p: COM.IUnknown; IN iid: COM.GUID);
		VAR int: COM.IUnknown;
	BEGIN
		int := NIL;
		IF COM.QUERY(p, iid, int) THEN arr[5] := 0 END;
		IF int # NIL THEN arr[6] := 0 END
	END Query;

	PROCEDURE Copy* (a: Str);
		VAR b: Str;
	BEGIN
		NEW(b, 2); b^ := a$;
		IF b[0] # 0X THEN arr[5] := 0 END
	END Copy;

	PROCEDURE RecCopy* (VAR a: ARRAY OF R);
		VAR p: Recs;
	BEGIN
		NEW(p, 2); p^ := a;
		IF p[0].a # 0 THEN arr[5] := 0 END
	END RecCopy;

	PROCEDURE SetY (VAR e: Ext);
	BEGIN
		e.y := 1
	END SetY;

	PROCEDURE Guard* (VAR s: Base);
	BEGIN
		SetY(s(Ext))
	END Guard;

END CpComUnblock.
