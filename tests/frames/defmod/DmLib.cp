MODULE DmLib;
(* Formal.DefaultModifies (formal-module.md, раздел 12): рамка по умолчанию экспортных процедур без своей Modifies.
	"" — процедура не меняет ни глобальных (своих и импортных), ни кучи, ни памяти. *)

	IMPORT F := Formal;

	VAR count-, other-: INTEGER;

	PROCEDURE Get* (): INTEGER;	(* рамка по умолчанию: "" *)
	BEGIN
		RETURN count
	END Get;

	PROCEDURE Twice* (x: INTEGER): INTEGER;	(* рамка по умолчанию: "" *)
	BEGIN
		RETURN x * 2
	END Twice;

	PROCEDURE Inc*;	(* явная рамка вместо умолчания *)
	BEGIN
		IF F.check THEN F.Modifies("count") END;
		INC(count)
	END Inc;

	PROCEDURE Reset;	(* закрытая: умолчание не действует, рамка вычисляется *)
	BEGIN
		count := 0; other := 0
	END Reset;

BEGIN
	IF F.check THEN F.DefaultModifies("") END;
	Reset
END DmLib.
