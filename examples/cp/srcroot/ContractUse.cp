MODULE ContractUse;
(* Модуль B: вызовы ContractLib проверяются по контрактам из её исходника (заглушка генерируется на лету:
	bin/obv verify ContractUse.cp --src-root examples/cp/srcroot). *)

	IMPORT L := ContractLib;

	PROCEDURE Use*;
		VAR c, q, x: INTEGER;
	BEGIN
		c := L.Clamp(500);
		q := L.Div(10, c + 1);	(* c + 1 > 0 — из ensures Clamp *)
		x := 5; L.Inc(x);
		ASSERT(x <= L.max, 200)	(* из ensures Inc (ASSERT 60) *)
	END Use;

END ContractUse.
