MODULE TsLoopReturn;
(* RETURN inside a loop with Formal.Decreases: the measure is checked only on the back edge, not on the RETURN path
   (typestate.md, 4.4; WasReset of TsH2Streams in its original FOR/RETURN form) *)
	IMPORT F := Formal;

	VAR rs: ARRAY 16 OF INTEGER;

	PROCEDURE Find* (sid: INTEGER): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0;
		WHILE i < LEN(rs) DO
			IF F.check THEN F.Invariant((0 <= i) & (i <= LEN(rs))); F.Decreases(LEN(rs) - i) END;
			IF rs[i] = sid THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END Find;

	PROCEDURE FindFor* (sid: INTEGER): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO LEN(rs) - 1 DO
			IF rs[i] = sid THEN RETURN TRUE END
		END;
		RETURN FALSE
	END FindFor;

	PROCEDURE FindBack* (sid, n: INTEGER): INTEGER;	(* FOR with RETURN, a bound that is not a constant, BY -1 *)
		VAR i: INTEGER;
	BEGIN
		IF F.check THEN F.Requires(n < LEN(rs)) END;
		FOR i := n TO 0 BY -1 DO
			IF rs[i] = sid THEN RETURN i END
		END;
		RETURN -1
	END FindBack;

	PROCEDURE Stuck* (sid: INTEGER): BOOLEAN;	(* FAIL: the measure does not decrease on the back edge *)
		VAR i: INTEGER;
	BEGIN
		i := 0;
		WHILE i < LEN(rs) DO
			IF F.check THEN F.Invariant((0 <= i) & (i <= LEN(rs))); F.Decreases(LEN(rs) - i) END;
			IF rs[i] = sid THEN RETURN TRUE END
		END;
		RETURN FALSE
	END Stuck;

END TsLoopReturn.
