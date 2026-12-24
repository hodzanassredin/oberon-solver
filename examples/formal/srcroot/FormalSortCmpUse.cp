MODULE FormalSortCmpUse;
(* Клиент FormalSortCmp через заглушку (bin/obv verify FormalSortCmpUse.cp --src-root examples/formal/srcroot):
	контракт процедурного типа Greater переносится stubgen-ом в заглушку как аннотации requires/ensures перед типом.
	Gt уточняет контракт типа — PROVED; Lt упорядочивает наоборот, Raw без контракта — FAIL в точке передачи. *)

	IMPORT F := Formal, S := FormalSortCmp;

	PROCEDURE Gt (x, y: INTEGER): BOOLEAN;
	BEGIN
		IF F.check THEN F.Ensures(F.ResultBool() = (x > y)) END;
		RETURN x > y
	END Gt;

	PROCEDURE Lt (x, y: INTEGER): BOOLEAN;
	BEGIN
		IF F.check THEN F.Ensures(F.ResultBool() = (x < y)) END;
		RETURN x < y
	END Lt;

	PROCEDURE Raw (x, y: INTEGER): BOOLEAN;
	BEGIN
		RETURN x # y
	END Raw;

	PROCEDURE SortAsc* (VAR a: S.Vec; n: INTEGER);
		VAR k: F.GInt;
	BEGIN
		IF F.check THEN F.Requires((0 <= n) & (n <= LEN(a))); k := F.AnyInt() END;
		S.Sort(a, n, Gt);
		IF F.check THEN F.Ensures(F.Implies((0 <= k) & (k < n - 1), a[k] <= a[k + 1])) END
	END SortAsc;

	PROCEDURE Pick* (x, y: INTEGER): INTEGER;
		VAR g: S.Greater;
	BEGIN
		g := Gt;
		IF g(x, y) THEN RETURN x ELSE RETURN y END
	END Pick;

	PROCEDURE SortDesc* (VAR a: S.Vec; n: INTEGER);
	BEGIN
		IF F.check THEN F.Requires((0 <= n) & (n <= LEN(a))) END;
		S.Sort(a, n, Lt)
	END SortDesc;

	PROCEDURE SortRaw* (VAR a: S.Vec; n: INTEGER);
	BEGIN
		IF F.check THEN F.Requires((0 <= n) & (n <= LEN(a))) END;
		S.Sort(a, n, Raw)
	END SortRaw;

END FormalSortCmpUse.
