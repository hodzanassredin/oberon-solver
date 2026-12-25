MODULE SmTellBad;
(* Двойник SmTell (TASK.md 16.4): Tell с письмом, которого сторона-получатель не принимает — 3 FAIL
	"machine: tell Chan: message to T not accepted": клиенту — Req (его принимает только сервер), серверу — Resp,
	серверу — чужое письмо без обещанного вида. *)

	IMPORT F := Formal;

	CONST idle = 0; wait = 1;

	TYPE
		MsgDesc* = EXTENSIBLE RECORD END;
		Msg* = POINTER TO MsgDesc;
		Req* = POINTER TO RECORD (MsgDesc) q: INTEGER END;
		Resp* = POINTER TO RECORD (MsgDesc) r: INTEGER END;
		Client* = POINTER TO RECORD st: INTEGER END;
		Server* = POINTER TO RECORD st: INTEGER END;

	PROCEDURE Tell (to: ANYPTR; m: Msg);
	END Tell;

	PROCEDURE Accept* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Recv(s.st, "Req") END;
		s.st := wait
	END Accept;

	PROCEDURE Done* (c: Client);
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Recv(c.st, "Resp") END;
		c.st := idle
	END Done;

	PROCEDURE Ask* (c: Client);
		VAR r: Req;
	BEGIN
		IF F.check THEN F.Requires(c # NIL); F.Send(c.st, "Req") END;
		NEW(r); r.q := 1; Tell(c, r); c.st := wait	(* FAIL: себе, а не серверу *)
	END Ask;

	PROCEDURE Reply* (s: Server);
		VAR r: Resp;
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Send(s.st, "Resp") END;
		NEW(r); Tell(s, r); s.st := idle	(* FAIL: ответ серверу *)
	END Reply;

	PROCEDURE Forward* (s: Server; m: Msg);
	BEGIN
		IF F.check THEN F.Requires((s # NIL) & (m # NIL)) END;
		Tell(s, m)	(* FAIL: вид не обещан *)
	END Forward;

BEGIN
	IF F.check THEN
		F.States("Chan", "idle wait");
		F.Transition("Chan", "idle -> wait : Req; wait -> idle : Resp");
		F.Tells("Tell", "Chan")
	END
END SmTellBad.
