MODULE OwnLoops;
(* Владение и циклы: флаги, которые тело не сбрасывает, сохраняются (инвариант f__0 -> f); передача в цикле
	без переприсваивания — FAIL на второй итерации; переприсваивание NEW в начале итерации — PROVED. *)

	IMPORT F := Formal;

	TYPE
		P* = POINTER TO RECORD v*: INTEGER END;
		Box* = POINTER TO RECORD a: ARRAY 8 OF P END;

	PROCEDURE (b: Box) Set* (i: INTEGER; x: P), NEW;
	BEGIN
		IF F.check THEN F.Requires((i >= 0) & (i < 8)) END;
		b.a[i] := x
	END Set;

	PROCEDURE Good* (b: Box);
		VAR i: INTEGER; x: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		NEW(x); x.v := 0; i := 0;
		WHILE i < 8 DO x.v := x.v + 1; INC(i) END;	(* x жив во всём цикле *)
		b.Set(0, x);
		i := 1;
		WHILE i < 8 DO
			IF F.check THEN F.Invariant((1 <= i) & (i <= 8)) END;
			NEW(x); b.Set(i, x); INC(i)
		END
	END Good;

	PROCEDURE Bad* (b: Box);
		VAR i: INTEGER; x: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		NEW(x); i := 0;
		WHILE i < 8 DO
			IF F.check THEN F.Invariant((0 <= i) & (i <= 8)) END;
			b.Set(i, x); INC(i)
		END
	END Bad;

BEGIN
	IF F.check THEN F.Linear("P"); F.Owner("Box", "a") END
END OwnLoops.
