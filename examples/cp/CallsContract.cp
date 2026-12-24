MODULE CallsContract;
(* Слой «calls: contract» (ADR 0012 п. 57): вызов в --safety — по контракту вызываемой, а не встраиванием.
	Use доказывается из постусловия Get; тело Get проверяется отдельно (BadGet нарушает своё постусловие). *)
	VAR g: INTEGER;

	PROCEDURE Get (x: INTEGER; OUT y: INTEGER);
	BEGIN
		g := x; y := 16
	END Get;

	PROCEDURE BadGet (x: INTEGER; OUT y: INTEGER);
	BEGIN
		y := x
	END BadGet;

	PROCEDURE Use (x: INTEGER);
		VAR y: INTEGER;
	BEGIN
		Get(x, y); ASSERT(y MOD 16 = 0, 60);
		BadGet(x, y); ASSERT(y MOD 16 = 0, 61);	(* из контракта BadGet, хотя тело его не выполняет *)
		ASSERT(g = x, 62)	(* g изменён Get: по контракту неизвестен — не доказывается *)
	END Use;

END CallsContract.
