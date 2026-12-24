MODULE FormalBagBad;
(* Сломанный близнец Bag: каждая процедура нарушает владение — FAIL (formal-module.md, раздел 15). *)

	IMPORT F := Formal;

	CONST cap* = 16;

	TYPE
		Item* = POINTER TO RECORD val*: INTEGER END;
		Bag* = POINTER TO RECORD items: ARRAY cap OF Item; n: INTEGER END;

	VAR last: Item;

	PROCEDURE (b: Bag) Put* (x: Item), NEW;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n < cap)); F.Ensures(b.n = F.OldInt(b.n) + 1) END;
		b.items[b.n] := x; INC(b.n)
	END Put;

	(* использование после передачи *)
	PROCEDURE UseAfterGive* (b: Bag);
		VAR x: Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n < cap)) END;
		NEW(x); b.Put(x); x.val := 1
	END UseAfterGive;

	(* двойная передача *)
	PROCEDURE DoubleGive* (b: Bag);
		VAR x: Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n + 1 < cap)) END;
		NEW(x); b.Put(x); b.Put(x)
	END DoubleGive;

	(* алиас, затем передача: x уже перемещён в y *)
	PROCEDURE AliasGive* (b: Bag);
		VAR x, y: Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n < cap)) END;
		NEW(x); y := x; b.Put(x)
	END AliasGive;

	(* утечка из займа: ссылка сохранена в глобальной *)
	PROCEDURE Keep* (x: Item);
	BEGIN
		last := x
	END Keep;

	(* контейнер ломает владение: два слота держат один объект *)
	PROCEDURE Dup* (b: Bag);
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 2) & (b.n <= cap)) END;
		b.items[0] := b.items[1]
	END Dup;

	(* передача на одном пути, использование после слияния *)
	PROCEDURE MaybeGive* (b: Bag; c: BOOLEAN);
		VAR x: Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n < cap)) END;
		NEW(x);
		IF c THEN b.Put(x) END;
		x.val := 2
	END MaybeGive;

	(* заёмная ссылка из поля владельца отдаётся *)
	PROCEDURE Steal* (b, c: Bag);
		VAR x: Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 1) & (c # NIL) & (c.n >= 0) & (c.n < cap)) END;
		x := b.items[0]; c.Put(x)
	END Steal;

BEGIN
	IF F.check THEN
		F.Linear("Item");
		F.Owner("Bag", "items")
	END
END FormalBagBad.
