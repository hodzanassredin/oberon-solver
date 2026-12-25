MODULE NzClientBadField;
(* поле записи типа NzLib.Date — обнуляемая память (глобальная запись, NEW), ошибка (код 2). *)

	IMPORT N := NzLib;

	TYPE R* = RECORD d: N.Date END;

	PROCEDURE P*;
	END P;

END NzClientBadField.
