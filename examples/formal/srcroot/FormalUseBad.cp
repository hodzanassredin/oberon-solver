MODULE FormalUseBad;
(* Нарушения контрактов Formal модуля FormalLib — FAIL у вызывающего. *)

	IMPORT L := FormalLib;

	PROCEDURE Use*;
		VAR c, q, x: INTEGER; v: L.Vec;
	BEGIN
		c := L.Clamp(500);
		q := L.Div(10, c);	(* c может быть 0: requires b > 0 *)
		x := L.Get(v, 10)	(* requires InRange(i, LEN(a)): LEN(v) = 10 *)
	END Use;

	PROCEDURE FrameBad*;
		VAR h: INTEGER;
	BEGIN
		h := L.hits; L.Hit;
		ASSERT(L.hits = h)	(* hits в рамке Hit — не доказывается *)
	END FrameBad;

END FormalUseBad.
