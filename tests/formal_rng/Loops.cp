MODULE Loops;
(* Диапазоны в циклах (formal-module.md, раздел 16): локальные и параметры с диапазоном, которые меняет цикл, —
	неявный инвариант (локальная — если ей уже было присваивание раньше по тексту); переменная FOR — запись.
	Good* доказаны, Bad* — FAIL. *)

	IMPORT F := Formal;

	TYPE Small* = INTEGER;

	VAR tab: ARRAY 10 OF INTEGER; g: Small;

	PROCEDURE GoodWhile* (): INTEGER;
		VAR i: Small; s: INTEGER;
	BEGIN
		i := 0; s := 0;
		WHILE i < 9 DO s := s + tab[i]; i := i + 1 END;
		RETURN tab[i]
	END GoodWhile;

	PROCEDURE GoodRepeat*;
		VAR i: Small;
	BEGIN
		i := 9;
		REPEAT tab[i] := 0; DEC(i) UNTIL i = 0
	END GoodRepeat;

	PROCEDURE GoodFor*;
		VAR i: Small;
	BEGIN
		FOR i := 0 TO 9 DO tab[i] := i END
	END GoodFor;

	(* v присваивается только в цикле: инварианта нет, факт — от записи *)
	PROCEDURE GoodFresh*;
		VAR k: INTEGER; v: Small;
	BEGIN
		k := 0;
		WHILE k < 10 DO v := k MOD 10; tab[v] := k; INC(k) END
	END GoodFresh;

	(* глобальная: факт при чтении, инвариант цикла *)
	PROCEDURE GoodGlobal*;
	BEGIN
		WHILE g > 0 DO tab[g] := 1; g := g - 1 END
	END GoodGlobal;

	PROCEDURE BadFor*;
		VAR i: Small;
	BEGIN
		FOR i := 0 TO 10 DO tab[i] := i END
	END BadFor;

	PROCEDURE BadWhile*;
		VAR i: Small;
	BEGIN
		i := 0;
		WHILE i < 10 DO i := i + 1 END
	END BadWhile;

BEGIN
	IF F.check THEN F.Range("Small", 0, 9) END
END Loops.
