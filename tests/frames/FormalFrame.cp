MODULE FramesFormalFrame;
(* Formal.Modifies: рамка проверяется против вычисленной рамки тела (FAIL, если не покрывает). *)

	IMPORT Formal;

	TYPE Node* = POINTER TO RECORD val*: INTEGER END;

	VAR count*, other*: INTEGER;

	PROCEDURE Inc*;
	BEGIN
		IF Formal.check THEN Formal.Modifies("count") END;
		INC(count)
	END Inc;

	PROCEDURE Set* (n: Node);
	BEGIN
		IF Formal.check THEN Formal.Requires(n # NIL); Formal.Modifies("n.val") END;
		n.val := 0
	END Set;

	PROCEDURE Pure* (x: INTEGER): INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Modifies("") END;
		RETURN x * 2
	END Pure;

	PROCEDURE Two*;
	BEGIN
		IF Formal.check THEN Formal.Modifies("count"); Formal.Modifies("other") END;
		Inc; other := 1
	END Two;

	PROCEDURE Bad*;
	BEGIN
		IF Formal.check THEN Formal.Modifies("count") END;
		Inc; other := 1
	END Bad;

END FramesFormalFrame.
