MODULE CpMisplacedInv;
(* An invariant code (100..120) outside a loop head and outside <T>Inv: a runtime check, ADR 0012 p. 15. *)

	PROCEDURE P* (x: INTEGER): INTEGER;
		VAR y: INTEGER;
	BEGIN
		y := x;
		ASSERT(y = x, 100)
		RETURN y
	END P;

END CpMisplacedInv.
