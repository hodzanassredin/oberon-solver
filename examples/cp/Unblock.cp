MODULE CpUnblock;
(* ADR 0012 п. 40–46 (разблокировка active_bb). Fwd: тип записи до объявления типа поля (п. 40). Len: LEN(x)
	переменной в константе и длине массива (п. 45) — значение точное: ASSERT(…, 60) доказывается, ASSERT(…, 61)
	нет. Pre: ASSERT(…, 20) с MAX(T) — не предусловие, а проверка (п. 43): у вызывающего Bad (встраивание) —
	FAIL. Post: ASSERT(…, 60) с вызовом не помощника — проверка. Guard: охрана d(T) элемента массива (п. 44).
	Lit: MAX(LONGINT) литералом, ASH в константе, тип ADDRESS (п. 46). *)

	TYPE
		Rec = RECORD t: Pair; n: INTEGER END;
		Pair = RECORD a, b: INTEGER END;
		Node = POINTER TO EXTENSIBLE RECORD END;
		Leaf = POINTER TO RECORD (Node) v: INTEGER END;
		ADDRESS = LONGINT;

	CONST
		big = 9223372036854775807;
		sh = ASH(3, 4) + ASH(-17, -2);

	VAR
		buf: ARRAY 7 OF CHAR;
		nodes: ARRAY 4 OF Node;

	PROCEDURE Fwd* (VAR r: Rec);
	BEGIN
		r.t.a := 1; r.n := 2;
		ASSERT(r.t.a = 1, 60)
	END Fwd;

	PROCEDURE Len*;
		CONST n = LEN(buf);
		VAR loc: ARRAY 3 OF INTEGER; key: ARRAY LEN(loc) * 2 + n OF CHAR;
	BEGIN
		ASSERT(n = 7, 60);
		ASSERT(LEN(key) = 13, 60);
		ASSERT(LEN(key) = 12, 61)
	END Len;

	PROCEDURE Inc (x: INTEGER): INTEGER;
	BEGIN
		ASSERT(x <= MAX(INTEGER) - 1, 20);
		RETURN x + 1
	END Inc;

	PROCEDURE Good* (): INTEGER;
	BEGIN
		RETURN Inc(5)
	END Good;

	PROCEDURE Bad* (): INTEGER;
	BEGIN
		RETURN Inc(MAX(INTEGER))
	END Bad;

	PROCEDURE Two (): INTEGER;
	BEGIN
		RETURN 2
	END Two;

	PROCEDURE Post* (VAR x: INTEGER);
	BEGIN
		x := 1;
		ASSERT(x # Two(), 60)
	END Post;

	PROCEDURE Guard* (i: INTEGER): INTEGER;
		VAR l: Leaf;
	BEGIN
		IF (i >= 0) & (i < LEN(nodes)) & (nodes[i] # NIL) & (nodes[i] IS Leaf) THEN
			l := nodes[i](Leaf); RETURN l.v
		END;
		RETURN 0
	END Guard;

	PROCEDURE Lit*;
		VAR x: LONGINT; a: ADDRESS;
	BEGIN
		x := big; a := 8;
		ASSERT(x = MAX(LONGINT), 60);
		ASSERT(sh = 43, 60);
		ASSERT(a = 8, 60)
	END Lit;

END CpUnblock.
