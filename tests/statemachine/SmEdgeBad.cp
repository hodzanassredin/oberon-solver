MODULE SmEdgeBad;
(* Сломанный двойник SmEdge: две FAIL "machine: edge Door (st)" — Force ставит open из любого состояния (locked -> open
	нет в диаграмме), Lock ставит locked, не проверив, что дверь закрыта (open -> locked нет). Процедуры без Formal.To:
	ребро проверяется у каждой записи поля состояния (TASK.md 16.1). *)

	IMPORT F := Formal;

	CONST closed = 0; open = 1; locked = 2;

	TYPE
		Door* = POINTER TO RECORD st: INTEGER END;

	PROCEDURE Init* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL) END;
		d.st := closed
	END Init;

	PROCEDURE Force* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL) END;
		d.st := open
	END Force;

	PROCEDURE Lock* (d: Door);
	BEGIN
		IF F.check THEN F.Requires(d # NIL); F.In(d.st, "closed open") END;
		d.st := locked
	END Lock;

BEGIN
	IF F.check THEN
		F.States("Door", "closed open locked");
		F.Transition("Door", "-> closed; closed -> open | locked; open | locked -> closed")
	END
END SmEdgeBad.
