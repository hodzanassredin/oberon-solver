MODULE ChainClient;
(* Вызов метода на результате вызова (c.ThisModel().NewReader в active_bb): n.Next().Val() — псевдопроцедура
	L.Node_Val на результате L.Node_Next, а не пропуск процедуры. Next без контракта: результат может быть NIL. *)

	IMPORT F := Formal, L := ChainLib;

	PROCEDURE Second* (n: L.Node): INTEGER;
	BEGIN
		IF F.check THEN F.Requires(n # NIL) END;
		RETURN n.Next().Val()	(* FAIL: приёмник Val может быть NIL *)
	END Second;

	PROCEDURE Own* (n: L.Node): INTEGER;
		VAR m: L.Node;
	BEGIN
		IF F.check THEN F.Requires(n # NIL); F.Ensures(F.ResultInt() = n.v) END;
		m := n; RETURN m.Val()
	END Own;

END ChainClient.
