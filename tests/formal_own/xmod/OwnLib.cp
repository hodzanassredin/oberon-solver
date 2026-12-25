MODULE OwnLib;
(* Библиотека с политикой владения (formal-module.md, раздел 15): New отдаёт новый объект, Show одалживает,
	Put забирает, Take отдаёт обратно (процедуры, не методы: вызовы импортных методов верификатор пока не поддерживает). stubgen переносит политику и выведенное «забирает / отдаёт» в OwnLib.def
	аннотациями «ownership:» модульного уровня; по ним проверяются клиенты (OwnClient, OwnClientBad). *)

	IMPORT F := Formal;

	CONST cap* = 8;

	TYPE
		Item* = POINTER TO RECORD val*: INTEGER END;
		Bag* = POINTER TO RECORD items: ARRAY cap OF Item; n-: INTEGER END;

	VAR total-: INTEGER;

	PROCEDURE New* (v: INTEGER): Item;
		VAR x: Item;
	BEGIN
		NEW(x); x.val := v; RETURN x
	END New;

	PROCEDURE Show* (x: Item);
	BEGIN
		IF F.check THEN F.Modifies("total") END;
		IF x # NIL THEN total := total + x.val END
	END Show;

	PROCEDURE Put* (b: Bag; x: Item);
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n < cap)); F.Ensures(b.n = F.OldInt(b.n) + 1) END;
		b.items[b.n] := x; b.n := b.n + 1
	END Put;

	PROCEDURE Take* (b: Bag): Item;
		VAR x: Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n > 0) & (b.n <= cap)); F.Ensures(b.n = F.OldInt(b.n) - 1) END;
		b.n := b.n - 1; x := b.items[b.n]; b.items[b.n] := NIL;
		IF F.check THEN F.Fresh(x) END;
		RETURN x
	END Take;

	PROCEDURE Drop* (b: Bag; x: Item);
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n < cap)); F.Ensures(b.n = F.OldInt(b.n) + 1) END;
		Put(b, x)
	END Drop;

BEGIN
	IF F.check THEN
		F.Linear("Item");
		F.Owner("Bag", "items")
	END
END OwnLib.
