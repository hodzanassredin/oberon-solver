MODULE RecUse;
(* клиент RecLib: постусловие Next — через взаимно рекурсивные функции заглушки *)
	IMPORT L := RecLib;
	PROCEDURE Use*;
		VAR k: INTEGER;
	BEGIN
		k := L.Next(2);
		ASSERT(k = 3)
	END Use;
END RecUse.
