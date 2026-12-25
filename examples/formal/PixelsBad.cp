MODULE FormalPixelsBad;
(* Сломанный близнец Pixels (formal-module.md, раздел 16): каждая процедура Bad* — FAIL по обязательству диапазона
	(или индекса массива), Ok* — доказана. *)

	IMPORT F := Formal;

	CONST size = 256;

	TYPE
		Byte* = INTEGER;
		Index* = INTEGER;
		Wide* = INTEGER;	(* диапазон шире массива *)
		Pixel* = POINTER TO RECORD r*: Byte END;

	VAR buf: ARRAY size OF Byte;

	PROCEDURE Put* (i: Index; v: Byte);
	BEGIN
		buf[i] := v
	END Put;

	PROCEDURE Raw (VAR x: INTEGER);
	BEGIN
		x := x * 2
	END Raw;

	(* аргумент вне диапазона: 300 не Byte *)
	PROCEDURE BadArg*;
	BEGIN
		Put(0, 300)
	END BadArg;

	(* v + 1 без проверки: 255 + 1 не Byte *)
	PROCEDURE BadInc* (VAR v: Byte);
	BEGIN
		v := v + 1
	END BadInc;

	(* диапазон Wide шире массива: индекс 256..300 вне buf *)
	PROCEDURE BadIndex* (w: Wide): Byte;
	BEGIN
		RETURN buf[w]
	END BadIndex;

	(* результат вне диапазона *)
	PROCEDURE BadResult* (v: Byte): Byte;
	BEGIN
		RETURN v + 10
	END BadResult;

	(* поле записи: запись вне диапазона *)
	PROCEDURE BadField* (p: Pixel);
	BEGIN
		IF p # NIL THEN p.r := -1 END
	END BadField;

	(* VAR-передача Byte процедуре с INTEGER: после вызова диапазон не гарантирован *)
	PROCEDURE BadVar* (VAR v: Byte);
	BEGIN
		Raw(v)
	END BadVar;

	(* INC без проверки *)
	PROCEDURE BadIncStd* (VAR v: Byte);
	BEGIN
		INC(v)
	END BadIncStd;

	(* проверка во время выполнения: 2 * v не Byte *)
	PROCEDURE BadInRange* (v: Byte);
	BEGIN
		IF F.check THEN F.InRange("Byte", 2 * v) END
	END BadInRange;

	(* то же с проверкой — доказано *)
	PROCEDURE OkInc* (VAR v: Byte);
	BEGIN
		IF v < 255 THEN v := v + 1 END
	END OkInc;

BEGIN
	IF F.check THEN
		F.Range("Byte", 0, 255);
		F.Range("Index", 0, size - 1);
		F.Range("Wide", 0, 300)
	END
END FormalPixelsBad.
