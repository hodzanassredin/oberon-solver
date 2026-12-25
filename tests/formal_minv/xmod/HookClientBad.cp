MODULE HookClientBad;
(* Клиент, который нарушает предусловие Set (NIL) — FAIL; инвариант не даёт ничего про свои переменные. *)

	IMPORT L := HookLib;

	VAR mine: L.Hook;

	PROCEDURE Reset*;
	BEGIN
		L.Set(NIL)
	END Reset;

	PROCEDURE Mine* (k: INTEGER): INTEGER;
	BEGIN
		RETURN mine.Do(k)
	END Mine;

END HookClientBad.
