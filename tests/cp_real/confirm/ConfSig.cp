MODULE ConfSig;
(** Драйвер подтверждения находки 8 (docs/findings/active_bb.md): CryptoSigState.Seal (active_bb Crypto/Mod/SigState.cp:62)
	проверяет LEN(blob) < Head + blen + Tail — при blen около MAX(INTEGER) сумма переносится в отрицательное, проверка
	проходит, и цикл копирования тела трапит индексом blob вместо RETURN FALSE. Нужен body длиной >= 2^31 - 40 байт:
	в этой сборке BlackBox NEW такого массива даёт NIL (Wrap печатает это) — находка не достижима, не подтверждена.
	scripts/cp_confirm.sh компилирует CryptoSigState и его импорты из active_bb (без правок) в .work/bb. *)

	IMPORT Console, Strings, Sig := CryptoSigState;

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

END ConfSig.
