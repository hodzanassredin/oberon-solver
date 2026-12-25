MODULE RecClientBadLocal;
(* локальная импортного структурного типа с диапазонной компонентой (L.Date) не инициализирована — ошибка (код 2). *)

	IMPORT L := RecLib;

	PROCEDURE P* (): L.Day;
		VAR d: L.Date;
	BEGIN
		RETURN d.day
	END P;

END RecClientBadLocal.
