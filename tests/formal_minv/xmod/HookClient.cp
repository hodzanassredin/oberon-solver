MODULE HookClient;
(* Клиент: разыменует L.hook и T.hook без своих проверок — инварианты из заглушек «exported invariant»;
	T — на доверии (попадает в список trusted). *)

	IMPORT L := HookLib, T := HookTrust;

	VAR last: INTEGER;

	PROCEDURE Run* (k: INTEGER): INTEGER;
	BEGIN
		last := L.hook.Do(k); RETURN last
	END Run;

	PROCEDURE RunT* (k: INTEGER): INTEGER;
	BEGIN
		RETURN T.hook.Do(k)
	END RunT;

	PROCEDURE Again* (k: INTEGER): INTEGER;
		VAR a: INTEGER;
	BEGIN
		a := L.hook.Do(k); L.Set(L.hook); RETURN L.hook.Do(a)
	END Again;

BEGIN
	last := L.hook.Do(0); last := T.hook.Do(last)
END HookClient.
