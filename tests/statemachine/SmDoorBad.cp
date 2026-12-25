MODULE SmDoorBad;
(* Сломанный двойник SmDoor: три FAIL — клиент открывает открытую дверь (precondition #2 of Open), Smash ведёт
	locked -> open в обход диаграммы (postcondition #2 of Smash), Jam обещает closed|locked, а ставит open
	(postcondition #1 of Jam; closed -> open — ребро, #2 доказано).
	Typestate через сахар Formal.States/Transition/In/To (TASK.md 16.1, docs/discussion/state-machines.md):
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

	PROCEDURE Smash* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "locked"); F.To(d.st, "open") END;
		d.st := open
	END Smash;

	PROCEDURE Jam* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "closed"); F.To(d.st, "closed locked") END;
		d.st := open
	END Jam;

	PROCEDURE Walk* (key: INTEGER);
	(* клиент: ходит только по диаграмме *)
		VAR d: Door;
	BEGIN
		NEW(d); Init(d, key); Open(d); Open(d); Close(d); Lock(d, key);
		IF d.st = locked THEN Unlock(d) END;
		Open(d)
	END Walk;

BEGIN
	IF F.check THEN
		F.States("Door", "closed open locked");
		F.Transition("Door", "-> closed; closed -> open | locked; open | locked -> closed")
	END
END SmDoorBad.
