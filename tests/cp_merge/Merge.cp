MODULE CpMerge;
(* ADR 0012 п. 40: заглушки одного модуля из двух каталогов --stubs сливаются — объявления первой приоритетнее,
	недостающие берутся из следующих. Bad: предусловие Of из ручной заглушки — FAIL; Hex: ToHex — из второй;
	вызов без контракта пишет s: ASSERT(…, 60) не доказывается. *)

	IMPORT CasHash;

	PROCEDURE Bad* (IN d: ARRAY OF BYTE);
		VAR id: CasHash.Id;
	BEGIN
		CasHash.Of(d, 0, LEN(d) + 1, id)
	END Bad;

	PROCEDURE Hex* (IN id: CasHash.Id);
		VAR s: ARRAY 65 OF CHAR;
	BEGIN
		s[0] := 0X; CasHash.ToHex(id, s);
		ASSERT(s[0] = 0X, 60)
	END Hex;

END CpMerge.
