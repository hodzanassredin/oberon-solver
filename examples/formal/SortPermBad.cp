MODULE FormalSortPermBad;
(* Сломанный двойник SortPerm.cp: при обмене во второй элемент пишется не сохранённое t, а a[j] (элемент
	дублируется, другой теряется). Упорядоченность по-прежнему доказывается, перестановка — нет: сохранение
	инварианта Count во внутреннем цикле — FAIL (TASK.md 13.8: развёртка Count до глубины 4 и точная перепроверка).
	SortWrongOrder — правильный обмен, но условие внутреннего цикла перевёрнуто (сортировка по убыванию):
	перестановка доказывается, инварианты упорядоченности — FAIL. *)

	IMPORT Formal;

	CONST N* = 100;

	TYPE Vec* = ARRAY N OF INTEGER;

	(* 1, если c, иначе 0 *)
	PROCEDURE Ind (c: BOOLEAN): INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Pure END;
		IF c THEN RETURN 1 ELSE RETURN 0 END
	END Ind;

	(* Count(a, v, i, n) — число вхождений v в a[i..n-1] *)
	PROCEDURE Count (IN a: ARRAY OF INTEGER; v, i, n: INTEGER): INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Pure; Formal.Decreases(n - i) END;
		IF (i < 0) OR (i >= n) OR (n > LEN(a)) THEN RETURN 0
		ELSIF a[i] = v THEN RETURN 1 + Count(a, v, i + 1, n)
		ELSE RETURN Count(a, v, i + 1, n)
		END
	END Count;

	(* b отличается от a только в элементе p: Count меняется на одно вхождение *)
	PROCEDURE CountUpd (IN a, b: ARRAY OF INTEGER; p, v, s, n: INTEGER);
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			Formal.Lemma;
			k := Formal.AnyInt();
			Formal.Requires((LEN(a) = LEN(b)) & (0 <= s) & (s <= p) & (p < n) & (n <= LEN(a)));
			Formal.Requires(Formal.Implies((0 <= k) & (k < LEN(a)) & (k # p), b[k] = a[k]));
			Formal.Ensures(Count(b, v, s, n) = Count(a, v, s, n) - Ind(a[p] = v) + Ind(b[p] = v));
			Formal.Lean("intro a a_len b b_len p v s n hl h; have hab : a_len = b_len := h.1.1.1.1.1; have hs : 0 <= s := h.1.1.1.1.2; have hsp : s <= p := h.1.1.1.2");
			Formal.Lean("; have hk := h.2");
			Formal.Lean("; have key : forall t, 0 <= t -> Count b b_len v t n = Count a a_len v t n - (if t <= p /\ a p = v then 1 else 0) + (if t <= p /\ b p = v then 1 else 0) := by { intro t");
			Formal.Lean("; fun_induction Count a a_len v t n with | case1 x hc => { intro ht; rw [Count]; rw [hab] at hc; rw [dite_eq_left_of_eq_true (eq_true hc)]");
			Formal.Lean("; split <;> split <;> omega } | case2 x hc hx ih => { intro ht; have ih' := ih (by omega); rw [Count]");
			Formal.Lean("; rw [dite_eq_right_of_eq_false (eq_false (by rw [<- hab]; exact hc))]; rw [ih']; by_cases hxp : x = p; { subst hxp");
			Formal.Lean("; by_cases hb : b x = v <;> simp_all <;> omega }; { have hbx : b x = a x := hk x trivial (And.intro (And.intro (by omega) (by omega)) hxp); rw [hbx]");
			Formal.Lean("; by_cases h1 : x <= p <;> by_cases h2 : x + 1 <= p <;> simp_all <;> omega } } | case3 x hc hx ih => { intro ht; have ih' := ih (by omega); rw [Count]");
			Formal.Lean("; rw [dite_eq_right_of_eq_false (eq_false (by rw [<- hab]; exact hc))]; rw [ih']; by_cases hxp : x = p; { subst hxp");
			Formal.Lean("; by_cases hb : b x = v <;> simp_all <;> omega }; { have hbx : b x = a x := hk x trivial (And.intro (And.intro (by omega) (by omega)) hxp); rw [hbx]");
			Formal.Lean("; by_cases h1 : x <= p <;> by_cases h2 : x + 1 <= p <;> simp_all <;> omega } } }; have := key s hs; simp [hsp] at this; rw [this]");
			Formal.Lean("; try (split <;> split <;> omega)")
		END
	END CountUpd;

	PROCEDURE Sort* (VAR a: Vec; n: INTEGER);
		VAR i, j, t: INTEGER; a0, a1: Vec; k, v: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			Formal.Requires((0 <= n) & (n <= N));
			k := Formal.AnyInt(); v := Formal.AnyInt();
			a0 := a	(* снимок входа: в Ensures — old(a) *)
		END;
		i := 1;
		WHILE i < n DO
			IF Formal.check THEN
				Formal.Invariant((1 <= i) & ((i <= n) OR (n <= 1)));
				Formal.Invariant(Formal.Implies((0 <= k) & (k < i - 1), a[k] <= a[k + 1]));
				Formal.Invariant(Count(a, v, 0, n) = Count(a0, v, 0, n));
				Formal.Decreases(n - i)
			END;
			j := i;
			WHILE (j > 0) & (a[j - 1] > a[j]) DO
				IF Formal.check THEN
					Formal.Invariant((0 <= j) & (j <= i) & (i < n));
					Formal.Invariant(Formal.Implies((0 <= k) & (k < i) & (k # j - 1), a[k] <= a[k + 1]));
					Formal.Invariant(Formal.Implies((0 < j) & (j < i), a[j - 1] <= a[j + 1]));
					Formal.Invariant(Count(a, v, 0, n) = Count(a0, v, 0, n));
					Formal.Decreases(j);
					a1 := a
				END;
				t := a[j]; a[j] := a[j - 1];
				IF Formal.check THEN CountUpd(a1, a, j, v, 0, n); a1 := a END;
				a[j - 1] := a[j];
				IF Formal.check THEN CountUpd(a1, a, j - 1, v, 0, n) END;
				DEC(j)
			END;
			INC(i)
		END;
		IF Formal.check THEN	(* постусловия; в конце тела — чтобы и проверка во время выполнения была осмысленной *)
			Formal.Ensures(Formal.Implies((0 <= k) & (k < n - 1), a[k] <= a[k + 1]));
			Formal.Ensures(Count(a, v, 0, n) = Count(a0, v, 0, n))
		END
	END Sort;

	PROCEDURE SortWrongOrder* (VAR a: Vec; n: INTEGER);
		VAR i, j, t: INTEGER; a0, a1: Vec; k, v: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			Formal.Requires((0 <= n) & (n <= N));
			k := Formal.AnyInt(); v := Formal.AnyInt();
			a0 := a	(* снимок входа: в Ensures — old(a) *)
		END;
		i := 1;
		WHILE i < n DO
			IF Formal.check THEN
				Formal.Invariant((1 <= i) & ((i <= n) OR (n <= 1)));
				Formal.Invariant(Formal.Implies((0 <= k) & (k < i - 1), a[k] <= a[k + 1]));
				Formal.Invariant(Count(a, v, 0, n) = Count(a0, v, 0, n));
				Formal.Decreases(n - i)
			END;
			j := i;
			WHILE (j > 0) & (a[j - 1] < a[j]) DO
				IF Formal.check THEN
					Formal.Invariant((0 <= j) & (j <= i) & (i < n));
					Formal.Invariant(Formal.Implies((0 <= k) & (k < i) & (k # j - 1), a[k] <= a[k + 1]));
					Formal.Invariant(Formal.Implies((0 < j) & (j < i), a[j - 1] <= a[j + 1]));
					Formal.Invariant(Count(a, v, 0, n) = Count(a0, v, 0, n));
					Formal.Decreases(j);
					a1 := a
				END;
				t := a[j]; a[j] := a[j - 1];
				IF Formal.check THEN CountUpd(a1, a, j, v, 0, n); a1 := a END;
				a[j - 1] := t;
				IF Formal.check THEN CountUpd(a1, a, j - 1, v, 0, n) END;
				DEC(j)
			END;
			INC(i)
		END;
		IF Formal.check THEN	(* постусловия; в конце тела — чтобы и проверка во время выполнения была осмысленной *)
			Formal.Ensures(Formal.Implies((0 <= k) & (k < n - 1), a[k] <= a[k + 1]));
			Formal.Ensures(Count(a, v, 0, n) = Count(a0, v, 0, n))
		END
	END SortWrongOrder;

END FormalSortPermBad.
