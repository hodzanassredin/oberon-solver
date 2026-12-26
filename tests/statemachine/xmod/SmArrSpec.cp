MODULE SmArrSpec;
(* Абстрактная машина-модуль с массивом и шагами с параметрами (TASK.md 16.4, docs/discussion/state-machines.md 6.4): ячейки
	a[0..2] неотрицательны, шаг Put(i, v) пишет ячейку, Move(i, j) переносит значение и обнуляет источник; n — счётчик шагов
	(история: у уточнения нет образа, Formal.AbsHidden). ObvStubGen пишет в заглушку machine-state a[3], шаги с параметрами
	(EXCEPT(a, i, v)) и machine-inv. *)

	IMPORT F := Formal;

	CONST K = 3;

	VAR a-: ARRAY K OF INTEGER; n-: INTEGER;

	PROCEDURE Put* (i, v: INTEGER);
	BEGIN
		IF F.check THEN F.Step; F.Requires((0 <= i) & (i < K) & (v >= 0)) END;
		a[i] := v; n := n + 1
	END Put;

	PROCEDURE Move* (i, j: INTEGER);
	BEGIN
		IF F.check THEN F.Step; F.Requires((0 <= i) & (i < K) & (0 <= j) & (j < K) & (i # j)) END;
		a[j] := a[i]; a[i] := 0; n := n + 1
	END Move;

BEGIN
	IF F.check THEN
		F.SystemState("a, n");
		F.SystemInv((a[0] >= 0) & (a[1] >= 0) & (a[2] >= 0) & (n >= 0))
	END;
	a[0] := 0; a[1] := 0; a[2] := 0; n := 0
END SmArrSpec.
