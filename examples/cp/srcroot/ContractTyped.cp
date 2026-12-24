MODULE ContractTyped;
(* Заглушка с предложением, которое загрузчик заглушек не принимает (IS с не указателем слева): аннотация переносится
	как есть, загрузчик опускает только это предложение (requires — с предупреждением, клиенты его не проверяют),
	процедура и её остальные предложения остаются; p IS B.T (тип импорта) загружается и проверяется у клиента. Сам
	модуль не проверяется. *)

	IMPORT B := ContractBase;

	PROCEDURE Typed* (p: ANYPTR; x: INTEGER);
	(*@ requires: x IS B.T *)
	(*@ requires: p IS B.T *)
	BEGIN
		ASSERT(x > B.lim, 22)
	END Typed;

END ContractTyped.
