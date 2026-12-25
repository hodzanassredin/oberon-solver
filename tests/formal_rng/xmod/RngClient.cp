MODULE RngClient;
(* Клиент RngLib без своих предусловий: аргументы доказываются по диапазонам результатов и своих переменных
	типа L.Byte / L.Index (диапазоны — из аннотаций «range:» в RngLib.def). *)

	IMPORT L := RngLib;

	VAR cur: L.Byte;

	PROCEDURE Copy* (from, to: L.Index);
	BEGIN
		L.Put(to, L.Get(from))
	END Copy;

	PROCEDURE Square* (i: L.Index): INTEGER;
		VAR v: L.Byte;
	BEGIN
		v := L.Get(i); RETURN v * v
	END Square;

	PROCEDURE Set* (x: INTEGER);
	BEGIN
		cur := L.Clamp(x); L.Put(0, cur)
	END Set;

	PROCEDURE Half* (i: L.Index);
	BEGIN
		L.Put(i DIV 2, L.Get(i) DIV 2)
	END Half;

END RngClient.
