MODULE SmClient;
(* Клиент SmLib (TASK.md 16, state-machines.md, 6): машины импортного модуля по имени "L.Door", "L.Chan" (из заглушки);
	typestate чужой двери — через призрачное поле d.st заглушки (код его не читает); своя сторона диалога Client
	двойственна стороне Server библиотеки (что шлёт одна, принимает другая). PROVED. *)

	IMPORT F := Formal, L := SmLib;

	CONST idle = 0; wait = 1;

	TYPE Client* = POINTER TO RECORD st: INTEGER END;

	PROCEDURE Pass* (d: L.Door);	(* открыть и закрыть чужую дверь: протокол библиотеки *)
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "L.Door: closed"); F.To(d.st, "L.Door: closed") END;
		L.Open(d); L.Close(d)
	END Pass;

	PROCEDURE Ask* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Send(c.st, "L.Chan: Req") END;
		c.st := wait
	END Ask;

	PROCEDURE Again* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Send(c.st, "L.Chan: Retry") END
	END Again;

	PROCEDURE Answer* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Recv(c.st, "L.Chan: Resp") END;
		c.st := idle
	END Answer;

	PROCEDURE Session* (c: Client; s: L.Server);	(* обе стороны: клиент здесь, сервер — библиотека *)
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL)); F.In(c.st, "L.Chan: idle"); F.In(s.st, "L.Chan: idle") END;
		Ask(c); L.Accept(s); Again(c); L.Retried(s); L.Reply(s); Answer(c)
	END Session;

END SmClient.
