MODULE ContractIsUse;
(* Клиент ContractIs: все предусловия с IS доказаны. *)

	IMPORT C := ContractIs, B := ContractBase;

	PROCEDURE Use*;
		VAR l: C.Leaf; t: B.T; n: C.Node;
	BEGIN
		NEW(l); C.Own(l);
		NEW(n); C.NotOwn(n);
		NEW(t); C.Imp(t);
		C.NotImp(l)
	END Use;

	PROCEDURE Guarded* (p: ANYPTR; n: C.Node);
	BEGIN
		IF p IS B.T THEN C.Imp(p) ELSE C.NotImp(p) END;
		IF n IS C.Leaf THEN C.Own(n) END
	END Guarded;

END ContractIsUse.
