MODULE CpAnyPtr;
(* ANYPTR/ANYREC и константные выражения CP (ADR 0012 п. 22–25).
	Get: p IS Node — проверка тега, индекс a[p(Node).v] не ограничен — находка. Guard: охрана p(Node) — находка.
	Handle: IN msg: ANYREC — варианты динамического типа (Ext, Msg, ANYREC): ветка Ext достижима — находка (раньше
	IN-запись считалась точного статического типа, и a[5] «доказывался»). Store: Node в ANYPTR без охраны.
	Consts: 0DX + 0AX, LEN строки (2), MAX(INTEGER) DIV 8 + 1, SIZE(LONGINT) (8), LEN(Buf) (10), MAX(SHORTCHAR) (0FFX). *)

	CONST crlf = 0DX + 0AX; n = LEN(crlf); h = MAX(INTEGER) DIV 8 + 1; sz = SIZE(LONGINT); top = MAX(SHORTCHAR);

	TYPE
		Node = POINTER TO RECORD v: INTEGER END;
		Msg = RECORD a: INTEGER END;
		Ext = RECORD (Msg) b: INTEGER END;
		Buf = ARRAY 10 OF CHAR;

	VAR g: ANYPTR; arr: ARRAY LEN(Buf) OF INTEGER; tab: ARRAY 256 OF INTEGER;

	PROCEDURE Get (p: ANYPTR): INTEGER;
		VAR a: ARRAY 3 OF INTEGER;
	BEGIN
		IF p IS Node THEN RETURN a[p(Node).v] END;
		RETURN 0
	END Get;

	PROCEDURE Guard (p: ANYPTR): INTEGER;
	BEGIN
		RETURN p(Node).v
	END Guard;

	PROCEDURE Store (x: Node);
	BEGIN
		g := x
	END Store;

	PROCEDURE Handle (IN msg: ANYREC): INTEGER;
		VAR a: ARRAY 3 OF INTEGER;
	BEGIN
		IF msg IS Ext THEN RETURN a[5] END;
		RETURN 0
	END Handle;

	PROCEDURE Consts (): INTEGER;
		VAR a: ARRAY 3 OF INTEGER; x: INTEGER;
	BEGIN
		ASSERT(h = 268435456); ASSERT(sz = 8); ASSERT(ORD(top) = 255); ASSERT(ORD(MAX(SHORTCHAR)) = 255);
		x := a[n]; x := arr[9]; x := tab[ORD(top)];
		RETURN x
	END Consts;

END CpAnyPtr.
