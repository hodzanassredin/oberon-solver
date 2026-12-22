MODULE CpCounterBad;
(* Broken twin of Counter.cp: each code-role is violated once. *)

	PROCEDURE Init* (VAR n: INTEGER; max: INTEGER);
	BEGIN
		ASSERT(max >= 0, 20);
		n := max + 1;
		ASSERT(n <= max, 60)	(* postcondition fails *)
	END Init;

	PROCEDURE Sum* (n: INTEGER): INTEGER;
		VAR i, s: INTEGER;
	BEGIN
		ASSERT(n >= 0, 20);
		s := 0; i := 0;
		WHILE i < n DO
			ASSERT(s = i, 100);	(* loop invariant is not preserved *)
			s := s + i; i := i + 1
		END
		RETURN s
	END Sum;

	PROCEDURE UseSum*;
		VAR r: INTEGER;
	BEGIN
		r := Sum(-1)	(* precondition of Sum fails *)
	END UseSum;

	PROCEDURE Check* (x: INTEGER);
	BEGIN
		ASSERT(x > 0, 7)	(* plain check fails *)
	END Check;

END CpCounterBad.
