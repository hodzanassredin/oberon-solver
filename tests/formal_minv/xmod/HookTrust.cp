MODULE HookTrust;
(* Инвариант на доверии (formal-module.md, раздел 18): hook ставит делегат, которого BEGIN грузит по имени
	(как Os: Kernel.LoadMod("LinOs") -> LinOs.BEGIN -> Os.Set) — телом модуля это не доказать. *)

	IMPORT F := Formal;

	TYPE
		Hook* = POINTER TO ABSTRACT RECORD END;
		Loader* = PROCEDURE (IN name: ARRAY OF CHAR);

	VAR hook-: Hook; load*: Loader;

	PROCEDURE (h: Hook) Do* (k: INTEGER): INTEGER, NEW, ABSTRACT;

	PROCEDURE Set* (h: Hook);
	BEGIN
		IF F.check THEN F.Requires(h # NIL) END;
		hook := h
	END Set;

BEGIN
	IF F.check THEN F.ModuleInvTrusted(hook # NIL, "set by the delegate that BEGIN loads by name") END;
	IF load # NIL THEN load("HookTrustDelegate") END
END HookTrust.
