MODULE SmLiveWitBad;
(* Двойник SmLiveMulti (TASK.md 16.5): свидетель включённости шага с параметром неверен — Formal.FairAt("Serve", pend + 1)
	не удовлетворяет охране k <= pend, поэтому включённость Serve не доказана после шагов: 2 FAIL "liveness enabled after
	Request" и "liveness enabled after Serve", хотя Serve(pend) был бы включён (в начале req = 0: H ложно, FAIL нет). *)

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

BEGIN
	IF F.check THEN
		F.SystemState("req, ack, pend");
		F.SystemInv((req >= 0) & (req <= 1) & (ack >= 0) & (ack <= 1) & (pend >= 0) & (pend <= 2)
			& ((ack = 0) OR (req = 1)) & ((req = 0) OR (ack = 1) OR (pend >= 1)));
		F.LeadsTo(req = 1, ack = 1);
		F.Progress(pend);
		F.Fair("Serve"); F.FairAt("Serve", pend + 1)
	END;
	req := 0; ack := 0; pend := 0
END SmLiveWitBad.
