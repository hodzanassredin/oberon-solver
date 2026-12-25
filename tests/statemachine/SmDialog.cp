MODULE SmDialog;
(* Диалог (TASK.md 16.2, docs/discussion/state-machines.md): протокол запрос-ответ с повтором (как ActorV) —
	машина Chan с видами сообщений на рёбрах: idle -Req-> wait, wait -Resp|Busy-> idle, wait -Retry-> wait.
	Каждая сторона ведёт свою копию состояния диалога (поле st своего конца) и доказывает ход по протоколу:
	Formal.Send(e, "M") у отправителя и Formal.Recv(e, "M") у получателя — requires: e — источник ребра M,
	ensures: (old(e), e) — ребро M. Контракт сообщения — обычный Requires отправителя (q > 0), обработчик принимает
	его на входе. *)

	IMPORT F := Formal;

	CONST idle = 0; wait = 1;

	TYPE
		Client* = POINTER TO RECORD st: INTEGER; q: INTEGER END;
		Server* = POINTER TO RECORD st: INTEGER; got: INTEGER END;

	PROCEDURE Ask* (c: Client; q: INTEGER);
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (q > 0)); F.Send(c.st, "Req") END;
		c.q := q; c.st := wait
	END Ask;

	PROCEDURE Again* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Send(c.st, "Retry") END
	END Again;

	PROCEDURE Accept* (s: Server; q: INTEGER);
	BEGIN
		IF F.check THEN F.Requires((s # NIL) & (q > 0)); F.Recv(s.st, "Req") END;
		s.got := q; s.st := wait
	END Accept;

	PROCEDURE Retried* (s: Server);	(* сервер принимает повтор: стороны двойственны (что шлёт одна, принимает другая) *)
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Recv(s.st, "Retry") END
	END Retried;

	PROCEDURE Reply* (s: Server; ok: BOOLEAN);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Send(s.st, "Resp"); F.Ensures(s.got = F.OldInt(s.got)) END;
		s.st := idle
	END Reply;

	PROCEDURE Answer* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Recv(c.st, "Resp") END;
		c.st := idle
	END Answer;

	PROCEDURE Session* (c: Client; s: Server; q: INTEGER);
	(* обе стороны в одном прогоне: ход по протоколу доказан статически *)
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL) & (q > 0)); F.In(c.st, "idle"); F.In(s.st, "idle") END;
		Ask(c, q); Accept(s, q); Again(c); Reply(s, TRUE); Answer(c)
	END Session;

BEGIN
	IF F.check THEN
		F.States("Chan", "idle wait");
		F.Transition("Chan", "idle -> wait : Req; wait -> idle : Resp | Busy; wait -> wait : Retry")
	END
END SmDialog.
