MODULE TriUse;
(* клиент TriLib (открытая задача 6): леммы заглушки — допущения (свои отчёты не дают), экземпляр L.TriClosed(k) в
	IF Formal.check — допущение формулы леммы на аргументах; Sum — по постусловию заглушки (TriLib_Tri) *)
	IMPORT F := Formal, L := TriLib;

	PROCEDURE Three* (): INTEGER;
		VAR a: INTEGER;
	BEGIN
		a := L.Sum(3);
		IF F.check THEN L.TriClosed(3) END;
		ASSERT(a = 6);
		RETURN a
	END Three;

	PROCEDURE Next* (k: INTEGER): INTEGER;
		VAR a, b: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((0 <= k) & (k < 1000)); F.Ensures(F.ResultInt() = k + 1) END;
		a := L.Sum(k); b := L.Sum(k + 1);
		IF F.check THEN L.TriStep(k) END;
		RETURN b - a
	END Next;
END TriUse.
