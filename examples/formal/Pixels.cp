MODULE FormalPixels;
(* Диапазоны через Formal (formal-module.md, раздел 16; type-system-extensions.md, раздел 5): политика модуля —
	первым блоком IF Formal.check в BEGIN. Byte и Index для компилятора — обычный INTEGER; верификатор смотрит на
	ОБЪЯВЛЕННЫЙ тип: запись в Byte/Index — обязательство, чтение — факт, параметр — предусловие (его доказывает
	вызывающий), результат — постусловие. Предусловий Requires(0 <= i) & (i < 256) нет ни в одной процедуре. *)

	IMPORT F := Formal;

	CONST size* = 256; max = 255;

	TYPE
		Byte* = INTEGER;
		Index* = INTEGER;
		Pixel* = POINTER TO RECORD r*, g*, b*: Byte END;

	VAR
		buf: ARRAY size OF Byte;
		last: Index;

	(* индекс в пределах — из диапазона Index; v — из диапазона Byte *)
	PROCEDURE Put* (i: Index; v: Byte);
	BEGIN
		buf[i] := v; last := i
	END Put;

	(* чтение элемента — факт: результат в Byte без проверок *)
	PROCEDURE Get* (i: Index): Byte;
	BEGIN
		RETURN buf[i]
	END Get;

	(* v * v не переполняется: v из Byte; buf[last] — факт для глобальной last *)
	PROCEDURE Square* (v: Byte): INTEGER;
	BEGIN
		RETURN v * v + buf[last]
	END Square;

	(* насыщение: v + 1 только при v < max *)
	PROCEDURE Inc* (VAR v: Byte);
	BEGIN
		IF v < max THEN v := v + 1 END
	END Inc;

	(* яркость: поля записи — факт при чтении, (r + g + b) DIV 3 в Byte *)
	PROCEDURE Gray* (p: Pixel): Byte;
	BEGIN
		IF p = NIL THEN RETURN 0 END;
		RETURN (p.r + p.g + p.b) DIV 3
	END Gray;

	(* цикл: неявный инвариант для i (Index), запись buf[i] доказана диапазоном Byte результата Gray *)
	PROCEDURE Fill* (p: Pixel);
		VAR i: Index;
	BEGIN
		i := 0;
		WHILE i < max DO
			buf[i] := Gray(p); INC(i)
		END;
		buf[i] := 0
	END Fill;

	(* VAR-передача поля своего типа: Inc гарантирует диапазон (постусловие) *)
	PROCEDURE Brighten* (p: Pixel);
	BEGIN
		IF p # NIL THEN Inc(p.r); Inc(p.g); Inc(p.b) END
	END Brighten;

	(* проверка во время выполнения (Formal.check = TRUE): Formal.InRange; верификатор её доказывает *)
	PROCEDURE Avg* (a, b: Byte): Byte;
		VAR r: Byte;
	BEGIN
		IF F.check THEN F.InRange("Byte", a); F.InRange("Byte", b) END;
		r := (a + b) DIV 2;
		IF F.check THEN F.InRange("Byte", r) END;
		RETURN r
	END Avg;

	PROCEDURE Clear*;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO size - 1 DO buf[i] := 0 END; last := 0
	END Clear;

BEGIN
	IF F.check THEN
		F.Range("Byte", 0, max);
		F.Range("Index", 0, size - 1)
	END
END FormalPixels.
