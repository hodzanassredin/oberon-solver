MODULE ContractPriv; IMPORT Formal;
(* Регрессия 64a2ec7 (вторая грань): условия о закрытых полях записей (f.state) в заглушку не переносятся — в .def
	этих полей нет; остальные предложения переносятся и проверяются у клиента, процедуры клиента не пропадают. *)

	TYPE
		Frame* = POINTER TO RECORD
			x*: INTEGER;
			state: INTEGER
		END;

	PROCEDURE Open* (f: Frame; n: INTEGER);
	BEGIN
		ASSERT(f # NIL, 20);
		ASSERT(f.state = 0, 21);
		ASSERT(n > 0, 22);
		f.state := n
	END Open;

	PROCEDURE Get* (f: Frame): INTEGER;
	BEGIN
		IF Formal.check THEN
		  Formal.Requires((f # NIL) & (f.state > 0));
		  Formal.Ensures(Formal.ResultInt() = f.state)
		END;
		RETURN f.state
	END Get;

	PROCEDURE X* (f: Frame): INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Requires(f # NIL); Formal.Ensures(Formal.ResultInt() = f.x) END;
		RETURN f.x
	END X;

END ContractPriv.
