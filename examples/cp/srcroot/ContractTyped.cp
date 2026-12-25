MODULE ContractTyped;
(* Заглушка с предложением, которое загрузчик заглушек не принимает (IS с не указателем слева): аннотация переносится
	как есть, загрузчик опускает только это предложение (requires — с предупреждением, клиенты его не проверяют),
	процедура и её остальные предложения остаются; p IS B.T (тип импорта) загружается и проверяется у клиента. Сам
	модуль не проверяется. *)

	IMPORT Formal, B := ContractBase;

	PROCEDURE Typed* (p: ANYPTR; x: INTEGER);
	BEGIN
		ASSERT(x > B.lim, 22);
		IF Formal.check THEN Formal.Requires(x IS B.T); Formal.Requires(p IS B.T) END
	END Typed;

END ContractTyped.
