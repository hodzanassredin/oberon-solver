MODULE ContractIsBad;
(* Клиент ContractIs без импорта ContractBase: предусловия с IS не доказуемы (динамический тип неизвестен) или
	нарушены (известный тип). *)

	IMPORT C := ContractIs;

	PROCEDURE Unknown* (n: C.Node; p: ANYPTR);
	BEGIN
		C.Own(n);
		C.Imp(p)
	END Unknown;

	PROCEDURE Known* ;
		VAR l: C.Leaf;
	BEGIN
		NEW(l); C.NotOwn(l)
	END Known;

	PROCEDURE NegUnknown* (p: ANYPTR);
	BEGIN
		C.NotImp(p)
	END NegUnknown;

END ContractIsBad.
