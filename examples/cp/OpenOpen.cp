MODULE CpOpenOpen;
(* ADR 0012 п. 42: ARRAY OF ARRAY OF T (параметр, POINTER TO) — тип принимается, значения такого типа верификатор не
	строит: процедура, что их касается, пропускается (SKIPPED), остальные проверяются. Len — прежнее «LEN = 0» дало бы
	ложное доказательство: ни одно ASSERT(…, 60) не должно доказываться. *)

	TYPE
		Grid = POINTER TO ARRAY OF ARRAY OF INTEGER;

	VAR g: Grid; n: INTEGER;

	PROCEDURE Len* (IN s: ARRAY OF ARRAY OF CHAR);
	BEGIN
		ASSERT(LEN(s, 1) = 0, 60)
	END Len;

	PROCEDURE Row* (IN s: ARRAY OF ARRAY OF CHAR): INTEGER;
	BEGIN
		ASSERT(LEN(s[0]) = 0, 60);
		RETURN 0
	END Row;

	PROCEDURE Heap*;
	BEGIN
		IF g # NIL THEN ASSERT(LEN(g[0]) = 0, 60) END
	END Heap;

	PROCEDURE Make*;
	BEGIN
		NEW(g, 3, 4)
	END Make;

	PROCEDURE Other* (i: INTEGER);
		VAR a: ARRAY 4 OF INTEGER;
	BEGIN
		a[i] := 0; n := 1
	END Other;

END CpOpenOpen.
