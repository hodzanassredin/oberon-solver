MODULE CbReadBad;
(* Обратный вызов читает clock (через Tick): перед TrapReg.OnTrap(DropLk) при clock = NIL — FAIL; depth >= 0
	проверяется всегда (DropLk пишет depth): BadDepth — FAIL. *)

	IMPORT F := Formal, R := TrapReg;

	TYPE Clock = POINTER TO RECORD t: INTEGER END;

	VAR clock: Clock; depth: INTEGER;

	PROCEDURE Tick;
	BEGIN
		IF clock.t < 1000 THEN INC(clock.t) END
	END Tick;

	PROCEDURE DropLk;
	BEGIN
		Tick; IF depth > 0 THEN DEC(depth) END
	END DropLk;

	PROCEDURE Init;
	BEGIN
		R.OnTrap(DropLk);	(* FAIL: DropLk читает clock, а он ещё NIL *)
		NEW(clock)
	END Init;

	PROCEDURE BadDepth*;
	BEGIN
		depth := -1; R.OnTrap(DropLk); depth := 0	(* FAIL *)
	END BadDepth;

BEGIN
	IF F.check THEN F.ModuleInv((clock # NIL) & (depth >= 0)) END;
	Init
END CbReadBad.
