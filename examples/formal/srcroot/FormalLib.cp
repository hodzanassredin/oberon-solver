MODULE FormalLib;
(* Модуль A примера «контракты Formal через границу модуля» (docs/discussion/formal-module.md, TASK.md п. 12):
	контракты экспортных процедур — блоки IF Formal.check. bin/obv stubgen переводит их (ObvFormal) в аннотации
	заглушки DEFINITION вместе с функциями Formal.Pure, на которые они ссылаются; bin/obv verify --src-root
	собирает заглушку на лету для FormalUse/FormalUseBad. Сам модуль проверяется обычным verify. *)

	IMPORT F := Formal;

	CONST max* = 100;

	TYPE Vec* = ARRAY 10 OF INTEGER;

	VAR calls: INTEGER;	(* закрытое состояние: контракт о нём в заглушку не переносится *)
		hits-, misses-: INTEGER;	(* рамка Hit (Formal.Modifies) — только hits *)

	(* функция спецификаций: индекс в пределах *)
	PROCEDURE InRange (i, n: INTEGER): BOOLEAN;
	BEGIN
		IF F.check THEN F.Pure END;
		RETURN (0 <= i) & (i < n)
	END InRange;

	(* рекурсивная функция спецификаций: a[i] + ... + a[n - 1] *)
	PROCEDURE Sum (IN a: ARRAY OF INTEGER; i, n: INTEGER): INTEGER;
	BEGIN
		IF F.check THEN F.Pure; F.Decreases(n - i) END;
		IF (i < 0) OR (i >= n) OR (n > LEN(a)) THEN RETURN 0
		ELSE RETURN a[i] + Sum(a, i + 1, n)
		END
	END Sum;

	PROCEDURE Clamp* (x: INTEGER): INTEGER;
		VAR r: INTEGER;
	BEGIN
		IF x < 0 THEN r := 0 ELSIF x > max THEN r := max ELSE r := x END;
		IF F.check THEN F.Ensures((0 <= F.ResultInt()) & (F.ResultInt() <= max)) END;
		RETURN r
	END Clamp;

	PROCEDURE Div* (a, b: INTEGER): INTEGER;
	BEGIN
		IF F.check THEN F.Requires(b > 0); F.Ensures(F.ResultInt() = a DIV b) END;
		RETURN a DIV b
	END Div;

	PROCEDURE Get* (IN a: ARRAY OF INTEGER; i: INTEGER): INTEGER;
	BEGIN
		IF F.check THEN F.Requires(InRange(i, LEN(a))); F.Ensures(F.ResultInt() = a[i]) END;
		RETURN a[i]
	END Get;

	PROCEDURE Inc* (VAR x: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(x < max) END;
		INC(x);
		IF F.check THEN F.Ensures(x = F.OldInt(x) + 1) END
	END Inc;

	(* AnyInt: «для всех k» в постусловии *)
	PROCEDURE Fill* (VAR a: ARRAY OF INTEGER; x: INTEGER);
		VAR i: INTEGER; k: F.GInt;
	BEGIN
		IF F.check THEN k := F.AnyInt() END;
		i := 0;
		WHILE i < LEN(a) DO
			IF F.check THEN
				F.Invariant((0 <= i) & (i <= LEN(a)));
				F.Invariant(F.Implies((0 <= k) & (k < i), a[k] = x));
				F.Decreases(LEN(a) - i)
			END;
			a[i] := x; INC(i)
		END;
		IF F.check THEN F.Ensures(F.Implies(InRange(k, LEN(a)), a[k] = x)) END
	END Fill;

	(* снимок a0 := a: в постусловии — old(a) *)
	PROCEDURE Swap* (VAR a: Vec; i, j: INTEGER);
		VAR t: INTEGER; a0: Vec; k: F.GInt;
	BEGIN
		IF F.check THEN F.Requires(InRange(i, LEN(a)) & InRange(j, LEN(a))); a0 := a; k := F.AnyInt() END;
		t := a[i]; a[i] := a[j]; a[j] := t;
		IF F.check THEN
			F.Ensures((a[i] = a0[j]) & (a[j] = a0[i]));
			F.Ensures(F.Implies(InRange(k, LEN(a)) & (k # i) & (k # j), a[k] = a0[k]))
		END
	END Swap;

	(* рекурсивная функция в постусловии; цикл сверху вниз: шаг — одно раскрытие Sum *)
	PROCEDURE Total* (IN a: ARRAY OF INTEGER; n: INTEGER): INTEGER;
		VAR i, s: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((0 <= n) & (n <= LEN(a))) END;
		i := n; s := 0;
		WHILE i > 0 DO
			IF F.check THEN F.Invariant((0 <= i) & (i <= n) & (s = Sum(a, i, n))); F.Decreases(i) END;
			DEC(i); s := s + a[i]
		END;
		IF F.check THEN F.Ensures(F.ResultInt() = Sum(a, 0, n)) END;
		RETURN s
	END Total;

	(* контракт о закрытом состоянии: в заглушку не переносится (вызов — без контракта) *)
	PROCEDURE Bump*;
	BEGIN
		IF F.check THEN F.Requires(calls < max) END;
		INC(calls);
		IF F.check THEN F.Ensures(calls <= max) END
	END Bump;

	(* рамка: Formal.Modifies проверяется против вычисленной рамки тела и переносится в заглушку — клиент
		хавочит только hits, а не все свои глобальные и кучу, как у импортной без контракта *)
	PROCEDURE Hit*;
	BEGIN
		IF F.check THEN F.Modifies("hits") END;
		INC(hits)
	END Hit;

END FormalLib.
