MODULE FramesFormalDisjoint;
(* Formal.Disjoint: объекты сырой записи (SYSTEM.VAL) по разным адресам могут перекрываться; Disjoint в Requires
	даёт непересечение вызываемой и становится обязательством вызывающего. *)

	IMPORT SYSTEM, Formal;

	TYPE A = POINTER TO RECORD [untagged] f, g: INTEGER END;

	PROCEDURE Keep (p, q: A);
	BEGIN
		IF Formal.check THEN Formal.Requires((p # NIL) & (q # NIL) & Formal.Disjoint(p, q)); Formal.Ensures(q.f = Formal.OldInt(q.f)) END;
		p.g := 7
	END Keep;

	PROCEDURE KeepBad (p, q: A);
	BEGIN
		IF Formal.check THEN Formal.Requires((p # NIL) & (q # NIL)); Formal.Ensures(q.f = Formal.OldInt(q.f)) END;
		p.g := 7	(* без Disjoint: q может перекрывать p *)
	END KeepBad;

	PROCEDURE CallOk (x: LONGINT);
	BEGIN
		IF Formal.check THEN Formal.Requires((x > 0) & (x < 1000000)) END;
		Keep(SYSTEM.VAL(A, x), SYSTEM.VAL(A, x + 16))
	END CallOk;

	PROCEDURE CallBad (x: LONGINT);
	BEGIN
		IF Formal.check THEN Formal.Requires((x > 0) & (x < 1000000)) END;
		Keep(SYSTEM.VAL(A, x), SYSTEM.VAL(A, x + 4))	(* Disjoint не доказывается *)
	END CallBad;

END FramesFormalDisjoint.
