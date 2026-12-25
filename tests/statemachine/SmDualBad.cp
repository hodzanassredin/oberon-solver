MODULE SmDualBad;
(* Двойственность сторон диалога (TASK.md 16.2, docs/discussion/state-machines.md, 2): стороны — типы корня выражения
	состояния (Client, Server); что шлёт одна сторона (Formal.Send), должна принимать другая (Formal.Recv), и наоборот.
	Здесь сервер не принимает Retry, а клиент — Busy: две FAIL "machine: dual Chan: ...". Каждая процедура в
	отдельности ходит по протоколу (доказано). *)

	IMPORT F := Formal;

	CONST idle = 0; wait = 1;

	TYPE
		Client* = POINTER TO RECORD st: INTEGER END;
		Server* = POINTER TO RECORD st: INTEGER END;

	PROCEDURE Ask* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Send(c.st, "Req") END;
		c.st := wait
	END Ask;

	PROCEDURE Again* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Send(c.st, "Retry") END
	END Again;

	PROCEDURE Answer* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Recv(c.st, "Resp") END;
		c.st := idle
	END Answer;

	PROCEDURE Accept* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Recv(s.st, "Req") END;
		s.st := wait
	END Accept;

	PROCEDURE Reply* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Send(s.st, "Resp") END;
		s.st := idle
	END Reply;

	PROCEDURE Refuse* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Send(s.st, "Busy") END;
		s.st := idle
	END Refuse;

BEGIN
	IF F.check THEN
		F.States("Chan", "idle wait");
		F.Transition("Chan", "-> idle; idle -> wait : Req; wait -> idle : Resp | Busy; wait -> wait : Retry")
	END
END SmDualBad.
