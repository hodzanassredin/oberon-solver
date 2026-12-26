MODULE SpecFrame;
(* Modifies в спецификации метода (TASK.md 18, formal-module.md, раздел 12): вызов x.Step по Shape_Step_Contract
	хавочит только рамку спецификации (поле n приёмника); count и cache сохраняются через вызов — Keep, KeepCache
	доказаны. Переопределения модуля проверены против рамки: Box.Step пишет s.n — укладывается. *)
	IMPORT F := Formal;
	TYPE
		Shape* = POINTER TO ABSTRACT RECORD n*: INTEGER END;
		Box* = POINTER TO RECORD (Shape) END;
		Cell = POINTER TO RECORD v: INTEGER END;
	VAR count: INTEGER; cache: Cell;

	PROCEDURE (s: Shape) Step* (), NEW, ABSTRACT;
	PROCEDURE Shape_Step_Contract (s: Shape);
	BEGIN IF F.check THEN F.Contract; F.Modifies("s^.n") END
	END Shape_Step_Contract;

	PROCEDURE (b: Box) Step* ();
	BEGIN b.n := 1
	END Step;

	PROCEDURE Keep* (s: Shape);
		VAR c: INTEGER;
	BEGIN
		ASSERT(s # NIL, 20);
		c := count; s.Step; ASSERT(count = c, 21)
	END Keep;

	PROCEDURE KeepCache* (s: Shape);
	BEGIN
		ASSERT(s # NIL, 20);
		IF (cache # NIL) & (cache.v = 5) THEN s.Step; ASSERT(cache.v = 5, 21) END
	END KeepCache;

BEGIN NEW(cache)
END SpecFrame.
