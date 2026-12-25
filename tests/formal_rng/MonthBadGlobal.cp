MODULE MonthBadGlobal;
(* Month = [1..12] исключает 0: обнуляемая память этого типа (global) — ошибка политики (код 2). *)

	IMPORT F := Formal;

	TYPE Month* = INTEGER;

	VAR g: Month;

	PROCEDURE P*;
	END P;

BEGIN
	IF F.check THEN F.Range("Month", 1, 12) END
END MonthBadGlobal.
