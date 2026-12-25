MODULE SmDoor;
(* Typestate через сахар Formal.States/Transition/In/To (TASK.md 16.1, docs/discussion/state-machines.md):
	дверь closed -> open -> closed, closed -> locked -> closed; состояние — настоящее поле записи. *)

	IMPORT F := Formal;

	CONST closed = 0; open = 1; locked = 2;

	TYPE
		Door* = POINTER TO RECORD st: INTEGER; key: INTEGER END;

	PROCEDURE Init* (d: Door; key: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.Ensures(d.st = closed) END;
		d.st := closed; d.key := key
	END Init;

	PROCEDURE Open* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "closed"); F.To(d.st, "open") END;
		d.st := open
	END Open;

	PROCEDURE Close* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "open"); F.To(d.st, "closed") END;
		d.st := closed
	END Close;

	PROCEDURE Lock* (d: Door; key: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "closed"); F.To(d.st, "closed locked") END;
		IF key = d.key THEN d.st := locked END
	END Lock;

	PROCEDURE Unlock* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "locked"); F.To(d.st, "closed") END;
		d.st := closed
	END Unlock;

	PROCEDURE Walk* (key: INTEGER);
	(* клиент: ходит только по диаграмме *)
		VAR d: Door;
	BEGIN
		NEW(d); Init(d, key); Open(d); Close(d); Lock(d, key);
		IF d.st = locked THEN Unlock(d) END;
		Open(d)
	END Walk;

BEGIN
	IF F.check THEN
		F.States("Door", "closed open locked");
		F.Transition("Door", "-> closed; closed -> open | locked; open | locked -> closed")
	END
END SmDoor.
