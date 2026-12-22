MODULE CpMisplaced;
(* Position check: a precondition code after an ordinary statement. *)

	PROCEDURE P* (x: INTEGER);
		VAR y: INTEGER;
	BEGIN
		y := x * 2;
		IF y > 0 THEN y := 0 END;
		ASSERT(x >= 0, 21)
	END P;

END CpMisplaced.
