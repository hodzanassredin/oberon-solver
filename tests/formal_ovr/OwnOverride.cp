MODULE OvrOwnOverride;
(* поведенческая подтипизация переопределений методов своего модуля (TASK.md, открытая задача 5; formal-module.md,
	раздел 11): спецификация T.Get — собственный контракт расширяемого метода (T_Get_Contract). U.Get ослабляет
	предусловие и усиливает постусловие и сам расширяемый: V.Get доказывает подтипизацию против U_Get_Contract
	(ближайшая спецификация выше), а не T. W.Get без своего контракта наследует контракт T.Get: тело проверяется
	против него, вызов по имени — по нему же. Всё доказано. *)
	IMPORT F := Formal;
	TYPE
		T* = POINTER TO EXTENSIBLE RECORD n*: INTEGER END;
		U* = POINTER TO EXTENSIBLE RECORD (T) END;
		V* = POINTER TO RECORD (U) END;
		W* = POINTER TO RECORD (T) END;

	PROCEDURE (t: T) Get* (k: INTEGER): INTEGER, NEW, EXTENSIBLE;
	BEGIN
		IF F.check THEN F.Requires(k >= 0); F.Ensures(F.ResultInt() >= k) END;
		RETURN k
	END Get;

	PROCEDURE (u: U) Get* (k: INTEGER): INTEGER, EXTENSIBLE;
	BEGIN
		IF F.check THEN F.Requires(k >= -5); F.Ensures(F.ResultInt() = k + 1) END;
		RETURN k + 1
	END Get;

	PROCEDURE (v: V) Get* (k: INTEGER): INTEGER;
	BEGIN
		IF F.check THEN F.Requires(k >= -10); F.Ensures(F.ResultInt() = k + 1) END;
		RETURN k + 1
	END Get;

	PROCEDURE (w: W) Get* (k: INTEGER): INTEGER;
	BEGIN
		RETURN k + w.n * 0
	END Get;

	PROCEDURE Use* (w: W; t: T): INTEGER;
		VAR a, b: INTEGER;
	BEGIN
		ASSERT((w # NIL) & (t # NIL), 20);
		a := w.Get(3); b := t.Get(4);
		IF F.check THEN F.Ensures(F.ResultInt() >= 7) END;
		RETURN a + b
	END Use;
END OvrOwnOverride.
