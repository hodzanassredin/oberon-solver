MODULE OwnShared;
(* Займы (TASK.md 13.10, formal-module.md раздел 15): параметр линейного типа, который не забирается, — исключительный
	заём (&mut T); Formal.Shared(x) — разделяемый (&T): только чтение, не сохраняется, не отдаётся, не возвращается;
	один объект в двух аргументах одного вызова — только если оба параметра разделяемые.
	Good* — PROVED, Bad* — FAIL по обязательству ownership:. *)

	IMPORT F := Formal;

	TYPE
		Item* = POINTER TO RECORD val*: INTEGER END;
		Bag* = POINTER TO RECORD items: ARRAY 4 OF Item END;

	VAR last: Item; total: INTEGER;

	PROCEDURE Peek* (x: Item): INTEGER;	(* разделяемый заём *)
	BEGIN
		IF F.check THEN F.Shared(x); F.Requires(x # NIL) END;
		RETURN x.val
	END Peek;

	PROCEDURE Sum* (a, b: Item): INTEGER;	(* оба разделяемые: Sum(x, x) допустим *)
	BEGIN
		IF F.check THEN F.Shared(a); F.Shared(b); F.Requires((a # NIL) & (b # NIL)) END;
		RETURN Peek(a) + b.val
	END Sum;

	PROCEDURE Bump* (x: Item);	(* исключительный заём: писать можно, сохранить нельзя *)
	BEGIN
		IF F.check THEN F.Requires(x # NIL) END;
		x.val := x.val + 1
	END Bump;

	PROCEDURE Copy* (dst, src: Item);	(* dst — исключительный, src — разделяемый *)
	BEGIN
		IF F.check THEN F.Shared(src); F.Requires((dst # NIL) & (src # NIL)) END;
		dst.val := src.val
	END Copy;

	PROCEDURE Put* (b: Bag; x: Item);	(* забирает x *)
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		b.items[0] := x
	END Put;

	PROCEDURE GoodCaller* (b: Bag);
		VAR x, y: Item; s: INTEGER;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		NEW(x); NEW(y);
		Bump(x); s := Peek(x); s := Sum(x, x); s := Sum(x, y);
		Copy(x, y); Copy(y, x);
		Put(b, x)	(* после займов x по-прежнему владеющая *)
	END GoodCaller;

	PROCEDURE GoodShared* (x: Item): INTEGER;	(* разделяемый передаётся дальше как разделяемый, копия — тоже заём *)
		VAR y: Item; s, i: INTEGER;
	BEGIN
		IF F.check THEN F.Shared(x); F.Requires((x # NIL) & (x.val >= 0) & (x.val < 1000)) END;
		y := x; s := Peek(y) + Sum(x, y);
		FOR i := 0 TO 3 DO s := s + y.val END;
		RETURN s
	END GoodShared;

	PROCEDURE BadWrite* (x: Item);
	BEGIN
		IF F.check THEN F.Shared(x); F.Requires(x # NIL) END;
		x.val := 0	(* FAIL: запись через разделяемый заём *)
	END BadWrite;

	PROCEDURE BadWriteAlias* (x: Item);
		VAR y: Item;
	BEGIN
		IF F.check THEN F.Shared(x); F.Requires(x # NIL) END;
		y := x; INC(y.val)	(* FAIL: запись через копию разделяемого заёма *)
	END BadWriteAlias;

	PROCEDURE BadKeep* (x: Item);
	BEGIN
		IF F.check THEN F.Shared(x) END;
		last := x	(* FAIL: разделяемый заём сохранён в глобальной *)
	END BadKeep;

	PROCEDURE BadGive* (b: Bag; x: Item);
	BEGIN
		IF F.check THEN F.Shared(x); F.Requires(b # NIL) END;
		Put(b, x)	(* FAIL: разделяемый заём отдан *)
	END BadGive;

	PROCEDURE BadReturn* (x: Item): Item;
	BEGIN
		IF F.check THEN F.Shared(x) END;
		RETURN x	(* FAIL: заём возвращён *)
	END BadReturn;

	PROCEDURE BadMut* (x: Item);
	BEGIN
		IF F.check THEN F.Shared(x); F.Requires(x # NIL) END;
		Bump(x)	(* FAIL: разделяемый передан как исключительный *)
	END BadMut;

	PROCEDURE BadEscape* (x: Item);	(* исключительный заём: сохранить в глобальной нельзя *)
	BEGIN
		last := x	(* FAIL *)
	END BadEscape;

	PROCEDURE BadTwice* ();
		VAR x: Item;
	BEGIN
		NEW(x); x.val := 1;
		Copy(x, x)	(* FAIL: один объект — исключительный и разделяемый заём одного вызова *)
	END BadTwice;

	PROCEDURE BadAliasSlot* (b: Bag);
		VAR x, y: Item;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.items[0]; y := b.items[0];
		IF (x # NIL) & (y # NIL) THEN Copy(x, y) END	(* FAIL: два заёма одного слота могут быть одним объектом *)
	END BadAliasSlot;

	PROCEDURE GoodAliasSlot* (b: Bag);
		VAR x, y: Item;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.items[0]; y := b.items[1];
		IF (x # NIL) & (y # NIL) & (x # y) THEN Copy(x, y) END
	END GoodAliasSlot;

BEGIN
	IF F.check THEN
		F.Linear("Item");
		F.Owner("Bag", "items")
	END
END OwnShared.
