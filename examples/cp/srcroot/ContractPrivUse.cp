MODULE ContractPrivUse;
(* Клиент ContractPriv: процедуры не пропускаются; переносимые предусловия (n > 0) доказываются. *)

	IMPORT P := ContractPriv;

	PROCEDURE Use* (f: P.Frame): INTEGER;
	BEGIN
		IF f # NIL THEN P.Open(f, 1); IF P.Get(f) > 0 THEN RETURN P.X(f) END END;
		RETURN 0
	END Use;

END ContractPrivUse.
