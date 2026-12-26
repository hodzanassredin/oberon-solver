MODULE RecPureMutual;
(* взаимная рекурсия функций спецификаций Formal.Pure с мерами (TASK.md 13.9, открытая задача 4): цикл Even/Odd —
	одна define-funs-rec; у каждого вызова внутри цикла — «мера неотрицательна» и «мера вызываемой на аргументах
	меньше меры вызывающей» (Odd(n) зовёт Even(n) на том же n: меры 2n+2 > 2n+1). Всё доказано. *)
	IMPORT Formal;
	PROCEDURE^ Odd (n: INTEGER): BOOLEAN;
	PROCEDURE Even (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Pure; Formal.Decreases(2 * n + 1) END;
		IF n <= 0 THEN RETURN TRUE ELSE RETURN Odd(n - 1) END
	END Even;
	PROCEDURE Odd (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Pure; Formal.Decreases(2 * n + 2) END;
		IF n <= 0 THEN RETURN FALSE ELSE RETURN ~Even(n) END
	END Odd;
	PROCEDURE P* (n: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN
			Formal.Requires(n >= 1);
			Formal.Ensures(Even(n + 1) = Odd(n));
			Formal.Ensures(Even(4) & ~Odd(4) & Odd(3))
		END;
		RETURN TRUE
	END P;
END RecPureMutual.
