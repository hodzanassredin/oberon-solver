MODULE ContractIs;
(* Проверки типа в переносимых в заглушку предложениях: IS своего типа (Leaf) и импортированного (B.T). Загрузчик
	заглушек разрешает имя типа в контексте заглушки (ObvSemCore.FoldIs), так что клиент, не импортирующий
	ContractBase, всё равно проверяется против requires с B.T. *)

	IMPORT Formal, B := ContractBase;

	TYPE
		Node* = POINTER TO NodeDesc;
		NodeDesc* = EXTENSIBLE RECORD END;
		Leaf* = POINTER TO RECORD (NodeDesc) END;

	PROCEDURE Own* (n: Node);
	BEGIN
		ASSERT(n IS Leaf, 20)
	END Own;

	PROCEDURE NotOwn* (n: Node);
	BEGIN
		ASSERT(~(n IS Leaf), 21)
	END NotOwn;

	PROCEDURE Imp* (p: ANYPTR);
	BEGIN
		ASSERT(p IS B.T, 22)
	END Imp;

	PROCEDURE NotImp* (p: ANYPTR);
	BEGIN
	  IF Formal.check THEN Formal.Requires(~(p IS B.T)) END;
	END NotImp;

END ContractIs.
