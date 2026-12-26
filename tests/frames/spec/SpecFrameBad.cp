MODULE SpecFrameBad;
(* Modifies в спецификации метода, нарушения (TASK.md 18): Box.Step пишет глобал count вне рамки спецификации —
	FAIL «modifies clause of Shape_Step_Contract covers count»; Pen.Step зовёт процедурную переменную — FAIL (чужой код
	рамкой не выражается); Disk.Step под расширяемым Round.Step проверяется против обеих спецификаций: пишет r.k,
	которого нет в рамке Shape_Step_Contract — FAIL; Round.Step со своей рамкой (поля n, k) — FAIL против рамки
	Shape. Без рамки у спецификации (Other) вызов хавочит всё: Lose не доказан. *)
	IMPORT F := Formal;
	TYPE
		Shape* = POINTER TO ABSTRACT RECORD n*: INTEGER END;
		Box* = POINTER TO RECORD (Shape) END;
		Pen* = POINTER TO RECORD (Shape) END;
		Round* = POINTER TO EXTENSIBLE RECORD (Shape) k*: INTEGER END;
		Disk* = POINTER TO RECORD (Round) END;
		Hook = PROCEDURE;
	VAR count: INTEGER; hook: Hook;

	PROCEDURE (s: Shape) Step* (), NEW, ABSTRACT;
	PROCEDURE Shape_Step_Contract (s: Shape);
	BEGIN IF F.check THEN F.Contract; F.Modifies("s^.n") END
	END Shape_Step_Contract;
	PROCEDURE (s: Shape) Other* (), NEW, ABSTRACT;

	PROCEDURE (b: Box) Step* ();
	BEGIN count := 1
	END Step;

	PROCEDURE (p: Pen) Step* ();
	BEGIN IF hook # NIL THEN hook END
	END Step;

	PROCEDURE (r: Round) Step* (), EXTENSIBLE;
	BEGIN IF F.check THEN F.Modifies("r^.n, r^.k") END; r.k := 1
	END Step;

	PROCEDURE (d: Disk) Step* ();
	BEGIN d.k := 2
	END Step;

	PROCEDURE Lose* (s: Shape);
		VAR c: INTEGER;
	BEGIN
		ASSERT(s # NIL, 20);
		c := count; s.Other; ASSERT(count = c, 21)
	END Lose;

END SpecFrameBad.
