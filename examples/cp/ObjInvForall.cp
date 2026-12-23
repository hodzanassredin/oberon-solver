MODULE ObjInvForall;
(* ADR 0012 п. 52: FORALL в объектном инварианте слоя (ObjInvForall.ann). Add, Get — доказаны; Bad* нарушают инвариант *)
	TYPE
		Item = POINTER TO RECORD next: Item; v: INTEGER END;
		Mem* = POINTER TO RECORD tab: ARRAY 4 OF Item END;

	PROCEDURE (m: Mem) Add* (v: INTEGER), NEW;
		VAR it: Item;
	BEGIN
		ASSERT(v >= 0, 20);
		NEW(it); it.v := v; it.next := m.tab[1]; m.tab[1] := it
	END Add;

	PROCEDURE (m: Mem) Get* (): INTEGER, NEW;
		VAR r: INTEGER;
	BEGIN
		r := 0;
		IF m.tab[2] # NIL THEN r := m.tab[2].v END;
		ASSERT(r >= 0);
		RETURN r
	END Get;
	PROCEDURE (m: Mem) BadAdd* (v: INTEGER), NEW;
		VAR it: Item;
	BEGIN
		NEW(it); it.v := v; m.tab[3] := it
	END BadAdd;

	PROCEDURE (m: Mem) BadSet* (), NEW;
	BEGIN
		IF m.tab[0] # NIL THEN m.tab[0].v := -1 END
	END BadSet;
END ObjInvForall.
