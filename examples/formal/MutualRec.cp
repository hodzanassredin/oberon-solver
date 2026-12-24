MODULE FormalMutualRec;
(* Завершаемость взаимной рекурсии процедур (TASK.md 13.9): Formal.Decreases на верхнем уровне тела —
	мера процедуры; несколько Decreases — лексикографический кортеж. Каждый вызов внутри цикла графа
	вызовов даёт обязательства «мера неотрицательна» и «мера убывает» (мера вызываемой на аргументах
	против меры вызывающей на входе). Все обязательства доказываются:
	bin/obv verify examples/formal/MutualRec.cp *)

	IMPORT Formal;

	CONST N = 64;

	VAR s: ARRAY N OF CHAR;

	PROCEDURE^ IsOdd* (n: INTEGER): BOOLEAN;

	(* чётность взаимной рекурсией: мера — n *)
	PROCEDURE IsEven* (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Requires(n >= 0); Formal.Decreases(n) END;
		IF n = 0 THEN RETURN TRUE ELSE RETURN IsOdd(n - 1) END
	END IsEven;

	PROCEDURE IsOdd* (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Requires(n >= 0); Formal.Decreases(n) END;
		IF n = 0 THEN RETURN FALSE ELSE RETURN IsEven(n - 1) END
	END IsOdd;

	(* разбор рекурсивным спуском: Expr = Term {"+" Term}, Term = Factor {"*" Factor},
		Factor = "(" Expr ")" | символ. Мера — (N - p, ранг): Expr -> Term -> Factor на той же позиции
		уменьшают ранг, Factor -> Expr — после "(", позиция растёт. Результат — позиция после разобранного. *)
	PROCEDURE^ Expr (p: INTEGER): INTEGER;

	PROCEDURE Factor (p: INTEGER): INTEGER;
		VAR q: INTEGER;
	BEGIN
		IF Formal.check THEN
			Formal.Requires((0 <= p) & (p <= N));
			Formal.Ensures((Formal.ResultInt() >= p) & (Formal.ResultInt() <= N));
			Formal.Decreases(N - p); Formal.Decreases(0)
		END;
		IF (p < N) & (s[p] = "(") THEN
			q := Expr(p + 1);
			IF (q < N) & (s[q] = ")") THEN RETURN q + 1 ELSE RETURN q END
		ELSIF p < N THEN RETURN p + 1
		ELSE RETURN p
		END
	END Factor;

	PROCEDURE Term (p: INTEGER): INTEGER;
		VAR q: INTEGER;
	BEGIN
		IF Formal.check THEN
			Formal.Requires((0 <= p) & (p <= N));
			Formal.Ensures((Formal.ResultInt() >= p) & (Formal.ResultInt() <= N));
			Formal.Decreases(N - p); Formal.Decreases(1)
		END;
		q := Factor(p);
		IF (q < N) & (s[q] = "*") THEN RETURN Term(q + 1) ELSE RETURN q END
	END Term;

	PROCEDURE Expr (p: INTEGER): INTEGER;
		VAR q: INTEGER;
	BEGIN
		IF Formal.check THEN
			Formal.Requires((0 <= p) & (p <= N));
			Formal.Ensures((Formal.ResultInt() >= p) & (Formal.ResultInt() <= N));
			Formal.Decreases(N - p); Formal.Decreases(2)
		END;
		q := Term(p);
		IF (q < N) & (s[q] = "+") THEN RETURN Expr(q + 1) ELSE RETURN q END
	END Expr;

	PROCEDURE Parse* (): INTEGER;
	BEGIN
		RETURN Expr(0)
	END Parse;

END FormalMutualRec.
