MODULE ConfSig;
(** Драйвер подтверждения находки 8 (docs/findings/active_bb.md): CryptoSigState.Seal (active_bb Crypto/Mod/SigState.cp:62)
	проверяет LEN(blob) < Head + blen + Tail — при blen около MAX(INTEGER) сумма переносится в отрицательное, проверка
	проходит, и цикл копирования тела трапит индексом blob вместо RETURN FALSE. Нужен body длиной >= 2^31 - 40 байт:
	в этой сборке BlackBox NEW такого массива даёт NIL (Wrap печатает это). Глобальный ARRAY 2^31 - 40 OF SHORTCHAR
	компилируется, но загрузчик модуля отвечает «not enough memory»; локальный — ошибка компилятора «structure too
	large» (стек BlackBox такого кадра не допускает). Big (ADR 0012 п. 54): настоящий массив той же длины в памяти
	из calloc (2 ГБ нулей) с заголовком блока массива BlackBox (раскладка 64-битного блока снята с NEW(p, 100):
	тег — p - 8, адрес последнего элемента — p, адрес первого — p + 16, длина — p + 24, данные — p + 28).
	scripts/cp_confirm.sh компилирует CryptoSigState и его импорты из active_bb (без правок) в .work/bb. *)

	IMPORT S := SYSTEM, Console, Strings, Sig := CryptoSigState, Mem := ConfSigMem;

	TYPE Body = POINTER TO ARRAY OF SHORTCHAR;

	PROCEDURE Show (r: BOOLEAN; len: INTEGER);
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		IF r THEN Console.WriteStr("Seal = TRUE, len = ") ELSE Console.WriteStr("Seal = FALSE, len = ") END;
		Strings.IntToString(len, s); Console.WriteStr(s); Console.WriteLn
	END Show;

	(** Контроль: тело 16 байт, blob 16 байт (нужно 8 + 16 + 32) — отказ FALSE. *)
	PROCEDURE Ok*;
		VAR body, blob: ARRAY 16 OF SHORTCHAR; len: INTEGER; r: BOOLEAN;
	BEGIN
		r := Sig.Seal(Sig.KindLms, body, 16, blob, len); Show(r, len)
	END Ok;

	(** blen = MAX(INTEGER) - 39: Head + blen + Tail = 2^31 -> MIN(INTEGER), проверка длины blob проходит. *)
	PROCEDURE Wrap*;
		CONST blen = MAX(INTEGER) - 39;
		VAR body: POINTER TO ARRAY OF SHORTCHAR; blob: ARRAY 16 OF SHORTCHAR; len: INTEGER; r: BOOLEAN;
	BEGIN
		NEW(body, blen);
		IF body = NIL THEN Console.WriteStr("NEW(body, MAX(INTEGER) - 39) = NIL: input not constructible"); Console.WriteLn; RETURN END;
		r := Sig.Seal(Sig.KindLms, body^, blen, blob, len); Show(r, len)
	END Wrap;

	(** blen = MAX(INTEGER) - 39, тело — массив длины blen вне кучи BlackBox: Seal должен вернуть FALSE (blob 16 байт),
		а трапит индексом blob в цикле копирования (сумма длины перенеслась, проверка прошла). *)
	PROCEDURE Big*;
		CONST blen = MAX(INTEGER) - 39;
		VAR model, body: Body; buf, a, t: S.ADRINT; blob: ARRAY 16 OF SHORTCHAR; len: INTEGER; r: BOOLEAN;
			str: ARRAY 32 OF CHAR;
	BEGIN
		NEW(model, 1); S.GET(S.VAL(S.ADRINT, model) - 8, t);	(* тег массива SHORTCHAR *)
		buf := Mem.calloc(LONG(blen) + 64, 1);
		IF buf = 0 THEN Console.WriteStr("calloc(2^31 + 24) = NULL"); Console.WriteLn; RETURN END;
		a := (buf + 8 + 15) DIV 16 * 16;
		S.PUT(a - 8, t); S.PUT(a, a + 28 + blen - 1); S.PUT(a + 8, LONG(0)); S.PUT(a + 16, a + 28); S.PUT(a + 24, blen);
		body := S.VAL(Body, a);
		Strings.IntToString(LEN(body^), str); Console.WriteStr("LEN(body) = "); Console.WriteStr(str); Console.WriteLn;
		r := Sig.Seal(Sig.KindLms, body^, blen, blob, len); Show(r, len);
		body := NIL; Mem.free(buf)
	END Big;

END ConfSig.
