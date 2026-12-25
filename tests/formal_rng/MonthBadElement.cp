MODULE MonthBadElement;
(* Month = [1..12] исключает 0: обнуляемая память этого типа (element) — ошибка политики (код 2). *)

	IMPORT F := Formal;

	TYPE Month* = INTEGER;

	VAR a: POINTER TO ARRAY 4 OF Month;

	PROCEDURE P*;
	END P;

BEGIN
	IF F.check THEN F.Range("Month", 1, 12) END
END MonthBadElement.
