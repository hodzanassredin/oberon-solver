MODULE RecClientBadWrite;
(* запись вне диапазона в поле/элемент импортного типа с диапазонным типом (range-field в .def): 3 FAIL. *)

	IMPORT L := RecLib;

	VAR today: L.Date; week: L.Week;

	PROCEDURE SetDay* (d: INTEGER);
	BEGIN
		today.day := d	(* FAIL: d не ограничен *)
	END SetDay;

	PROCEDURE SetWeek*;
	BEGIN
		week[1] := -1	(* FAIL *)
	END SetWeek;

	PROCEDURE SetPtr* (p: L.DatePtr);
	BEGIN
		IF p # NIL THEN p.day := 32 END	(* FAIL *)
	END SetPtr;

	PROCEDURE Ok* (d: INTEGER);
	BEGIN
		IF (d >= 0) & (d <= 31) THEN today.day := d END;
		INC(today.year)
	END Ok;

END RecClientBadWrite.
