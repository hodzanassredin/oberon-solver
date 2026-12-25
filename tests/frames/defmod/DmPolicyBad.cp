MODULE DmPolicyBad;
(* Formal.DefaultModifies вне политики модуля — ошибка (код 2). *)

	IMPORT F := Formal;

	VAR count-: INTEGER;

	PROCEDURE Inc*;
	BEGIN
		IF F.check THEN F.DefaultModifies("count") END;
		INC(count)
	END Inc;

END DmPolicyBad.
