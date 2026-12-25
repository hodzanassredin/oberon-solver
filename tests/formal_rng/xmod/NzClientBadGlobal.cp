MODULE NzClientBadGlobal;
(* глобальная импортного типа NzLib.Date (компонента Month [1, 12]) — обнуляемая память, ошибка (код 2);
	заглушка — tests/formal_rng/xmod/nozero/NzLib.def. *)

	IMPORT N := NzLib;

	VAR d: N.Date;

	PROCEDURE P*;
	END P;

END NzClientBadGlobal.
