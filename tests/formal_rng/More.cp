MODULE More;
(* Диапазоны (TASK.md 13.11, хвосты): VAR-аргументы функций в условиях IF/WHILE/CASE, LOOP с EXIT (сводится к
	WHILE — неявный инвариант), вызовы через процедурные переменные с формальными диапазонного типа.
	Good* доказаны, Bad* — FAIL (range). *)

	IMPORT F := Formal;

	TYPE
		Small* = INTEGER;
		Op* = PROCEDURE (x: Small): INTEGER;
		Upd* = PROCEDURE (VAR x: Small);

	VAR tab: ARRAY 10 OF INTEGER; op: Op; up: Upd;

	PROCEDURE Bump (VAR x: Small): BOOLEAN;
	BEGIN
		IF x < 9 THEN INC(x) END;
		RETURN x = 9
	END Bump;

	PROCEDURE Spoil (VAR x: INTEGER): BOOLEAN;
	BEGIN
		x := x + 1;
		RETURN x > 0
	END Spoil;

	(* VAR того же диапазонного типа: функция обязана вернуть значение в диапазоне. Функции с VAR-параметрами в
		выражениях VC контрактного режима не поддерживает (процедура пропускается), проверки видны в --safety *)
	PROCEDURE GoodCond*;
		VAR i: Small;
	BEGIN
		i := 0;
		IF Bump(i) THEN tab[i] := 1 ELSIF Bump(i) THEN tab[i] := 2 ELSE tab[i] := 3 END
	END GoodCond;

	(* VAR формальному INTEGER в условии: после вызова — проверка *)
	PROCEDURE BadCondIf*;
		VAR i: Small;
	BEGIN
		i := 9;
		IF Spoil(i) THEN tab[0] := 1 END
	END BadCondIf;

	PROCEDURE BadCondWhile*;
		VAR i: Small;
	BEGIN
		i := 9;
		WHILE Spoil(i) & (i < 20) DO tab[0] := 1 END
	END BadCondWhile;

	PROCEDURE GoodLoop* (): INTEGER;
		VAR i: Small;
	BEGIN
		i := 0;
		LOOP
			IF i >= 9 THEN EXIT END;
			i := i + 1
		END;
		RETURN tab[i]
	END GoodLoop;

	PROCEDURE BadLoop*;
		VAR i: Small;
	BEGIN
		i := 0;
		LOOP
			i := i + 1;
			IF i >= 10 THEN EXIT END
		END
	END BadLoop;

	(* процедурная переменная: VAR того же типа — допущение после вызова; значение — проверка до вызова *)
	PROCEDURE GoodProcVar* (k: Small): INTEGER;
		VAR i: Small; r: INTEGER;
	BEGIN
		r := 0;
		IF up # NIL THEN i := 0; up(i); tab[i] := 1 END;
		IF op # NIL THEN r := op(k) END;
		RETURN r
	END GoodProcVar;

	PROCEDURE BadProcVar* (k: INTEGER): INTEGER;
		VAR r: INTEGER;
	BEGIN
		r := 0;
		IF op # NIL THEN r := op(k) END;
		RETURN r
	END BadProcVar;

BEGIN
	IF F.check THEN F.Range("Small", 0, 9) END
END More.
