MODULE ShClient;
(* Клиент займов ShLib по ShLib.def: разделяемый Sum(x, x), исключительный Swap(x, y) разных объектов, Copy(x, y);
	после займов x по-прежнему владеющая и отдаётся Put; передача в ShPlain (без политики) — последнее обращение. PROVED. *)

	IMPORT F := Formal, L := ShLib, P := ShPlain;

	PROCEDURE Run* (b: L.Bag): INTEGER;
		VAR x, y: L.Item; s: INTEGER;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := L.New(1); y := L.New(2);
		IF (x # NIL) & (y # NIL) THEN
			s := L.Sum(x, x) + L.Sum(x, y);
			IF x # y THEN L.Swap(x, y); L.Copy(x, y) END
		END;
		L.Put(b, x); P.Keep(y);
		RETURN s
	END Run;

END ShClient.
