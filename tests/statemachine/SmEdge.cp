MODULE SmEdge;
(* Проверка ребра без Formal.To (TASK.md 16.1, docs/discussion/state-machines.md, 1): процедура, которая пишет поле
	состояния d.st и не объявляет Formal.To/Msg/Send/Recv над ним, получает призрачную проверку у каждой записи:
	новое значение — начальное состояние ("-> closed") или ребро машины из текущего (или на месте), метка
	"machine: edge Door (st)". Здесь все записи по диаграмме: PROVED. *)

	IMPORT F := Formal;

	CONST closed = 0; open = 1; locked = 2;

	TYPE
		Door* = POINTER TO RECORD st: INTEGER; key: INTEGER END;

	PROCEDURE New* (key: INTEGER): Door;	(* начальное состояние: запись closed разрешена из любого *)
		VAR d: Door;
	BEGIN
		NEW(d); d.st := closed; d.key := key; RETURN d
	END New;

	PROCEDURE Toggle* (d: Door);	(* без F.To: closed -> open, open -> closed — рёбра *)
	BEGIN
		IF F.check THEN F.Requires(d # NIL) END;
		IF d.st = closed THEN d.st := open ELSIF d.st = open THEN d.st := closed END
	END Toggle;

	PROCEDURE Secure* (d: Door; key: INTEGER);	(* две записи подряд: open -> closed -> locked *)
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "open") END;
		d.st := closed;
		IF key = d.key THEN d.st := locked END
	END Secure;

BEGIN
	IF F.check THEN
		F.States("Door", "closed open locked");
		F.Transition("Door", "-> closed; closed -> open | locked; open | locked -> closed")
	END
END SmEdge.
