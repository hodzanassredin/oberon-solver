MODULE SmLib;
(* Протокол между модулями (TASK.md 16, docs/discussion/state-machines.md, 6): модуль-библиотека с машинами Door
	(typestate двери) и Chan (диалог, сторона Server). ObvStubGen переносит в заглушку SmLib.def машины
	(аннотация machine:), сторону диалога (machine-side:), закрытые поля состояния из контрактов как
	призрачные поля (st-, аннотация ghost field Door.st) и контракты In/To/Send/Recv над ними. Клиенты —
	SmClient (PROVED), SmClientBad (FAIL). *)

	IMPORT F := Formal;

	CONST closed = 0; open = 1; idle = 0; wait = 1;

	TYPE
		Door* = POINTER TO RECORD st: INTEGER END;
		Server* = POINTER TO RECORD st: INTEGER; n: INTEGER END;

	PROCEDURE Init* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.To(d.st, "Door: closed") END;
		d.st := closed
	END Init;

	PROCEDURE Open* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "Door: closed"); F.To(d.st, "Door: open") END;
		d.st := open
	END Open;

	PROCEDURE Close* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "Door: open"); F.To(d.st, "Door: closed") END;
		d.st := closed
	END Close;

	PROCEDURE Accept* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Recv(s.st, "Chan: Req") END;
		s.st := wait; INC(s.n)
	END Accept;

	PROCEDURE Retried* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Recv(s.st, "Chan: Retry") END
	END Retried;

	PROCEDURE Reply* (s: Server);
	BEGIN
		IF F.check THEN F.Requires(s # NIL); F.Send(s.st, "Chan: Resp") END;
		s.st := idle
	END Reply;

BEGIN
	IF F.check THEN
		F.States("Door", "closed open");
		F.Transition("Door", "-> closed; closed -> open; open -> closed");
		F.States("Chan", "idle wait");
		F.Transition("Chan", "-> idle; idle -> wait : Req; wait -> idle : Resp | Busy; wait -> wait : Retry")
	END
END SmLib.
