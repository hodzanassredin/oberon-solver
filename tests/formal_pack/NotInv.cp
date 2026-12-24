MODULE NotInv;
	IMPORT Formal;
	TYPE R* = RECORD lo*, hi*: INTEGER; p*: P END; P* = POINTER TO RECORD n*: INTEGER END;
	VAR g: R; k: INTEGER; q: INTEGER;
	PROCEDURE RInv (VAR r: R); BEGIN ASSERT(r.lo <= r.hi, 100) END RInv;
	PROCEDURE Set* (a: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Unpack(q) END;
		q := a;
		IF Formal.check THEN Formal.Pack(q) END
	END Set;
END NotInv.
