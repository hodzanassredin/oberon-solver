MODULE SmLiveMulti;
(* Живость, расширенные формы (TASK.md 16.5, docs/discussion/state-machines.md, 10): две цели, у каждой своя мера и свои
	справедливые шаги.
	Цель 1 — Formal.Eventually(done = 1): работа из todo пачек по batch частей; справедливо множество шагов
	"Work, Refill, Finish" как целое (WF_vars(Work \/ Refill \/ Finish)): пока done = 0, хотя бы один включён;
	мера лексикографическая (todo, batch): Work уменьшает batch, Refill уменьшает todo и заново заполняет batch (3),
	Finish ставит done.
	Цель 2 — Formal.LeadsTo(req = 1, ack = 1): запрос с pend частями; шаг с параметром Serve(k) снимает k частей, ack —
	когда частей нет; справедливость действия как целого (\E k : Serve(k)), свидетель включённости Formal.FairAt — k = pend;
	мера pend. Request/Reset — шаги среды (вне H: req = 1 & ack = 0 они выключены). PROVED. *)

	IMPORT F := Formal;

	VAR todo-, batch-, done-, req-, ack-, pend-: INTEGER;

	PROCEDURE Work*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (batch > 0)) END;
		DEC(batch)
	END Work;

	PROCEDURE Refill*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (batch = 0) & (todo > 0)) END;
		DEC(todo); batch := 3
	END Refill;

	PROCEDURE Finish*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (batch = 0) & (todo = 0)) END;
		done := 1
	END Finish;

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

	PROCEDURE Reset*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(ack = 1) END;
		req := 0; ack := 0
	END Reset;

BEGIN
	IF F.check THEN
		F.SystemState("todo, batch, done, req, ack, pend");
		F.SystemInv((todo >= 0) & (todo <= 2) & (batch >= 0) & (batch <= 3) & (done >= 0) & (done <= 1)
			& (req >= 0) & (req <= 1) & (ack >= 0) & (ack <= 1) & (pend >= 0) & (pend <= 2)
			& ((ack = 0) OR (req = 1)) & ((req = 0) OR (ack = 1) OR (pend >= 1)));
		F.Eventually(done = 1);
		F.Progress(todo); F.Progress(batch);
		F.Fair("Work, Refill, Finish");
		F.LeadsTo(req = 1, ack = 1);
		F.Progress(pend);
		F.Fair("Serve"); F.FairAt("Serve", pend)
	END;
	todo := 2; batch := 0; done := 0; req := 0; ack := 0; pend := 0
END SmLiveMulti.
