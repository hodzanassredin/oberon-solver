MODULE PolicyBad;
(* Formal.ModuleInv над экспортированной на запись переменной: другие модули могут нарушить инвариант — отказ. *)

	IMPORT F := Formal;

	TYPE H* = POINTER TO RECORD n: INTEGER END;

	VAR h*: H;

	PROCEDURE Get* (): INTEGER;
	BEGIN
		RETURN h.n
	END Get;

BEGIN
	IF F.check THEN F.ModuleInv(h # NIL) END;
	NEW(h)
END PolicyBad.
