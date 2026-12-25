MODULE SmClientBad;
(* Сломанный клиент SmLib (TASK.md 16, state-machines.md, 6): три FAIL — Twice открывает открытую чужую дверь
	(precondition of L.Open через призрачное поле заглушки), Early отвечает серверу до запроса (precondition of
	L.Reply), сторона Client принимает Busy, а сервер библиотеки его не шлёт (machine: dual L.Chan). *)

	IMPORT F := Formal, L := SmLib;

	CONST idle = 0; wait = 1;

	TYPE Client* = POINTER TO RECORD st: INTEGER END;

	PROCEDURE Twice* (d: L.Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "L.Door: closed") END;
		L.Open(d); L.Open(d)
	END Twice;

	PROCEDURE Early* (s: L.Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.In(s.st, "L.Chan: idle") END;
		L.Reply(s)
	END Early;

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

	PROCEDURE Refused* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Recv(c.st, "L.Chan: Busy") END;
		c.st := idle
	END Refused;

END SmClientBad.
