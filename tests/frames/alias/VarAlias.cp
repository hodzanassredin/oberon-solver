MODULE VarAlias;
(* VAR-VAR алиасинг обязательством (TASK.md 18): два VAR-аргумента с общим корнем — «VAR arguments #i and #j of P are
	distinct»: A2 (i # j), A3 (разные поля), A4 (p # q) доказаны; B1 (g, g), B2 (i = j возможно), B3 (p = q возможно) — FAIL;
	A1 — разные переменные, обязательства нет *)
	TYPE R = POINTER TO RECORD x, y: INTEGER END;
	VAR a: ARRAY 10 OF INTEGER; g, h: INTEGER;
	PROCEDURE Swap (VAR u, w: INTEGER);
		VAR t: INTEGER;
	BEGIN t := u; u := w; w := t
	END Swap;
	PROCEDURE A1*; BEGIN Swap(g, h) END A1;
	PROCEDURE A2* (i, j: INTEGER); BEGIN IF (i >= 0) & (i < 10) & (j >= 0) & (j < 10) & (i # j) THEN Swap(a[i], a[j]) END END A2;
	PROCEDURE A3* (p, q: R); BEGIN IF (p # NIL) & (q # NIL) THEN Swap(p.x, q.y) END END A3;
	PROCEDURE A4* (p, q: R); BEGIN IF (p # NIL) & (q # NIL) & (p # q) THEN Swap(p.x, q.x) END END A4;
	PROCEDURE B1*; BEGIN Swap(g, g) END B1;
	PROCEDURE B2* (i, j: INTEGER); BEGIN IF (i >= 0) & (i < 10) & (j >= 0) & (j < 10) THEN Swap(a[i], a[j]) END END B2;
	PROCEDURE B3* (p, q: R); BEGIN IF (p # NIL) & (q # NIL) THEN Swap(p.x, q.x) END END B3;
END VarAlias.
