MODULE ContractPrivBad;
(* Клиент ContractPriv: перенесённое предусловие n > 0 нарушено — FAIL (остальные предложения действуют). *)

	IMPORT P := ContractPriv;

	PROCEDURE Use* (f: P.Frame);
	BEGIN
		IF f # NIL THEN P.Open(f, 0) END
	END Use;

END ContractPrivBad.
