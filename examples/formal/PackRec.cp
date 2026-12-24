MODULE FormalPackRec;
(* Инварианты записей по методике pack/unpack (formal-module.md, раздел 13).
	Range: инвариант lo <= hi (процедура RangeInv). Промежуточные состояния, где он нарушен,
	допустимы внутри окна: у VAR-параметров и локальных — всё тело (распаковка на входе, упаковка
	на выходе), у глобальной g — явное окно Formal.Unpack(g) .. Formal.Pack(g). *)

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

	(* VAR-параметр: после r.lo := a инвариант может не держаться (a > старого hi), к выходу восстановлен *)
	PROCEDURE Set* (VAR r: Range; a, b: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Requires(a <= b) END;
		r.lo := a; r.hi := b
	END Set;

	(* локальная запись: инвариант нужен только там, где значение уходит (вызов, глобальная, выход) *)
	PROCEDURE Make* (VAR out: Range; a, b: INTEGER);
		VAR t: Range;
	BEGIN
		IF Formal.check THEN Formal.Requires(a <= b) END;
		t.lo := a; t.hi := b;
		Set(out, t.lo, t.hi)
	END Make;

	(* глобальная: явное окно; Pack доказывает инвариант *)
	PROCEDURE SetG* (a, b: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Requires(a <= b); Formal.Unpack(g) END;
		g.lo := a; g.hi := b;
		IF Formal.check THEN Formal.Pack(g) END;
		Note
	END SetG;

	(* окно с вызовом внутри: вызов требует инварианта g (вызываемая его предполагает) *)
	PROCEDURE Swap*;
		VAR t: INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Unpack(g) END;
		t := g.lo; g.lo := g.hi; g.hi := t;
		g.lo := g.hi;
		Note;
		IF Formal.check THEN Formal.Pack(g) END
	END Swap;

	(* окно в теле цикла: на границе итерации g закрыта *)
	PROCEDURE Widen* (n: INTEGER);
		VAR i: INTEGER;
	BEGIN
		i := 0;
		WHILE i < n DO
			IF Formal.check THEN Formal.Unpack(g) END;
			IF g.lo > -1000 THEN g.lo := g.lo - 1 END;
			IF Formal.check THEN Formal.Pack(g) END;
			i := i + 1
		END
	END Widen;

	(* без окна присваивание глобальной — своё окно: проверка сразу (здесь верна) *)
	PROCEDURE Lower* ;
	BEGIN
		IF g.lo > -1000 THEN g.lo := g.lo - 1 END
	END Lower;

END FormalPackRec.
