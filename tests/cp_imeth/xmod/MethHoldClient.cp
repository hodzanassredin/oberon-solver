MODULE MethHoldClient;
(* Метод типа неимпортированного модуля (MethLib.Counter через поле MethHold.Holder.c): Ok — PROVED,
	Bad — FAIL на предусловии MethLib.Counter_Inc. *)

	IMPORT F := Formal, H := MethHold;

	(* Inc без modifies меняет всю кучу (и h.c): после вызова о h.c ничего не известно *)
	PROCEDURE Ok* (h: H.Holder);
	BEGIN
		IF F.check THEN F.Requires((h # NIL) & (h.c # NIL) & (h.c.n >= 0) & (h.c.n < 10)) END;
		h.c.Inc(1)
	END Ok;

	PROCEDURE Bad* (h: H.Holder);
	BEGIN
		IF F.check THEN F.Requires((h # NIL) & (h.c # NIL)) END;
		h.c.Inc(-1)
	END Bad;

END MethHoldClient.
