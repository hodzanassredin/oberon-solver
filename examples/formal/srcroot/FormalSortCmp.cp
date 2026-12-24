MODULE FormalSortCmp;
(* Контракт процедурного типа (docs/discussion/formal-module.md, раздел 11): сортировка вставками с
	процедурой сравнения. Контракт типа Greater — процедура-контракт Greater_Contract с Formal.Contract.
	Вызов gt(x, y) проверяется по контракту типа (предусловие — обязательство, постусловие — допущение,
	рамка — всё, что может изменить чужая процедура); передача процедуры как значения типа Greater
	доказывает подтипизацию: предусловие типа влечёт предусловие процедуры, её постусловие — постусловие типа. *)

	IMPORT F := Formal;

	CONST N* = 100;

	TYPE
		Vec* = ARRAY N OF INTEGER;
		Greater* = PROCEDURE (x, y: INTEGER): BOOLEAN;

	PROCEDURE Greater_Contract (x, y: INTEGER): BOOLEAN;
	(* «x и y стоят не по порядку» — ровно x > y *)
	BEGIN
		IF F.check THEN F.Contract; F.Ensures(F.ResultBool() = (x > y)) END;
		RETURN FALSE
	END Greater_Contract;

	PROCEDURE Sort* (VAR a: Vec; n: INTEGER; gt: Greater);
		VAR i, j, t, go: INTEGER; k: F.GInt;
	BEGIN
		ASSERT(gt # NIL, 20);
		IF F.check THEN F.Requires((0 <= n) & (n <= N)); k := F.AnyInt() END;
		i := 1;
		WHILE i < n DO
			IF F.check THEN
				F.Invariant((1 <= i) & ((i <= n) OR (n <= 1)));
				F.Invariant(F.Implies((0 <= k) & (k < i - 1), a[k] <= a[k + 1]));
				F.Decreases(n - i)
			END;
			j := i; go := 1;
			WHILE (j > 0) & (go = 1) DO
				IF F.check THEN
					F.Invariant((0 <= j) & (j <= i) & (i < n));
					F.Invariant(F.Implies((0 <= k) & (k < i) & (k # j - 1), a[k] <= a[k + 1]));
					F.Invariant(F.Implies((0 < j) & (j < i), a[j - 1] <= a[j + 1]));
					F.Invariant((go = 0) OR (go = 1));
					F.Invariant(F.Implies((go = 0) & (0 < j), a[j - 1] <= a[j]));
					F.Decreases(j + go)
				END;
				IF gt(a[j - 1], a[j]) THEN
					t := a[j]; a[j] := a[j - 1]; a[j - 1] := t; DEC(j)
				ELSE go := 0
				END
			END;
			INC(i)
		END;
		IF F.check THEN F.Ensures(F.Implies((0 <= k) & (k < n - 1), a[k] <= a[k + 1])) END
	END Sort;

END FormalSortCmp.
