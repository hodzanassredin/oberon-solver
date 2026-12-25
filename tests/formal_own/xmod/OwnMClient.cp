MODULE OwnMClient;
(* Клиент методов OwnMLib (из OwnMLib.def): b.Put забирает x, b.Take отдаёт владеющую ссылку, b.Show одалживает.
	PROVED. *)

	IMPORT F := Formal, L := OwnMLib;

	PROCEDURE Fill* (b: L.Bag; x: L.Item);
		VAR y: L.Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n + 2 < L.cap)) END;
		b.Show(x); b.Put(x);
		y := b.Take(); b.Show(y); b.Put(y)
	END Fill;

END OwnMClient.
