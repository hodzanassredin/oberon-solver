MODULE SmArrImplBad;
(* Ошибки уточнения машины с массивом (TASK.md 16.4, state-machines.md 6.4), 4 FAIL: SetX без допущения v >= 0 (охрана Put),
	SetWrong — свидетель не той ячейки, ShiftLost — перенос без обнуления источника, PeekNeg — посылка, которая не следует
	из SystemInv; тело модуля начинает с a[2] = 1 (init). *)

	IMPORT F := Formal;

	TYPE Cell = POINTER TO RECORD x, y: INTEGER END;

	VAR r: Cell; c: ARRAY 1 OF INTEGER;

	PROCEDURE SetX* (v: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(r # NIL); F.RefinesStep("Put", 0, v) END;
		r.x := v
	END SetX;

	PROCEDURE SetWrong* (v: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(r # NIL); F.RefinesIf(v >= 0); F.RefinesStep("Put", 1, v) END;
		r.x := v
	END SetWrong;

	PROCEDURE ShiftLost* ();
	BEGIN
		IF F.check THEN F.Requires(r # NIL); F.RefinesStep("Move", 1, 2) END;
		c[0] := r.y
	END ShiftLost;

	PROCEDURE PeekNeg* (): INTEGER;
	BEGIN
		IF F.check THEN F.Requires(r # NIL); F.RefinesPremise(r.y > 0) END;
		RETURN r.y
	END PeekNeg;

BEGIN
	IF F.check THEN
		F.ModuleInv(r # NIL);
		F.RefinesModule("SmArrSpec");
		F.AbsVar("a[0]", r.x); F.AbsVar("a[1]", r.y); F.AbsVar("a[2]", c[0]);
		F.AbsHidden("n")
	END;
	NEW(r); r.x := 0; r.y := 0; c[0] := 1
END SmArrImplBad.
