MODULE ThisArr;
(* SYSTEM.THISARRAY(a, n) на месте VAR-параметра открытого массива (docs/findings/sweep_2026-12-26.md, Sql/Mod/DB.cp:449):
	временный открытый массив длины n со свежим содержимым над памятью по адресу a; n >= 0 — обязательство; после вызова
	память и куча забываются. LenOk — LEN(s) = n в вызываемой, LenBad — n может быть отрицательным, ContentBad —
	содержимое неизвестно *)
	IMPORT SYSTEM;

	PROCEDURE Len (VAR s: ARRAY OF CHAR): INTEGER;
	BEGIN
		RETURN LEN(s)
	END Len;

	PROCEDURE First (VAR s: ARRAY OF CHAR): CHAR;
	BEGIN
		IF LEN(s) > 0 THEN RETURN s[0] ELSE RETURN 0X END
	END First;

	PROCEDURE LenOk* (a, n: INTEGER);
	BEGIN
		IF n >= 0 THEN ASSERT(Len(SYSTEM.THISARRAY(a, n)) = n) END
	END LenOk;

	PROCEDURE LenBad* (a, n: INTEGER);
		VAR k: INTEGER;
	BEGIN
		k := Len(SYSTEM.THISARRAY(a, n))
	END LenBad;

	PROCEDURE ContentBad* (a: INTEGER);
	BEGIN
		ASSERT(First(SYSTEM.THISARRAY(a, 4)) = 0X)
	END ContentBad;

END ThisArr.
