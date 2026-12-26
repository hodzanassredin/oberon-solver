MODULE ObjPack;
(* Инварианты объектов в куче по методике pack/unpack (TASK.md 16, formal-module.md раздел 13): призрачный флаг
	closed (Formal.Packed) у каждого объекта Node; инвариант NodeInv верен у упакованных объектов вне окна
	Formal.Unpack(p^) .. Formal.Pack(p^). Запись в поле, которое читает инвариант (lo, hi, next), — только в открытый
	объект; поле tag инвариант не читает — его пишут без окна (окна по полю). Все обязательства доказаны. *)

	IMPORT Formal;

	TYPE
		Node* = POINTER TO RECORD lo, hi: INTEGER; next: Node; tag: INTEGER END;

	VAR count: INTEGER;

	PROCEDURE NodeInv (self: Node): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.PackedObjectInv END;
		RETURN (self.lo <= self.hi) & ((self.next = NIL) OR Formal.Packed(self.next))
	END NodeInv;

	PROCEDURE Note;
	BEGIN
		INC(count)
	END Note;

	(* новый объект открыт: поля пишутся без окна, первая упаковка — Pack без Unpack *)
	PROCEDURE Make* (a: INTEGER): Node;
		VAR n: Node;
	BEGIN
		NEW(n); n.lo := a; n.hi := a + 1; n.lo := a - 1;
		IF Formal.check THEN Formal.Pack(n^) END;
		RETURN n
	END Make;

	(* окно: промежуточное состояние lo > hi допустимо, Pack доказывает инвариант *)
	PROCEDURE Set* (n: Node; a, b: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Requires((n # NIL) & (a <= b) & Formal.Packed(n)); Formal.Unpack(n^) END;
		n.lo := b + 1; n.hi := b; n.lo := a;
		IF Formal.check THEN Formal.Pack(n^) END
	END Set;

	(* поле, которое инвариант не читает: без окна *)
	PROCEDURE Tag* (n: Node; t: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Requires(n # NIL) END;
		n.tag := t
	END Tag;

	(* инвариант упакованного объекта предполагается *)
	PROCEDURE Width* (n: Node): INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Requires((n # NIL) & Formal.Packed(n)); Formal.Ensures(Formal.ResultInt() >= 0) END;
		RETURN n.hi - n.lo
	END Width;

	(* связь: Pack(a^) требует Packed(b) (инвариант a) *)
	PROCEDURE Link* (a, b: Node);
	BEGIN
		IF Formal.check THEN Formal.Requires((a # NIL) & (b # NIL) & Formal.Packed(a) & Formal.Packed(b)); Formal.Unpack(a^) END;
		a.next := b;
		IF Formal.check THEN Formal.Pack(a^) END
	END Link;

	(* обход: каждый узел списка упакован (инвариант предыдущего), значит его инвариант верен *)
	PROCEDURE Walk* (n: Node): INTEGER;
		VAR s: INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Requires((n # NIL) & Formal.Packed(n)) END;
		s := 0;
		WHILE (n.next # NIL) & (s < 100) DO
			IF Formal.check THEN Formal.Invariant((n # NIL) & Formal.Packed(n) & (s >= 0) & (s <= 100)); Formal.Decreases(100 - s) END;
			ASSERT(n.lo <= n.hi);
			n := n.next; INC(s)
		END;
		ASSERT(n.lo <= n.hi);
		RETURN s
	END Walk;

	(* вызов вне окна: после него упакованный объект остаётся упакованным (флаг монотонен) *)
	PROCEDURE After* (n: Node): INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Requires((n # NIL) & Formal.Packed(n)) END;
		Note;
		RETURN Width(n)
	END After;

	(* окно с вызовом: инвариант восстановлен до вызова *)
	PROCEDURE Shift* (n: Node; d: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Requires((n # NIL) & (d >= 0) & (d < 1000) & Formal.Packed(n)); Formal.Unpack(n^) END;
		n.hi := n.hi + d;
		Note;
		n.tag := 0;
		IF Formal.check THEN Formal.Pack(n^) END
	END Shift;

END ObjPack.
