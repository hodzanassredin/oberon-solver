MODULE TriLib;
(* леммы в заглушке (TASK.md, открытая задача 6): экспортные леммы (Formal.Lemma) и функция Tri (Formal.Pure), на которую
	они ссылаются, — в TriLib.def (lemma: TriLib_TriNonNeg(...)); клиент предполагает их и может звать экземпляр
	L.TriNonNeg(n) в IF Formal.check. Сами леммы доказываются здесь (z3; TriNonNeg — по индукции не берётся, поэтому
	её доказательство — экземпляр TriStep и мера). Hidden не экспортная — в заглушку не идёт. *)
	IMPORT F := Formal;

	PROCEDURE Tri (n: INTEGER): INTEGER;	(* 0 + 1 + ... + n *)
	BEGIN
		IF F.check THEN F.Pure; F.Decreases(n) END;
		IF n <= 0 THEN RETURN 0 ELSE RETURN n + Tri(n - 1) END
	END Tri;

	PROCEDURE TriStep* (n: INTEGER);
	BEGIN
		IF F.check THEN F.Lemma; F.Requires(n >= 0); F.Ensures(Tri(n + 1) = Tri(n) + n + 1) END
	END TriStep;

	PROCEDURE TriClosed* (n: INTEGER);
	BEGIN
		IF F.check THEN F.Lemma; F.Requires((0 <= n) & (n <= 3)); F.Ensures(2 * Tri(n) = n * (n + 1)) END
	END TriClosed;

	PROCEDURE Hidden (n: INTEGER);
	BEGIN
		IF F.check THEN F.Lemma; F.Ensures(Tri(n) = Tri(n)) END
	END Hidden;

	PROCEDURE Sum* (n: INTEGER): INTEGER;
		VAR i, s: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((0 <= n) & (n <= 1000)); F.Ensures(F.ResultInt() = Tri(n)) END;
		i := 0; s := 0;
		WHILE i < n DO
			IF F.check THEN F.Invariant((0 <= i) & (i <= n) & (s = Tri(i))); F.Decreases(n - i) END;
			IF F.check THEN TriStep(i) END;
			INC(i); s := s + i
		END;
		RETURN s
	END Sum;
END TriLib.
