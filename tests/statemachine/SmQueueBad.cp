MODULE SmQueueBad;
(* Сломанный двойник SmQueue: три FAIL — Clear сбрасывает очередь из n > 1 сразу в 0 (нет такого шага:
	postcondition #1 of Clear), PutTwo кладёт два элемента за шаг (postcondition #1 of PutTwo), тело модуля
	начинает с одного «призрачного» элемента (machine: refines init).
	Уточнение (TASK.md 16.4, docs/discussion/state-machines.md): кольцевой буфер (head, tail) уточняет абстрактную
	машину «очередь из n элементов, 0 <= n <= Cap»: шаги Put (n -> n + 1), Take (n -> n - 1) и шаг на месте.
	Функция абстракции Abs(head, tail) = tail - head; отношение шага Next и начальное состояние Init — функции
	Formal.Pure. Formal.Refines: каждая экспортная процедура — разрешённый шаг (ensures Next(old(Abs), Abs));
	Formal.RefinesInit: тело модуля даёт начальное состояние. Индуктивный инвариант кода — Formal.ModuleInv. *)

	IMPORT F := Formal;

	CONST Cap = 8; Lim = 1000000;

	VAR buf: ARRAY Cap OF INTEGER; head, tail: INTEGER;

	PROCEDURE Abs (h, t: INTEGER): INTEGER;
	BEGIN
		IF F.check THEN F.Pure END;
		RETURN t - h
	END Abs;

	PROCEDURE Next (a0, a1: INTEGER): BOOLEAN;
	BEGIN
		IF F.check THEN F.Pure END;
		RETURN (a1 = a0) OR (a0 < Cap) & (a1 = a0 + 1) OR (a0 > 0) & (a1 = a0 - 1)
	END Next;

	PROCEDURE Init (a: INTEGER): BOOLEAN;
	BEGIN
		IF F.check THEN F.Pure END;
		RETURN a = 0
	END Init;

	PROCEDURE Put* (x: INTEGER);
	BEGIN
		IF (tail - head < Cap) & (tail < Lim - 1) THEN buf[tail MOD Cap] := x; INC(tail) END
	END Put;

	PROCEDURE Take* (): INTEGER;
		VAR x: INTEGER;
	BEGIN
		x := 0;
		IF tail > head THEN x := buf[head MOD Cap]; INC(head);
			IF head = tail THEN head := 0; tail := 0 END	(* пустая: сдвиг к нулю — шаг на месте для абстракции *)
		END;
		RETURN x
	END Take;

	PROCEDURE Clear*;
	BEGIN
		head := 0; tail := 0
	END Clear;

	PROCEDURE PutTwo* (x: INTEGER);
	BEGIN
		IF (tail - head < Cap - 1) & (tail < Lim - 2) THEN buf[tail MOD Cap] := x; buf[(tail + 1) MOD Cap] := x; INC(tail, 2) END
	END PutTwo;

	PROCEDURE Count* (): INTEGER;
	BEGIN
		RETURN tail - head
	END Count;

BEGIN
	IF F.check THEN
		F.ModuleInv((0 <= head) & (head <= tail) & (tail - head <= Cap) & (tail < Lim));
		F.Refines(Next(F.OldInt(Abs(head, tail)), Abs(head, tail)));
		F.RefinesInit(Init(Abs(head, tail)))
	END;
	head := 0; tail := 1
END SmQueueBad.
