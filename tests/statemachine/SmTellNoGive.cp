MODULE SmTellNoGive;
(* Ошибка описания (код 2, TASK.md 16.2/16.4): письмо линейного типа (F.Linear("Msg")) — передача владения, а процедура
	отправки Formal.Tells его не забирает (нет F.Give(m)). *)

	IMPORT F := Formal;

	CONST idle = 0; wait = 1;

	TYPE
		MsgDesc* = EXTENSIBLE RECORD END;
		Msg* = POINTER TO MsgDesc;
		Req* = POINTER TO RECORD (MsgDesc) END;
		Server* = POINTER TO RECORD st: INTEGER END;

	PROCEDURE Tell (to: ANYPTR; m: Msg);
	END Tell;

	PROCEDURE Accept* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Recv(s.st, "Req") END;
		s.st := 1
	END Accept;

BEGIN
	IF F.check THEN
		F.Linear("Msg");
		F.States("Chan", "idle wait");
		F.Transition("Chan", "idle -> wait : Req");
		F.Tells("Tell", "Chan")
	END
END SmTellNoGive.
