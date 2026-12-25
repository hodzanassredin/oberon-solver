MODULE RngClientBad;
(* Плохой клиент RngLib: каждая процедура — FAIL по диапазону. *)

	IMPORT L := RngLib;

	VAR cur: L.Byte;

	PROCEDURE BadArg*;
	BEGIN
		L.Put(0, 300)
	END BadArg;

	PROCEDURE BadIndex* (x: INTEGER);
	BEGIN
		L.Put(x, 0)
	END BadIndex;

	PROCEDURE BadVar* (x: INTEGER);
	BEGIN
		cur := x
	END BadVar;

	PROCEDURE BadSum* (i: L.Index);
		VAR v: L.Byte;
	BEGIN
		v := L.Get(i) + 1
	END BadSum;

END RngClientBad.
