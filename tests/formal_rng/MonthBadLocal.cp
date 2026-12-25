MODULE MonthBadLocal;
(* Локальный массив диапазонного типа не инициализирован (даже при 0 в диапазоне): ошибка политики (код 2). *)

	IMPORT F := Formal;

	TYPE Small* = INTEGER;

	PROCEDURE P* (): Small;
		VAR a: ARRAY 4 OF Small;
	BEGIN
		RETURN a[0]
	END P;

BEGIN
	IF F.check THEN F.Range("Small", 0, 9) END
END MonthBadLocal.
