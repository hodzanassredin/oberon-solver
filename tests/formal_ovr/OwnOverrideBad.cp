MODULE OvrOwnOverrideBad;
(* сломанный близнец OwnOverride: U.Get усиливает предусловие (FAIL «precondition #1 of U_Get follows from the
	contract of T_Get_Contract»), V.Get ослабляет постусловие U.Get (FAIL «postcondition #1 of U_Get_Contract
	follows ...»), W.Get без своего контракта нарушает унаследованное постусловие T.Get (FAIL «postcondition #1»),
	вызов W.Get с отрицательным k — FAIL унаследованного предусловия *)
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
		IF F.check THEN F.Requires(k >= 10); F.Ensures(F.ResultInt() = k + 1) END;
		RETURN k + 1
	END Get;

	PROCEDURE (v: V) Get* (k: INTEGER): INTEGER;
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() >= k) END;
		RETURN k
	END Get;

	PROCEDURE (w: W) Get* (k: INTEGER): INTEGER;
	BEGIN
		RETURN k - 1
	END Get;

	PROCEDURE Use* (w: W): INTEGER;
	BEGIN
		ASSERT(w # NIL, 20);
		RETURN w.Get(-1)
	END Use;
END OvrOwnOverrideBad.
