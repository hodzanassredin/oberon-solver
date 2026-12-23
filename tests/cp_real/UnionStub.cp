MODULE CpUnionStub;
(* ADR 0012 п. 34 (гейт): запись [union] из заглушки (tests/cp_real/stubs/CpSysLib.def) — без полей, обращение к полю —
	ошибка семантики (модуль заблокирован), а не модель отдельных полей. *)

	IMPORT L := CpSysLib;

	PROCEDURE P*;
		VAR u: L.U;
	BEGIN
		u.y := 0; u.x := 1;
		ASSERT(u.y = 0, 60)
	END P;

END CpUnionStub.
