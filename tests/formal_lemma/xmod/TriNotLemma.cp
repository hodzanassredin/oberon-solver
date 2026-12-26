MODULE TriNotLemma;
(* L.Sum — не лемма заглушки: вызов в IF Formal.check — ошибка Formal (код 2) *)
	IMPORT F := Formal, L := TriLib;

	PROCEDURE P* (k: INTEGER);
	BEGIN
		IF F.check THEN L.Sum(k) END
	END P;
END TriNotLemma.
