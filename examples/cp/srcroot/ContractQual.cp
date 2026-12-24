MODULE ContractQual;
(* Регрессия 64a2ec7: перенесённые в заглушку предложения ссылаются на константу другого модуля (B.lim). Заглушка
	ContractQual.def пишет их как «B . lim»; загрузчик заглушек сводит B.lim к константе импорта. Проверка типа
	(IS B.T) в ASSERT не переносится (stubgen): процедура в заглушке остаётся без этого предложения. *)

	IMPORT B := ContractBase;

	PROCEDURE Pos* (x: INTEGER): INTEGER;
	BEGIN
		ASSERT(x > B.lim, 20);
		RETURN x
	END Pos;

	PROCEDURE Above* (x: INTEGER): INTEGER;
	(*@ requires: (x >= B.lim) & (x < 100) *)
	(*@ ensures: result > B.lim *)
	BEGIN
		RETURN x + 1
	END Above;

	PROCEDURE Kind* (p: ANYPTR);
	BEGIN
		ASSERT(p IS B.T, 21)
	END Kind;

END ContractQual.
