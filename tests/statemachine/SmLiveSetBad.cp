MODULE SmLiveSetBad;
(* Двойник SmLiveMulti, цель Formal.Eventually с множеством справедливых шагов и лексикографической мерой (TASK.md 16.5):
	2 FAIL — Refill заполняет пачку, не уменьшая todo (справедливый шаг мера (todo, batch) не убывает строго: "liveness
	progress of Refill"), Spoil — несправедливый шаг: batch растёт при том же todo (мера растёт лексикографически:
	"liveness progress of Spoil"). *)

	IMPORT F := Formal;

	VAR todo-, batch-, done-: INTEGER;

	PROCEDURE Work*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (batch > 0)) END;
		DEC(batch)
	END Work;

	PROCEDURE Refill*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (batch = 0) & (todo > 0)) END;
		batch := 3
	END Refill;

	PROCEDURE Finish*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (batch = 0) & (todo = 0)) END;
		done := 1
	END Finish;

	PROCEDURE Spoil*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (batch < 3)) END;
		INC(batch)
	END Spoil;

BEGIN
	IF F.check THEN
		F.SystemState("todo, batch, done");
		F.SystemInv((todo >= 0) & (todo <= 2) & (batch >= 0) & (batch <= 3) & (done >= 0) & (done <= 1));
		F.Eventually(done = 1);
		F.Progress(todo); F.Progress(batch);
		F.Fair("Work, Refill, Finish")
	END;
	todo := 2; batch := 0; done := 0
END SmLiveSetBad.
