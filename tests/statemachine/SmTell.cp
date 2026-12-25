MODULE SmTell;
(* Каждое Tell — разрешённое письмо (TASK.md 16.4, docs/discussion/state-machines.md, 8): акторы в духе ActorV —
	клиент и сервер протокола Chan; письма — расширения Msg, вид письма — тип с именем вида на ребре. Formal.Tells("Tell",
	"Chan"): у каждого вызова Tell(to, m) призрачная проверка — m имеет тип вида, который сторона типа to принимает
	(её F.Recv): серверу — Req или Retry, клиенту — Resp или Busy. Ask/Again/Answer/Forward — PROVED. *)

	IMPORT F := Formal;

	CONST idle = 0; wait = 1;

	TYPE
		MsgDesc* = EXTENSIBLE RECORD END;
		Msg* = POINTER TO MsgDesc;
		Req* = POINTER TO RECORD (MsgDesc) q: INTEGER END;
		Retry* = POINTER TO RECORD (MsgDesc) END;
		Resp* = POINTER TO RECORD (MsgDesc) r: INTEGER END;
		Busy* = POINTER TO RECORD (MsgDesc) END;
		Client* = POINTER TO RECORD st: INTEGER END;
		Server* = POINTER TO RECORD st: INTEGER END;

	PROCEDURE Tell (to: ANYPTR; m: Msg);	(* очередь актора (ActorV.Tell); доставка — вне модели *)
	END Tell;

	(* приём писем сторонами: виды F.Recv задают, что сторона принимает *)
	PROCEDURE Accept* (s: Server; m: Req);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Recv(s.st, "Req") END;
		s.st := wait
	END Accept;

	PROCEDURE Retried* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Recv(s.st, "Retry") END
	END Retried;

	PROCEDURE Done* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Recv(c.st, "Resp") END;
		c.st := idle
	END Done;

	PROCEDURE Refused* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Recv(c.st, "Busy") END;
		c.st := idle
	END Refused;

	PROCEDURE Reply* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Send(s.st, "Resp") END;
		s.st := idle
	END Reply;

	PROCEDURE Decline* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Send(s.st, "Busy") END;
		s.st := idle
	END Decline;

	PROCEDURE Ask* (c: Client; s: Server; q: INTEGER);
		VAR r: Req;
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL)); F.Send(c.st, "Req") END;
		NEW(r); r.q := q; Tell(s, r); c.st := wait
	END Ask;

	PROCEDURE Again* (c: Client; s: Server);
		VAR r: Retry;
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (s # NIL)); F.Send(c.st, "Retry") END;
		NEW(r); Tell(s, r)
	END Again;

	PROCEDURE Answer* (c: Client; ok: BOOLEAN);
		VAR r: Resp; b: Busy;
	BEGIN
		IF F.check THEN F.Requires(c # NIL) END;
		IF ok THEN NEW(r); r.r := 1; Tell(c, r) ELSE NEW(b); Tell(c, b) END
	END Answer;

	PROCEDURE Forward* (s: Server; m: Msg);	(* чужое письмо: разрешено, если вызывающий обещал вид *)
	BEGIN
		IF F.check THEN F.Requires((s # NIL) & (m # NIL) & ((m IS Req) OR (m IS Retry))) END;
		Tell(s, m)
	END Forward;

BEGIN
	IF F.check THEN
		F.States("Chan", "idle wait");
		F.Transition("Chan", "idle -> wait : Req; wait -> idle : Resp | Busy; wait -> wait : Retry");
		F.Tells("Tell", "Chan")
	END
END SmTell.
