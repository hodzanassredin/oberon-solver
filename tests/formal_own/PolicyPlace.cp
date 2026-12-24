MODULE OwnPolicyPlace;
(* Formal.Linear в теле процедуры: политика — только первым блоком BEGIN модуля (rc 2). *)

	IMPORT F := Formal;

	TYPE P* = POINTER TO RECORD x*: INTEGER END;

	PROCEDURE Q* (p: P);
	BEGIN
		IF F.check THEN F.Linear("P") END
	END Q;

END OwnPolicyPlace.
