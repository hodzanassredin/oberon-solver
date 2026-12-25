MODULE Hook;
(* Инвариант модуля (formal-module.md, раздел 17): BEGIN ставит h, процедуры полагаются на h # NIL. *)

	IMPORT F := Formal;

	TYPE
		H = POINTER TO RECORD n: INTEGER END;
		Action* = PROCEDURE (k: INTEGER);

	VAR h: H; act: Action; count: INTEGER;

	PROCEDURE Get* (): INTEGER;
	BEGIN
		RETURN h.n
	END Get;

	PROCEDURE Set* (k: INTEGER);
	BEGIN
		h.n := k
	END Set;

	PROCEDURE Renew*;
		VAR t: H;
	BEGIN
		NEW(t); t.n := h.n; h := t
	END Renew;

	PROCEDURE Default (k: INTEGER);
	BEGIN
		h.n := k; count := k
	END Default;

	PROCEDURE Install* (a: Action);
	BEGIN
		IF a # NIL THEN act := a ELSE act := Default END
	END Install;

	PROCEDURE Fire* (k: INTEGER);
	BEGIN
		act(k); h.n := k
	END Fire;

BEGIN
	IF F.check THEN F.ModuleInv((h # NIL) & (act # NIL)) END;
	NEW(h); act := Default
END Hook.
