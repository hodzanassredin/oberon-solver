MODULE SmTokenBad;
(* Сломанный двойник SmToken: сеть теряет и дублирует сообщения (шаги среды Lose, Dup) — инвариант «токен ровно
	один» не индуктивен: два FAIL «global invariant #1 (exit of Lose/Dup)».
	Система как машина состояний (TASK.md 16.3, docs/discussion/state-machines.md): два узла A и B передают токен по
	сети; сеть — мультимножество сообщений (счётчики токенов в пути по направлениям). Состояние системы —
	Formal.SystemState, шаги — экспортные процедуры с Formal.Step (охрана — Requires, действие — тело), среда тоже
	шаги (задержка — просто ещё не доставлено; переупорядочение мультимножеству безразлично). Инвариант системы
	«токен ровно один» — Formal.SystemInv: верен после BEGIN и сохраняется каждым шагом (индукция, движок — VC + Z3). *)

	IMPORT F := Formal;

	VAR
		hasA-, hasB-: INTEGER;	(* 1 — токен у узла *)
		netAB-, netBA-: INTEGER;	(* токенов в пути A -> B и B -> A *)
		sent-: INTEGER;	(* счётчик переходов: не часть инварианта, но тоже состояние системы *)

	PROCEDURE SendA*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(hasA = 1) END;
		hasA := 0; INC(netAB); INC(sent)
	END SendA;

	PROCEDURE RecvB*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(netAB > 0) END;
		DEC(netAB); hasB := 1
	END RecvB;

	PROCEDURE SendB*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(hasB = 1) END;
		hasB := 0; INC(netBA); INC(sent)
	END SendB;

	PROCEDURE Deliver;	(* не экспортная: действие шага RecvA (граница процедуры — тоже точка инварианта) *)
	BEGIN
		IF F.check THEN F.Requires(netBA > 0) END;
		DEC(netBA); hasA := 1
	END Deliver;

	PROCEDURE RecvA*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(netBA > 0) END;
		Deliver
	END RecvA;


	PROCEDURE Lose*;	(* среда: сообщение A -> B потеряно *)
	BEGIN
		IF F.check THEN F.Step; F.Requires(netAB > 0) END;
		DEC(netAB)
	END Lose;

	PROCEDURE Dup*;	(* среда: сообщение B -> A продублировано *)
	BEGIN
		IF F.check THEN F.Step; F.Requires(netBA > 0) END;
		INC(netBA)
	END Dup;

	PROCEDURE Holder* (): INTEGER;	(* запрос, не шаг: состояние не меняет *)
	BEGIN
		IF hasA = 1 THEN RETURN 0 ELSIF hasB = 1 THEN RETURN 1 ELSE RETURN -1 END
	END Holder;

BEGIN
	IF F.check THEN
		F.SystemState("hasA, hasB, netAB, netBA, sent");
		F.SystemInv((hasA >= 0) & (hasB >= 0) & (netAB >= 0) & (netBA >= 0) & (hasA + hasB + netAB + netBA = 1))
	END;
	hasA := 1; hasB := 0; netAB := 0; netBA := 0; sent := 0
END SmTokenBad.
