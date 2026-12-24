MODULE RecPureMutual;
(* взаимная рекурсия функций спецификаций Formal.Pure: определения стали бы аксиомами — отказ *)
	IMPORT Formal;
	PROCEDURE^ Odd (n: INTEGER): BOOLEAN;
	PROCEDURE Even (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Pure; Formal.Decreases(n) END;
		IF n <= 0 THEN RETURN TRUE ELSE RETURN Odd(n - 1) END
	END Even;
	PROCEDURE Odd (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Pure; Formal.Decreases(n) END;
		IF n <= 0 THEN RETURN FALSE ELSE RETURN Even(n - 1) END
	END Odd;
	PROCEDURE P* (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Ensures(Formal.ResultBool() = Even(n)) END;
		RETURN TRUE
	END P;
END RecPureMutual.
