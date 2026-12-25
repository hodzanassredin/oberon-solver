MODULE SmLive;
(* Живость (TASK.md 16.5, docs/discussion/state-machines.md, 10): работа из n частей; шаг Advance делает часть или,
	когда частей нет, ставит done; Noise — шаг среды (счётчик тактов), Feed — подбрасывает работу, пока её мало, но не
	дальше лимита и только ценой бюджета. Formal.Eventually(done = 1) при слабой справедливости Advance
	(Formal.Fair) с мерой Formal.Progress(2 * budget + n + 1 - done): пока done = 0, Advance включён и строго уменьшает
	меру, Noise её не меняет, Feed (+1 работы, -1 бюджета) уменьшает. PROVED. *)

	IMPORT F := Formal;

	VAR n-, done-, ticks-, budget-: INTEGER;

	PROCEDURE Advance*;
	BEGIN
		IF F.check THEN F.Step; F.Requires(done = 0) END;
		IF n > 0 THEN DEC(n) ELSE done := 1 END
	END Advance;

	PROCEDURE Noise*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (ticks < 1000)) END;
		INC(ticks)
	END Noise;

	PROCEDURE Feed*;
	BEGIN
		IF F.check THEN F.Step; F.Requires((done = 0) & (budget > 0) & (n < 10)) END;
		INC(n); DEC(budget)
	END Feed;

BEGIN
	IF F.check THEN
		F.SystemState("n, done, ticks, budget");
		F.SystemInv((n >= 0) & (n <= 10) & (done >= 0) & (done <= 1) & (budget >= 0) & (ticks >= 0));
		F.Eventually(done = 1);
		F.Progress(2 * budget + n + 1 - done);
		F.Fair("Advance")
	END;
	n := 3; done := 0; ticks := 0; budget := 5
END SmLive.
