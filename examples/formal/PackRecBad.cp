MODULE FormalPackRecBad;
(* Сломанный близнец PackRec: каждая процедура нарушает методику pack/unpack — FAIL. *)

	IMPORT Formal;

	TYPE
		Range* = RECORD lo*, hi*: INTEGER END;

	VAR
		g: Range;
		calls: INTEGER;

	PROCEDURE RangeInv (VAR r: Range);
	BEGIN
		ASSERT(r.lo <= r.hi, 100)
	END RangeInv;

	PROCEDURE Note;
	BEGIN
		calls := 0
	END Note;

	(* VAR-параметр оставлен нарушенным на выходе *)
	PROCEDURE SetBad* (VAR r: Range; a, b: INTEGER);
	BEGIN
		r.lo := a; r.hi := b
	END SetBad;

	(* Pack при нарушенном инварианте *)
	PROCEDURE SetGBad* (a: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Unpack(g) END;
		g.lo := a; g.hi := a - 1;
		IF Formal.check THEN Formal.Pack(g) END;
		g.hi := a
	END SetGBad;

	(* вызов внутри окна, пока инвариант g нарушен *)
	PROCEDURE SwapBad*;
		VAR t: INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Unpack(g) END;
		t := g.lo; g.lo := g.hi; g.hi := t;
		Note;
		g.lo := g.hi;
		IF Formal.check THEN Formal.Pack(g) END
	END SwapBad;

	(* без окна: присваивание глобальной проверяется сразу *)
	PROCEDURE SwapNoWindow*;
		VAR t: INTEGER;
	BEGIN
		t := g.lo; g.lo := g.hi; g.hi := t;
		g.lo := g.hi
	END SwapNoWindow;

	(* локальная запись с нарушенным инвариантом уходит в VAR-параметр: FAIL на выходе *)
	PROCEDURE MakeBad* (VAR out: Range; a: INTEGER);
		VAR t: Range;
	BEGIN
		t.lo := a; t.hi := a - 1;
		out := t
	END MakeBad;

END FormalPackRecBad.
