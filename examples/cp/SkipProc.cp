MODULE SkipProc;
(* Пропущенная процедура (bin/obv verify, код выхода 4): Nested вне подмножества
	(ARRAY OF ARRAY OF T) — в JSON массив "skipped" со строкой и причиной, в --safety --keep-going —
	строка SKIPPED; Good доказана. --allow-skipped — код 0. *)

PROCEDURE Good* (x: INTEGER): INTEGER;
BEGIN
	IF x < 0 THEN x := 0 END;
	ASSERT(x >= 0);
	RETURN x
END Good;

PROCEDURE Nested* (VAR a: ARRAY OF ARRAY OF INTEGER);
BEGIN
	a[0, 0] := 1
END Nested;

END SkipProc.
