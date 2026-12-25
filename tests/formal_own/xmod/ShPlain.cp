MODULE ShPlain;
(* Модуль без политики владения (в ShPlain.def нет аннотаций ownership:): клиент считает, что линейный аргумент
	его процедур может быть сохранён — передача (TASK.md 13.10). Keep действительно сохраняет
	(контракт — только рамка, политики нет). *)

	IMPORT F := Formal, L := ShLib;

	VAR kept: L.Item;

	PROCEDURE Keep* (x: L.Item);
	BEGIN
		IF F.check THEN F.Modifies("kept"); F.Ensures(TRUE) END;
		kept := x
	END Keep;

END ShPlain.
