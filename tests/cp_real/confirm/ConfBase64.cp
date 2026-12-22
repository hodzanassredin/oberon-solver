MODULE ConfBase64;
(** Подтверждение находки CryptoBase64.Decode (docs/findings/active_bb.md): тексты Decode и InitTables
	скопированы из tests/cp_real/CryptoBase64.cp (active_bb Crypto/Mod/Base64.cp, BSD-2) без изменений,
	кроме синонимов AO.SIGNED32 -> INTEGER, AO.SIGNED16 -> SHORTINT (CryptoAosCompat); импорт потоков не нужен. *)

	IMPORT Console, Strings;

	VAR
		etab: ARRAY 64 OF SHORTCHAR;
		dtab: ARRAY 128 OF SHORTINT;

	PROCEDURE Decode* (IN b64 : ARRAY OF SHORTCHAR; VAR image : ARRAY OF SHORTCHAR): INTEGER;
		VAR
			i, d, code, group, ix, len: INTEGER;
			c: SHORTCHAR;


	BEGIN
		len := 0;
		ix := 0;
		group := 0;
		i := 0;
		REPEAT
			c := b64[ix];
			INC(ix)
		UNTIL (c > ' ') OR (c = 0X);
		code := (*WARN CONV CAST*)LONG(dtab[ORD(c)]);
		WHILE code >= 0 DO
			group := group * 64 + code;
			INC(i);
			IF i = 4 THEN
				image[len] := (*WARN CONV CAST*)SHORT(CHR(group DIV 10000H MOD 100H));
				INC(len);
				image[len] := (*WARN CONV CAST*)SHORT(CHR(group DIV 100H MOD 100H));
				INC(len);
				image[len] := (*WARN CONV CAST*)SHORT(CHR(group MOD 100H));
				INC(len);
				group := 0;
				i := 0
			END;
			REPEAT
				c := b64[ix];
				INC(ix)
			UNTIL (c > ' ') OR (c = 0X);
			code := (*WARN CONV CAST*)LONG(dtab[ORD(c)])
		END;
		IF c = '=' THEN
			IF i < 2 THEN
				RETURN (-1)
			END;
			group := group * 64;
			d := 1;
			c := b64[ix];
			IF c = '=' THEN
				group := group * 64;
				d := 2
			END;
			image[len] := (*WARN CONV CAST*)SHORT(CHR(group DIV 10000H));
			INC(len);
			IF d = 1 THEN
				image[len] := (*WARN CONV CAST*)SHORT(CHR(group DIV 100H MOD 100H));
				INC(len)
			END
		ELSIF i > 0 THEN
			RETURN (-1)
		END;
		RETURN len
	END Decode;

	PROCEDURE InitTables ;
		CONST
			letters = 26;
			digits = 10;

		VAR
			i, j: SHORTINT;


	BEGIN
		j := (*WARN CONV CAST*)SHORT(0);
		FOR i := 0 TO letters - 1 DO
			etab[j] := (*WARN CONV CAST*)SHORT(CHR(i + ORD("A")));
			INC(j)
		END;
		FOR i := 0 TO letters - 1 DO
			etab[j] := (*WARN CONV CAST*)SHORT(CHR(i + ORD("a")));
			INC(j)
		END;
		FOR i := 0 TO digits - 1 DO
			etab[j] := (*WARN CONV CAST*)SHORT(CHR(i + ORD("0")));
			INC(j)
		END;
		etab[62] := "+";
		etab[63] := "/";
		FOR i := 0 TO 127 DO
			dtab[i] := (*WARN CONV CAST*)SHORT((-1))
		END;
		FOR i := 0 TO 63 DO
			dtab[ORD(etab[i])] := i
		END
	END InitTables;

	(** байт >= 80X во входе: dtab[ORD(c)] за пределами ARRAY 128 — трап индекса *)
	PROCEDURE DecodeHigh*;
		VAR in: ARRAY 8 OF SHORTCHAR; img: ARRAY 16 OF SHORTCHAR; n: INTEGER; s: ARRAY 16 OF CHAR;
	BEGIN
		in := "QUJD"; in[2] := 0C3X;	(* байт UTF-8 вместо знака Base64 *)
		n := Decode(in, img);
		Strings.IntToString(n, s); Console.WriteStr("Decode = "); Console.WriteStr(s); Console.WriteLn
	END DecodeHigh;

	(** контроль: корректный вход *)
	PROCEDURE DecodeOk*;
		VAR in: ARRAY 8 OF SHORTCHAR; img: ARRAY 16 OF SHORTCHAR; n: INTEGER; s: ARRAY 16 OF CHAR;
	BEGIN
		in := "QUJD"; n := Decode(in, img);
		Strings.IntToString(n, s); Console.WriteStr("Decode = "); Console.WriteStr(s); Console.WriteLn
	END DecodeOk;

BEGIN
	InitTables()
END ConfBase64.
