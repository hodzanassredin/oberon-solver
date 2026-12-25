MODULE DmUse;
(* клиент DmLib: вызовы с рамкой по умолчанию "" не трогают L.other и свои глобальные (без заглушки с рамкой — FAIL). *)

	IMPORT L := DmLib;

	VAR g: INTEGER;

	PROCEDURE Keep*;
		VAR m, c, x: INTEGER;
	BEGIN
		g := 1; m := L.other; c := L.count;
		x := L.Get() + L.Twice(3);
		ASSERT((g = 1) & (L.other = m) & (L.count = c))
	END Keep;

	PROCEDURE KeepInc*;
		VAR m: INTEGER;
	BEGIN
		g := 1; m := L.other;
		L.Inc;
		ASSERT((g = 1) & (L.other = m))
	END KeepInc;

END DmUse.
