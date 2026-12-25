MODULE SmTokenImpl;
(* Уточнение абстрактной машины-модуля (TASK.md 16.4, docs/discussion/state-machines.md, 4): код хранит токен одним
	числом where (0 — у A, 1 — в пути к B, 2 — у B, 3 — в пути к A); Formal.RefinesModule("SmTokenSpec") и
	Formal.AbsVar("v", e) — функция абстракции по переменным абстрактного модуля. Каждая экспортная процедура —
	шаг SmTokenSpec на месте или разрешённый шаг (охрана и действие из заглушки), тело модуля — начальное
	состояние: PROVED. Свойство абстрактной машины («токен один») доказано в SmTokenSpec — до кода. *)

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
		IF where = 2 THEN where := 3 END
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
	where := 0
END SmTokenImpl.
