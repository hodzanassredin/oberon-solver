MODULE VarDeref;
(* p^ на месте VAR ARRAY OF BYTE параметра метода по контракту: обратная запись после вызова сравнивает длину до и после;
	длина размещённого массива после вызова чужого кода прежняя (карта $len не хавочится) — Pump, Pump2 доказаны.
	Copy: настоящее копирование p^ := q^ после вызова по-прежнему требует LEN(q^) <= LEN(p^) — FAIL;
	Copy2: после проверки длин до вызова — доказано (длины не меняются вызовом) *)
	TYPE S = POINTER TO ABSTRACT RECORD END; B = POINTER TO ARRAY OF BYTE;
	VAR buf: B;
	PROCEDURE (s: S) Out (VAR x: ARRAY OF BYTE; OUT n: INTEGER), NEW, ABSTRACT;
	PROCEDURE Pump* (s: S; p: B);
		VAR n: INTEGER;
	BEGIN
		IF (s # NIL) & (p # NIL) THEN s.Out(p^, n) END
	END Pump;
	PROCEDURE Pump2* (s: S);
		VAR n: INTEGER;
	BEGIN
		IF (s # NIL) & (buf # NIL) THEN s.Out(buf^, n) END
	END Pump2;
	PROCEDURE Copy* (s: S; p, q: B);
		VAR n: INTEGER;
	BEGIN
		IF (s # NIL) & (p # NIL) & (q # NIL) THEN s.Out(p^, n); p^ := q^ END
	END Copy;
	PROCEDURE Copy2* (s: S; p, q: B);
		VAR n: INTEGER;
	BEGIN
		IF (s # NIL) & (p # NIL) & (q # NIL) & (LEN(q^) <= LEN(p^)) THEN s.Out(p^, n); p^ := q^ END
	END Copy2;
BEGIN NEW(buf, 64)
END VarDeref.
