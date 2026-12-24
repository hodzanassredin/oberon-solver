MODULE RecOneSided;
(* цикл A <-> B, мера только у A: ошибка (обе процедуры цикла должны иметь меру) *)
	IMPORT Formal;
	PROCEDURE^ B (n: INTEGER);
	PROCEDURE A* (n: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Decreases(n) END;
		IF n > 0 THEN B(n - 1) END
	END A;
	PROCEDURE B (n: INTEGER);
	BEGIN
		IF n > 0 THEN A(n - 1) END
	END B;
END RecOneSided.
