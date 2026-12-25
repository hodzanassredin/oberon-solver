MODULE HookLibBad;
(* Сломанная библиотека: Clear обнуляет hook, видимый клиентам по инварианту — FAIL в самой библиотеке. *)

	IMPORT F := Formal;

	TYPE Hook* = POINTER TO RECORD n*: INTEGER END;

	VAR hook-: Hook;

	PROCEDURE Clear*;
	BEGIN
		hook := NIL
	END Clear;

	PROCEDURE Set* (h: Hook);
	BEGIN
		hook := h
	END Set;

BEGIN
	IF F.check THEN F.ModuleInv(hook # NIL) END;
	NEW(hook)
END HookLibBad.
