MODULE RngLib;
(* Библиотека с диапазонами (formal-module.md, раздел 16): stubgen переносит Formal.Range в RngLib.def аннотацией
	«range: T lo hi» модульного уровня, а предусловия параметров и постусловия результатов — контрактами;
	по ним проверяются клиенты (RngClient, RngClientBad). *)

	IMPORT F := Formal;

	CONST size* = 256;

	TYPE
		Byte* = INTEGER;
		Index* = INTEGER;

	VAR buf: ARRAY size OF Byte;

	PROCEDURE Put* (i: Index; v: Byte);
	BEGIN
		buf[i] := v
	END Put;

	PROCEDURE Get* (i: Index): Byte;
	BEGIN
		RETURN buf[i]
	END Get;

	PROCEDURE Clamp* (x: INTEGER): Byte;
	BEGIN
		IF x < 0 THEN RETURN 0 ELSIF x > 255 THEN RETURN 255 ELSE RETURN x END
	END Clamp;

BEGIN
	IF F.check THEN
		F.Range("Byte", 0, 255);
		F.Range("Index", 0, size - 1)
	END
END RngLib.
