MODULE SmTlaLocal;
(* bin/obv extract-tla (TASK.md 16.3/16.4): машина с массивом; скалярная локальная шага — промежуточное значение
	(подставляется в действие), ASSERT шага — обязательство верификатора (доказано), в модель TLA+ не входит *)

	IMPORT F := Formal;

	CONST N = 2;

	VAR
		a-: ARRAY N OF INTEGER;
		s-: INTEGER;

	PROCEDURE Move* (i: INTEGER);	(* единица из a[i] в общий запас s *)
		VAR t: INTEGER;
	BEGIN
		IF F.check THEN F.Step; F.Requires((0 <= i) & (i < N) & (a[i] > 0) & (s < 100)) END;
		t := a[i] - 1; ASSERT(t >= 0); a[i] := t; s := s + 1
	END Move;

	PROCEDURE Fill* (i: INTEGER);	(* единица из запаса в a[i] *)
		VAR t: INTEGER;
	BEGIN
		IF F.check THEN F.Step; F.Requires((0 <= i) & (i < N) & (s > 0) & (a[i] < 100)) END;
		t := s; s := t - 1; a[i] := a[i] + 1
	END Fill;

BEGIN
	IF F.check THEN
		F.SystemState("a, s");
		F.SystemInv((0 <= a[0]) & (0 <= a[1]) & (0 <= s))
	END;
	a[0] := 1; a[1] := 1; s := 0
END SmTlaLocal.
