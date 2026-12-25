MODULE OwnClientBad;
(* Клиент другого модуля, нарушающий политику OwnLib (из OwnLib.def): каждая процедура — FAIL только по
	обязательству ownership: (контракты Put/Take/Drop выполнены). *)

	IMPORT F := Formal, L := OwnLib;

	VAR keep: L.Item;

	(* использование после передачи в импортную процедуру *)
	PROCEDURE UseAfterPut* (b: L.Bag; x: L.Item);
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (x # NIL) & (b.n > 0) & (b.n + 2 < L.cap)) END;
		L.Put(b, x); x.val := 2
	END UseAfterPut;

	(* двойная передача *)
	PROCEDURE DoublePut* (b: L.Bag; x: L.Item);
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n > 0) & (b.n + 2 < L.cap)) END;
		L.Put(b, x); L.Put(b, x)
	END DoublePut;

	(* алиас: после перемещения в y передаётся x *)
	PROCEDURE AliasPut* (b: L.Bag; x: L.Item);
		VAR y: L.Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n > 0) & (b.n + 2 < L.cap)) END;
		y := x; L.Put(b, y); L.Show(x)
	END AliasPut;

	(* линейная ссылка в глобальной *)
	PROCEDURE Keep* (x: L.Item);
	BEGIN
		keep := x
	END Keep;

	(* после Take объект снова у клиента; второй Put того же — передача отданного *)
	PROCEDURE PutTwice* (b: L.Bag);
		VAR x: L.Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n > 0) & (b.n + 2 < L.cap)) END;
		x := L.Take(b); L.Put(b, x); L.Drop(b, x)
	END PutTwice;

END OwnClientBad.
