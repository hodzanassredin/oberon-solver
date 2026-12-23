MODULE ScanFill;
(* ADR 0012 п. 52: кандидаты Houdini «поиск» (FORALL k < i: P(k) из условия цикла) и «заполнение»
   (FORALL k < i: a[k] = E); постусловия — слой ScanFill.ann. Equal, Clear доказаны, Bad* — нет *)
	CONST size = 32;
	TYPE Id = ARRAY size OF BYTE;

	PROCEDURE Equal* (IN a, b: Id): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0;
		WHILE (i < size) & (a[i] = b[i]) DO INC(i) END;
		RETURN i = size
	END Equal;

	PROCEDURE BadEqual* (IN a, b: Id): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 1;
		WHILE (i < size) & (a[i] = b[i]) DO INC(i) END;
		RETURN i = size
	END BadEqual;

	PROCEDURE Clear* (OUT id: Id);
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO size - 1 DO id[i] := 0 END
	END Clear;

	PROCEDURE BadClear* (OUT id: Id);
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO size - 2 DO id[i] := 0 END
	END BadClear;
END ScanFill.
