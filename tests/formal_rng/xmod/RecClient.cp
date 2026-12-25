MODULE RecClient;
(* клиент RecLib: глобальные L.Date / L.Week, указатель на L.Date — локальный (NEW обнуляет), L.Plain — локальный.
	Поля и элементы импортных типов с диапазонным типом (аннотация range-field в .def): запись проверяется, чтение даёт
	факт — Later доказывает предусловие L.Next по today.day, week[i] и p.day. *)

	IMPORT L := RecLib;

	VAR today: L.Date; week: L.Week;

	PROCEDURE Tick*;
		VAR p: L.DatePtr; q: L.Plain;
	BEGIN
		NEW(p); p.day := L.Next(3); q.n := 1;
		today.day := p.day; today.year := 2026; week[0] := L.Next(0)
	END Tick;

	PROCEDURE Later* (p: L.DatePtr; i: INTEGER): INTEGER;
		VAR d, x: INTEGER;
	BEGIN
		d := 0;
		IF p # NIL THEN x := p^.day; d := L.Next(x) END;	(* L.Next(p^.day): после импортного вызова (куча) поле не доказать *)
		IF (i >= 0) & (i < LEN(week)) THEN d := d + L.Next(week[i]) END;
		RETURN d + L.Next(today.day)
	END Later;

END RecClient.
