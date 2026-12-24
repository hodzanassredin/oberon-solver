MODULE ContractQualUse;
(* Клиент ContractQual: все процедуры заглушки на месте; предусловия с B.lim доказываются. *)

	IMPORT Q := ContractQual;

	PROCEDURE Use* (p: ANYPTR);
		VAR y: INTEGER;
	BEGIN
		y := Q.Above(0);
		y := Q.Pos(y);
		Q.Kind(p)
	END Use;

END ContractQualUse.
