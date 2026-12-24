MODULE ContractQualUse;
(* Клиент ContractQual: все процедуры заглушки на месте; предусловия с B.lim и IS B.T доказываются. *)

	IMPORT Q := ContractQual, B := ContractBase;

	PROCEDURE Use* (p: ANYPTR);
		VAR y: INTEGER;
	BEGIN
		y := Q.Above(0);
		y := Q.Pos(y);
		IF p IS B.T THEN Q.Kind(p) END
	END Use;

END ContractQualUse.
