MODULE InvNeg;
(* Недопустимый packed object invariant (TASK.md 16): Formal.Packed под отрицанием — флаг монотонен, Pack другого
	объекта сломал бы инвариант без проверки. Ошибка ObvSema, код 2. *)
	IMPORT Formal;
	TYPE Node* = POINTER TO RECORD lo: INTEGER; next: Node END;

	PROCEDURE NodeInv (self: Node): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.PackedObjectInv END;
		RETURN (self.next = NIL) OR ~Formal.Packed(self.next)
	END NodeInv;

END InvNeg.
