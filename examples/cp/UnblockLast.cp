MODULE CpUnblockLast;
(* ADR 0012 п. 56 (последние блокировки active_bb). Self: запись, чьё поле процедурного типа принимает ту же запись
	(WinOleAut.EXCEPINFO.pfnDeferredFillIn). Size: SIZE записи в длине массива — длина неизвестна, процедура
	пропускается (SKIPPED), ложного доказательства ASSERT(LEN(…) = …) нет; соседняя Plain проверяется. Nil: NIL на месте
	OUT [nil] своей процедуры с пустым телом (Dev_devPtrInit.OutNil): запись отбрасывается. *)

	TYPE
		Info = RECORD code: INTEGER; fill: PROCEDURE (VAR i: Info): INTEGER END;
		Pair = RECORD a, b: INTEGER END;
		P = POINTER TO RECORD v: INTEGER END;

	PROCEDURE Fill (VAR i: Info): INTEGER;
	BEGIN
		i.code := 1; RETURN 0
	END Fill;

	PROCEDURE Self*;
		VAR i: Info; r: INTEGER;
	BEGIN
		i.fill := Fill; r := Fill(i);
		ASSERT(i.code = 1, 60)
	END Self;

	PROCEDURE Size*;
		VAR storage: ARRAY SIZE(Pair) + 15 OF BYTE;
	BEGIN
		storage[0] := 1;
		ASSERT(LEN(storage) = 15, 61)
	END Size;

	PROCEDURE Plain* (x: INTEGER): INTEGER;
	BEGIN
		ASSERT(x < 100, 20);
		RETURN x + 1
	END Plain;

	PROCEDURE OutNil (OUT [nil] p: P);
	BEGIN
	END OutNil;

	PROCEDURE Nil*;
		VAR p: P;
	BEGIN
		NEW(p); OutNil(p); OutNil(NIL)
	END Nil;

END CpUnblockLast.
