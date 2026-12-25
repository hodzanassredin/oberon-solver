MODULE SmTokenImplBad;
(* Сломанный двойник SmTokenImpl (TASK.md 16.4): две FAIL — Back переносит токен от B прямо к A, минуя сеть (нет такого
	шага SmTokenSpec: "machine: refines step Back"), тело модуля начинает с токеном у B ("machine: refines init"). *)

	IMPORT F := Formal;

	VAR where: INTEGER;

	PROCEDURE Is (w, k: INTEGER): INTEGER;	(* 1, если w = k *)
	BEGIN
		IF F.check THEN F.Pure END;
		IF w = k THEN RETURN 1 ELSE RETURN 0 END
	END Is;

	PROCEDURE Pass*;	(* A отдаёт токен в сеть *)
	BEGIN
		IF where = 0 THEN where := 1 END
	END Pass;

	PROCEDURE Arrive*;	(* токен доходит до получателя *)
	BEGIN
		IF where = 1 THEN where := 2 ELSIF where = 3 THEN where := 0 END
	END Arrive;

	PROCEDURE Back*;	(* B отдаёт токен *)
	BEGIN
		IF where = 2 THEN where := 0 END
	END Back;

	PROCEDURE AtA* (): BOOLEAN;	(* запрос: шаг на месте *)
	BEGIN
		RETURN where = 0
	END AtA;

BEGIN
	IF F.check THEN
		F.ModuleInv((where >= 0) & (where <= 3));
		F.RefinesModule("SmTokenSpec");
		F.AbsVar("hasA", Is(where, 0)); F.AbsVar("netAB", Is(where, 1));
		F.AbsVar("hasB", Is(where, 2)); F.AbsVar("netBA", Is(where, 3))
	END;
	where := 2
END SmTokenImplBad.
