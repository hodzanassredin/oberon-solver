MODULE ContractPriv;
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
	(*@ requires: (f # NIL) & (f.state > 0) *)
	(*@ ensures: result = f.state *)
	BEGIN
		RETURN f.state
	END Get;

	PROCEDURE X* (f: Frame): INTEGER;
	(*@ requires: f # NIL *)
	(*@ ensures: result = f.x *)
	BEGIN
		RETURN f.x
	END X;

END ContractPriv.
