MODULE CpDialect;
(* ADR 0012: конструкции CP, что понижаются до подмножества: ранний RETURN, LOOP/EXIT, WITH,
   методы со статической диспетчеризацией, LONGINT/SHORTINT/BYTE, SYSTEM.ROT/LSH, `$`, IN/OUT. *)

	IMPORT S := SYSTEM;

	TYPE
		Node* = POINTER TO EXTENSIBLE RECORD key-: INTEGER END;
		Leaf* = POINTER TO RECORD (Node) val: INTEGER END;
		Buf* = RECORD n-: INTEGER; a: ARRAY 16 OF INTEGER END;

	PROCEDURE Find* (IN a: ARRAY OF INTEGER; x: INTEGER): INTEGER;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO LEN(a) - 1 DO
			IF a[i] = x THEN RETURN i END
		END;
		RETURN -1
	END Find;

	PROCEDURE Scan* (IN a: ARRAY OF INTEGER): INTEGER;
		VAR i: INTEGER;
	BEGIN
		i := 0;
		LOOP
			IF i >= LEN(a) THEN EXIT END;
			IF a[i] < 0 THEN EXIT END;
			INC(i)
		END;
		RETURN i
	END Scan;

	PROCEDURE Val* (n: Node): INTEGER;
		VAR r: INTEGER;
	BEGIN
		ASSERT(n # NIL, 20);
		WITH n: Leaf DO r := n.val
		ELSE r := n.key
		END;
		RETURN r
	END Val;

	PROCEDURE (VAR b: Buf) Put* (x: INTEGER), NEW;
	BEGIN
		ASSERT(b.n >= 0, 20); ASSERT(b.n < LEN(b.a), 21);
		b.a[b.n] := x; INC(b.n)
	END Put;

	PROCEDURE Fill* (OUT b: Buf);
	BEGIN
		b.n := 0;
		b.Put(1); b.Put(2);
		ASSERT(b.n = 2, 60)
	END Fill;

	PROCEDURE Wide* (x: INTEGER): LONGINT;
	BEGIN
		RETURN LONG(x) * LONG(x)
	END Wide;

	PROCEDURE Narrow* (x: INTEGER): BYTE;
	BEGIN
		ASSERT((x >= -128) & (x <= 127), 20);
		RETURN SHORT(SHORT(x))
	END Narrow;

	PROCEDURE Mix* (h: SET; k: INTEGER): SET;
	BEGIN
		RETURN S.ROT(h, 5) / S.VAL(SET, S.LSH(k, 3))
	END Mix;

	PROCEDURE Len* (IN s: ARRAY OF CHAR): INTEGER;
		VAR t: ARRAY 8 OF CHAR;
	BEGIN
		t := "abc";
		RETURN LEN(t$)
	END Len;

END CpDialect.
