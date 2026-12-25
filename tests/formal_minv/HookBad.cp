MODULE HookBad;
(* Инвариант модуля нарушен (formal-module.md, раздел 17): BEGIN не ставит act; Clear обнуляет h;
	Fire зовёт обратный вызов при h = NIL. Ожидается FAIL 3 обязательств инварианта. *)

	IMPORT F := Formal;

	TYPE
		H = POINTER TO RECORD n: INTEGER END;
		Action* = PROCEDURE (k: INTEGER);

	VAR h: H; act: Action;

	PROCEDURE Get* (): INTEGER;
	BEGIN
		RETURN h.n
	END Get;

	PROCEDURE Clear*;
	BEGIN
		h := NIL
	END Clear;

	PROCEDURE Fire* (k: INTEGER);
		VAR t: H;
	BEGIN
		t := h; h := NIL; act(k); h := t
	END Fire;

BEGIN
	IF F.check THEN F.ModuleInv((h # NIL) & (act # NIL)) END;
	NEW(h)
END HookBad.
