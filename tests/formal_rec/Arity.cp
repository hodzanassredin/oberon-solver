MODULE RecArity;
(* меры разной длины на одном цикле: ошибка *)
	IMPORT Formal;
	PROCEDURE^ B (n: INTEGER);
	PROCEDURE A* (n: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Decreases(n); Formal.Decreases(1) END;
		IF n > 0 THEN B(n - 1) END
	END A;
	PROCEDURE B (n: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Decreases(n) END;
		IF n > 0 THEN A(n - 1) END
	END B;
END RecArity.
