MODULE MonthBadField;
(* Month = [1..12] исключает 0: обнуляемая память этого типа (field) — ошибка политики (код 2). *)

	IMPORT F := Formal;

	TYPE Month* = INTEGER;

	TYPE Rec = RECORD m: Month END;

	PROCEDURE P*;
	END P;

BEGIN
	IF F.check THEN F.Range("Month", 1, 12) END
END MonthBadField.
