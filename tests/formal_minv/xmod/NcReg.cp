MODULE NcReg;
(* Регистрация обработчика с Formal.NoCallback (как ActorV.OnTrap): процедура только запоминается; верификатор
	доказывает, что OnTrap не зовёт процедурные значения и чужой код, stubgen пишет nocallback в .def (раздел 17).
	Fire зовёт сохранённые обработчики — у неё пометки нет. *)

	IMPORT F := Formal;

	TYPE Hook* = PROCEDURE;

	VAR hooks: ARRAY 8 OF Hook; n: INTEGER;

	PROCEDURE Store (h: Hook);
	BEGIN
		IF n < LEN(hooks) THEN hooks[n] := h; INC(n) END
	END Store;

	PROCEDURE OnTrap* (h: Hook);
	BEGIN
		IF F.check THEN F.NoCallback END;
		Store(h)	(* своя процедура: те же правила, транзитивно *)
	END OnTrap;

	PROCEDURE Fire*;
	BEGIN
		IF (n > 0) & (hooks[n - 1] # NIL) THEN hooks[n - 1] END
	END Fire;

BEGIN
	IF F.check THEN F.ModuleInv((n >= 0) & (n <= 8)) END
END NcReg.
