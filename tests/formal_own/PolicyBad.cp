MODULE OwnPolicyBad;
(* Formal.Linear принимает только указательный тип: ошибка политики модуля (rc 2). *)

	IMPORT F := Formal;

	TYPE R* = RECORD x*: INTEGER END;

	VAR r: R;

BEGIN
	IF F.check THEN F.Linear("R") END;
	r.x := 0
END OwnPolicyBad.
