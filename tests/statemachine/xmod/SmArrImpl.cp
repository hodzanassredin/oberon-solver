MODULE SmArrImpl;
(* Уточнение машины с массивом и шагами с параметрами (TASK.md 16.4, state-machines.md 6.4): ячейки хранятся в записи в куче
	(r.x, r.y) и в массиве c; Formal.AbsVar("a[k]", e) — образ элемента, Formal.AbsVar("a", c) — целого массива нельзя
	(у c другая длина), поэтому поэлементно; счётчик n модели — Formal.AbsHidden. Свидетели параметров шагов —
	Formal.RefinesStep("Put", 0, v); допущение окружения — Formal.RefinesIf; Formal.RefinesPremise — следствие SystemInv. *)

	IMPORT F := Formal;

	TYPE Cell = POINTER TO RECORD x, y: INTEGER END;

	VAR r: Cell; c: ARRAY 1 OF INTEGER;

	PROCEDURE SetX* (v: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(r # NIL); F.RefinesIf(v >= 0); F.RefinesStep("Put", 0, v) END;
		r.x := v
	END SetX;

	PROCEDURE ShiftY* ();	(* y -> c[0], y := 0 *)
	BEGIN
		IF F.check THEN F.Requires(r # NIL); F.RefinesStep("Move", 1, 2) END;
		c[0] := r.y; r.y := 0
	END ShiftY;

	PROCEDURE Peek* (): INTEGER;	(* на месте *)
	BEGIN
		IF F.check THEN F.Requires(r # NIL); F.RefinesPremise(r.y >= 0) END;
		RETURN r.y
	END Peek;

BEGIN
	IF F.check THEN
		F.ModuleInv(r # NIL);
		F.RefinesModule("SmArrSpec");
		F.AbsVar("a[0]", r.x); F.AbsVar("a[1]", r.y); F.AbsVar("a[2]", c[0]);
		F.AbsHidden("n")
	END;
	NEW(r); r.x := 0; r.y := 0; c[0] := 0
END SmArrImpl.
