MODULE InvLib;
(* Выводимые инварианты переменных x- переносятся в заглушку (ObvStubGen.InferredInvariants, sweep_2026-12-26.md,
	раздел 7): clock — NEW в начальном отрезке тела и в Reset; level — константы 0..2; log — установщик (не выводится) *)

	TYPE Clock* = POINTER TO RECORD ticks*: INTEGER END;

	VAR clock-, log-: Clock; level-: INTEGER;

	PROCEDURE Reset*; BEGIN NEW(clock) END Reset;
	PROCEDURE SetLog* (c: Clock); BEGIN log := c END SetLog;
	PROCEDURE Raise*; BEGIN level := 2 END Raise;
	PROCEDURE Lower*; BEGIN level := 1 END Lower;

BEGIN
	NEW(clock)
END InvLib.
