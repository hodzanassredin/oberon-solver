MODULE InvOther;
(* Недопустимый packed object invariant (TASK.md 16): читает поле другого объекта (self.next.lo) — тот может быть
	распакован и изменён, пока self закрыт. Ошибка ObvSema, код 2. *)
	IMPORT Formal;
	TYPE Node* = POINTER TO RECORD lo: INTEGER; next: Node END;

	PROCEDURE NodeInv (self: Node): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.PackedObjectInv END;
		RETURN (self.next = NIL) OR (self.next.lo >= 0)
	END NodeInv;

END InvOther.
