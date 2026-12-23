MODULE CpLoopInv;
(* ADR 0012 п. 7 (вывод инвариантов цикла режима --safety): кандидаты Houdini из условия цикла (x < E — x <= E),
	из ведущих ASSERT (предусловия), счётчики с постоянным шагом (x - x0 и пары cy * (x - x0) = cx * (y - y0)),
	убывание варианта только при истинных флагах условия (досрочный RETURN, CpLower: cpRet), запись p[i] / p.f
	меняет только свою карту кучи. Хорошие процедуры должны доказываться целиком; в плохих (имена на Bad) ошибка
	настоящая и не должна доказываться: FAIL или UNKNOWN, но не PASS. *)

	TYPE
		Block = POINTER TO ARRAY OF BYTE;
		Item = POINTER TO RECORD next: Item; data: Block END;

	PROCEDURE Scan* (IN name: ARRAY OF CHAR): BOOLEAN;
	(* граница i <= LEN(name) после цикла с досрочным RETURN; завершение — LEN(name) - i при ~cpRet *)
		VAR i: INTEGER;
	BEGIN
		i := 0;
		WHILE (i < LEN(name)) & (i < 64) & (name[i] # 0X) DO
			IF name[i] = "/" THEN RETURN FALSE END;
			INC(i)
		END;
		RETURN (i > 0) & ((i = LEN(name)) OR (name[i] = 0X))
	END Scan;

	PROCEDURE Hex* (IN s: ARRAY OF CHAR; OUT ok: BOOLEAN);
	(* флаг ok в условии: путь ok := FALSE не меняет i — цикл всё равно выходит *)
		VAR i: INTEGER;
	BEGIN
		ok := TRUE; i := 0;
		WHILE ok & (i < 32) DO
			IF (i < LEN(s)) & (s[i] >= "0") & (s[i] <= "9") THEN INC(i) ELSE ok := FALSE END
		END
	END Hex;

	PROCEDURE Copy* (IN data: ARRAY OF BYTE; len: INTEGER);
	(* it.data[i] := … пишет только $data носителя: it.data и LEN(it.data) переживают цикл *)
		VAR it: Item; i: INTEGER;
	BEGIN
		ASSERT((len > 0) & (len <= LEN(data)), 20);
		NEW(it); NEW(it.data, len);
		FOR i := 0 TO len - 1 DO it.data[i] := data[i] END
	END Copy;

	PROCEDURE Words* (IN m: ARRAY OF BYTE; beg: INTEGER): INTEGER;
	(* beg растёт на 4 за шаг i: инвариант beg - beg0 = 4 * (i - i0) *)
		VAR i, s: INTEGER;
	BEGIN
		ASSERT((beg >= 0) & (beg <= LEN(m) - 64), 20);
		s := 0;
		FOR i := 0 TO 15 DO
			s := m[beg] + m[beg + 3];
			INC(beg, 4)
		END;
		RETURN s
	END Words;

	PROCEDURE Blocks* (IN data: ARRAY OF BYTE; beg, len: INTEGER): INTEGER;
	(* предусловие len <= LEN(data) - beg — инвариант цикла, что сдвигает beg и len *)
		VAR s: INTEGER;
	BEGIN
		ASSERT((beg >= 0) & (len >= 0), 20); ASSERT(len <= LEN(data) - beg, 21);
		s := 0;
		WHILE len >= 64 DO s := data[beg + 63]; INC(beg, 64); DEC(len, 64) END;
		RETURN s
	END Blocks;

	PROCEDURE BadScan* (IN name: ARRAY OF CHAR): CHAR;
	(* после цикла i = LEN(name) возможно: name[i] — настоящий выход за границу *)
		VAR i: INTEGER;
	BEGIN
		i := 0;
		WHILE (i < LEN(name)) & (name[i] # 0X) DO INC(i) END;
		RETURN name[i]
	END BadScan;

	PROCEDURE BadWords* (IN m: ARRAY OF BYTE; beg: INTEGER): INTEGER;
	(* граница на одно слово меньше нужной: m[beg + 3] на последнем шаге за концом *)
		VAR i, s: INTEGER;
	BEGIN
		ASSERT((beg >= 0) & (beg <= LEN(m) - 61), 20);
		s := 0;
		FOR i := 0 TO 15 DO
			s := m[beg + 3];
			INC(beg, 4)
		END;
		RETURN s
	END BadWords;

	PROCEDURE BadLoop* (n: INTEGER): INTEGER;
	(* при n < 0 цикл не завершается: флаг done не помогает, вариант не убывает *)
		VAR i: INTEGER; done: BOOLEAN;
	BEGIN
		i := 0; done := FALSE;
		WHILE ~done & (i # n) DO INC(i); IF i > 1000 THEN i := 0 END END;
		RETURN i
	END BadLoop;

END CpLoopInv.
