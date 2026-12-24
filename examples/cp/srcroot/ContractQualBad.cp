MODULE ContractQualBad;
(* Клиент ContractQual нарушает предусловие Pos (x > B.lim, B.lim = 0). *)

	IMPORT Q := ContractQual;

	PROCEDURE Use*;
		VAR y: INTEGER;
	BEGIN
		y := Q.Pos(0)
	END Use;

END ContractQualBad.
