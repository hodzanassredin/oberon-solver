MODULE StrCopy;
(* ADR 0012 п. 52: s$ — строка до 0X, LEN(s$), копия r := s$, сравнение строк CP. *Ok — доказаны, *Bad — нет *)
	TYPE Name = ARRAY 8 OF CHAR; P = POINTER TO ARRAY OF CHAR;

	PROCEDURE Len* (IN s: ARRAY OF CHAR): INTEGER;
	BEGIN
		RETURN LEN(s$)
	END Len;

	PROCEDURE CopyOk* (IN s: ARRAY OF CHAR);
		VAR n: Name; i: INTEGER;
	BEGIN
		i := 0; WHILE (i < LEN(s)) & (i < 7) & (s[i] # 0X) DO INC(i) END;
		IF (i < 7) & (i < LEN(s)) & (s[i] = 0X) THEN n := s$ END
	END CopyOk;

	PROCEDURE CopyBad* (IN s: ARRAY OF CHAR);
		VAR n: Name;
	BEGIN
		n := s$
	END CopyBad;

	PROCEDURE LenBad* (IN s: ARRAY OF CHAR);
	BEGIN
		ASSERT(LEN(s$) # 0)
	END LenBad;

	PROCEDURE LenBad2* (IN s: ARRAY OF CHAR);
	BEGIN
		IF s[0] = 0X THEN ASSERT(LEN(s$) = LEN(s) - 1) END
	END LenBad2;

	PROCEDURE LenOk* (IN s: ARRAY OF CHAR);
	BEGIN
		IF (LEN(s) > 0) & (s[0] = 0X) THEN ASSERT(LEN(s$) = 0) END
	END LenOk;

	PROCEDURE EqBad* (IN a: ARRAY OF CHAR);
		VAR b: Name;
	BEGIN
		b := "ab";
		IF a = b THEN ASSERT(LEN(a) = 8) END
	END EqBad;

	PROCEDURE EqOk* (IN a: ARRAY OF CHAR);
		VAR b: Name;
	BEGIN
		b := "ab";
		IF a = b THEN ASSERT(a[1] = "b") END
	END EqOk;

	PROCEDURE PtrOk* (p: P);
		VAR n: Name;
	BEGIN
		IF (p # NIL) & (LEN(p^) > 0) THEN p[0] := 0X; n := p$ END
	END PtrOk;

	PROCEDURE Pass* (IN s: ARRAY OF CHAR): INTEGER;
	BEGIN
		RETURN Len(s$)
	END Pass;
END StrCopy.
