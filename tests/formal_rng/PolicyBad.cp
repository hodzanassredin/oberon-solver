MODULE PolicyBad;
(* Formal.Range для типа, который не синоним целого: ошибка политики модуля (код 2). *)

	IMPORT F := Formal;

	TYPE R* = RECORD x: INTEGER END;

	PROCEDURE P*;
	END P;

BEGIN
	IF F.check THEN F.Range("R", 0, 1) END
END PolicyBad.
