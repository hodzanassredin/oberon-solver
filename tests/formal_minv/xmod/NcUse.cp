MODULE NcUse;
(* Клиент NcReg (formal-module.md, раздел 17, nocallback): DropLk читает clock (через Tick), Init зовёт
	NcReg.OnTrap(DropLk) до NEW(clock). OnTrap помечен nocallback (доказано в NcReg) — перед вызовом инвариант не
	проверяется, после него сохраняется (Again). С TrapReg (без пометки) то же — FAIL (CbReadBad). Позже
	обработчик зовёт NcReg.Fire (без пометки): перед ней инвариант проверяется (Later). *)

	IMPORT F := Formal, R := NcReg;

	TYPE Clock = POINTER TO RECORD t: INTEGER END;

	VAR clock-: Clock; depth: INTEGER;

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
		depth := 0;
		R.OnTrap(DropLk);	(* clock = NIL: OnTrap DropLk не зовёт *)
		NEW(clock)
	END Init;

	PROCEDURE Again*;
	BEGIN
		R.OnTrap(DropLk);
		ASSERT((clock # NIL) & (depth >= 0))
	END Again;

	PROCEDURE Later*;
	BEGIN
		R.Fire
	END Later;

	PROCEDURE Now* (): INTEGER;
	BEGIN
		RETURN clock.t
	END Now;

BEGIN
	IF F.check THEN F.ModuleInv((clock # NIL) & (depth >= 0)) END;
	Init
END NcUse.
