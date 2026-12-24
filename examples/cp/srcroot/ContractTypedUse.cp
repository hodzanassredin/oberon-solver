MODULE ContractTypedUse;
(* Клиент ContractTyped: Typed есть в заглушке; первое предложение опущено (заметка), второе (p IS B.T) не доказуемо
	без проверки типа, третье (x > B.lim) нарушено. *)

	IMPORT T := ContractTyped;

	PROCEDURE Use* (p: ANYPTR);
	BEGIN
		T.Typed(p, 1);
		T.Typed(p, 0)
	END Use;

END ContractTypedUse.
