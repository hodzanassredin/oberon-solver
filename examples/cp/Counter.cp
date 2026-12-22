MODULE CpCounter;
(* M8: Component Pascal style contracts. BlackBox ASSERT trap codes give the roles:
   20..59 precondition, 60..99 postcondition, 100..120 invariant (loop or type), other codes check. *)

	TYPE
		Counter* = RECORD n*, max*: INTEGER END;

	PROCEDURE CounterInv (VAR c: Counter);
	BEGIN
		ASSERT(c.n >= 0, 100);
		ASSERT(c.n <= c.max, 101)
	END CounterInv;

	PROCEDURE Init* (VAR c: Counter; max: INTEGER);
	BEGIN
		ASSERT(max >= 0, 20);
		c.n := 0; c.max := max;
		ASSERT(c.max = max, 60)
	END Init;

	PROCEDURE Sum* (n: INTEGER): INTEGER;
		VAR i, s: INTEGER;
	BEGIN
		ASSERT(n >= 0, 20);
		s := 0; i := 0;
		WHILE i < n DO
			ASSERT((0 <= i) & (i <= n), 100);
			ASSERT(s >= 0, 101);
			s := s + i; i := i + 1
		END;
		ASSERT(s >= 0, 61)
		RETURN s
	END Sum;

	PROCEDURE Max* (IN a, b: INTEGER; OUT m: INTEGER);
	BEGIN
		IF a > b THEN m := a ELSE m := b END;
		ASSERT(m >= a, 1);
		ASSERT((m >= a) & (m >= b), 60)
	END Max;

	PROCEDURE UseSum*;
		VAR r: INTEGER;
	BEGIN
		r := Sum(5);
		ASSERT(r >= 0, 200)
	END UseSum;

END CpCounter.
