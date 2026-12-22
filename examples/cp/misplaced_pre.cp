MODULE CpMisplaced;
(* A precondition code after an ordinary statement: not a contract, a runtime check (BlackBox traps), ADR 0012 p. 15. *)

	PROCEDURE P* (x: INTEGER);
		VAR y: INTEGER;
	BEGIN
		y := x * 2;
		IF y > 0 THEN y := 0 END;
		ASSERT(x >= 0, 21)
	END P;

END CpMisplaced.
