MODULE TriUseBad;
(* сломанный клиент: гипотеза экземпляра не выполнена (k = 5 > 3) — заключение леммы не следует, ASSERT — FAIL;
	лишнее обещание — FAIL *)
	IMPORT F := Formal, L := TriLib;

	PROCEDURE Five* (): INTEGER;
		VAR a: INTEGER;
	BEGIN
		a := L.Sum(5);
		IF F.check THEN L.TriClosed(5) END;
		ASSERT(a = 16);
		RETURN a
	END Five;
END TriUseBad.
