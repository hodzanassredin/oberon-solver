MODULE OwnMLib;
(* Вариант OwnLib с методами (TASK.md 13.10): Bag.Put забирает, Bag.Take отдаёт обратно, Bag.Show одалживает.
	stubgen пишет «takes Bag_Put.x #1» (приёмник — #0) и вид привязки методов; клиенты (OwnMClient, OwnMClientBad)
	вызывают b.Put(x) / b.Take(). *)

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

	PROCEDURE (b: Bag) Show* (x: Item), NEW;
	BEGIN
		IF F.check THEN F.Modifies("total") END;
		IF x # NIL THEN total := total + x.val END
	END Show;

	PROCEDURE (b: Bag) Put* (x: Item), NEW;
	BEGIN
		IF F.check THEN F.Requires((b.n >= 0) & (b.n < cap)); F.Ensures(b.n = F.OldInt(b.n) + 1) END;
		b.items[b.n] := x; b.n := b.n + 1
	END Put;

	PROCEDURE (b: Bag) Take* (): Item, NEW;
		VAR x: Item;
	BEGIN
		IF F.check THEN F.Requires((b.n > 0) & (b.n <= cap)); F.Ensures(b.n = F.OldInt(b.n) - 1) END;
		b.n := b.n - 1; x := b.items[b.n]; b.items[b.n] := NIL;
		IF F.check THEN F.Fresh(x) END;
		RETURN x
	END Take;

BEGIN
	IF F.check THEN
		F.Linear("Item");
		F.Owner("Bag", "items")
	END
END OwnMLib.
