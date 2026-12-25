MODULE TrapReg;
(* Регистрация обработчика без контракта (как ActorV.OnTrap): процедура только запоминается, но заглушка
	этого не говорит — клиент считает, что вызов может сразу позвать обработчик (раздел 17). *)

	TYPE Hook* = PROCEDURE;

	VAR hooks: ARRAY 8 OF Hook; n: INTEGER;

	PROCEDURE OnTrap* (h: Hook);
	BEGIN
		IF n < LEN(hooks) THEN hooks[n] := h; INC(n) END
	END OnTrap;

END TrapReg.
