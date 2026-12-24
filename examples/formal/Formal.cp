MODULE Formal;
(** Внутренний DSL контрактов для Component Pascal (docs/discussion/formal-module.md).

	Контракт — обычные вызовы этого модуля внутри IF Formal.check THEN ... END:
	компилятор проверяет типы, при check = FALSE блок — мёртвый код (не порождается),
	верификатор (bin/obv verify --dialect cp) читает блоки как контракты.
	При check = TRUE (сборка с проверками) контракты проверяются во время выполнения,
	насколько это возможно: Requires/Ensures/Invariant — ASSERT с кодами 20/60/100,
	Decreases — неотрицательность (101). AnyInt во время выполнения даёт 0: проверяется
	один частный случай квантора (верный, если верен контракт). Выражение, в котором
	вычислялись ResultInt/ResultBool или OldInt/OldBool, во время выполнения не
	проверяется (результата функции и старого значения там нет): эти функции поднимают
	флаг, и ближайший Requires/Ensures/Invariant пропускает проверку. Implies вычисляет
	оба аргумента (это обычная функция). Ensures проверяется там, где стоит: для
	проверки во время выполнения ставьте блок с Ensures в конец тела (перед RETURN);
	верификатору место не важно — постусловие проверяется на всех выходах. *)

	CONST
		check* = FALSE;	(** TRUE — проверять контракты во время выполнения *)

	TYPE
		GInt* = INTEGER;	(** призрачные (ghost) переменные: только в IF Formal.check *)
		GBool* = BOOLEAN;

	VAR
		opaque: BOOLEAN;	(* в текущем выражении был result или old *)

	PROCEDURE Done (): BOOLEAN;
		VAR r: BOOLEAN;
	BEGIN
		r := ~opaque; opaque := FALSE; RETURN r
	END Done;

	(** Контракты процедур: верхний уровень тела. *)

	PROCEDURE Requires* (c: BOOLEAN);
	BEGIN
		IF Done() THEN ASSERT(c, 20) END
	END Requires;

	PROCEDURE Ensures* (c: BOOLEAN);
	(** Проверяется на всех выходах процедуры (верификатор); во время выполнения — там, где стоит вызов. *)
	BEGIN
		IF Done() THEN ASSERT(c, 60) END
	END Ensures;

	(** Циклы: блок в начале тела WHILE/REPEAT. *)

	PROCEDURE Invariant* (c: BOOLEAN);
	BEGIN
		IF Done() THEN ASSERT(c, 100) END
	END Invariant;

	PROCEDURE Decreases* (v: INTEGER);
	(** Мера цикла; в процедуре с Pure — мера рекурсии. Флаг result/old не трогает: Decreases функции
		спецификаций выполняется и внутри вычисления другого контракта. *)
	BEGIN
		ASSERT(v >= 0, 101)
	END Decreases;

	(** Выражения контрактов. *)

	PROCEDURE Implies* (a, b: BOOLEAN): BOOLEAN;
	BEGIN
		RETURN ~a OR b
	END Implies;

	PROCEDURE AnyInt* (): INTEGER;
	(** Любое целое: в контракте — переменная под квантором всеобщности (над всем предложением).
		x := Formal.AnyInt() в блоке связывает призрачную x: каждое предложение с x — «для всех x». *)
	BEGIN
		RETURN 0
	END AnyInt;

	PROCEDURE ResultInt* (): INTEGER;
	(** Результат функции (только в Ensures). *)
	BEGIN
		opaque := TRUE; RETURN 0
	END ResultInt;

	PROCEDURE ResultBool* (): BOOLEAN;
	BEGIN
		opaque := TRUE; RETURN FALSE
	END ResultBool;

	PROCEDURE OldInt* (x: INTEGER): INTEGER;
	(** Значение выражения при входе в процедуру (только в Ensures). *)
	BEGIN
		opaque := TRUE; RETURN x
	END OldInt;

	PROCEDURE OldBool* (x: BOOLEAN): BOOLEAN;
	BEGIN
		opaque := TRUE; RETURN x
	END OldBool;

	(** Функции спецификаций и леммы: первый оператор тела — блок с Pure или Lemma. *)

	PROCEDURE Pure*;
	(** Функция спецификаций: тело — IF/ELSIF/ELSE и RETURN, рекурсия — с Formal.Decreases. *)
	END Pure;

	PROCEDURE Lemma*;
	(** Лемма: Requires — гипотезы, Ensures — заключение; вызов леммы в блоке даёт её экземпляр. *)
	END Lemma;

	PROCEDURE Contract*;
	(** Процедура-контракт X_Contract: её Requires/Ensures — контракт процедурного типа X или
		динамически связанного метода X = T_M (ABSTRACT/EMPTY/EXTENSIBLE). Сама не вызывается. *)
	END Contract;

	PROCEDURE Lean* (IN tactics: ARRAY OF CHAR);
	(** Доказательство леммы на Lean 4 (тактики; несколько вызовов склеиваются). *)
	END Lean;

BEGIN
	opaque := FALSE
END Formal.
