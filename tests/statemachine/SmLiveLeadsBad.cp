MODULE SmLiveLeadsBad;
(* Двойник SmLiveMulti, цель Formal.LeadsTo(req = 1, ack = 1) со справедливым шагом с параметром (TASK.md 16.5): 2 FAIL —
	Cancel снимает запрос без ответа (pre теряется до цели: "liveness progress of Cancel"; иначе справедливость Serve
	больше не обязывает), Stall — несправедливый шаг: добавляет части запросу (мера pend растёт: "liveness progress of
	Stall"). *)

	IMPORT F := Formal;

	VAR req-, ack-, pend-: INTEGER;

	PROCEDURE Request*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(req = 0) END;
		req := 1; ack := 0; pend := 2
	END Request;

	PROCEDURE Serve* (k: INTEGER);
	BEGIN
		IF F.check THEN F.Step; F.Requires((req = 1) & (ack = 0) & (k >= 1) & (k <= pend)) END;
		pend := pend - k;
		IF pend = 0 THEN ack := 1 END
	END Serve;

	PROCEDURE Cancel*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((req = 1) & (ack = 0)) END;
		req := 0; pend := 0
	END Cancel;

	PROCEDURE Stall*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((req = 1) & (ack = 0) & (pend < 2)) END;
		INC(pend)
	END Stall;

	PROCEDURE Reset*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(ack = 1) END;
		req := 0; ack := 0
	END Reset;

BEGIN
	IF F.check THEN
		F.SystemState("req, ack, pend");
		F.SystemInv((req >= 0) & (req <= 1) & (ack >= 0) & (ack <= 1) & (pend >= 0) & (pend <= 2)
			& ((ack = 0) OR (req = 1)) & ((req = 0) OR (ack = 1) OR (pend >= 1)));
		F.LeadsTo(req = 1, ack = 1);
		F.Progress(pend);
		F.Fair("Serve"); F.FairAt("Serve", pend)
	END;
	req := 0; ack := 0; pend := 0
END SmLiveLeadsBad.
