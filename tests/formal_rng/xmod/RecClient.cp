MODULE RecClient;
(* клиент RecLib: глобальные L.Date / L.Week, указатель на L.Date — локальный (NEW обнуляет), L.Plain — локальный. *)

	IMPORT L := RecLib;

	VAR today: L.Date; week: L.Week;

	PROCEDURE Tick*;
		VAR p: L.DatePtr; q: L.Plain;
	BEGIN
		NEW(p); p.day := L.Next(3); q.n := 1;
		today.day := p.day; today.year := 2026; week[0] := L.Next(0)
	END Tick;

END RecClient.
