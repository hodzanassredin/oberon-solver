MODULE ContractUseBad;
(* Нарушение предусловия ContractLib.Div (ASSERT(b > 0, 20)): c может быть 0 — FAIL у вызывающего. *)

	IMPORT L := ContractLib;

	PROCEDURE Use*;
		VAR c, q: INTEGER;
	BEGIN
		c := L.Clamp(500);
		q := L.Div(10, c)
	END Use;

END ContractUseBad.
