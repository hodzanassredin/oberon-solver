MODULE OwnClient;
(* Клиент другого модуля по политике из OwnLib.def: New и Take — владеющий результат, Show — заём, Put и Drop —
	передача; контракты Put/Take — тоже из заглушки. PROVED. *)

	IMPORT F := Formal, L := OwnLib;

	(* x забирается (Put); New — после последнего обращения к b: его рамка — вся куча *)
	PROCEDURE Fill* (b: L.Bag; x: L.Item);
		VAR y: L.Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n + 2 < L.cap)) END;
		L.Show(x); L.Put(b, x);
		y := L.Take(b); L.Show(y); L.Drop(b, y);
		y := L.New(3); L.Show(y)
	END Fill;

END OwnClient.
