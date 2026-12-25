MODULE HookInit;
(* Инвариант модуля (formal-module.md, раздел 17): BEGIN ставит хук через процедуру Init. *)

	IMPORT F := Formal;

	TYPE
		Clock* = POINTER TO ABSTRACT RECORD END;
		SysClock = POINTER TO RECORD (Clock) END;

	VAR clock-: Clock; sys: SysClock; n: INTEGER;

	PROCEDURE (c: Clock) Now* (): INTEGER, NEW, ABSTRACT;

	PROCEDURE (c: SysClock) Now (): INTEGER;
	BEGIN
		RETURN 1
	END Now;

	PROCEDURE Now* (): INTEGER;
	BEGIN
		RETURN clock.Now()
	END Now;

	PROCEDURE SetClock* (c: Clock);
	BEGIN
		IF c = NIL THEN clock := sys ELSE clock := c END
	END SetClock;

	PROCEDURE Init;
	BEGIN
		NEW(sys); clock := sys; n := 0
	END Init;

BEGIN
	IF F.check THEN F.ModuleInv((clock # NIL) & (sys # NIL)) END;
	Init
END HookInit.
