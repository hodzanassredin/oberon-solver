MODULE SmTokenUse;
(* Клиент модуля 16.3 (TASK.md 16, state-machines.md, 6): контракты шагов SmTokenSpec над его переменными (x-) переносятся
	в заглушку (requires: (hasA = 1)), клиент пишет спецификации над импортными переменными (T.hasA) и зовёт шаги
	по их охранам: Round — PROVED; Wrong зовёт RecvB, когда токен у A (сеть пуста по инварианту): FAIL precondition. *)

	IMPORT F := Formal, T := SmTokenSpec;

	PROCEDURE Round*;
	BEGIN
		IF F.check THEN F.Requires(T.hasA = 1) END;
		T.SendA; T.RecvB; T.SendB; T.RecvA
	END Round;

	PROCEDURE Wrong*;
	BEGIN
		IF F.check THEN F.Requires(T.hasA = 1) END;
		T.RecvB
	END Wrong;

END SmTokenUse.
