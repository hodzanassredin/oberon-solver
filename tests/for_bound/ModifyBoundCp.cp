MODULE ModifyBoundCp;
(* Component Pascal (language report 9.8: temp := end; v := beg; ...;
	BlackBox DevCPP stores a non-constant bound in the temporary "@for"):
	the bound is evaluated once, so INC(n) in the body neither extends the
	loop nor lets a[i] leave the array.  Accepted under --dialect cp; under
	re-evaluation (Oberon-07) the loop would run off the array. *)

	VAR a: ARRAY 10 OF INTEGER;

	PROCEDURE Grow* (n: INTEGER);
		VAR i: INTEGER;
	BEGIN
		ASSERT((0 <= n) & (n < LEN(a)), 20);
		FOR i := 0 TO n DO INC(n); a[i] := 0 END
	END Grow;

END ModifyBoundCp.
