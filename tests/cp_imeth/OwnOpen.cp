MODULE OwnOpen;
(* Вызовы открытых методов своего модуля без контракта (TASK.md 13.10): ABSTRACT Get, EMPTY Hook, EXTENSIBLE Ext
	без предусловий и постусловий — вызов неизвестного кода (вся рамка, инвариант модуля до и после), а не пропуск
	процедуры; базовый вызов EMPTY s.Hook^ — пустое тело. Нарушения: *Bad. *)

	IMPORT F := Formal;

	TYPE
		R* = POINTER TO ABSTRACT RECORD n: INTEGER END;
		S = POINTER TO RECORD (R) END;

	VAR g: INTEGER;

	PROCEDURE (r: R) Get- (VAR b: ARRAY OF CHAR): INTEGER, NEW, ABSTRACT;
	PROCEDURE (r: R) Hook-, NEW, EMPTY;

	PROCEDURE (r: R) Ext* (): INTEGER, NEW, EXTENSIBLE;
	BEGIN
		RETURN 1
	END Ext;

	PROCEDURE (s: S) Get- (VAR b: ARRAY OF CHAR): INTEGER;
	BEGIN
		RETURN 0
	END Get;

	PROCEDURE (s: S) Hook-;
	BEGIN
		s.Hook^; IF g < 1000 THEN INC(g) END
	END Hook;

	PROCEDURE Use* (r: R): INTEGER;
		VAR b: ARRAY 4 OF CHAR; k, e: INTEGER;
	BEGIN
		IF F.check THEN F.Requires(r # NIL) END;
		k := r.Get(b); r.Hook; e := r.Ext();
		ASSERT(g >= 0);	(* инвариант модуля после неизвестного кода *)
		RETURN 0
	END Use;

	PROCEDURE FrameBad* (r: R);
	BEGIN
		IF F.check THEN F.Requires(r # NIL) END;
		g := 5; r.Hook; ASSERT(g = 5)	(* переопределение Hook может менять g *)
	END FrameBad;

	PROCEDURE NilBad* (r: R): INTEGER;
		VAR b: ARRAY 4 OF CHAR;
	BEGIN
		RETURN r.Get(b)	(* приёмник может быть NIL *)
	END NilBad;

	PROCEDURE InvBad* (r: R);
	BEGIN
		IF F.check THEN F.Requires(r # NIL) END;
		g := -1; r.Hook; g := 0	(* инвариант нарушен перед неизвестным кодом *)
	END InvBad;

BEGIN
	IF F.check THEN F.ModuleInv(g >= 0) END
END OwnOpen.
