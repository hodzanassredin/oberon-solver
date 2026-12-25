MODULE SmDialogBad;
(* Сломанный двойник SmDialog: три FAIL — Busy отвечает «занят», но остаётся в wait (postcondition #1 of Busy),
	клиент шлёт второй Req, не дождавшись ответа (precondition #2 of Ask), сервер отвечает, не приняв запрос
	(precondition #2 of Reply).
	Диалог (TASK.md 16.2, docs/discussion/state-machines.md): протокол запрос-ответ с повтором (как ActorV) —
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

	PROCEDURE Busy* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Send(s.st, "Busy") END;
		s.st := wait
	END Busy;

	PROCEDURE Answer* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Recv(c.st, "Resp") END;
		c.st := idle
	END Answer;

	PROCEDURE Refused* (c: Client);	(* клиент принимает отказ Busy (двойственность) *)
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Recv(c.st, "Busy") END;
		c.st := idle
	END Refused;

	PROCEDURE Session* (c: Client; s: Server; q: INTEGER);
	(* обе стороны в одном прогоне: ход по протоколу доказан статически *)
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL) & (q > 0)); F.In(c.st, "idle"); F.In(s.st, "idle") END;
		Ask(c, q); Ask(c, q)
	END Session;

	PROCEDURE Rogue* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.In(s.st, "idle") END;
		Reply(s, TRUE)
	END Rogue;

BEGIN
	IF F.check THEN
		F.States("Chan", "idle wait");
		F.Transition("Chan", "idle -> wait : Req; wait -> idle : Resp | Busy; wait -> wait : Retry")
	END
END SmDialogBad.
