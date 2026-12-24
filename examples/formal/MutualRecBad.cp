MODULE FormalMutualRecBad;
(* Сломанный близнец MutualRec (TASK.md 13.9): мера не убывает или уходит ниже нуля — FAIL. *)

	IMPORT Formal;

	CONST N = 64;

	VAR s: ARRAY N OF CHAR;

	PROCEDURE^ IsOdd* (n: INTEGER): BOOLEAN;

	(* IsOdd зовёт IsEven с тем же n: мера не убывает *)
	PROCEDURE IsEven* (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Requires(n >= 0); Formal.Decreases(n) END;
		IF n = 0 THEN RETURN TRUE ELSE RETURN IsOdd(n - 1) END
	END IsEven;

	PROCEDURE IsOdd* (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Requires(n >= 0); Formal.Decreases(n) END;
		IF n = 0 THEN RETURN FALSE ELSE RETURN IsEven(n) END
	END IsOdd;

	(* нет случая n = 0: мера уходит ниже нуля (и рекурсия бесконечна) *)
	PROCEDURE Down* (n: INTEGER): INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Decreases(n) END;
		RETURN Down(n - 1)
	END Down;

	(* разбор: Factor зовёт Expr, не продвинув позицию после "(" — лексикографическая мера не убывает *)
	PROCEDURE^ Expr (p: INTEGER): INTEGER;

	PROCEDURE Factor (p: INTEGER): INTEGER;
	BEGIN
		IF Formal.check THEN
			Formal.Requires((0 <= p) & (p <= N));
			Formal.Ensures((Formal.ResultInt() >= p) & (Formal.ResultInt() <= N));
			Formal.Decreases(N - p); Formal.Decreases(0)
		END;
		IF (p < N) & (s[p] = "(") THEN RETURN Expr(p)
		ELSIF p < N THEN RETURN p + 1
		ELSE RETURN p
		END
	END Factor;

	PROCEDURE Expr (p: INTEGER): INTEGER;
		VAR q: INTEGER;
	BEGIN
		IF Formal.check THEN
			Formal.Requires((0 <= p) & (p <= N));
			Formal.Ensures((Formal.ResultInt() >= p) & (Formal.ResultInt() <= N));
			Formal.Decreases(N - p); Formal.Decreases(1)
		END;
		q := Factor(p);
		IF (q < N) & (s[q] = "+") THEN RETURN Expr(q + 1) ELSE RETURN q END
	END Expr;

END FormalMutualRecBad.
