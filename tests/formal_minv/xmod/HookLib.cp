MODULE HookLib;
(* Инвариант модуля, видимый клиентам (formal-module.md, раздел 18): hook- экспортирован только для чтения,
	BEGIN его ставит, Set сохраняет; stubgen переносит «exported invariant: hook # NIL» в HookLib.def. *)

	IMPORT F := Formal;

	TYPE
		Hook* = POINTER TO ABSTRACT RECORD END;
		Std = POINTER TO RECORD (Hook) END;

	VAR hook-: Hook; calls: INTEGER;

	PROCEDURE (h: Hook) Do* (k: INTEGER): INTEGER, NEW, ABSTRACT;

	PROCEDURE (h: Std) Do (k: INTEGER): INTEGER;
	BEGIN
		RETURN k
	END Do;

	PROCEDURE Set* (h: Hook);
	BEGIN
		IF F.check THEN F.Requires(h # NIL) END;
		hook := h
	END Set;

	PROCEDURE Count* (): INTEGER;
	BEGIN
		RETURN calls
	END Count;

	PROCEDURE Init;
		VAR s: Std;
	BEGIN
		NEW(s); hook := s; calls := 0
	END Init;

BEGIN
	IF F.check THEN F.ModuleInv((hook # NIL) & (calls >= 0)) END;
	Init
END HookLib.
