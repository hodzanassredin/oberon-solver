MODULE ObjPackBad;
(* Сломанный близнец ObjPack.cp (TASK.md 16): каждая процедура нарушает методику pack/unpack объектов — FAIL. *)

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

	(* запись в упакованный объект без окна: FAIL «written only in an unpacked object» *)
	PROCEDURE WriteClosed* (n: Node);
	BEGIN
		IF Formal.check THEN Formal.Requires((n # NIL) & Formal.Packed(n)) END;
		n.lo := n.hi
	END WriteClosed;

	(* Pack при нарушенном инварианте: FAIL *)
	PROCEDURE BadPack* (n: Node);
	BEGIN
		IF Formal.check THEN Formal.Requires((n # NIL) & Formal.Packed(n)); Formal.Unpack(n^) END;
		n.lo := 2; n.hi := 1;
		IF Formal.check THEN Formal.Pack(n^) END
	END BadPack;

	(* связь с неупакованным объектом: Pack(a^) не доказывает Packed(b) — FAIL *)
	PROCEDURE BadLink* (a, b: Node);
	BEGIN
		IF Formal.check THEN Formal.Requires((a # NIL) & (b # NIL) & Formal.Packed(a)); Formal.Unpack(a^) END;
		a.next := b;
		IF Formal.check THEN Formal.Pack(a^) END
	END BadLink;

	(* вызов внутри окна при нарушенном инварианте: FAIL «n^ is unpacked at call of Note» *)
	PROCEDURE CallInWindow* (n: Node);
	BEGIN
		IF Formal.check THEN Formal.Requires((n # NIL) & Formal.Packed(n)); Formal.Unpack(n^) END;
		n.lo := n.hi + 1;
		Note;
		n.lo := n.hi;
		IF Formal.check THEN Formal.Pack(n^) END
	END CallInWindow;

	(* Unpack без Pack в той же последовательности: FAIL (нарушение окна) *)
	PROCEDURE NoPack* (n: Node);
	BEGIN
		IF Formal.check THEN Formal.Requires((n # NIL) & Formal.Packed(n)); Formal.Unpack(n^) END;
		n.lo := n.hi
	END NoPack;

	(* новый объект не упакован: его инвариант не предполагается — FAIL ASSERT *)
	PROCEDURE NotPacked* (n: Node);
	BEGIN
		IF Formal.check THEN Formal.Requires(n # NIL) END;
		ASSERT(n.lo <= n.hi)
	END NotPacked;

	(* окно закрывает другой объект: FAIL «Formal.Pack(p^) packs the object of Formal.Unpack(p^)» *)
	PROCEDURE Moved* (p, q: Node);
	BEGIN
		IF Formal.check THEN Formal.Requires((p # NIL) & (q # NIL) & Formal.Packed(p) & Formal.Packed(q)); Formal.Unpack(p^) END;
		p.lo := p.hi + 1;
		p := q;
		IF Formal.check THEN Formal.Pack(p^) END
	END Moved;

END ObjPackBad.
