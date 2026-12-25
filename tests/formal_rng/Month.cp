MODULE Month;
(* Диапазон без нуля (formal-module.md, раздел 16, начальные значения): Month = [1..12] — только параметры,
	результаты и скалярные локальные; память с нулём (глобальная Day — [0..31]) допустима. *)

	IMPORT F := Formal;

	TYPE
		Month* = INTEGER;
		Day* = INTEGER;

	VAR today: Day;

	PROCEDURE Next* (m: Month): Month;
		VAR r: Month;
	BEGIN
		IF m = 12 THEN r := 1 ELSE r := m + 1 END;
		RETURN r
	END Next;

	PROCEDURE Quarter* (m: Month): INTEGER;
	BEGIN
		RETURN (m - 1) DIV 3
	END Quarter;

	PROCEDURE Tick*;
	BEGIN
		IF today < 31 THEN INC(today) ELSE today := 0 END
	END Tick;

BEGIN
	IF F.check THEN F.Range("Month", 1, 12); F.Range("Day", 0, 31) END
END Month.
