MODULE CpUnion;
(* ADR 0012 п. 34: RECORD [union] — поля перекрываются в памяти; модель отдельных полей доказала бы
	ASSERT(u.b = 0) после u.a := 1 (в BlackBox u.b = 1). В своём модуле — ошибка разбора (модуль заблокирован),
	в заглушке — запись без полей. *)

	TYPE
		U = RECORD [union] a, b: INTEGER END;

	PROCEDURE P*;
		VAR u: U;
	BEGIN
		u.b := 0; u.a := 1;
		ASSERT(u.b = 0, 60)
	END P;

END CpUnion.
