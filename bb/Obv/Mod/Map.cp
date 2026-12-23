MODULE ObvMap;
(** Хеш-таблица строка -> значение (ANYPTR и/или LONGINT).
	Обход — в порядке вставки, как у dict в Python: детерминированный
	вывод не зависит от хеша. Удаление оставляет дыру в порядке; дыры
	убираются при перестройке таблицы. *)

	CONST
		minCap = 16;
		prime = 2147483629;

	TYPE
		Key* = POINTER TO ARRAY OF CHAR;
		Entry = POINTER TO RECORD
			key: Key;
			val: ANYPTR;
			int: LONGINT;
			hash: INTEGER;
			chain: Entry;
			live: BOOLEAN
		END;
		Map* = POINTER TO RECORD
			heads: POINTER TO ARRAY OF Entry;
			order: POINTER TO ARRAY OF Entry;
			used: INTEGER;	(* занятые места в order, включая удалённые *)
			count: INTEGER
		END;

	VAR
		ops-: LONGINT;	(** символов хеширования ключей и шагов обхода At с запуска: детерминированная мера работы
			(ADR 0012 п. 54, ObvVc.Work) *)

	PROCEDURE Hash (IN s: ARRAY OF CHAR): INTEGER;
		VAR h: LONGINT; i: INTEGER;
	BEGIN
		h := 5381; i := 0;
		WHILE (i < LEN(s)) & (s[i] # 0X) DO h := (h * 131 + ORD(s[i])) MOD prime; INC(i) END;
		INC(ops, i + 1);
		RETURN SHORT(h)
	END Hash;

	PROCEDURE New* (): Map;
		VAR m: Map;
	BEGIN
		NEW(m); NEW(m.heads, minCap); NEW(m.order, minCap); m.used := 0; m.count := 0;
		RETURN m
	END New;

	PROCEDURE (m: Map) Find (IN key: ARRAY OF CHAR; h: INTEGER): Entry, NEW;
		VAR e: Entry;
	BEGIN
		e := m.heads[h MOD LEN(m.heads^)];
		WHILE (e # NIL) & ((e.hash # h) OR (e.key^ # key)) DO e := e.chain END;
		RETURN e
	END Find;

	PROCEDURE (m: Map) Rebuild (cap: INTEGER), NEW;
		VAR old: POINTER TO ARRAY OF Entry; i, n, k: INTEGER; e: Entry;
	BEGIN
		old := m.order; n := m.used;
		NEW(m.heads, cap); NEW(m.order, cap); m.used := 0;
		FOR i := 0 TO n - 1 DO
			e := old[i];
			IF e.live THEN
				k := e.hash MOD cap; e.chain := m.heads[k]; m.heads[k] := e;
				m.order[m.used] := e; INC(m.used)
			END
		END;
		ASSERT(m.used = m.count, 100)
	END Rebuild;

	PROCEDURE (m: Map) Slot (IN key: ARRAY OF CHAR): Entry, NEW;
	(* запись для key; новая — в конец порядка *)
		VAR e: Entry; h, k, cap: INTEGER;
	BEGIN
		h := Hash(key); e := m.Find(key, h);
		IF e = NIL THEN
			IF m.used >= LEN(m.order^) * 3 DIV 4 THEN
				cap := LEN(m.order^);
				IF m.count >= cap DIV 2 THEN cap := cap * 2 END;
				m.Rebuild(cap)
			END;
			NEW(e); NEW(e.key, LEN(key$) + 1); e.key^ := key$; e.hash := h; e.live := TRUE;
			k := h MOD LEN(m.heads^); e.chain := m.heads[k]; m.heads[k] := e;
			m.order[m.used] := e; INC(m.used); INC(m.count)
		END;
		RETURN e
	END Slot;

	PROCEDURE (m: Map) Put* (IN key: ARRAY OF CHAR; val: ANYPTR), NEW;
		VAR e: Entry;
	BEGIN
		e := m.Slot(key); e.val := val
	END Put;

	PROCEDURE (m: Map) PutInt* (IN key: ARRAY OF CHAR; x: LONGINT), NEW;
		VAR e: Entry;
	BEGIN
		e := m.Slot(key); e.int := x
	END PutInt;

	PROCEDURE (m: Map) Has* (IN key: ARRAY OF CHAR): BOOLEAN, NEW;
	BEGIN
		RETURN m.Find(key, Hash(key)) # NIL
	END Has;

	PROCEDURE (m: Map) Get* (IN key: ARRAY OF CHAR): ANYPTR, NEW;
	(** NIL, если ключа нет. *)
		VAR e: Entry;
	BEGIN
		e := m.Find(key, Hash(key));
		IF e = NIL THEN RETURN NIL ELSE RETURN e.val END
	END Get;

	PROCEDURE (m: Map) GetInt* (IN key: ARRAY OF CHAR; OUT x: LONGINT): BOOLEAN, NEW;
		VAR e: Entry;
	BEGIN
		e := m.Find(key, Hash(key));
		IF e = NIL THEN x := 0; RETURN FALSE ELSE x := e.int; RETURN TRUE END
	END GetInt;

	PROCEDURE (m: Map) Delete* (IN key: ARRAY OF CHAR): BOOLEAN, NEW;
		VAR e, p: Entry; h, k: INTEGER;
	BEGIN
		h := Hash(key); k := h MOD LEN(m.heads^);
		e := m.heads[k]; p := NIL;
		WHILE (e # NIL) & ((e.hash # h) OR (e.key^ # key)) DO p := e; e := e.chain END;
		IF e = NIL THEN RETURN FALSE END;
		IF p = NIL THEN m.heads[k] := e.chain ELSE p.chain := e.chain END;
		e.live := FALSE; e.val := NIL; DEC(m.count);
		RETURN TRUE
	END Delete;

	PROCEDURE (m: Map) Count* (): INTEGER, NEW;
	BEGIN
		RETURN m.count
	END Count;

	PROCEDURE (m: Map) Slots* (): INTEGER, NEW;
	(** Верхняя граница индексов для At: 0 <= i < Slots(). *)
	BEGIN
		RETURN m.used
	END Slots;

	PROCEDURE (m: Map) At* (i: INTEGER; OUT key: Key; OUT val: ANYPTR; OUT int: LONGINT): BOOLEAN, NEW;
	(** i-я запись в порядке вставки; FALSE — место удалённой записи. *)
		VAR e: Entry;
	BEGIN
		ASSERT((i >= 0) & (i < m.used), 20);
		e := m.order[i]; INC(ops, 4);
		IF e.live THEN key := e.key; val := e.val; int := e.int; RETURN TRUE
		ELSE key := NIL; val := NIL; int := 0; RETURN FALSE
		END
	END At;

END ObvMap.
