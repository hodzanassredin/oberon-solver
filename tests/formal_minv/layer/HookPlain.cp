MODULE HookPlain;
(* Модуль без Formal (formal-module.md, раздел 19): политика — в слое аннотаций ann/HookPlain.ann
	(как HookTrust, но исходник не трогается). *)

	TYPE
		Hook* = POINTER TO ABSTRACT RECORD END;
		Loader* = PROCEDURE (IN name: ARRAY OF CHAR);

	VAR hook-: Hook; load*: Loader; calls: INTEGER; open*: INTEGER;

	PROCEDURE (h: Hook) Do* (k: INTEGER): INTEGER, NEW, ABSTRACT;

	PROCEDURE Set* (h: Hook);
	BEGIN
		hook := h
	END Set;

BEGIN
	IF load # NIL THEN load("HookPlainDelegate") END
END HookPlain.
