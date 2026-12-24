MODULE FormalConstructs;
(* По одному небольшому примеру на каждую конструкцию Formal (docs/discussion/formal-module.md).
	Все обязательства должны доказываться: bin/obv verify examples/formal/Constructs.cp --dialect cp *)

	IMPORT F := Formal;	(* псевдоним допустим *)

	(* Requires / Ensures / ResultInt / Implies *)
	PROCEDURE Max* (a, b: INTEGER): INTEGER;
	BEGIN
		IF F.check THEN
			F.Ensures((F.ResultInt() >= a) & (F.ResultInt() >= b));
			F.Ensures(F.Implies(a >= b, F.ResultInt() = a))
		END;
		IF a > b THEN RETURN a ELSE RETURN b END
	END Max;

	(* OldInt: значение при входе *)
	PROCEDURE Inc* (VAR x: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(x < 2147483647) END;
		INC(x);
		IF F.check THEN F.Ensures(x = F.OldInt(x) + 1) END
	END Inc;

	(* призрачный снимок: n0 := n в ведущем блоке; в Ensures n0 — old(n), в инварианте — обычная переменная *)
	PROCEDURE CountDown* (VAR n: INTEGER; VAR steps: INTEGER);
		VAR n0: F.GInt;
	BEGIN
		IF F.check THEN F.Requires(n >= 0); n0 := n END;
		steps := 0;
		WHILE n > 0 DO
			IF F.check THEN F.Invariant((n >= 0) & (steps + n = n0)); F.Decreases(n) END;
			DEC(n); INC(steps)
		END;
		IF F.check THEN F.Ensures((n = 0) & (steps = n0)) END
	END CountDown;

	(* AnyInt: квантор всеобщности; k — связанная призрачная переменная *)
	PROCEDURE Fill* (VAR a: ARRAY OF INTEGER; n, x: INTEGER);
		VAR i: INTEGER; k: F.GInt;
	BEGIN
		IF F.check THEN F.Requires((0 <= n) & (n <= LEN(a))); k := F.AnyInt() END;
		i := 0;
		WHILE i < n DO
			IF F.check THEN
				F.Invariant((0 <= i) & (i <= n));
				F.Invariant(F.Implies((0 <= k) & (k < i), a[k] = x));
				F.Decreases(n - i)
			END;
			a[i] := x; INC(i)
		END;
		IF F.check THEN F.Ensures(F.Implies((0 <= k) & (k < n), a[k] = x)) END
	END Fill;

	(* Pure: рекурсивная функция спецификаций (сумма 0 + 1 + ... + n), мера — Decreases *)
	PROCEDURE Tri (n: INTEGER): INTEGER;
	BEGIN
		IF F.check THEN F.Pure; F.Decreases(n) END;
		IF n <= 0 THEN RETURN 0 ELSE RETURN n + Tri(n - 1) END
	END Tri;

	(* лемма, которую доказывает z3 (без Lean): Tri не убывает *)
	PROCEDURE TriStep (n: INTEGER);
	BEGIN
		IF F.check THEN F.Lemma; F.Requires(n >= 0); F.Ensures(Tri(n + 1) = Tri(n) + n + 1) END
	END TriStep;

	PROCEDURE SumTo* (n: INTEGER): INTEGER;
		VAR i, s: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((0 <= n) & (n <= 1000)); F.Ensures(F.ResultInt() = Tri(n)) END;
		i := 0; s := 0;
		WHILE i < n DO
			IF F.check THEN F.Invariant((0 <= i) & (i <= n) & (s = Tri(i))); F.Decreases(n - i) END;
			IF F.check THEN TriStep(i) END;	(* экземпляр леммы: Tri(i + 1) = Tri(i) + i + 1 *)
			INC(i); s := s + i
		END;
		RETURN s
	END SumTo;

END FormalConstructs.
