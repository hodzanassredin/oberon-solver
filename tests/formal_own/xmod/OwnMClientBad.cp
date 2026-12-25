MODULE OwnMClientBad;
(* Нарушения политики OwnMLib через методы: каждая процедура — FAIL только по обязательству ownership:. *)

	IMPORT F := Formal, L := OwnMLib;

	(* использование после b.Put(x) *)
	PROCEDURE UseAfterPut* (b: L.Bag; x: L.Item);
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (x # NIL) & (b.n > 0) & (b.n + 2 < L.cap)) END;
		b.Put(x); x.val := 2
	END UseAfterPut;

	(* двойная передача *)
	PROCEDURE DoublePut* (b: L.Bag; x: L.Item);
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n > 0) & (b.n + 2 < L.cap)) END;
		b.Put(x); b.Put(x)
	END DoublePut;

	(* после Take объект снова у клиента; заём после передачи *)
	PROCEDURE ShowAfterPut* (b: L.Bag);
		VAR x: L.Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n > 0) & (b.n + 2 < L.cap)) END;
		x := b.Take(); b.Put(x); b.Show(x)
	END ShowAfterPut;

END OwnMClientBad.
