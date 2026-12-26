MODULE RecLib;
(* взаимно рекурсивные функции Formal.Pure в заглушке (TASK.md 13.9, открытая задача 4): stubgen переносит цикл Even/Odd
	с мерами под именами RecLib_*; клиент берёт define-funs-rec на веру (меры проверяет сам RecLib) *)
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
	PROCEDURE Next* (n: INTEGER): INTEGER;
	BEGIN
		IF Formal.check THEN
			Formal.Requires(n >= 0);
			Formal.Ensures((Formal.ResultInt() = n + 1) & (Even(Formal.ResultInt()) = Odd(n)))
		END;
		RETURN n + 1
	END Next;
END RecLib.
