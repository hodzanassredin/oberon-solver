MODULE SmBadState;
(* Ошибка (код 2): в Formal.In состояние, которого нет в машине Door. *)

	IMPORT F := Formal;

	CONST closed = 0; open = 1;

	TYPE Door* = POINTER TO RECORD st: INTEGER END;

	PROCEDURE Open* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "closed ajar"); F.To(d.st, "open") END;
		d.st := open
	END Open;

BEGIN
	IF F.check THEN
		F.States("Door", "closed open");
		F.Transition("Door", "closed -> open; open -> closed")
	END
END SmBadState.
