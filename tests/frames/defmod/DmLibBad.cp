MODULE DmLibBad;
(* Formal.DefaultModifies("count"): Other пишет other без своей Modifies — FAIL «modifies clause covers other». *)

	IMPORT F := Formal;

	VAR count-, other-: INTEGER;

	PROCEDURE Inc*;
	BEGIN
		INC(count)
	END Inc;

	PROCEDURE Other*;
	BEGIN
		other := 1
	END Other;

	PROCEDURE Both*;	(* явная рамка покрывает *)
	BEGIN
		IF F.check THEN F.Modifies("count, other") END;
		INC(count); other := 2
	END Both;

BEGIN
	IF F.check THEN F.DefaultModifies("count") END
END DmLibBad.
