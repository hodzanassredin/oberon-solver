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

	IMPORT SYSTEM;

	CONST
		check* = FALSE;	(** TRUE — проверять контракты во время выполнения *)

	TYPE
		GInt* = INTEGER;	(** призрачные (ghost) переменные: только в IF Formal.check *)
		GBool* = BOOLEAN;

		Given = POINTER TO RECORD	(* владение (раздел 15): объект, отданный через Give *)
			obj: ANYPTR; next: Given
		END;

	VAR
		opaque: BOOLEAN;	(* в текущем выражении был result или old *)
		given: ARRAY 64 OF Given;	(* побочная таблица отданных объектов: хэш по адресу (только при check = TRUE) *)
		rngName: ARRAY 64, 32 OF CHAR;	(* диапазоны (раздел 16): таблица Range (только при check = TRUE) *)
		rngLo, rngHi: ARRAY 64 OF LONGINT;
		rngN: INTEGER;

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

	PROCEDURE Modifies* (IN what: ARRAY OF CHAR);
	(** Рамка: список через запятую, как в внутреннем «modifies: ...» — глобальные переменные (элемент или поле
		обозначает всю переменную), объекты в куче (p^.f, p.f: на деле — вся куча, рамка кучи не делится по полям),
		HEAP, MEMORY (память SYSTEM); "" — пустая рамка. Несколько вызовов — объединение. Строка, а не
		обозначения: у CP нет параметра «переменная любого типа»; имена проверяет верификатор (не переменная
		модуля — ошибка). Он же проверяет, что заявленная рамка покрывает вычисленную рамку тела (FAIL иначе), и
		переносит её в заглушку: клиент хавочит только заявленное. VAR-параметры всегда в рамке. Без Modifies рамка
		не заявлена (прежнее поведение). Во время выполнения ничего не делает. *)
	END Modifies;

	PROCEDURE NoCallback*;
	(** Процедура синхронно не зовёт чужой код: ни процедурные значения (параметры, поля, переменные), ни методы без
		статической привязки, ни импортные процедуры без NoCallback (свои процедуры — по тем же правилам, транзитивно);
		переданную процедуру она может только сохранить. Верификатор проверяет это (FAIL иначе), stubgen переносит
		«nocallback» в заглушку: клиент не проверяет перед вызовом инвариант модуля и сохраняет свои глобальные
		(formal-module.md, раздел 17). Во время выполнения ничего не делает. *)
	END NoCallback;

	(** Инварианты записей (pack/unpack): окно, в котором инвариант типа переменной x может не держаться.
		Unpack и парный Pack — в одной последовательности операторов (как expose-блок Spec#); Pack доказывает
		инвариант. Аргумент — имя переменной-записи с инвариантом <T>Inv или p^ — объект с инвариантом
		Formal.PackedObjectInv (Pack без Unpack — первая упаковка нового объекта). Во время выполнения ничего не делают. *)

	PROCEDURE Unpack* (VAR x: ANYREC);
	END Unpack;

	PROCEDURE Pack* (VAR x: ANYREC);
	END Pack;

	(** Циклы: блок в начале тела WHILE/REPEAT. *)

	PROCEDURE Invariant* (c: BOOLEAN);
	BEGIN
		IF Done() THEN ASSERT(c, 100) END
	END Invariant;

	PROCEDURE Decreases* (v: INTEGER);
	(** Мера цикла; в процедуре с Pure — мера рекурсии; на верхнем уровне тела процедуры — мера её рекурсии (TASK.md 13.9). Флаг result/old не трогает: Decreases функции
		спецификаций выполняется и внутри вычисления другого контракта. *)
	BEGIN
		ASSERT(v >= 0, 101)
	END Decreases;

	(** Выражения контрактов. *)

	PROCEDURE Implies* (a, b: BOOLEAN): BOOLEAN;
	BEGIN
		RETURN ~a OR b
	END Implies;

	PROCEDURE Disjoint* (p, q: ANYPTR): BOOLEAN;
	(** Объекты записи (тип p) по адресам p и q не пересекаются: p + SIZE(T) <= q или q + SIZE(T) <= p. Нужна, когда
		объекты получены SYSTEM.VAL(P, адрес): без неё верификатор не считает объекты одного типа по разным адресам
		непересекающимися. В Requires — обязательство вызывающего. Во время выполнения проверяется только p # q. *)
	BEGIN
		RETURN p # q
	END Disjoint;

	PROCEDURE Packed* (p: ANYPTR): BOOLEAN;
	(** Объект p^ хотя бы раз упакован (Formal.Pack(p^)) для типа с инвариантом Formal.PackedObjectInv: вне окна
		Unpack(p^) .. Pack(p^) его инвариант верен. Флаг призрачный и монотонный (TASK.md 16, formal-module.md
		раздел 13). Во время выполнения — TRUE. *)
	BEGIN
		RETURN TRUE
	END Packed;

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

	PROCEDURE OldChar* (x: CHAR): CHAR;
	(** Как OldInt для CHAR. OldInt/OldBool/OldChar допустимы в Ensures и Invariant (значение на входе процедуры). *)
	BEGIN
		opaque := TRUE; RETURN x
	END OldChar;

	PROCEDURE IteInt* (c: BOOLEAN; a, b: INTEGER): INTEGER;
	(** Условное выражение ITE(c, a, b). Во время выполнения вычисляются оба a и b. *)
	BEGIN
		IF c THEN RETURN a ELSE RETURN b END
	END IteInt;

	PROCEDURE IteBool* (c, a, b: BOOLEAN): BOOLEAN;
	BEGIN
		IF c THEN RETURN a ELSE RETURN b END
	END IteBool;

	PROCEDURE AllInt* (VAR x: INTEGER; c: BOOLEAN): BOOLEAN;
	(** Квантор всеобщности FORALL x: c, x — локальная INTEGER (связанная переменная); AllInt(x, Implies(D, B)) —
		FORALL x: D -> B, AllInt(i, AllInt(j, ...)) — FORALL i, j: .... Во время выполнения не проверяется. *)
	BEGIN
		opaque := TRUE; RETURN c
	END AllInt;

	PROCEDURE ExistsInt* (VAR x: INTEGER; c: BOOLEAN): BOOLEAN;
	(** Квантор существования EXISTS x: c (ExistsInt(x, Implies(D, B)) — EXISTS x: D -> B, как во внутреннем формате).
		Во время выполнения не проверяется. *)
	BEGIN
		opaque := TRUE; RETURN c
	END ExistsInt;

	PROCEDURE Perm* (IN a, b: ARRAY OF INTEGER; lo, hi: INTEGER): BOOLEAN;
	(** a[lo..hi) и b[lo..hi) — одно мультимножество (встроенная PERM, TCB.md). Во время выполнения не проверяется. *)
	BEGIN
		opaque := TRUE; RETURN TRUE
	END Perm;

	PROCEDURE Count* (IN a: ARRAY OF INTEGER; v, lo, hi: INTEGER): INTEGER;
	(** Число k в [lo, hi) с a[k] = v (встроенная COUNT). Во время выполнения не проверяется. *)
	BEGIN
		opaque := TRUE; RETURN 0
	END Count;

	PROCEDURE MemInt* (adr: INTEGER): INTEGER;
	(** Слово памяти по адресу adr (SYSTEM.GET(adr) спецификаций; модуль импортирует SYSTEM). Во время выполнения не
		проверяется. *)
	BEGIN
		opaque := TRUE; RETURN 0
	END MemInt;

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

	PROCEDURE DefinitionInt* (v: INTEGER);
	(** Явное определение функции-помощника (обычная функция без побочных эффектов, верхний уровень тела): значение
		результата v — выражение над параметрами; верификатор доказывает, что код с ним согласен. Во время выполнения
		не проверяется. *)
	END DefinitionInt;

	PROCEDURE DefinitionBool* (v: BOOLEAN);
	END DefinitionBool;

	PROCEDURE TypeInv*;
	(** Инвариант записи: процедура PROCEDURE P (VAR x: T) из ведущих ASSERT с TypeInv в ведущем блоке — инвариант типа T
		(formal-module.md, раздел 13; в CP связь есть и по имени TInv). *)
	END TypeInv;

	PROCEDURE ObjectInv*;
	(** Инвариант объекта: PROCEDURE Name (self: T): BOOLEAN с ObjectInv в ведущем блоке, тело — как у Pure;
		держится для каждого размещённого объекта указательного типа T на входе и выходе каждой процедуры (TCB.md).
		Из модуля удаляется (сама не вызывается). *)
	END ObjectInv;

	PROCEDURE PackedObjectInv*;
	(** Инвариант объекта по методике pack/unpack: PROCEDURE Name (self: T): BOOLEAN с PackedObjectInv в ведущем
		блоке; держится для каждого упакованного объекта (Formal.Packed) вне окна Formal.Unpack(p^) .. Formal.Pack(p^);
		запись в поле, которое он читает, — только в открытый (распакованный или ни разу не упакованный) объект.
		Читает только поля self, адрес self и Formal.Packed (положительно). formal-module.md, раздел 13. *)
	END PackedObjectInv;

	PROCEDURE Reach* (IN field: ARRAY OF CHAR);
	(** PROCEDURE Name (x, y: P): BOOLEAN с Reach("f") в ведущем блоке: вызов Name(x, y) в контракте — встроенный
		предикат «y достижим из x по полю f» (Reach(x, y, f)); тело — заглушка для компилятора, процедура удаляется. *)
	END Reach;

	PROCEDURE ListLen* (IN field: ARRAY OF CHAR);
	(** PROCEDURE Name (x, y: P): INTEGER с ListLen("f"): Name(x, y) — число шагов по f от x до y (ListLen(x, y, f)). *)
	END ListLen;

	(** Владение в духе Rust (formal-module.md, раздел 15). Политика модуля — первым блоком IF Formal.check в BEGIN:
		Linear("T"), Owner("R", "field") (имена строками: тип не передаётся аргументом). Give/Unique — в контракте
		процедуры: она забирает параметр; Shared — параметр только читается (разделяемый заём). Во время выполнения (check = TRUE) — побочная таблица отданных объектов:
		Give отданного объекта — трап 120, Unique отданного — трап 121; Fresh — объект снова у владельца (после NEW
		или получения из контейнера). Проверки каждого разыменования нет: нужен компилятор. *)

	PROCEDURE Linear* (IN type: ARRAY OF CHAR);
	END Linear;

	PROCEDURE Owner* (IN type, field: ARRAY OF CHAR);
	END Owner;

	PROCEDURE Slot (p: ANYPTR): INTEGER;
	BEGIN
		RETURN SHORT(ABS(SYSTEM.VAL(LONGINT, p) DIV 16 MOD 64))
	END Slot;

	PROCEDURE IsGiven (p: ANYPTR): BOOLEAN;
		VAR g: Given;
	BEGIN
		IF p = NIL THEN RETURN FALSE END;
		g := given[Slot(p)]; WHILE (g # NIL) & (g.obj # p) DO g := g.next END;
		RETURN g # NIL
	END IsGiven;

	PROCEDURE Give* (p: ANYPTR);
	(** Процедура забирает p: вызывающий больше его не трогает. Повторная передача — трап 120. *)
		VAR g: Given; k: INTEGER;
	BEGIN
		IF p = NIL THEN RETURN END;
		ASSERT(~IsGiven(p), 120);
		k := Slot(p); NEW(g); g.obj := p; g.next := given[k]; given[k] := g
	END Give;

	PROCEDURE Unique* (p: ANYPTR): BOOLEAN;
	(** p — единственная владеющая ссылка (не отдана); отданный объект — трап 121. *)
	BEGIN
		ASSERT(~IsGiven(p), 121); RETURN TRUE
	END Unique;

	PROCEDURE Shared* (p: ANYPTR);
	(** Параметр p процедуры — разделяемый заём (&T): только чтение, не сохраняется, не отдаётся; один объект можно
		передать в два разделяемых параметра одного вызова. Проверяет верификатор; во время выполнения — как Unique:
		отданный объект — трап 121. *)
	BEGIN
		ASSERT(~IsGiven(p), 121)
	END Shared;

	PROCEDURE Fresh* (p: ANYPTR);
	(** p снова у владельца (новый объект, извлечение из контейнера): снять отметку Give. *)
		VAR g, prev: Given; k: INTEGER;
	BEGIN
		IF p = NIL THEN RETURN END;
		k := Slot(p); g := given[k]; prev := NIL;
		WHILE (g # NIL) & (g.obj # p) DO prev := g; g := g.next END;
		IF g # NIL THEN IF prev = NIL THEN given[k] := g.next ELSE prev.next := g.next END END
	END Fresh;

	(** Диапазоны (formal-module.md, раздел 16). Политика модуля — первым блоком IF Formal.check в BEGIN:
		Range("T", lo, hi) — T (синоним целого типа) принимает значения lo..hi; верификатор проверяет каждую запись по
		объявленному типу. Во время выполнения (check = TRUE) Range заносит диапазон в таблицу, InRange("T", v) —
		трап 122, если v вне диапазона T (ставьте в точках контрактов: вход процедуры, перед RETURN); верификатор
		доказывает InRange как обязательство. Проверки каждого присваивания нет: нужен компилятор. *)

	PROCEDURE Range* (IN type: ARRAY OF CHAR; lo, hi: LONGINT);
	BEGIN
		IF rngN < LEN(rngLo) THEN rngName[rngN] := type$; rngLo[rngN] := lo; rngHi[rngN] := hi; INC(rngN) END
	END Range;

	PROCEDURE ModuleInv* (cond: BOOLEAN);
	(** инвариант модуля (политика модуля, formal-module.md, раздел 17): верификатору — «module invariant: cond»;
		во время выполнения ничего не делает: блок политики исполняется в начале BEGIN, до инициализации, поэтому
		cond не проверяется (и должен вычисляться без ловушек в нулевом состоянии модуля — например, h # NIL). *)
	BEGIN
	END ModuleInv;

	PROCEDURE DefaultModifies* (IN what: ARRAY OF CHAR);
	(** рамка по умолчанию (политика модуля, formal-module.md, раздел 12): как Modifies(what) у каждой экспортной процедуры
		модуля (не метода) без своей Modifies. Во время выполнения ничего не делает. *)
	BEGIN
	END DefaultModifies;

	PROCEDURE ModuleInvTrusted* (cond: BOOLEAN; IN reason: ARRAY OF CHAR);
	(** инвариант модуля на доверии (formal-module.md, раздел 18): тело модуля его не доказывает (например, ставит крючок
		побочным эффектом Kernel.LoadMod), процедуры модуля сохраняют; верификатор печатает его в списке trusted.
		Во время выполнения ничего не делает (как ModuleInv). *)
	BEGIN
	END ModuleInvTrusted;

	PROCEDURE GhostField* (IN type, field, links, roots: ARRAY OF CHAR);
	(** призрачное поле (политика модуля, formal-module.md, раздел 21): поле field записи указательного типа type объявлено
		в записи (компилятору), верификатору оно призрачное: код его не трогает, меняется оно по связям links (поля через
		запятую) и корням roots. Во время выполнения ничего не делает. *)
	BEGIN
	END GhostField;

	PROCEDURE InRange* (IN type: ARRAY OF CHAR; v: LONGINT);
	(** v в диапазоне типа type (Range); вне — трап 122; тип без Range — без проверки. *)
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (i < rngN) & (rngName[i] # type) DO INC(i) END;
		IF i < rngN THEN ASSERT((rngLo[i] <= v) & (v <= rngHi[i]), 122) END
	END InRange;

	(* --- машины состояний (TASK.md 16, docs/discussion/state-machines.md): только верификатору, во время выполнения
		ничего не делают --- *)

	PROCEDURE States* (IN machine, states: ARRAY OF CHAR);
	(** политика модуля: машина machine, состояния — целые константы модуля через пробел *)
	END States;

	PROCEDURE Transition* (IN machine, edges: ARRAY OF CHAR);
	(** политика модуля: рёбра "a | b -> c | d [: Msg1 | Msg2]; ...", начальные состояния "-> s0 | s1" *)
	END Transition;

	PROCEDURE StateField* (IN machine, field: ARRAY OF CHAR);
	(** политика модуля: поле "T.f" — состояние машины; каждая его запись без To/Msg/Send/Recv — ребро машины или начальное *)
	END StateField;

	PROCEDURE Tells* (IN proc, machine: ARRAY OF CHAR);
	(** политика модуля: proc(to, msg, ...) — отправка письма актору машины M; у каждого вызова msg — вид, который принимает
		сторона M типа to (F.Recv), тип письма — с именем вида (16.4) *)
	END Tells;

	PROCEDURE Protocol* (IN machine, protocol: ARRAY OF CHAR);
	(** политика модуля: машина M из грамматики протокола над видами сообщений — "a ; b" (последовательность), "a | b"
		(выбор), "a*" (повтор), скобки; состояния s0 (начало), s1..sn (16.2) *)
	END Protocol;

	PROCEDURE Eventually* (goal: BOOLEAN);
	(** политика модуля 16.3: живость — goal когда-нибудь наступит при слабой справедливости шагов Fair с мерой Progress (16.5); целей может быть несколько *)
	END Eventually;

	PROCEDURE Progress* (measure: LONGINT);
	(** политика модуля: целая мера последней цели; несколько Progress — лексикографическая мера по порядку *)
	END Progress;

	PROCEDURE Fair* (IN step: ARRAY OF CHAR);
	(** политика модуля: справедливые шаги последней цели ("A, B": слабая справедливость множества как целого) *)
	END Fair;

	PROCEDURE LeadsTo* (pre, goal: BOOLEAN);
	(** политика модуля: живость pre ~> goal — из состояния с pre когда-нибудь goal (16.5); мера и справедливые шаги — Progress/Fair после неё *)
	END LeadsTo;

	PROCEDURE FairAt* (IN step: ARRAY OF CHAR; witness: LONGINT);
	(** политика модуля: свидетель очередного параметра справедливого шага с параметрами (включённость \E p: охрана) *)
	END FairAt;

	PROCEDURE In* (state: INTEGER; IN set: ARRAY OF CHAR);
	(** контракт: на входе state — одно из состояний set ("[M:] s1 s2") *)
	END In;

	PROCEDURE To* (state: INTEGER; IN set: ARRAY OF CHAR);
	(** контракт: на выходе state — одно из set, и old(state) -> state — ребро машины (или то же состояние) *)
	END To;

	PROCEDURE Msg* (state: INTEGER; IN msg: ARRAY OF CHAR);
	(** контракт: шаг по сообщению msg — на входе источник ребра msg, на выходе — его цель *)
	END Msg;

	PROCEDURE Send* (state: INTEGER; IN msg: ARRAY OF CHAR);
	(** как Msg: сторона-отправитель диалога *)
	END Send;

	PROCEDURE Recv* (state: INTEGER; IN msg: ARRAY OF CHAR);
	(** как Msg: сторона-получатель диалога *)
	END Recv;

	PROCEDURE SystemState* (IN vars: ARRAY OF CHAR);
	(** политика модуля: переменные модуля — состояние системы; менять их могут только шаги (Step) *)
	END SystemState;

	PROCEDURE SystemInv* (cond: BOOLEAN);
	(** политика модуля: инвариант системы над SystemState, индуктивный по всем экспортным шагам *)
	END SystemInv;

	PROCEDURE Step*;
	(** метка экспортной процедуры: шаг системы (охрана — Requires, действие — тело) *)
	END Step;

	PROCEDURE Refines* (next: BOOLEAN);
	(** политика модуля: каждая экспортная процедура — разрешённый шаг абстрактной машины, next — отношение шага над
		OldInt(abs) и abs (abs — функция абстракции состояния кода) *)
	END Refines;

	PROCEDURE RefinesInit* (init: BOOLEAN);
	(** политика модуля: после тела модуля абстрактное состояние начальное *)
	END RefinesInit;

	PROCEDURE RefinesModule* (IN spec: ARRAY OF CHAR);
	(** политика модуля: абстрактная машина — модуль spec с SystemState (его заглушка spec.def); каждая экспортная процедура —
		шаг spec на месте или разрешённый шаг spec, тело модуля — начальное состояние spec *)
	END RefinesModule;

	PROCEDURE AbsVar* (IN v: ARRAY OF CHAR; x: INTEGER);
	(** политика модуля: значение переменной v абстрактной машины (RefinesModule) — выражение x над состоянием кода *)
	END AbsVar;

BEGIN
	rngN := 0; opaque := FALSE
END Formal.
