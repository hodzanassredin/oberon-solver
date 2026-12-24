MODULE ContractTypedUse;
(* Клиент ContractTyped: Typed есть в заглушке; первое предложение опущено (заметка), второе (x > B.lim) нарушено. *)

	IMPORT T := ContractTyped;

	PROCEDURE Use* (p: ANYPTR);
	BEGIN
		T.Typed(p, 1);
		T.Typed(p, 0)
	END Use;

END ContractTypedUse.
