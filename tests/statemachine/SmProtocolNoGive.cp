MODULE SmProtocolNoGive;
(* Ошибка описания (код 2, TASK.md 16.2): письмо Req несёт Buf ("Req(Buf)"), а Ask шлёт его, не забирая буфер (F.Give). *)

	IMPORT F := Formal;

	TYPE
		Buf* = POINTER TO RECORD n: INTEGER END;
		Client* = POINTER TO RECORD st: INTEGER END;
		Server* = POINTER TO RECORD st: INTEGER; got: Buf END;

	PROCEDURE Ask* (c: Client; s: Server; b: Buf);	(* Req с буфером: владение переходит серверу *)
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL)); F.Send(c.st, "Req"); F.Recv(s.st, "Req") END;
		s.got := b; c.st := 1; s.st := 1
	END Ask;

	PROCEDURE Again* (c: Client; s: Server);
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL)); F.Send(c.st, "Retry"); F.Recv(s.st, "Retry") END;
		c.st := 2; s.st := 2
	END Again;

	PROCEDURE Reply* (c: Client; s: Server);
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL)); F.Send(s.st, "Resp"); F.Recv(c.st, "Resp") END;
		c.st := 3; s.st := 3
	END Reply;

	PROCEDURE Refuse* (c: Client; s: Server);
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL)); F.Send(s.st, "Busy"); F.Recv(c.st, "Busy") END;
		c.st := 4; s.st := 4
	END Refuse;

	PROCEDURE Session* (c: Client; s: Server);
		VAR b: Buf;
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL)); F.In(c.st, "s0"); F.In(s.st, "s0") END;
		NEW(b); b.n := 1;
		Ask(c, s, b); Again(c, s); Again(c, s); Reply(c, s);
		NEW(b); Ask(c, s, b); Refuse(c, s)
	END Session;

BEGIN
	IF F.check THEN
		F.Linear("Buf"); F.Owner("Server", "got");
		F.Protocol("Chan", "(Req(Buf) ; Retry* ; (Resp | Busy))*")
	END
END SmProtocolNoGive.
