MODULE CbRead;
(* Обратный вызов читает не весь инвариант (formal-module.md, раздел 17, «Что читает обратный вызов»): перед
	TrapReg.OnTrap(DropLk) проверяются только конъюнкты, которые может прочитать DropLk (и то, что она зовёт);
	clock # NIL и limit > 0 она не читает (пишет depth вне инварианта) — Init зовёт OnTrap до установки часов (как ActorVRemind). После вызова
	непроверенные конъюнкты сохраняются: обратные вызовы его не трогают (Again). *)

	IMPORT F := Formal, R := TrapReg;

	TYPE Clock = POINTER TO RECORD t: INTEGER END;

	VAR clock: Clock; depth, limit: INTEGER;

	PROCEDURE Release;
	BEGIN
		IF depth > 0 THEN DEC(depth) END
	END Release;

	PROCEDURE DropLk;
	BEGIN
		Release
	END DropLk;

	PROCEDURE Init;
	BEGIN
		R.OnTrap(DropLk);	(* clock = NIL, limit = 0: DropLk их не читает *)
		NEW(clock); limit := 10
	END Init;

	PROCEDURE Again*;
	BEGIN
		R.OnTrap(DropLk);
		ASSERT((clock # NIL) & (limit > 0))	(* не проверялись перед вызовом, но и не тронуты *)
	END Again;

	PROCEDURE Now* (): INTEGER;
	BEGIN
		RETURN clock.t
	END Now;

BEGIN
	IF F.check THEN F.ModuleInv((clock # NIL) & (limit > 0)) END;
	Init
END CbRead.
