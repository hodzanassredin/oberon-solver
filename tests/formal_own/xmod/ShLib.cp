MODULE ShLib;
(* Займы для клиентов других модулей (TASK.md 13.10): stubgen пишет в .def «borrows P.x #i» (исключительный заём)
	и «shared P.x #i» (Formal.Shared — только чтение); клиенты — ShClient (PROVED), ShClientBad (FAIL). *)

	IMPORT F := Formal;

	TYPE
		Item* = POINTER TO RECORD val*: INTEGER END;
		Bag* = POINTER TO RECORD items: ARRAY 4 OF Item END;

	PROCEDURE New* (v: INTEGER): Item;
		VAR x: Item;
	BEGIN
		NEW(x); x.val := v; RETURN x
	END New;

	PROCEDURE Sum* (a, b: Item): INTEGER;
	BEGIN
		IF F.check THEN F.Shared(a); F.Shared(b); F.Requires((a # NIL) & (b # NIL)) END;
		RETURN a.val + b.val
	END Sum;

	PROCEDURE Copy* (dst, src: Item);
	BEGIN
		IF F.check THEN F.Shared(src); F.Requires((dst # NIL) & (src # NIL)) END;
		dst.val := src.val
	END Copy;

	PROCEDURE Swap* (a, b: Item);
		VAR t: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((a # NIL) & (b # NIL)) END;
		t := a.val; a.val := b.val; b.val := t
	END Swap;

	PROCEDURE Put* (b: Bag; x: Item);
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		b.items[0] := x
	END Put;

BEGIN
	IF F.check THEN
		F.Linear("Item");
		F.Owner("Bag", "items")
	END
END ShLib.
