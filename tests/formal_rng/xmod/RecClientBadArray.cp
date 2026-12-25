MODULE RecClientBadArray;
(* локальный массив импортного структурного типа (ARRAY 2 OF L.Week) — ошибка (код 2). *)

	IMPORT L := RecLib;

	PROCEDURE P* (): L.Day;
		VAR w: ARRAY 2 OF L.Week;
	BEGIN
		RETURN w[0][0]
	END P;

END RecClientBadArray.
