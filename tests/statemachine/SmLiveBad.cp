MODULE SmLiveBad;
(* Двойник SmLive (TASK.md 16.5): 2 FAIL — Grow добавляет работу без бюджета (мера растёт: "liveness: progress of
	Grow"; так можно расти бесконечно, и done не наступит), Pause выключает справедливый шаг Advance, пока done = 0
	("liveness: enabled after Pause": справедливость его больше не обязывает). *)

	IMPORT F := Formal;

	VAR n-, done-, paused-: INTEGER;

	PROCEDURE Advance*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (paused = 0)) END;
		IF n > 0 THEN DEC(n) ELSE done := 1 END
	END Advance;

	PROCEDURE Grow*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (paused = 0) & (n < 10)) END;
		INC(n)
	END Grow;

	PROCEDURE Pause*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(done = 0) END;
		paused := 1
	END Pause;

BEGIN
	IF F.check THEN
		F.SystemState("n, done, paused");
		F.SystemInv((n >= 0) & (n <= 10) & (done >= 0) & (done <= 1) & (paused >= 0) & (paused <= 1));
		F.Eventually(done = 1);
		F.Progress(n + 1 - done);
		F.Fair("Advance")
	END;
	n := 3; done := 0; paused := 0
END SmLiveBad.
