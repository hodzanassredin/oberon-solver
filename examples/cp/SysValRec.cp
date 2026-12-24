MODULE SysValRec;
(* SYSTEM.VAL(P, a), P = POINTER TO RECORD: объект типа P по адресу a (ADR 0012 п. 57, пилот распределителя ядра).
	Поля — карты кучи P; запись в поле сырой записи забывает карты других записей (объекты разных типов могут
	перекрываться). Good* доказываются, Bad* — нет. AssumedDisjoint доказывается ТОЛЬКО в силу допущения
	«типизированной памяти»: объекты одной записи по разным адресам не пересекаются (здесь оно нарушено). *)
	IMPORT SYSTEM;
	TYPE
		A = POINTER TO RECORD [untagged] f, g: INTEGER END;
		B = POINTER TO RECORD [untagged] h: INTEGER END;

	PROCEDURE GoodSame (x: LONGINT);
		VAR p: A;
	BEGIN
		p := SYSTEM.VAL(A, x);
		IF p # NIL THEN p.f := 1; p.g := 2; ASSERT(p.f = 1, 60); ASSERT(p.g = 2, 61) END
	END GoodSame;

	PROCEDURE GoodRound (p: A);
		VAR q: A;
	BEGIN
		q := SYSTEM.VAL(A, SYSTEM.VAL(LONGINT, p));
		ASSERT(q = p, 60)
	END GoodRound;

	PROCEDURE BadCrossType (x: LONGINT);
		VAR p: A; q: B;
	BEGIN
		p := SYSTEM.VAL(A, x); q := SYSTEM.VAL(B, x);
		IF (p # NIL) & (q.h = 5) THEN p.f := 7; ASSERT(q.h = 5, 60) END	(* q.h и p.f — одна ячейка: не доказывается *)
	END BadCrossType;

	PROCEDURE AssumedDisjoint (x: LONGINT);
		VAR p, q: A;
	BEGIN
		p := SYSTEM.VAL(A, x); q := SYSTEM.VAL(A, x + 4);	(* x + 4 — переполнение LONGINT при x около MAX *)
		IF (p # NIL) & (q # NIL) & (q.f = 5) THEN p.g := 7; ASSERT(q.f = 5, 60) END	(* p.g и q.f — одна ячейка: доказано по допущению *)
	END AssumedDisjoint;

END SysValRec.
