MODULE RecLib;
(* Импортные структурные типы с диапазонной компонентой (formal-module.md, раздел 16, начальные значения):
	stubgen помечает Date и Week аннотацией (*@ range-struct: ... *); клиент не может объявить их локальными
	(не инициализированы), глобальные и NEW допустимы (0 в [0, 31]). *)

	IMPORT F := Formal;

	TYPE
		Day* = INTEGER;
		Date* = RECORD day*: Day; year*: INTEGER END;
		Week* = ARRAY 7 OF Day;
		DatePtr* = POINTER TO Date;
		Plain* = RECORD n*: INTEGER END;

	PROCEDURE Next* (d: Day): Day;
	BEGIN
		IF d < 31 THEN RETURN d + 1 ELSE RETURN 0 END
	END Next;

BEGIN
	IF F.check THEN F.Range("Day", 0, 31) END
END RecLib.
