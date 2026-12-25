MODULE OwnTake;
(* Извлечение из контейнера (formal-module.md, раздел 15): заём из слота владельца становится владеющим, когда
	тот же слот (по значениям приёмника и индекса) очищен или перезаписан; слот отдаёт объект один раз; вызов
	между чтением и записью снимает происхождение (вызываемая могла вынуть объект сама). Good* — PROVED,
	Bad* — FAIL (обязательства ownership:). *)

	IMPORT F := Formal;

	TYPE
		P* = POINTER TO RECORD v*: INTEGER END;
		Box* = POINTER TO RECORD it: P END;
		Arr* = POINTER TO RECORD a: ARRAY 8 OF P END;

	PROCEDURE Touch (b: Arr);
	BEGIN
		IF b # NIL THEN b.a[0] := NIL END
	END Touch;

	(* поле без индекса: очистка *)
	PROCEDURE GoodClear* (b: Box): P;
		VAR x: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.it; b.it := NIL; RETURN x
	END GoodClear;

	(* перезапись новым объектом: старый вынут *)
	PROCEDURE GoodSwap* (b: Box): P;
		VAR x, y: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.it; NEW(y); b.it := y; RETURN x
	END GoodSwap;

	(* слот массива: индекс сравнивается по значению; перемещение слота в слот — через локальную *)
	PROCEDURE GoodMove* (b: Arr; i, j: INTEGER);
		VAR x: P;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (i >= 0) & (i < 8) & (j >= 0) & (j < 8)) END;
		x := b.a[i]; b.a[i] := NIL; b.a[j] := x
	END GoodMove;

	(* на одной ветви: после слияния — только там, где очищен *)
	PROCEDURE GoodBranch* (b: Arr; c: BOOLEAN): P;
		VAR x: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.a[3];
		IF c THEN b.a[3] := NIL; RETURN x END;
		RETURN NIL
	END GoodBranch;

	(* не очищен: заём вернуть нельзя *)
	PROCEDURE BadNoClear* (b: Box): P;
		VAR x: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.it; RETURN x
	END BadNoClear;

	(* два заёма одного слота: владеющим становится один *)
	PROCEDURE BadTwice* (b: Arr): P;
		VAR x, y: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.a[0]; y := b.a[0]; b.a[0] := NIL; b.a[1] := x; RETURN y
	END BadTwice;

	(* очищен другой слот *)
	PROCEDURE BadOther* (b: Arr; i, j: INTEGER): P;
		VAR x: P;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (i >= 0) & (i < 8) & (j >= 0) & (j < 8)) END;
		x := b.a[i]; b.a[j] := NIL; RETURN x
	END BadOther;

	(* вызов между чтением и очисткой *)
	PROCEDURE BadCall* (b: Arr): P;
		VAR x: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.a[0]; Touch(b); b.a[0] := NIL; RETURN x
	END BadCall;

	(* второй заём того же объекта: после извлечения его происхождение снято, повторная очистка не помогает *)
	PROCEDURE BadAgain* (b: Box): P;
		VAR x, y: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.it; y := b.it; b.it := NIL; b.it := x; b.it := NIL; RETURN y
	END BadAgain;

	(* очистка на одной ветви *)
	PROCEDURE BadBranch* (b: Arr; c: BOOLEAN): P;
		VAR x: P;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.a[3];
		IF c THEN b.a[3] := NIL END;
		RETURN x
	END BadBranch;

	(* в цикле: происхождение снимается в начале итерации *)
	PROCEDURE BadLoop* (b: Arr): P;
		VAR x: P; i: INTEGER;
	BEGIN
		IF F.check THEN F.Requires(b # NIL) END;
		x := b.a[0]; i := 0;
		WHILE i < 2 DO b.a[0] := NIL; INC(i) END;
		RETURN x
	END BadLoop;

BEGIN
	IF F.check THEN
		F.Linear("P");
		F.Owner("Box", "it");
		F.Owner("Arr", "a")
	END
END OwnTake.
