MODULE ShClientBad;
(* Плохой клиент займов ShLib: Copy(x, x) и Swap(x, x) — один объект в исключительном и другом заёме; повторная
	передача в модуль без политики (ShPlain: линейный аргумент забирается). 3 FAIL (ownership). *)

	IMPORT F := Formal, L := ShLib, P := ShPlain;

	PROCEDURE CopySelf* (x: L.Item);
	BEGIN
		IF F.check THEN F.Requires(x # NIL) END;
		L.Copy(x, x)
	END CopySelf;

	PROCEDURE SwapSelf* (x: L.Item);
	BEGIN
		IF F.check THEN F.Requires(x # NIL) END;
		L.Swap(x, x)
	END SwapSelf;

	PROCEDURE DoubleKeep* (x: L.Item);
	BEGIN
		P.Keep(x); P.Keep(x)	(* ShPlain без политики: первая передача забирает x *)
	END DoubleKeep;

END ShClientBad.
