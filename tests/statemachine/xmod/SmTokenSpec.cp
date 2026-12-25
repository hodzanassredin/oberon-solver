MODULE SmTokenSpec;
(* Абстрактная машина как модуль 16.3 (TASK.md 16.4, docs/discussion/state-machines.md, 4): токен между узлами A и B,
	сеть — счётчики в пути. ObvStubGen выписывает в заглушку состояние, начальное состояние и шаги (охрана и действие —
	символьное выполнение тела): аннотации machine-state, machine-init, machine-step; их читает Formal.RefinesModule("SmTokenSpec")
	уточняющего модуля (SmTokenImpl). Сам модуль доказан как 16.3 (инвариант «токен один»). *)

	IMPORT F := Formal;

	VAR hasA-, hasB-, netAB-, netBA-: INTEGER;

	PROCEDURE SendA*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(hasA = 1) END;
		hasA := 0; INC(netAB)
	END SendA;

	PROCEDURE RecvB*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(netAB > 0) END;
		DEC(netAB); hasB := 1
	END RecvB;

	PROCEDURE SendB*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(hasB = 1) END;
		hasB := 0; INC(netBA)
	END SendB;

	PROCEDURE RecvA*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(netBA > 0) END;
		DEC(netBA); hasA := 1
	END RecvA;

BEGIN
	IF F.check THEN
		F.SystemState("hasA, hasB, netAB, netBA");
		F.SystemInv((hasA >= 0) & (hasB >= 0) & (netAB >= 0) & (netBA >= 0) & (hasA + hasB + netAB + netBA = 1))
	END;
	hasA := 1; hasB := 0; netAB := 0; netBA := 0
END SmTokenSpec.
