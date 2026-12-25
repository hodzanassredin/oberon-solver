MODULE LayClient;
(* Клиент HookPlain: разыменует P.hook без проверок — инвариант из заглушки, которую stubgen собрал по слою. *)

	IMPORT P := HookPlain;

	PROCEDURE Run* (k: INTEGER): INTEGER;
	BEGIN
		RETURN P.hook.Do(k)
	END Run;

	PROCEDURE Again* (k: INTEGER): INTEGER;
		VAR a: INTEGER;
	BEGIN
		a := P.hook.Do(k); P.Set(P.hook); RETURN P.hook.Do(a)
	END Again;

	PROCEDURE Bad*;
	BEGIN
		P.Set(NIL)
	END Bad;

END LayClient.
