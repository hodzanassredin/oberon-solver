MODULE CpMethodBind;
(* ADR 0012 п. 36: привязка x.M по статическому типу получателя. Set объявлен у A и у C с разным числом
	параметров (раньше — не привязывался или «expects N arguments»); b: B — расширение A — берёт A.Set;
	f.c.Set — тип поля; Get открыт (EXTENSIBLE) — не привязывается: ASSERT после него не доказывается. *)

	TYPE
		A = POINTER TO EXTENSIBLE RECORD n: INTEGER END;
		B = POINTER TO RECORD (A) END;
		C = POINTER TO RECORD k: INTEGER END;
		F = POINTER TO RECORD c: C END;
		Base = POINTER TO EXTENSIBLE RECORD v: INTEGER END;

	PROCEDURE (a: A) Set (x: INTEGER), NEW;
	BEGIN
		a.n := x
	END Set;

	PROCEDURE (c: C) Set (x, y: INTEGER), NEW;
	BEGIN
		c.k := x + y
	END Set;

	PROCEDURE (b: Base) Get (): INTEGER, NEW, EXTENSIBLE;
	BEGIN
		RETURN 0
	END Get;

	PROCEDURE SetA* (a: A);
	BEGIN
		IF a = NIL THEN RETURN END;
		a.Set(1); ASSERT(a.n = 1, 60)
	END SetA;

	PROCEDURE SetB* (b: B);
	BEGIN
		IF b = NIL THEN RETURN END;
		b.Set(5); ASSERT(b.n = 5, 60)
	END SetB;

	PROCEDURE SetF* (f: F);
	BEGIN
		IF (f = NIL) OR (f.c = NIL) THEN RETURN END;
		f.c.Set(1, 2); ASSERT(f.c.k = 3, 60)
	END SetF;

	PROCEDURE GetOpen* (b: Base): INTEGER;
		VAR x: INTEGER;
	BEGIN
		IF b = NIL THEN RETURN 0 END;
		x := b.Get(); ASSERT(x = 0, 60);
		RETURN x
	END GetOpen;

END CpMethodBind.
