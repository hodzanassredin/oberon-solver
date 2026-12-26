MODULE SmRefNoModule;
(* Formal.RefinesStep/RefinesIf/RefinesPremise без Formal.RefinesModule в политике модуля — ошибка описания (код 2) *)

	IMPORT F := Formal;

	VAR x-: INTEGER;

	PROCEDURE Inc* (d: INTEGER);
	BEGIN
		IF F.check THEN F.RefinesIf(d > 0); F.RefinesStep("Add", d) END;
		x := x + d
	END Inc;

BEGIN
	x := 0
END SmRefNoModule.
