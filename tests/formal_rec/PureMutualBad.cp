MODULE RecPureMutualBad;
(* сломанный близнец PureMutual: у Odd мера не больше меры Even, вызов Even(n) из Odd не уменьшает меру
	(FAIL «definition measure decreases»); P обещает лишнее (FAIL постусловия); верное постусловие Even(2) опирается
	on непроверенные определения — UNKNOWN, не PROVED *)
	IMPORT Formal;
	PROCEDURE^ Odd (n: INTEGER): BOOLEAN;
	PROCEDURE Even (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Pure; Formal.Decreases(2 * n + 1) END;
		IF n <= 0 THEN RETURN TRUE ELSE RETURN Odd(n - 1) END
	END Even;
	PROCEDURE Odd (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Pure; Formal.Decreases(2 * n) END;
		IF n <= 0 THEN RETURN FALSE ELSE RETURN ~Even(n) END
	END Odd;
	PROCEDURE P* (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Requires(n >= 1); Formal.Ensures(Even(n) = Odd(n)); Formal.Ensures(Even(2)) END;
		RETURN TRUE
	END P;
END RecPureMutualBad.
