MODULE ObvVc;
(** Генерация условий верификации (verifier.py, ProcedureVerifier и
	verify_module), подмножество M4: целые (с --check-overflow), логические,
	CHAR, массивы (в т.ч. открытые), записи и расширения (варианты VAR-
	параметров), процедуры и вызовы с контрактами, функции в выражениях,
	IF/CASE/WHILE/REPEAT/FOR с инвариантами и decreases, кванторы,
	инварианты типов, модуля и глобальные, усиление инварианта расширения.
	Термы — строки, как в Python; имена констант — ObvSmt.SmtBuilder.

	M5, этап 1 (ADR 0005): массивы записей (ArrVal.cols), IS и охраны записей.
	M5, этап 2 (ADR 0006): спецификационные функции и помощники (define-fun-rec,
	helper_equivalence, ApplyHelperDependencies).
	M5, этапы 3-4 (ADR 0007): куча, процедурные значения, Reach, объектные
	инварианты, SYSTEM. M5, завершение (ADR 0008): SET (BitVec 32), REAL
	(непрозрачные значения под селектором абстракции), строки и строковые
	константы, SYSTEM.VAL с REAL/SET, вызовы и переменные импортированных
	модулей (заглушки --stubs), обязательство «loop termination» для --pure.
	Режим --safety — VerifySafety (ADR 0009). Нет пока (см. unsupported): --bitvec и редкие конструкции;
	встретив такое, генератор запоминает причину (Unsupported) и прекращает работу.
	Семантические ошибки — ObvTypes.Fail (первая), как SemanticError. *)

	IMPORT ObvStr, ObvMap, ObvErrors, A := ObvAst, T := ObvTypes, C := ObvSemCore, Sm := ObvSema, ObvModInv,
		ObvScopes, ObvRoles, ObvHelpers, X := ObvSexp, S := ObvSmt, Services, ObvO7Parse, ObvPure, ObvPrinter,
		F := ObvFol, SF := ObvSmtFol, ObvSpecFol, ObvIvl, Console, Kernel;

	CONST
		wpTimeoutMs = 3000;	(* --ivl-wp: срок запроса WP процедуры (SolveWp) *)
		intMin = -2147483648; intMax = 2147483647;
		compactChars = 600;
		compactScalarChars = 3000;	(* CP: скаляр длиннее — имя и равенство в фактах (SHA-1: термы растут экспоненциально) *)
		compactJoinChars = 4000;	(* CP: формула пути слияния длиннее — имя (MergeStates, Shrink) *)
		hugeTermChars = 16000000;	(* CP: формула пути длиннее — процедура пропускается (Shrink) *)
		memoryVar = "$memory";
		resultVar = "$result";
		maxInlineDepth = 8; inlineBudget = 1000; maxInlinedCalleeSize = 300;	(* verifier.py *)
		maxHoudiniSteps = 6;
		(* бюджет Houdini процедуры (ADR 0012 п. 53) — число запросов к решателю, а не время: вердикт не зависит от
			загрузки машины. Время — только страховка (houdiniSeconds/cpHoudiniSeconds): по ней циклы остаются без
			выведенных инвариантов (вердикт слабее, не неверный) *)
		houdiniQueries = 1500; cpHoudiniQueries = 6000;	(* CP: Of в CasHash встраивает Compress трижды *)
		houdiniSeconds = 100; cpHoudiniSeconds = 3600;	(* CP: страховка дальше --work-budget (ADR 0012 п. 54) *)
		houdiniQueryMs = 2000; houdiniMaxDepth = 2;
		charsPerMs = 25000; rlimitPerMs = 2000; mapOpsPerMs = 50000; listOpsPerMs = 50000;	(* Work (ADR 0012 п. 54): символов новых строк / единиц :rlimit z3 на мс
			ненагруженной машины (замер прогона active_bb) *)
		returnFactMaxSize = 300;
		heapPrefix = "$heap:";
		tagVar = "$tag";

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;
		Names = A.Names;
		Builder = ObvStr.Builder;

		Value* = POINTER TO ABSTRACT RECORD type-: T.Type END;
		Scalar* = POINTER TO RECORD (Value) term-: Str END;
		ArrVal* = POINTER TO RECORD (Value)
			term-, length-: Str;
			cols-: Map	(** # NIL: RecArrayVal, массив записей по столбцам (поле -> ArrVal) *)
		END;
		RecVal* = POINTER TO RECORD (Value) fields-: Map; inexact: BOOLEAN END;
		MemVal = POINTER TO RECORD (Value) term: Str END;
		HeapVal = POINTER TO RECORD (Value) term, sort: Str END;	(* поле кучи или $tag *)

		Layout = POINTER TO RECORD	(* HeapLayout *)
			records: A.List;	(* все записи по имени: type_ids = индекс + 1 *)
			keyList: Names;	(* активные ключи карт в порядке вставки (без lazy — все) *)
			allKeys: Names;	(* все ключи в порядке вставки *)
			active: Map;	(* lazy: ключ -> NIL, карта нужна (её читали) *)
			lazy: BOOLEAN;	(* --dialect cp: карта входит в окружение, только когда её прочли (ADR 0012 п. 55) *)
			leaf, sort: Map;	(* ключ -> T.Type, T.Name *)
			keys: Map;	(* "tid|path" -> T.Name(ключ) *)
			imported: Map;
			hasHeap: BOOLEAN;
			raw: A.List	(* записи P из SYSTEM.VAL(P, a) в теле процедур модуля (RawVis): запись в поле одной
				из них забывает активные карты остальных (их объекты могут перекрываться в памяти) *)
		END;

		Frozen = POINTER TO RECORD (A.Expr) value: Value END;	(* FrozenExpr *)

		State = POINTER TO RECORD env: Map; asm: Names END;

		Obligation* = POINTER TO RECORD
			label-, proc-, goal-: Str;
			line-, col-: INTEGER;
			asm-: Names;
			status-: INTEGER;	(** ObvSmt.proved/failed/unknown после решателя *)
			forced-: Str;	(** forced_unknown: причина, решатель не спрашивают *)
			helperDep-: BOOLEAN;	(** unknown из-за непроверенного помощника (relies on helper) *)
			kind-: Str;	(** вид обязательства (Obligation.kind), выводится из метки *)
			originLine-, originCol-: INTEGER;	(** origin_pos: место проверки во встроенной процедуре, 0 — нет *)
			candKey: Str;	(** candidate_key (Houdini), NIL — нет *)
			candKeep: BOOLEAN;	(** candidate_keep: обязательство угаданного варианта *)
			candidate-: BOOLEAN;	(** UNKNOWN с моделью только через абстракцию (_solve_with_abstractions) *)
			reason-: Str;	(** причина UNKNOWN (для отчёта --safety) *)
			prover-: Str;	(** 10.1: "lean" — доказано ядром Lean (а не Z3); NIL — обычный путь *)
			node: ObvIvl.Node;	(* TASK.md 13.6: проверка в программе IVL (NIL — --no-ivl, принудительное UNKNOWN) *)
			facts: Names	(* факты определений и леммы запроса (без допущений пути) — --ivl-wp *)
		END;

		Input* = POINTER TO RECORD	(** input_values: входы процедуры для контрпримера *)
			name-: Str; type-: T.Type; value-: Value; byVar-, isParam-: BOOLEAN
		END;

		Pos = POINTER TO RECORD line, col: INTEGER END;

		SafeInv = POINTER TO RECORD	(* инвариант цикла в режиме --safety (Assert с candidate_key/houdini_proved) *)
			cond: A.Expr; line, col: INTEGER; ghost: BOOLEAN; key: Str; proved: BOOLEAN
		END;
		SafeContract = POINTER TO RECORD	(* LoopContract режима --safety *)
			invs: A.List;	(* of SafeInv *)
			variant: A.Expr; vl, vc: INTEGER; vkey, vtext: Str;
			body: A.List
		END;
		Variant = POINTER TO RECORD expr: A.Expr; key, text: Str END;
		HMemo = POINTER TO RECORD keys: ObvMap.Map; vkey: Str END;

		Report* = POINTER TO RECORD
			name-: Str;
			moduleBody-: BOOLEAN;
			obligations-: A.List;	(** of Obligation *)
			builder-: S.SmtBuilder;
			procName-: Str;	(** proc.name (без варианта) *)
			helpersUsed-: Map;	(** helpers_used *)
			proc-: C.ProcInfo;
			inputs-: A.List;	(** of Input (--safety) *)
			heapEntry-: Map;	(** ключ кучи -> T.Name *)
			tagEntry-: Str;
			named-: Map;	(** spec_named_terms: канонический терм -> ObvSmtFol.Named (M7) *)
			specDefs-: A.List;	(** spec_definitions: ObvFol.Definition помощников; пусто — перевод не удался *)
			noBuilder-: BOOLEAN;	(** отчёт verify_invariant_strengthening: в Python без builder (certify: «no SMT query recorded») *)
			lemma-: Sm.Lemma;	(** отчёт леммы (10.1): обязательство «lemma» — формула леммы; NIL — нет *)
			ivl-: ObvIvl.Program	(** TASK.md 13.6: программа IVL процедуры (пути и проверки обязательств); NIL — нет *)
		END;

		Result* = POINTER TO RECORD
			reports-: A.List;	(** of Report *)
			err-: ObvErrors.Error;	(** семантическая ошибка (SemanticError) *)
			unsupported-: Str;	(** вне подмножества M4 *)
			skipped-: A.Names	(** --keep-going: «имя: причина» пропущенных процедур *)
		END;

		InvOracle = POINTER TO RECORD (ObvModInv.Oracle) m: Sm.ModuleInfo END;	(* InitOnce: типы глобалов и режимы параметров *)

		Verifier = POINTER TO RECORD
			m: Sm.ModuleInfo;
			bodyRoot: BOOLEAN;	(* проверяется тело модуля *)
			initOnce: A.List;	(* InitOnce: выводимые инварианты модуля (ObvModInv.Inv); NIL — не собраны *)
			invNames: Map;	(* имена в инвариантах модуля (ForeignKeepsGlobals), NIL — не собраны *)
			methName: Str;	(* HavocMethodCall: имя вызываемого метода (InitSpared), иначе NIL *)
			cbFoot: ARRAY 2 OF Map;	(* CallbackFootprint: имена, которые трогают обратные вызовы ([1] — и методы модуля); NIL — не собраны *)
			cbAll: ARRAY 2 OF BOOLEAN;	(* CallbackFootprint: оценить нельзя (неизвестный оператор) — проверять весь инвариант *)
			inImpInv: BOOLEAN;	(* вычисляется инвариант импорта (AssumeImportInvariants): без рекурсии *)
			noGInv: BOOLEAN;	(* вызов процедуры bodyOnly из тела модуля: глобальный инвариант перед вызовом не проверяется *)
			p: C.ProcInfo;
			b: S.SmtBuilder;
			ivl: ObvIvl.Program;	(* TASK.md 13.6: пути обязательств (AddObligation) *)
			factNames, factTerms: Names;
			obligations: A.List;
			oldEnv: Map;
			qCounter, forCounter: INTEGER;
			overflow, noAssume: BOOLEAN;
			dyn: Map;	(* имя параметра -> T.Record *)
			helpersUsed: Map;	(* множество имён помощников *)
			specStack: Names;	(* _spec_call_stack *)
			open: Map;	(* 13.5: переменные в явном окне Formal.Unpack .. Formal.Pack (лексически, ExecBlock); "p^" — окно объекта (16) *)
			wasm: Names;	(* TASK.md 16: допущения пути текущей записи в кучу (обязательства packed object invariant в HeapStoreField) *)
			tinv: Sm.InvariantInfo;	(* вычисляется инвариант типа: чтение кучи — отказ (допустимость) *)
			extArr: Map;	(* tid -> T.Name *)
			rawSizes: Map;	(* T.Record.name#id -> T.Name: константа «размер раскладки» сырой записи (DISJOINT, рамка записи в сырую) *)
			heapEntry: Map;	(* ключ -> T.Name *)
			tagEntry, heapTop: Str;
			allocCount: INTEGER;
			objinv: Sm.ObjectInvariant;	(* _objinv_reading *)
			refT, refS: A.List;	(* _refinements_done *)
			addrKeys, addrNames: Names;	(* address_consts *)
			pureTerm: Map;	(* _pure_termination: "строка:колонка" *)
			realSel: Str;	(* _real_selector *)
			(* --safety (ADR 0009) *)
			safety, assumeTerm, houdini: BOOLEAN;
			unroll, inlineSpent, houdiniDepth: INTEGER;
			houdiniStart, houdiniQ0: LONGINT;
			inlineStack: A.List;	(* of T.Name *)
			callSites: A.List;	(* of Pos *)
			root: C.ProcInfo;
			inputs: A.List;
			hMemo: Map;	(* "строка:колонка" -> HMemo *)
			named: Map;	(* spec_named_terms *)
			namedOn: BOOLEAN;	(* spec_named_enabled *)
			specDefs: A.List;
			lemmaLimit: INTEGER;	(* 10.1: сколько первых лемм модуля предполагать (-1 — все, 0 — ни одной) *)
			lemmaTerms: Names;	(* формулы лемм в этом построителе, NIL — ещё не вычислены *)
			lemArrs: A.List;	(* 10.10: массивы (ArrVal), встреченные при вычислении, — для экземпляров лемм с одним параметром-массивом *)
			lemNoNote: BOOLEAN;
			forHead: A.Expr;	(* 10.9: факт головы следующего ExecWhile (инвариант последнего шага FOR), предполагается без обязательства *)	(* при вычислении формул лемм массивы не запоминаются (там связанные переменные) *)
			lemArrKeys, lemInst: Map	(* термы массивов в lemArrs; "лемма|терм" -> экземпляр *)
		END;

		BDecls = POINTER TO RECORD (SF.Decls) b: S.SmtBuilder END;
		StrBox = POINTER TO RECORD s: Str END;
		RecCall = POINTER TO RECORD call: A.CallExpr; conds: A.List; pos: Names END;	(* 10.2: conds — A.Expr, pos — "+"/"-" *)

		Ctx = POINTER TO RECORD
			emit, spec, inOld, allowSpec: BOOLEAN;
			old: Map;
			res: Value;
			consts: Map
		END;

		MVis = POINTER TO RECORD (ObvScopes.Visitor) v: Verifier; out: Map END;
		NameVis = POINTER TO RECORD (ObvScopes.Visitor) names: Map END;
		ConjVis = POINTER TO RECORD (ObvScopes.Visitor) names: Map; heap: BOOLEAN END;	(* IndependentConj *)
		GUse = POINTER TO RECORD path: A.List; direct, cb: BOOLEAN END;	(* D1: обращение вызываемой к глобалу: Index/Field от корня; direct — индексы в области вызываемой;
			cb — только запись через обратный вызов (callee.modified), синтаксического обращения нет *)
		HUse = POINTER TO RECORD kind: INTEGER; rec: T.Record; name: Str; ptype: T.Type; base: A.Expr; direct: BOOLEAN; proc: C.ProcInfo END;	(* D1, куча: доступ вызываемой (HAccess) *)
		HitVis = POINTER TO RECORD (ObvScopes.Visitor) m: Sm.ModuleInfo; p: C.ProcInfo; names, out: Map; hit: BOOLEAN END;
		RawVis = POINTER TO RECORD (ObvScopes.Visitor) m: Sm.ModuleInfo; p: C.ProcInfo; out: A.List END;

	VAR
		traceWork*: BOOLEAN;	(** --trace-work: Trace печатает *)
		traceT0: LONGINT;
		unsupported: Str;
		sysTemps: INTEGER;	(* счётчик $sysargN, SysTemps *)
		layout: Layout;
		layoutGrew: BOOLEAN;	(* lazy: процедура прочла неактивную карту — повтор с ней *)
		procIds, procSigs: Map;	(* _proc_value_ids, _proc_value_sigs *)
		irrelevant: Map;	(* object_invariant_irrelevant *)
		packedInvs: A.List;	(* TASK.md 16: инварианты объектов с флагом closed (Sm.ObjectInvariant.packed) *)
		gSafety, gAssumeTerm, gHoudini: BOOLEAN;	(* параметры VerifySafety для NewVerifier *)
		gUnroll: INTEGER;
		gSolver: S.Solver;
		gKeepGoing: BOOLEAN;
		gReach: Map; gReachMod: Sm.ModuleInfo;	(* 13.9: имя процедуры -> множество процедур модуля, достижимых по прямым вызовам *)
		gMeasures: Map;	(* 10.2: имя define-fun-rec sf_F -> терм меры над его параметрами (для Lean) *)
		(* --budget / --deadline (--safety): бюджет времени процедуры, мс (0 — нет), и срок модуля (Services.Ticks,
			0 — нет). Исчерпан — процедура SKIPPED (построение условий) или оставшиеся обязательства unknown (решение,
			ObvCli.SolveReport): модуль даёт частичный итог вместо внешнего тайм-аута *)
		gBudgetMs*: INTEGER;
		gDeadline*: LONGINT;
		gGenDeadline: LONGINT;	(* построение условий — до 60% срока: остальное на решение *)
		gInferDeadline: LONGINT;	(* вывод «result # NIL» (InferReturnFacts) — до 30% срока: CtlExcel9 — тысячи функций *)
		gProcStart: LONGINT;
		gQueryBudget*: INTEGER;	(** --query-budget N (ADR 0012 п. 53): запросов к решателю на процедуру (построение условий
			и решение — порознь), 0 — нет; детерминированная замена --budget, который остаётся страховкой по времени *)
		gProcQ0: LONGINT;
		gModQBudget*: INTEGER;	(** --module-query-budget N (ADR 0012 п. 54): запросов на модуль, 0 — нет; вывод фактов
			«result # NIL» — до 30%, построение условий — до 60%, решение — до 100% (как доли --deadline, но счётом) *)
		gModQ0: LONGINT;
		gWorkBudget*, gModWorkBudget*: INTEGER;	(** --work-budget / --module-work-budget W (ADR 0012 п. 54): мера работы в мс
			«ненагруженной машины» — символы новых строк (ObvStr.work, charsPerMs) и :rlimit z3 (ObvSmt.zwork, rlimitPerMs);
			не зависит от загрузки. 0 — нет. Доли модуля — как у --module-query-budget *)
		gModW0, gProcW0: LONGINT;
		gBitvec: BOOLEAN;	(* --bitvec (SetBitvec, M7) *)
		ivlWp*: BOOLEAN;	(** TASK.md 13.6, этап 3: --ivl-wp — сначала одно условие WP программы процедуры (SolveWp) *)
		leanWp*: BOOLEAN;	(** TASK.md 13.6, этап 4: --lean-wp — факты обязательств для WpGoal (теоремы Lean процедур) *)
		ivlFallbacks-: INTEGER;	(** обязательства, путь которых пришлось восстанавливать Sync (список допущений — не курсор программы) *)
		wpTried-, wpProved-: INTEGER;	(** --ivl-wp: запросы WP процедур / доказанные одним запросом *)
		noIvl*: BOOLEAN;	(** TASK.md 13.6: --no-ivl — допущения пути обязательства из списка генератора (прежний путь); FALSE — из программы IVL *)
		cpDialect*: BOOLEAN;	(** --dialect cp (ADR 0012): в --safety ведущий ASSERT(c, 20..59) процедуры — допущение *)

	PROCEDURE SetBitvec* (on: BOOLEAN);
	(** --bitvec для следующих VerifyModule: Reach/ListLen и LSL/ASR/ROR — ошибка,
		кандидаты ListLen для --pure не предлагаются *)
	BEGIN
		gBitvec := on
	END SetBitvec;

	PROCEDURE (o: Obligation) SetStatus* (st: INTEGER), NEW;
	BEGIN
		o.status := st
	END SetStatus;

	PROCEDURE (o: Obligation) SetResult* (st: INTEGER; candidate: BOOLEAN; reason: Str), NEW;
	BEGIN
		o.status := st; o.candidate := candidate; o.reason := reason
	END SetResult;

	PROCEDURE (o: Obligation) SetProver* (p: Str), NEW;
	BEGIN
		o.prover := p
	END SetProver;

	(* --- общее ---------------------------------------------------------- *)

	PROCEDURE Ok (): BOOLEAN;
	BEGIN
		RETURN T.Ok() & (unsupported = NIL)
	END Ok;

	PROCEDURE Fail (IN msg: ARRAY OF CHAR; line, col: INTEGER);
	BEGIN
		T.FailS(msg, line, col)
	END Fail;

	PROCEDURE OverBudget* (start: LONGINT): BOOLEAN;
	(** бюджет процедуры, начатой в start (Services.Ticks), или срок модуля исчерпан *)
		VAR now: LONGINT;
	BEGIN
		now := Services.Ticks();
		IF (gBudgetMs > 0) & (now - start > gBudgetMs) OR (gDeadline > 0) & (now > gDeadline) THEN S.NoteWallCap(S.capDeadline); RETURN TRUE END;
		RETURN FALSE
	END OverBudget;

	PROCEDURE QueryOver* (q0: LONGINT): BOOLEAN;
	(** --query-budget: с отметки q0 (ObvSmt.queries) запросов больше бюджета *)
	BEGIN
		RETURN (gQueryBudget > 0) & (S.queries - q0 > gQueryBudget)
	END QueryOver;

	PROCEDURE GenLate (): BOOLEAN;
	(* построение условий позже 60% --deadline (страховка по часам) *)
	BEGIN
		IF (gGenDeadline > 0) & (Services.Ticks() > gGenDeadline) THEN S.NoteWallCap(S.capDeadline); RETURN TRUE END;
		RETURN FALSE
	END GenLate;

	PROCEDURE Work* (): LONGINT;
	(** детерминированная мера работы с запуска, мс «ненагруженной машины» *)
	BEGIN
		RETURN ObvStr.work DIV charsPerMs + S.zwork DIV rlimitPerMs + ObvMap.ops DIV mapOpsPerMs + A.ops DIV listOpsPerMs
	END Work;

	PROCEDURE Trace* (IN what, name: ARRAY OF CHAR);
	(** --trace-work: строка «obv: note: trace <мс> <мера работы, мс> what name» (где уходит время вне меры работы) *)
		VAR b: Builder;
	BEGIN
		IF ~traceWork THEN RETURN END;
		IF traceT0 = 0 THEN traceT0 := Services.Ticks() END;
		b := ObvStr.NewBuilder(); b.Add("obv: note: trace "); b.Int(Services.Ticks() - traceT0); b.Char(" "); b.Int(Work());
		b.Add(" q="); b.Int(S.queries); b.Add(" heap="); b.Int(Kernel.Allocated() DIV 1000000); b.Char(" "); b.Add(what); b.Char(" "); b.Add(name);
		Console.WriteStr(b.Done()^); Console.WriteLn
	END Trace;

	PROCEDURE ModQueryOver* (pct: INTEGER): BOOLEAN;
	(** --module-query-budget / --module-work-budget: с начала модуля запросов (работы) больше pct% бюджета *)
	BEGIN
		RETURN (gModQBudget > 0) & (S.queries - gModQ0 > LONG(gModQBudget) * pct DIV 100)
			OR (gModWorkBudget > 0) & (Work() - gModW0 > LONG(gModWorkBudget) * pct DIV 100)
	END ModQueryOver;

	PROCEDURE WorkOver* (w0: LONGINT): BOOLEAN;
	(** --work-budget: с отметки w0 (Work) работы процедуры больше бюджета *)
	BEGIN
		RETURN (gWorkBudget > 0) & (Work() - w0 > gWorkBudget)
	END WorkOver;

	PROCEDURE SetModuleQueryBudget* (n: INTEGER);
	(** отсчёт --module-query-budget — с этого вызова *)
	BEGIN
		gModQBudget := n; gModQ0 := S.queries
	END SetModuleQueryBudget;

	PROCEDURE SetWorkBudget* (proc, module: INTEGER);
	(** --work-budget (на процедуру) и --module-work-budget (отсчёт — с этого вызова), мс работы *)
	BEGIN
		gWorkBudget := proc; gModWorkBudget := module; gModW0 := Work()
	END SetWorkBudget;

	PROCEDURE PastDeadline* (): BOOLEAN;
	BEGIN
		IF (gDeadline > 0) & (Services.Ticks() > gDeadline) THEN S.NoteWallCap(S.capDeadline); RETURN TRUE END;
		RETURN FALSE
	END PastDeadline;

	PROCEDURE SetBudget* (budgetS, deadlineS: INTEGER);
	(** --budget S (на процедуру), --deadline S (на модуль, от вызова); 0 — без ограничения *)
	BEGIN
		gBudgetMs := budgetS * 1000;
		IF deadlineS > 0 THEN
			gDeadline := Services.Ticks() + LONG(deadlineS) * 1000; gGenDeadline := Services.Ticks() + LONG(deadlineS) * 600;
			gInferDeadline := Services.Ticks() + LONG(deadlineS) * 300
		ELSE gDeadline := 0; gGenDeadline := 0; gInferDeadline := 0
		END
	END SetBudget;

	PROCEDURE Now* (): LONGINT;
	BEGIN
		RETURN Services.Ticks()
	END Now;

	PROCEDURE Unsup (IN what: ARRAY OF CHAR; line: INTEGER);
		VAR b: Builder;
	BEGIN
		IF unsupported = NIL THEN
			b := ObvStr.NewBuilder(); b.Add(what);
			IF line > 0 THEN b.Add(" (line "); b.Int(line); b.Char(")") END;
			unsupported := b.Done()
		END
	END Unsup;

	PROCEDURE New (IN s: ARRAY OF CHAR): Str;
	BEGIN
		RETURN ObvStr.New(s)
	END New;

	PROCEDURE Cat (IN a, b, c, d, e: ARRAY OF CHAR): Str;
		VAR x: Builder;
	BEGIN
		x := ObvStr.NewBuilder(); x.Add(a); x.Add(b); x.Add(c); x.Add(d); x.Add(e);
		RETURN x.Done()
	END Cat;

	PROCEDURE IntStr (x: LONGINT): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Int(x);
		RETURN b.Done()
	END IntStr;

	PROCEDURE PrefixNames (n: Names; k: INTEGER): Names;
	(* первые k элементов n; курсор программы IVL (TASK.md 13.6) — курсор в той же точке пути (копия — ветвь) *)
		VAR r: Names; i: INTEGER; x: Str;
	BEGIN
		IF n IS ObvIvl.Cursor THEN
			r := n(ObvIvl.Cursor).Prefix(k); FOR i := 0 TO k - 1 DO x := n.Get(i) END	(* мера работы как у копии *)
		ELSE r := A.NewNames(); FOR i := 0 TO k - 1 DO r.Add(n.Get(i)) END
		END;
		RETURN r
	END PrefixNames;

	PROCEDURE CopyNames (n: Names): Names;
	BEGIN
		RETURN PrefixNames(n, n.len)
	END CopyNames;

	PROCEDURE AddAll (dst, src: Names);
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO src.len - 1 DO dst.Add(src.Get(i)) END
	END AddAll;

	PROCEDURE NewScalar (term: Str; t: T.Type): Scalar;
		VAR v: Scalar;
	BEGIN
		NEW(v); v.term := term; v.type := t;
		RETURN v
	END NewScalar;

	PROCEDURE OpenOfOpen (t: T.Type);
	(* значение ARRAY OF ARRAY OF T (CP): у внутреннего измерения нет длины в модели — ошибка, процедура
		пропускается (ADR 0012 п. 42); NewArr, NewRecArr — все значения-массивы строятся здесь *)
	BEGIN
		IF (t # NIL) & (t IS T.Array) & (t(T.Array).elem IS T.Array) & t(T.Array).elem(T.Array).open THEN
			Fail("open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported", 0, 0)
		END
	END OpenOfOpen;

	PROCEDURE NewArr (term, length: Str; t: T.Type): ArrVal;
		VAR v: ArrVal;
	BEGIN
		OpenOfOpen(t);
		NEW(v); v.term := term; v.length := length; v.type := t;
		RETURN v
	END NewArr;

	PROCEDURE NewRecArr (cols: Map; length: Str; t: T.Type): ArrVal;
		VAR v: ArrVal;
	BEGIN
		OpenOfOpen(t);
		NEW(v); v.term := ObvStr.New("false"); v.cols := cols; v.length := length; v.type := t;
		RETURN v
	END NewRecArr;

	PROCEDURE NewRec (fields: Map; t: T.Type; inexact: BOOLEAN): RecVal;
		VAR v: RecVal;
	BEGIN
		NEW(v); v.fields := fields; v.type := t; v.inexact := inexact;
		RETURN v
	END NewRec;

	PROCEDURE NewHeap (term, sort: Str): HeapVal;
		VAR v: HeapVal;
	BEGIN
		NEW(v); v.term := term; v.sort := sort; v.type := T.NewArray(TRUE, 0, T.intT);
		RETURN v
	END NewHeap;

	PROCEDURE Dummy (): Value;
	BEGIN
		RETURN NewScalar(New("false"), T.boolT)
	END Dummy;

	PROCEDURE NewState (env: Map; asm: Names): State;
		VAR s: State;
	BEGIN
		NEW(s); s.env := env; s.asm := asm;
		RETURN s
	END NewState;

	PROCEDURE Clone (s: State): State;
	BEGIN
		RETURN NewState(ObvScopes.CopyMap(s.env), CopyNames(s.asm))
	END Clone;

	PROCEDURE Get (env: Map; IN name: ARRAY OF CHAR): Value;
		VAR x: ANYPTR;
	BEGIN
		x := env.Get(name);
		IF x = NIL THEN RETURN NIL END;
		RETURN x(Value)
	END Get;

	PROCEDURE TermOf (v: Value): Str;
	BEGIN
		WITH v: Scalar DO RETURN v.term
		| v: ArrVal DO RETURN v.term
		| v: MemVal DO RETURN v.term
		| v: HeapVal DO RETURN v.term
		ELSE RETURN New("false")
		END
	END TermOf;

	PROCEDURE Kind (v: Value): INTEGER;
	(* left.type.kind для ScalarVal, иначе -1 *)
	BEGIN
		IF (v # NIL) & (v IS Scalar) & (v.type # NIL) & (v.type IS T.Prim) THEN RETURN v.type.kind END;
		RETURN -1
	END Kind;

	PROCEDURE SortOf (t: T.Type; b: Builder);
	BEGIN
		IF t IS T.Array THEN b.Add("(Array Int "); SortOf(t(T.Array).elem, b); b.Char(")")
		ELSIF T.IsPrimKind(t, T.bool) THEN b.Add("Bool")
		ELSIF T.IsPrimKind(t, T.set) THEN b.Add("(_ BitVec 32)")
		ELSIF T.IsPrimKind(t, T.real) THEN b.Add("Real")
		ELSE b.Add("Int")
		END
	END SortOf;

	PROCEDURE Sort (t: T.Type): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); SortOf(t, b);
		RETURN b.Done()
	END Sort;

	PROCEDURE AllFields (r: T.Record; out: A.List);
	(* all_fields: сначала база *)
	BEGIN
		IF r.base # NIL THEN AllFields(r.base, out) END;
		out.AddAll(r.fields)
	END AllFields;

	PROCEDURE Fields (r: T.Record): A.List;
		VAR l: A.List;
	BEGIN
		l := A.NewList(); AllFields(r, l);
		RETURN l
	END Fields;

	PROCEDURE IsRecordish (t: T.Type): BOOLEAN;
	BEGIN
		WHILE (t # NIL) & (t IS T.Array) DO t := t(T.Array).elem END;
		RETURN (t # NIL) & (t IS T.Record)
	END IsRecordish;

	PROCEDURE InnermostRecord (t: T.Type): T.Record;
	BEGIN
		WHILE t IS T.Array DO t := t(T.Array).elem END;
		RETURN t(T.Record)
	END InnermostRecord;

	PROCEDURE ReplaceInnermost (t, ft: T.Type): T.Type;
	(* typesys.replace_innermost *)
	BEGIN
		IF t IS T.Array THEN
			RETURN T.NewArray(t(T.Array).open, t(T.Array).length, ReplaceInnermost(t(T.Array).elem, ft))
		END;
		RETURN ft
	END ReplaceInnermost;

	PROCEDURE EntryPoint (p: C.ProcInfo): BOOLEAN;
	BEGIN
		RETURN (p.exported OR p.escapes) & ~p.isImported & ~p.isModuleBody
	END EntryPoint;

	PROCEDURE IsParam (p: C.ProcInfo; IN name: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO p.params.len - 1 DO
			IF p.params.Get(i)(T.Param).name^ = name THEN RETURN TRUE END
		END;
		RETURN FALSE
	END IsParam;

	PROCEDURE RangeTerm (t: Str; lo, hi: LONGINT): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		b.Add("(and (<= "); b.AddStr(S.Int(lo)); b.Char(" "); b.AddStr(t); b.Add(") (<= "); b.AddStr(t); b.Char(" ");
		b.AddStr(S.Int(hi)); b.Add("))");
		RETURN b.Done()
	END RangeTerm;

	PROCEDURE IntRange (t: Str): Str;
	BEGIN
		RETURN RangeTerm(t, intMin, intMax)
	END IntRange;

	PROCEDURE CharRange (t: Str): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		b.Add("(and (<= 0 "); b.AddStr(t); b.Add(") (<= "); b.AddStr(t); b.Char(" "); b.Int(T.charMax); b.Add("))");
		RETURN b.Done()
	END CharRange;

	(* --- факты типов и обязательства ----------------------------------- *)

	PROCEDURE TypeRange (t: Str; ty: T.Type): Str;
	(* --dialect cp: диапазон целого типа CP; иначе INTEGER *)
		CONST longMin = MIN(LONGINT); longMax = MAX(LONGINT);
	BEGIN
		IF ty = T.longT THEN RETURN RangeTerm(t, longMin, longMax)
		ELSIF ty = T.shortT THEN RETURN RangeTerm(t, -32768, 32767)
		ELSIF ty = T.byteT THEN RETURN RangeTerm(t, -128, 127)
		END;
		RETURN IntRange(t)
	END TypeRange;

	PROCEDURE ArithType (l, r: ANYPTR): T.Type;
	(* тип результата арифметики CP: LONGINT, если один из операндов LONGINT, иначе INTEGER *)
	BEGIN
		IF (l # NIL) & (l(Value).type = T.longT) OR (r # NIL) & (r(Value).type = T.longT) THEN RETURN T.longT END;
		RETURN T.intT
	END ArithType;

	PROCEDURE (v: Verifier) ScalarRange (term: Str; t: T.Type): Str, NEW;
	BEGIN
		IF T.IsPrimKind(t, T.char) THEN RETURN CharRange(term) END;
		IF T.IsPrimKind(t, T.int) & v.overflow THEN RETURN TypeRange(term, t) END;
		IF cpDialect & ((t = T.byteT) OR (t = T.shortT)) THEN RETURN TypeRange(term, t) END;
		RETURN NIL
	END ScalarRange;

	PROCEDURE (v: Verifier) AddFact (name, fact: Str), NEW;
	BEGIN
		v.factNames.Add(name); v.factTerms.Add(fact)
	END AddFact;

	PROCEDURE IsNameStart (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "a") & (ch <= "z") OR (ch >= "A") & (ch <= "Z") OR (ch = "_") OR (ch = "$")
	END IsNameStart;

	PROCEDURE IsNameCh (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN IsNameStart(ch) OR (ch >= "0") & (ch <= "9") OR (ch = ".")
	END IsNameCh;

	PROCEDURE Tokens (text: Str; out: Names);
	(* _NAME_RE.findall, различные по первому вхождению *)
		VAR i, j: INTEGER; seen: Map; t: Str;
	BEGIN
		seen := ObvMap.New(); i := 0;
		WHILE text[i] # 0X DO
			IF IsNameStart(text[i]) THEN
				j := i; WHILE IsNameCh(text[j]) DO INC(j) END;
				t := ObvStr.Sub(text^, i, j - i);
				IF ~seen.Has(t^) THEN seen.Put(t^, NIL); out.Add(t) END;
				i := j
			ELSE INC(i)
			END
		END
	END Tokens;

	PROCEDURE IsDefName (t: Str): BOOLEAN;
	(* имя v.Define: «v_cpdef…» без пробелов *)
		VAR i: INTEGER;
	BEGIN
		IF ~((t[0] = "v") & (t[1] = "_") & (t[2] = "c") & (t[3] = "p") & (t[4] = "d") & (t[5] = "e") & (t[6] = "f")) THEN RETURN FALSE END;
		i := 7; WHILE (t[i] # 0X) & (t[i] # " ") & (t[i] # "(") DO INC(i) END;
		RETURN t[i] = 0X
	END IsDefName;

	PROCEDURE IsDefFact (f: Str): BOOLEAN;
	(* определение v.Define: «(= v_cpdef… терм)» *)
	BEGIN
		RETURN (f[0] = "(") & (f[1] = "=") & (f[2] = " ") & (f[3] = "v") & (f[4] = "_") & (f[5] = "c") & (f[6] = "p")
			& (f[7] = "d") & (f[8] = "e") & (f[9] = "f")
	END IsDefFact;

	PROCEDURE IsChainFact (f: Str): BOOLEAN;
	(* TASK.md 16: рамки записей в сырые записи и монотонность closed — цепочки свежих карт («(forall ((rb Int))» /
		«(forall ((co Int))»): с packed object invariant факты берутся транзитивно, иначе после второй записи значение
		поля объекта терялось бы *)
	BEGIN
		RETURN (ObvStr.Len(f^) > 16) & (ObvStr.Eq(ObvStr.Sub(f^, 0, 16), "(forall ((rb Int") OR ObvStr.Eq(ObvStr.Sub(f^, 0, 16), "(forall ((co Int"))
	END IsChainFact;

	PROCEDURE (v: Verifier) Define (term: Str; t: T.Type; IN sort: ARRAY OF CHAR): Str, NEW;
	(** --dialect cp: свежая константа с определяющим равенством среди фактов (RelevantFacts берёт факты имён
		из определения транзитивно) — большой терм в путях и значениях не копируется *)
		VAR name: Str;
	BEGIN
		name := v.b.Declare("cpdef", sort);
		v.AddFact(name, Cat("(= ", name^, " ", term^, ")"));
		RETURN name
	END Define;

	PROCEDURE (v: Verifier) Shrink (term: Str): Str, NEW;
	(** --dialect cp: формула пути длиннее compactJoinChars — имя (Define); длиннее hugeTermChars — процедура
		пропускается (иначе NEW в ObvStr.Builder даёт NIL и трап, Crypto_dev/Mod/X509Slh.cp) *)
	BEGIN
		IF ~cpDialect OR (ObvStr.Len(term^) <= compactJoinChars) OR (term[0] = "v") & IsDefName(term) THEN RETURN term END;
		IF ObvStr.Len(term^) > hugeTermChars THEN
			Fail("path formula too large (> 16M characters)", v.p.line, v.p.col); RETURN C.S("true")
		END;
		RETURN v.Define(term, T.boolT, "Bool")
	END Shrink;

	PROCEDURE (v: Verifier) FactsOf (IN name: ARRAY OF CHAR; out: Names), NEW;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO v.factNames.len - 1 DO
			IF v.factNames.Get(i)^ = name THEN out.Add(v.factTerms.Get(i)) END
		END
	END FactsOf;

	PROCEDURE (v: Verifier) RelevantFacts (asm: Names; goal: Str): Names, NEW;
		VAR names, found: Map; facts, toks: Names; i, j: INTEGER; t: Str;
	BEGIN
		facts := A.NewNames();
		IF v.factNames.len = 0 THEN RETURN facts END;
		names := ObvMap.New();
		FOR i := 0 TO v.factNames.len - 1 DO names.Put(v.factNames.Get(i)^, NIL) END;
		found := ObvMap.New();
		FOR i := 0 TO asm.len - 1 DO
			toks := A.NewNames(); Tokens(asm.Get(i), toks);
			FOR j := 0 TO toks.len - 1 DO
				t := toks.Get(j);
				IF names.Has(t^) & ~found.Has(t^) THEN found.Put(t^, NIL); v.FactsOf(t^, facts) END
			END
		END;
		toks := A.NewNames(); Tokens(goal, toks);
		FOR j := 0 TO toks.len - 1 DO
			t := toks.Get(j);
			IF names.Has(t^) & ~found.Has(t^) THEN v.FactsOf(t^, facts) END
		END;
		IF cpDialect THEN	(* замыкание по определениям v.Define *)
			FOR j := 0 TO toks.len - 1 DO found.Put(toks.Get(j)^, NIL) END;
			i := 0;
			WHILE i < facts.len DO
				IF IsDefFact(facts.Get(i)) OR (packedInvs # NIL) & (packedInvs.len > 0) & IsChainFact(facts.Get(i)) THEN
					toks := A.NewNames(); Tokens(facts.Get(i), toks);
					FOR j := 0 TO toks.len - 1 DO
						t := toks.Get(j);
						IF names.Has(t^) & ~found.Has(t^) THEN found.Put(t^, NIL); v.FactsOf(t^, facts) END
					END
				END;
				INC(i)
			END
		END;
		RETURN facts
	END RelevantFacts;

	PROCEDURE Prefix (IN s, p: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (p[i] # 0X) & (s[i] = p[i]) DO INC(i) END;
		RETURN p[i] = 0X
	END Prefix;

	PROCEDURE Has (IN s, p: ARRAY OF CHAR): BOOLEAN;
		VAR i, j: INTEGER;
	BEGIN
		i := 0;
		WHILE s[i] # 0X DO
			j := 0; WHILE (p[j] # 0X) & (s[i + j] = p[j]) DO INC(j) END;
			IF p[j] = 0X THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END Has;

	PROCEDURE KindOf (IN label: ARRAY OF CHAR): Str;
	(* Obligation.kind по метке: в CP вид не передаётся, а выводится (метки однозначны) *)
		VAR k: ARRAY 32 OF CHAR;
	BEGIN
		IF (label = "NIL dereference") OR (label = "procedure variable is not NIL") THEN k := "nil"
		ELSIF Prefix(label, "type invariant ") THEN k := "type_invariant"
		ELSIF label = "missing return" THEN k := "return"
		ELSIF Has(label, " follows from the contract of ") THEN k := "proc_refinement"
		ELSIF Prefix(label, "postcondition #") OR Prefix(label, "machine: refines step ") OR Prefix(label, "machine: liveness ") & ~Prefix(label, "machine: liveness enabled (init)") THEN k := "postcondition"
		ELSIF Prefix(label, "precondition #") THEN k := "precondition"
		ELSIF label = "code agrees with explicit definition" THEN k := "helper_equivalence"
		ELSIF Prefix(label, "object invariant #") OR Prefix(label, "global invariant #") OR Prefix(label, "module invariant #") THEN
			k := "module_invariant"
		ELSIF Prefix(label, "ASSERT") THEN k := "assert"
		ELSIF (label = "source array fits into destination") OR (label = "string fits into array") THEN k := "array_copy"
		ELSIF label = "CASE exhaustive" THEN k := "case_exhaustive"
		ELSIF label = "loop termination" THEN k := "termination"
		ELSIF label = "recursion termination" THEN k := "recursion_termination"
		ELSIF Prefix(label, "recursion measure") THEN k := "recursion_variant"
		ELSIF label = "loop invariant entry" THEN k := "loop_entry"
		ELSIF label = "loop invariant preservation" THEN k := "loop_preservation"
		ELSIF Prefix(label, "inferred loop invariant entry") THEN k := "candidate_entry"
		ELSIF Prefix(label, "inferred loop invariant preservation") THEN k := "candidate_preservation"
		ELSIF Prefix(label, "loop variant") THEN k := "loop_variant"
		ELSIF label = "type guard" THEN k := "type_guard"
		ELSIF label = "array bounds" THEN k := "bounds"
		ELSIF label = "set element range" THEN k := "set_range"
		ELSIF label = "integer overflow" THEN k := "overflow"
		ELSIF (label = "division by zero") OR (label = "positive divisor") THEN k := "division"
		ELSIF label = "CHR range" THEN k := "chr_range"
		ELSIF Prefix(label, "narrowing to ") OR Prefix(label, "SHORT to ") THEN k := "narrowing"	(* ADR 0012 п. 15 *)
		ELSIF label = "shift count" THEN k := "shift"
		ELSIF Has(label, " invariant implies ") THEN k := "invariant_strengthening"
		ELSE k := "other"
		END;
		RETURN New(k)
	END KindOf;

	PROCEDURE (v: Verifier) SiteLabel (o: Obligation; VAR line, col: INTEGER; VAR label: Str), NEW;
	(* обязательство встроенной процедуры: позиция внешнего вызова, метка «... in P (line N)» *)
		VAR site: Pos; b: Builder;
	BEGIN
		IF v.callSites.len > 0 THEN
			o.originLine := line; o.originCol := col;
			site := v.callSites.Get(0)(Pos); line := site.line; col := site.col;
			b := ObvStr.NewBuilder(); b.AddStr(label); b.Add(" in "); b.AddStr(v.p.name); b.Add(" (line "); b.Int(o.originLine);
			b.Char(")"); label := b.Done()
		END
	END SiteLabel;

	PROCEDURE^ (v: Verifier) AddLemmaFacts (asm: Names), NEW;

	PROCEDURE (v: Verifier) NewAsm (): Names, NEW;
	(* пустой путь генератора: курсор программы IVL процедуры (TASK.md 13.6, этап 3); --no-ivl — список *)
	BEGIN
		IF noIvl THEN RETURN A.NewNames() ELSE RETURN v.ivl.NewCursor() END
	END NewAsm;

	PROCEDURE (v: Verifier) AddObligation (line, col: INTEGER; asm: Names; goal, label: Str), NEW;
		VAR o: Obligation; n: ObvIvl.Node; i: INTEGER; x: Str;
	BEGIN
		IF ~Ok() OR (goal^ = "true") THEN RETURN END;
		NEW(o); o.kind := KindOf(label^);
		v.SiteLabel(o, line, col, label);
		o.label := label; o.proc := v.root.name; o.goal := goal; o.line := line; o.col := col;
		o.asm := v.RelevantFacts(asm, goal);
		IF ~noIvl THEN	(* TASK.md 13.6: путь — команды assume программы IVL, проверка — assert *)
			IF (asm IS ObvIvl.Cursor) & (asm(ObvIvl.Cursor).prog = v.ivl) THEN	(* этап 3: курсор — конец пути генератора *)
				FOR i := 0 TO asm.len - 1 DO x := asm.Get(i) END;	(* мера работы как у прежнего AddAll *)
				n := v.ivl.AssertAt(asm(ObvIvl.Cursor), goal, label, line, col)
			ELSE v.ivl.Sync(asm); n := v.ivl.Assert(goal, label, line, col); INC(ivlFallbacks)
			END;
			o.node := n;
			IF ivlWp OR leanWp THEN o.facts := CopyNames(o.asm); v.AddLemmaFacts(o.facts) END;
			ObvIvl.PathAssumptions(n, o.asm)
		ELSE AddAll(o.asm, asm)
		END;
		v.AddLemmaFacts(o.asm);
		v.obligations.Add(o);
		IF v.safety & ~v.noAssume THEN asm.Add(goal) END	(* assert-then-assume: проверка, которая не прошла, — ловушка *)
	END AddObligation;

	PROCEDURE (v: Verifier) HavocBegin (asm: Names; VAR saved: Names; VAR m, stamp: INTEGER), NEW;
	(* TASK.md 13.6, этап 2: окно команды havoc — новые константы SMT (Declare) до HavocEnd *)
	BEGIN
		saved := v.b.trace; v.b.trace := A.NewNames(); m := asm.len; stamp := v.ivl.stamp
	END HavocBegin;

	PROCEDURE (v: Verifier) HavocEnd (asm: Names; saved: Names; m, stamp: INTEGER; what: INTEGER; name: Str; line, col: INTEGER), NEW;
	(* havoc новых констант окна в программу IVL после первых m допущений пути (состояние на HavocBegin); если
		программа менялась внутри окна (проверки, вложенные окна) — после всех текущих допущений. Мера работы
		не меняется (ObvIvl.SyncTo без счёта); запросы тоже: havoc в путь допущений не входит *)
		VAR t: Names;
	BEGIN
		t := v.b.trace; v.b.trace := saved;
		IF ~noIvl & (t.len > 0) THEN
			IF m > asm.len THEN m := asm.len END;
			IF (asm IS ObvIvl.Cursor) & (asm(ObvIvl.Cursor).prog = v.ivl) THEN	(* этап 3: в путь курсора после m допущений *)
				asm(ObvIvl.Cursor).HavocAt(t, m, what, name, line, col)
			ELSE
				IF v.ivl.stamp # stamp THEN m := asm.len END;
				v.ivl.SyncTo(asm, m, FALSE); v.ivl.HavocAt(t, what, name, line, col)
			END
		END
	END HavocEnd;

	PROCEDURE (v: Verifier) AddWrapObligation (line, col: INTEGER; asm: Names; goal, label: Str), NEW;
	(* находка без трапа (тихий перенос при сужении): значение уже перенесено точно, поэтому цель после
		проверки не предполагается — следующие доказательства не зависят от того, что переноса не было *)
	BEGIN
		v.noAssume := TRUE; v.AddObligation(line, col, asm, goal, label); v.noAssume := FALSE
	END AddWrapObligation;

	PROCEDURE (v: Verifier) AddUnknownObligation (line, col: INTEGER; reason, label: Str), NEW;
	(** add_unknown_obligation: UNKNOWN без решателя, запрос — (assert (not true)) без предположений *)
		VAR o: Obligation;
	BEGIN
		IF ~Ok() THEN RETURN END;
		NEW(o); o.kind := KindOf(label^);
		v.SiteLabel(o, line, col, label);
		o.label := label; o.proc := v.root.name; o.goal := ObvStr.New("true"); o.line := line; o.col := col;
		o.asm := A.NewNames(); o.forced := reason; o.reason := reason;
		v.obligations.Add(o)
	END AddUnknownObligation;

	PROCEDURE (v: Verifier) AddScalarFact (name: Str; t: T.Type), NEW;
		VAR f: Str;
	BEGIN
		f := v.ScalarRange(name, t);
		IF f # NIL THEN v.AddFact(name, f) END
	END AddScalarFact;

	(* --- SET, REAL, строки (ADR 0008) ------------------------------------ *)

	PROCEDURE (v: Verifier) TieReal (name: Str), NEW;
	(* _tie_to_real_abstraction *)
	BEGIN
		IF v.realSel = NIL THEN v.realSel := v.b.NewAbstraction("REAL arithmetic is not interpreted") END;
		v.AddFact(name, v.realSel)
	END TieReal;

	PROCEDURE (v: Verifier) Opaque (IN suffix, sort: ARRAY OF CHAR; t: T.Type): Value, NEW;
		VAR b: Builder; name: Str;
	BEGIN
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add(suffix);
		name := v.b.Declare(b.Done()^, sort); v.TieReal(name);
		RETURN NewScalar(name, t)
	END Opaque;

	PROCEDURE (v: Verifier) OpaqueReal (): Value, NEW;
	(* opaque_real: REAL не интерпретируется *)
	BEGIN
		RETURN v.Opaque("_real", "Real", T.realT)
	END OpaqueReal;

	PROCEDURE (v: Verifier) OpaqueBool (): Value, NEW;
	BEGIN
		RETURN v.Opaque("_rcmp", "Bool", T.boolT)
	END OpaqueBool;

	PROCEDURE SetToInt (t: Str): Str;
	(* set_to_int: ORD(s) *)
	BEGIN
		RETURN Cat("(- (bv2int ", t^, ") (ite (bvslt ", t^, " (_ bv0 32)) 4294967296 0))")
	END SetToInt;

	PROCEDURE SexpEnd (IN s: ARRAY OF CHAR; i: INTEGER): INTEGER;
	(* позиция за s-выражением, начатым в s[i] (атом или скобки) *)
		VAR d: INTEGER;
	BEGIN
		IF s[i] = "(" THEN
			d := 0;
			REPEAT
				IF s[i] = "(" THEN INC(d) ELSIF s[i] = ")" THEN DEC(d) END;
				INC(i)
			UNTIL (d = 0) OR (s[i] = 0X)
		ELSE
			WHILE (s[i] # 0X) & (s[i] # " ") & (s[i] # "(") & (s[i] # ")") DO INC(i) END
		END;
		RETURN i
	END SexpEnd;

	PROCEDURE HasPrefix (IN s, p: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (p[i] # 0X) & (s[i] = p[i]) DO INC(i) END;
		RETURN p[i] = 0X
	END HasPrefix;

	PROCEDURE UnSetToInt (t: Str): Str;
	(* t = SetToInt(x) — x, иначе NIL *)
		VAR j: INTEGER; x: Str;
	BEGIN
		IF (t = NIL) OR ~HasPrefix(t^, "(- (bv2int ") THEN RETURN NIL END;
		j := SexpEnd(t^, 11); x := ObvStr.Sub(t^, 11, j - 11);
		IF SetToInt(x)^ = t^ THEN RETURN x END;
		RETURN NIL
	END UnSetToInt;

	PROCEDURE ^ BvOf (t: Str): Str;

	PROCEDURE BvArith (t: Str): Str;
	(* --dialect cp: int2bv — гомоморфизм по модулю 2^32: (+ a b) -> bvadd, (- a b) -> bvsub, (- a) -> bvneg,
		ORD(x) -> x; без круга int -> bv -> int в цепочках ROT/LSH/SYSTEM.VAL (ADR 0012). Иначе NIL. *)
		VAR x, a, c: Str; i, j, k, n: INTEGER;
	BEGIN
		x := UnSetToInt(t); IF x # NIL THEN RETURN x END;
		IF ~(HasPrefix(t^, "(+ ") OR HasPrefix(t^, "(- ")) THEN RETURN NIL END;
		n := ObvStr.Len(t^); IF (n < 5) OR (t[n - 1] # ")") THEN RETURN NIL END;
		i := 3; j := SexpEnd(t^, i); a := ObvStr.Sub(t^, i, j - i);
		IF t[j] = ")" THEN
			IF (t[1] = "-") & (j = n - 1) THEN RETURN Cat("(bvneg ", BvOf(a)^, ")", "", "") END;
			RETURN NIL
		END;
		IF t[j] # " " THEN RETURN NIL END;
		k := SexpEnd(t^, j + 1);
		IF k # n - 1 THEN RETURN NIL END;
		c := ObvStr.Sub(t^, j + 1, k - j - 1);
		IF t[1] = "+" THEN RETURN Cat("(bvadd ", BvOf(a)^, " ", BvOf(c)^, ")") END;
		RETURN Cat("(bvsub ", BvOf(a)^, " ", BvOf(c)^, ")")
	END BvArith;

	PROCEDURE BvOf (t: Str): Str;
		VAR x: LONGINT; b: Builder; r: Str;
	BEGIN
		IF cpDialect THEN r := BvArith(t); IF r # NIL THEN RETURN r END END;
		IF S.LiteralInt(t, x) & (x >= 0) & (x < 4294967296) THEN
			b := ObvStr.NewBuilder(); b.Add("(_ bv"); b.Int(x); b.Add(" 32)"); RETURN b.Done()
		END;
		RETURN Cat("((_ int2bv 32) ", t^, ")", "", "")
	END BvOf;

	PROCEDURE (v: Verifier) StringValue (text: Str; line, col: INTEGER): Value, NEW;
	(* string_value: литерал как ARRAY OF CHAR с 0X *)
		VAR name: Str; i, n: INTEGER; b: Builder;
	BEGIN
		n := ObvStr.Len(text^);
		FOR i := 0 TO n - 1 DO
			IF ORD(text[i]) > T.charMax THEN Fail("string literal contains a character outside 0X..0FFX", line, col); RETURN Dummy() END
		END;
		name := v.b.Declare("str", "(Array Int Int)");
		FOR i := 0 TO n DO
			b := ObvStr.NewBuilder(); b.Add("(= (select "); b.AddStr(name); b.Char(" "); b.Int(i); b.Char(")");
			b.Char(" "); IF i < n THEN b.Int(ORD(text[i])) ELSE b.Char("0") END; b.Char(")");
			v.AddFact(name, b.Done())
		END;
		RETURN NewArr(name, S.Int(n + 1), T.NewArray(FALSE, n + 1, T.charT))
	END StringValue;

	(* --- значения -------------------------------------------------------- *)

	PROCEDURE^ (v: Verifier) InvariantFor (t: T.Type): Sm.InvariantInfo, NEW;

	PROCEDURE (v: Verifier) RejectInvariantElements (a: T.Array), NEW;
		VAR t: T.Type; cur: T.Record; fl: A.List; i: INTEGER; f: T.Field; b: Builder;
	BEGIN
		t := a; WHILE t IS T.Array DO t := t(T.Array).elem END;
		cur := t(T.Record);
		WHILE cur # NIL DO
			IF v.InvariantFor(cur) # NIL THEN
				b := ObvStr.NewBuilder(); b.Add("arrays of records with a type invariant ("); b.AddStr(cur.name);
				b.Add(") are not supported"); T.FailB(b, 0, 0); RETURN
			END;
			cur := cur.base
		END;
		fl := Fields(t(T.Record));
		FOR i := 0 TO fl.len - 1 DO
			f := fl.Get(i)(T.Field);
			IF (f.type IS T.Record) & (v.InvariantFor(f.type) # NIL) THEN
				b := ObvStr.NewBuilder(); b.Add("arrays of records with a type invariant ("); b.AddStr(f.type(T.Record).name);
				b.Add(") are not supported"); T.FailB(b, 0, 0); RETURN
			END;
			IF (f.type IS T.Array) & IsRecordish(f.type) THEN v.RejectInvariantElements(f.type(T.Array)) END
		END
	END RejectInvariantElements;

	PROCEDURE ArrLen (a: T.Array): Str;
	(* длина массива фиксированной длины — литерал; длина < 0 (неизвестна: SIZE записи в длине, ObvSemCore.ResolveArray,
		ADR 0012 п. 56) — «не поддержано»: значение такого массива не строится, процедура пропускается *)
	BEGIN
		IF a.length < 0 THEN Fail("array length depends on SIZE of a record (CP layout is not modelled)", 0, 0); RETURN S.Int(0) END;
		RETURN S.Int(a.length)
	END ArrLen;

	PROCEDURE (v: Verifier) Fresh (t: T.Type; IN hint: ARRAY OF CHAR; asm: Names; lenOv: Str): Value, NEW;
		VAR name, len: Str; a: T.Array; fl: A.List; i: INTEGER; f: T.Field; fields: Map; b: Builder;
	BEGIN
		IF ~Ok() THEN RETURN Dummy() END;
		IF t IS T.Prim THEN
			name := v.b.Declare(hint, Sort(t)^); v.AddScalarFact(name, t);
			RETURN NewScalar(name, t)
		ELSIF (t IS T.Pointer) OR (t IS T.Proc) THEN
			name := v.b.Declare(hint, "Int"); v.AddFact(name, Cat("(>= ", name^, " 0)", "", ""));
			RETURN NewScalar(name, t)
		ELSIF t IS T.Unsupported THEN
			name := v.b.Declare(hint, "Int");
			RETURN NewScalar(name, t)
		ELSIF t IS T.Array THEN
			a := t(T.Array);
			IF IsRecordish(a) & ~a.open & (lenOv = NIL) THEN lenOv := ArrLen(a) END;
			IF IsRecordish(a) & (lenOv # NIL) THEN
				v.RejectInvariantElements(a);
				fl := Fields(InnermostRecord(a)); fields := ObvMap.New();
				FOR i := 0 TO fl.len - 1 DO
					f := fl.Get(i)(T.Field);
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
					fields.Put(f.name^, v.Fresh(ReplaceInnermost(a, f.type), b.Done()^, asm, lenOv))
				END;
				RETURN NewRecArr(fields, lenOv, a)
			END;
			IF lenOv # NIL THEN len := lenOv
			ELSIF ~a.open THEN len := ArrLen(a)
			ELSE
				b := ObvStr.NewBuilder(); b.Add(hint); b.Add("_len");
				len := v.b.Declare(b.Done()^, "Int");
				IF v.safety THEN
					(* OBNC не допускает массивов длины 0; LEN — INTEGER *)
					v.AddFact(len, Cat("(and (>= ", len^, " 1) (<= ", len^, Cat(" ", IntStr(intMax)^, "))", "", "")^))
				ELSIF asm # NIL THEN
					asm.Add(Cat("(>= ", len^, " 0)", "", ""));
					IF v.overflow THEN asm.Add(Cat("(<= ", len^, " ", IntStr(intMax)^, ")")) END
				END
			END;
			IF IsRecordish(a) THEN RETURN v.Fresh(a, hint, asm, len) END;
			name := v.b.Declare(hint, Sort(a)^);
			RETURN NewArr(name, len, a)
		ELSIF t IS T.Record THEN
			fl := Fields(t(T.Record)); fields := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
				fields.Put(f.name^, v.Fresh(f.type, b.Done()^, asm, NIL))
			END;
			RETURN NewRec(fields, t, FALSE)
		END;
		Unsup("unsupported type", 0);
		RETURN Dummy()
	END Fresh;

	PROCEDURE (v: Verifier) Havoc (val: Value; IN hint: ARRAY OF CHAR): Value, NEW;
		VAR name: Str; fl: A.List; i: INTEGER; f: T.Field; fields: Map; b: Builder;
	BEGIN
		WITH val: Scalar DO
			name := v.b.Declare(hint, Sort(val.type)^);
			IF (val.type IS T.Pointer) OR (val.type IS T.Proc) THEN v.AddFact(name, Cat("(>= ", name^, " 0)", "", ""))
			ELSE v.AddScalarFact(name, val.type)
			END;
			RETURN NewScalar(name, val.type)
		| val: MemVal DO
			NEW(val); val.term := v.b.Declare(hint, "(Array Int Int)"); RETURN val
		| val: HeapVal DO
			RETURN NewHeap(v.b.Declare(hint, val.sort^), val.sort)
		| val: ArrVal DO
			IF val.cols # NIL THEN
				fl := Fields(InnermostRecord(val.type)); fields := ObvMap.New();
				FOR i := 0 TO fl.len - 1 DO
					f := fl.Get(i)(T.Field);
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
					fields.Put(f.name^, v.Havoc(Get(val.cols, f.name^), b.Done()^))
				END;
				RETURN NewRecArr(fields, val.length, val.type)
			END;
			name := v.b.Declare(hint, Sort(val.type)^);
			RETURN NewArr(name, val.length, val.type)
		| val: RecVal DO
			fl := Fields(val.type(T.Record)); fields := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
				fields.Put(f.name^, v.Havoc(Get(val.fields, f.name^), b.Done()^))
			END;
			RETURN NewRec(fields, val.type, val.inexact)
		ELSE
			Unsup("havoc of this value", 0); RETURN Dummy()
		END
	END Havoc;

	PROCEDURE^ (v: Verifier) PointerFacts (term: Str; pt: T.Pointer; env: Map; entry: BOOLEAN; out: Names), NEW;

	PROCEDURE (v: Verifier) Project (arr: ArrVal; idx: Str; env: Map; asm: Names; spec: BOOLEAN): Value, NEW;
		VAR term, f: Str; elem: T.Type; fl: A.List; i: INTEGER; fd: T.Field; cols: Map;
	BEGIN
		IF arr.cols # NIL THEN
			elem := arr.type(T.Array).elem;
			fl := Fields(InnermostRecord(arr.type)); cols := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				fd := fl.Get(i)(T.Field);
				cols.Put(fd.name^, v.Project(Get(arr.cols, fd.name^)(ArrVal), idx, env, asm, spec))
			END;
			IF elem IS T.Record THEN RETURN NewRec(cols, elem, FALSE) END;
			IF elem(T.Array).open THEN Fail("open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported", 0, 0) END;
			RETURN NewRecArr(cols, ArrLen(elem(T.Array)), elem)
		END;
		term := Cat("(select ", arr.term^, " ", idx^, ")");
		elem := arr.type(T.Array).elem;
		IF elem IS T.Array THEN
			IF elem(T.Array).open THEN Fail("open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported", 0, 0) END;
			RETURN NewArr(term, ArrLen(elem(T.Array)), elem)
		END;
		IF ~spec & ~(elem IS T.Unsupported) THEN
			IF elem IS T.Pointer THEN v.PointerFacts(term, elem(T.Pointer), env, FALSE, asm)
			ELSE f := v.ScalarRange(term, elem); IF f # NIL THEN asm.Add(f) END
			END
		END;
		RETURN NewScalar(term, elem)
	END Project;

	PROCEDURE Update (arr: ArrVal; idx: Str; val: Value): Value;
		VAR nt, sel: Str; b: Builder; fl: A.List; i: INTEGER; fd: T.Field; cols, src: Map;
	BEGIN
		IF arr.cols # NIL THEN
			IF val IS RecVal THEN src := val(RecVal).fields
			ELSIF (val IS ArrVal) & (val(ArrVal).cols # NIL) THEN src := val(ArrVal).cols
			ELSE Fail("internal: record element expected", 0, 0); RETURN arr
			END;
			fl := Fields(InnermostRecord(arr.type)); cols := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				fd := fl.Get(i)(T.Field);
				cols.Put(fd.name^, Update(Get(arr.cols, fd.name^)(ArrVal), idx, Get(src, fd.name^)))
			END;
			RETURN NewRecArr(cols, arr.length, arr.type)
		END;
		nt := TermOf(val);
		sel := Cat("(select ", arr.term^, " ", idx^, ")");
		IF nt^ = sel^ THEN RETURN arr END;
		b := ObvStr.NewBuilder(); b.Add("(store "); b.AddStr(arr.term); b.Char(" "); b.AddStr(idx); b.Char(" ");
		b.AddStr(nt); b.Char(")");
		RETURN NewArr(b.Done(), arr.length, arr.type)
	END Update;

	(* --- куча: раскладка (heap_layout) ------------------------------------ *)

	PROCEDURE Contains (l: A.List; x: ANYPTR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO IF l.Get(i) = x THEN RETURN TRUE END END;
		RETURN FALSE
	END Contains;

	PROCEDURE TypeId (r: T.Record): INTEGER;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO layout.records.len - 1 DO IF layout.records.Get(i) = r THEN RETURN i + 1 END END;
		RETURN 0
	END TypeId;

	PROCEDURE Activate (key: Str);
	(* ADR 0012 п. 55: карта становится активной во всём модуле; текущая процедура повторяется с ней *)
		VAR i: INTEGER;
	BEGIN
		layout.active.Put(key^, NIL); layout.keyList := A.NewNames();
		FOR i := 0 TO layout.allKeys.len - 1 DO
			IF layout.active.Has(layout.allKeys.Get(i)^) THEN layout.keyList.Add(layout.allKeys.Get(i)) END
		END;
		(* попытка доигрывается вхолостую (запросы z3 — unknown без решателя, HeapMap даёт пустышку), чтобы за один
			повтор собрать все новые карты процедуры, а не по одной на попытку *)
		layoutGrew := TRUE; S.dryRun := TRUE
	END Activate;

	PROCEDURE KeyOf (r: T.Record; IN path: ARRAY OF CHAR): Str;
	(* layout.keys.get((id(r), path)) *)
		VAR b: Builder; x: ANYPTR;
	BEGIN
		IF r = NIL THEN RETURN NIL END;
		b := ObvStr.NewBuilder(); b.Int(TypeId(r)); b.Char("|"); b.Add(path);
		x := layout.keys.Get(b.Done()^);
		IF x = NIL THEN RETURN NIL END;
		IF layout.lazy & ~layout.active.Has(x(T.Name).s^) THEN Activate(x(T.Name).s) END;
		RETURN x(T.Name).s
	END KeyOf;

	PROCEDURE Inactive (r: T.Record; IN path: ARRAY OF CHAR): BOOLEAN;
	(* lazy: карта r.path есть, но её ещё никто не читал — запись в неё можно пропустить (её не прочтут: иначе повтор) *)
		VAR b: Builder; x: ANYPTR;
	BEGIN
		IF (r = NIL) OR ~layout.lazy THEN RETURN FALSE END;
		b := ObvStr.NewBuilder(); b.Int(TypeId(r)); b.Char("|"); b.Add(path);
		x := layout.keys.Get(b.Done()^);
		RETURN (x # NIL) & ~layout.active.Has(x(T.Name).s^)
	END Inactive;

	PROCEDURE DeclaringRecord (r: T.Record; IN name: ARRAY OF CHAR): T.Record;
		VAR i: INTEGER;
	BEGIN
		WHILE r # NIL DO
			FOR i := 0 TO r.fields.len - 1 DO
				IF r.fields.Get(i)(T.Field).name^ = name THEN RETURN r END
			END;
			r := r.base
		END;
		RETURN NIL
	END DeclaringRecord;

	PROCEDURE OwnField (r: T.Record; IN name: ARRAY OF CHAR): T.Field;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO r.fields.len - 1 DO
			IF r.fields.Get(i)(T.Field).name^ = name THEN RETURN r.fields.Get(i)(T.Field) END
		END;
		RETURN NIL
	END OwnField;

	PROCEDURE LWalk (t: T.Type; onHeap: BOOLEAN; seenOn, seenOff, recs, heap: A.List);
		VAR i: INTEGER; r: T.Record;
	BEGIN
		IF t = NIL THEN RETURN END;
		IF onHeap THEN
			IF Contains(seenOn, t) THEN RETURN END; seenOn.Add(t)
		ELSE
			IF Contains(seenOff, t) THEN RETURN END; seenOff.Add(t)
		END;
		IF t IS T.Pointer THEN LWalk(t(T.Pointer).target, TRUE, seenOn, seenOff, recs, heap)
		ELSIF t IS T.Array THEN LWalk(t(T.Array).elem, onHeap, seenOn, seenOff, recs, heap)
		ELSIF t IS T.Record THEN
			r := t(T.Record);
			IF ~Contains(recs, r) THEN recs.Add(r) END;
			IF onHeap & ~Contains(heap, r) THEN heap.Add(r) END;
			IF r.base # NIL THEN LWalk(r.base, onHeap, seenOn, seenOff, recs, heap) END;
			FOR i := 0 TO r.fields.len - 1 DO LWalk(r.fields.Get(i)(T.Field).type, FALSE, seenOn, seenOff, recs, heap) END
		END
	END LWalk;

	PROCEDURE LWalkMap (m: Map; vars: BOOLEAN; seenOn, seenOff, recs, heap: A.List);
		VAR i: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT;
	BEGIN
		FOR i := 0 TO m.Slots() - 1 DO
			IF m.At(i, k, x, n) & (x # NIL) THEN
				IF vars THEN LWalk(x(C.VarInfo).type, FALSE, seenOn, seenOff, recs, heap)
				ELSIF x IS T.Type THEN LWalk(x(T.Type), FALSE, seenOn, seenOff, recs, heap)
				END
			END
		END
	END LWalkMap;

	PROCEDURE SortByName (l: A.List);
		VAR i, j: INTEGER; x: ANYPTR;
	BEGIN
		FOR i := 1 TO l.len - 1 DO
			x := l.Get(i); j := i;
			WHILE (j > 0) & (l.Get(j - 1)(T.Record).name^ > x(T.Record).name^) DO l.Set(j, l.Get(j - 1)); DEC(j) END;
			l.Set(j, x)
		END
	END SortByName;

	PROCEDURE Leaves (prefix: Str; t: T.Type; outP: Names; outT: A.List);
		VAR fl: A.List; i: INTEGER; f: T.Field;
	BEGIN
		IF t IS T.Record THEN
			fl := Fields(t(T.Record));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field); Leaves(Cat(prefix^, ".", f.name^, "", ""), f.type, outP, outT)
			END
		ELSIF (t IS T.Array) & IsRecordish(t) THEN
			fl := Fields(InnermostRecord(t));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field); Leaves(Cat(prefix^, ".", f.name^, "", ""), ReplaceInnermost(t, f.type), outP, outT)
			END
		ELSE outP.Add(prefix); outT.Add(t)
		END
	END Leaves;

	PROCEDURE (rv: RawVis) Visit- (e: A.Expr; isCallee: BOOLEAN);
	(* SYSTEM.VAL(P, a), P — имя типа POINTER TO RECORD (модуля или процедуры): запись P — «сырая» *)
		VAR x: ANYPTR; t: T.Type; n: Str;
	BEGIN
		WITH e: A.CallExpr DO
			IF (e.callee IS A.Field) & (e.callee(A.Field).base IS A.Ident) & (e.callee(A.Field).base(A.Ident).name^ = "SYSTEM")
				& (e.callee(A.Field).name^ = "VAL") & (e.args.len = 2) & (e.args.Get(0) IS A.Ident) THEN
				n := e.args.Get(0)(A.Ident).name; x := NIL;
				IF rv.p # NIL THEN x := rv.p.types.Get(n^) END;
				IF x = NIL THEN x := rv.m.types.Get(n^) END;
				IF (x # NIL) & (x IS T.Pointer) THEN
					t := x(T.Pointer).target;
					IF (t # NIL) & (t IS T.Record) & ~Contains(rv.out, t) THEN rv.out.Add(t) END
				END
			END
		ELSE
		END
	END Visit;

	PROCEDURE RawRecords (m: Sm.ModuleInfo): A.List;
		VAR rv: RawVis; i: INTEGER; kk: ObvMap.Key; x: ANYPTR; n: LONGINT;
	BEGIN
		NEW(rv); rv.m := m; rv.out := A.NewList();
		IF cpDialect THEN
			FOR i := 0 TO m.procs.Slots() - 1 DO
				IF m.procs.At(i, kk, x, n) & ~x(C.ProcInfo).isImported & (x(C.ProcInfo).body # NIL) THEN
					rv.p := x(C.ProcInfo); ObvScopes.VisitStmtExprs(x(C.ProcInfo).body, rv)
				END
			END
		END;
		RETURN rv.out
	END RawRecords;

	PROCEDURE BuildLayout (m: Sm.ModuleInfo): Layout;
		VAR l: Layout; seenOn, seenOff, recs, heap, hs, lt: A.List; i, j, k: INTEGER; kk: ObvMap.Key; x: ANYPTR; n: LONGINT;
			p: C.ProcInfo; r, base: T.Record; changed: BOOLEAN; f: T.Field; lp: Names; key: Str; b: Builder;
	BEGIN
		seenOn := A.NewList(); seenOff := A.NewList(); recs := A.NewList(); heap := A.NewList();
		LWalkMap(m.types, FALSE, seenOn, seenOff, recs, heap);
		LWalkMap(m.globals, TRUE, seenOn, seenOff, recs, heap);
		LWalkMap(m.importedVars, TRUE, seenOn, seenOff, recs, heap);
		FOR i := 0 TO m.procs.Slots() - 1 DO
			IF m.procs.At(i, kk, x, n) THEN
				p := x(C.ProcInfo);
				FOR j := 0 TO p.params.len - 1 DO LWalk(p.params.Get(j)(T.Param).type, FALSE, seenOn, seenOff, recs, heap) END;
				IF p.ret # NIL THEN LWalk(p.ret, FALSE, seenOn, seenOff, recs, heap) END;
				LWalkMap(p.locals, TRUE, seenOn, seenOff, recs, heap);
				LWalkMap(p.types, FALSE, seenOn, seenOff, recs, heap)
			END
		END;
		changed := TRUE;
		WHILE changed DO
			changed := FALSE;
			FOR i := 0 TO recs.len - 1 DO
				r := recs.Get(i)(T.Record);
				IF ~Contains(heap, r) & (r.base # NIL) THEN
					base := r.base;
					WHILE base # NIL DO
						IF Contains(heap, base) THEN heap.Add(r); changed := TRUE; base := NIL ELSE base := base.base END
					END
				END
			END
		END;
		NEW(l); l.records := recs.Copy(); SortByName(l.records);
		l.keyList := A.NewNames(); l.leaf := ObvMap.New(); l.sort := ObvMap.New(); l.keys := ObvMap.New();
		l.imported := ObvMap.New(); l.hasHeap := heap.len > 0; l.raw := RawRecords(m);
		l.allKeys := A.NewNames(); l.active := ObvMap.New(); l.lazy := cpDialect;
		layout := l;
		hs := heap.Copy(); SortByName(hs);
		FOR i := 0 TO hs.len - 1 DO
			r := hs.Get(i)(T.Record);
			FOR j := 0 TO r.fields.len - 1 DO
				f := r.fields.Get(j)(T.Field);
				lp := A.NewNames(); lt := A.NewList(); Leaves(f.name, f.type, lp, lt);
				FOR k := 0 TO lp.len - 1 DO
					b := ObvStr.NewBuilder(); b.Add(heapPrefix); b.AddStr(r.name); b.Char("#"); b.Int(TypeId(r)); b.Char(".");
					b.AddStr(lp.Get(k)); key := b.Done();
					l.allKeys.Add(key); IF ~l.lazy THEN l.keyList.Add(key) END; l.leaf.Put(key^, lt.Get(k));
					l.sort.Put(key^, T.Box(Cat("(Array Int ", Sort(lt.Get(k)(T.Type))^, ")", "", "")));
					b := ObvStr.NewBuilder(); b.Int(TypeId(r)); b.Char("|"); b.AddStr(lp.Get(k));
					l.keys.Put(b.Done()^, T.Box(key));
					IF Contains(m.importedRecords, r) THEN l.imported.Put(key^, NIL) END
				END
			END
		END;
		RETURN l
	END BuildLayout;

	(* --- TASK.md 16: флаг closed объектов с packed object invariant ------------------------------------------- *)

	PROCEDURE ClosedKey (oi: Sm.ObjectInvariant): Str;
	(* призрачная карта «объект хотя бы раз упакован» (Formal.Packed) типа oi: адрес -> Bool, монотонна *)
	BEGIN
		RETURN Cat("$closed:", oi.typeName^, "", "", "")
	END ClosedKey;

	PROCEDURE AddClosedKeys (n: Names);
		VAR i: INTEGER;
	BEGIN
		IF packedInvs # NIL THEN FOR i := 0 TO packedInvs.len - 1 DO n.Add(ClosedKey(packedInvs.Get(i)(Sm.ObjectInvariant))) END END
	END AddClosedKeys;

	PROCEDURE AddClosedOut (out: Map);
	(* рамка цикла: флаг closed меняют Pack(p^) и любой вызов (вызываемая может упаковать объект) *)
		VAR n: Names; i: INTEGER;
	BEGIN
		n := A.NewNames(); AddClosedKeys(n);
		FOR i := 0 TO n.len - 1 DO out.Put(n.Get(i)^, NIL) END
	END AddClosedOut;

	PROCEDURE PackedFor (r: T.Record): Sm.ObjectInvariant;
	(* packed object invariant записи r (тип объекта — ровно r или её расширение) *)
		VAR i: INTEGER; oi: Sm.ObjectInvariant;
	BEGIN
		IF (packedInvs = NIL) OR (r = NIL) THEN RETURN NIL END;
		FOR i := 0 TO packedInvs.len - 1 DO
			oi := packedInvs.Get(i)(Sm.ObjectInvariant);
			IF (oi.ptype.target = r) OR r.Extends(oi.ptype.target) THEN RETURN oi END
		END;
		RETURN NIL
	END PackedFor;

	PROCEDURE HeapKeys (): Names;
		VAR n: Names;
	BEGIN
		n := CopyNames(layout.keyList);
		IF layout.hasHeap THEN n.Add(New(tagVar)) END;
		AddClosedKeys(n);
		RETURN n
	END HeapKeys;

	PROCEDURE SortOfKey (IN key: ARRAY OF CHAR): Str;
	BEGIN
		RETURN layout.sort.Get(key)(T.Name).s
	END SortOfKey;

	PROCEDURE (v: Verifier) SharedNames (p: C.ProcInfo): Names, NEW;
		VAR n: Names;
	BEGIN
		n := C.Keys(v.m.globals); AddAll(n, C.Keys(v.m.importedVars)); AddAll(n, C.Keys(p.outer));
		n.Add(New(memoryVar)); AddAll(n, HeapKeys());
		RETURN n
	END SharedNames;

	PROCEDURE (v: Verifier) GlobalsWithMemory (env: Map): Map, NEW;
		VAR n: Names; i: INTEGER; out: Map; x: ANYPTR;
	BEGIN
		n := v.SharedNames(v.p); out := ObvMap.New();
		FOR i := 0 TO n.len - 1 DO x := env.Get(n.Get(i)^); IF x # NIL THEN out.Put(n.Get(i)^, x) END END;
		RETURN out
	END GlobalsWithMemory;

	PROCEDURE (v: Verifier) ContractEnv (env: Map): Map, NEW;
		VAR out: Map; i: INTEGER; prm: T.Param; x: ANYPTR;
	BEGIN
		out := v.GlobalsWithMemory(env);
		FOR i := 0 TO v.p.params.len - 1 DO
			prm := v.p.params.Get(i)(T.Param); x := env.Get(prm.name^);
			IF x # NIL THEN out.Put(prm.name^, x) END
		END;
		RETURN out
	END ContractEnv;

	(* --- выражения -------------------------------------------------------- *)

	PROCEDURE CopyCx (c: Ctx): Ctx;
		VAR r: Ctx;
	BEGIN
		NEW(r); r^ := c^;
		RETURN r
	END CopyCx;

	PROCEDURE Cx (emit: BOOLEAN): Ctx;
		VAR c: Ctx;
	BEGIN
		NEW(c); c.emit := emit; c.spec := FALSE; c.inOld := FALSE; c.allowSpec := FALSE; c.old := NIL; c.res := NIL; c.consts := NIL;
		RETURN c
	END Cx;

	PROCEDURE SpecCx (old: Map; res: Value; consts: Map): Ctx;
		VAR c: Ctx;
	BEGIN
		c := Cx(FALSE); c.spec := TRUE; c.allowSpec := TRUE; c.old := old; c.res := res; c.consts := consts;
		RETURN c
	END SpecCx;

	PROCEDURE^ (v: Verifier) Eval (e: A.Expr; env: Map; asm: Names; c: Ctx): Value, NEW;
	PROCEDURE^ (v: Verifier) AssertInvariantsOfValue (val: Value; env: Map; asm: Names; line, col: INTEGER;
		assume: BOOLEAN), NEW;
	PROCEDURE^ (v: Verifier) AssumeInvariantsOfValue (val: Value; env: Map; asm: Names), NEW;
	PROCEDURE^ NilLocalFacts (val: Value; inRec: BOOLEAN; asm: Names);
	PROCEDURE^ (v: Verifier) FlagGuard (cond: A.Expr; st: State): Str, NEW;
	PROCEDURE^ (v: Verifier) HavocMemory (env: Map; IN suffix: ARRAY OF CHAR), NEW;
	PROCEDURE^ (v: Verifier) AddMemory (out: Map), NEW;
	PROCEDURE^ (v: Verifier) CheckGlobalInvariant (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	PROCEDURE^ (v: Verifier) ExecBlock (stmts: A.List; st: State): A.List, NEW;
	PROCEDURE^ (v: Verifier) HavocMethodCall (callee: A.Expr; args: A.List; st: State; line, col: INTEGER), NEW;
	PROCEDURE^ (v: Verifier) Write (st: State; target: A.Expr; val: Value; allowOpen: BOOLEAN), NEW;
	PROCEDURE^ (v: Verifier) Freeze (e: A.Expr; env: Map; asm: Names): A.Expr, NEW;
	PROCEDURE^ (v: Verifier) CheckModuleInvariant (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	PROCEDURE^ (v: Verifier) AssumeModuleInvariant (st: State), NEW;
	PROCEDURE^ (v: Verifier) AssumeGlobalInvariant (st: State), NEW;
	PROCEDURE^ (v: Verifier) Hint (IN name, suffix: ARRAY OF CHAR): Str, NEW;
	PROCEDURE^ (v: Verifier) CheckAssignmentInvariants (st: State; target: A.Expr), NEW;
	PROCEDURE^ (v: Verifier) AssertOpenAtCall (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	PROCEDURE^ (v: Verifier) Violation (st: State; s: ANYPTR; b: Builder), NEW;

	PROCEDURE RequireBool (val: Value; e: A.Expr): Str;
	BEGIN
		IF ~Ok() THEN RETURN New("false") END;
		IF Kind(val) # T.bool THEN Fail("must be BOOLEAN", e.line, e.col); RETURN New("false") END;
		RETURN val(Scalar).term
	END RequireBool;

	PROCEDURE RequireInt (val: Value; e: A.Expr): Str;
	BEGIN
		IF ~Ok() THEN RETURN New("0") END;
		IF Kind(val) # T.int THEN Fail("must be INTEGER", e.line, e.col); RETURN New("0") END;
		RETURN val(Scalar).term
	END RequireInt;

	PROCEDURE ValueMatches (expected: T.Type; val: Value): BOOLEAN;
		VAR ea: T.Array; va: T.Array;
	BEGIN
		IF val = NIL THEN RETURN FALSE END;
		IF expected IS T.Proc THEN
			RETURN (val IS Scalar) & ((val.type = T.nilT) OR (val.type IS T.Proc) & T.ProcSignatureMatches(expected(T.Proc), val.type(T.Proc)))
		ELSIF expected IS T.Pointer THEN
			RETURN (val IS Scalar) & (val.type IS T.Pointer) & T.PointerAccepts(expected(T.Pointer), val.type(T.Pointer))
		ELSIF expected IS T.Prim THEN
			RETURN (val IS Scalar) & ~(val.type IS T.Pointer) & (val.type.kind = expected.kind)
		ELSIF expected IS T.Array THEN
			IF ~(val IS ArrVal) THEN RETURN FALSE END;
			ea := expected(T.Array); va := val.type(T.Array);
			IF ~T.ElemCompatible(ea.elem, va.elem) THEN RETURN FALSE END;
			IF ea.open THEN RETURN TRUE END;
			RETURN ~va.open & (va.length = ea.length)
		ELSIF expected IS T.Record THEN
			RETURN (val IS RecVal) & (val.type = expected)
		END;
		RETURN FALSE
	END ValueMatches;

	PROCEDURE RequireValue (expected: T.Type; val: Value; e: A.Expr);
	BEGIN
		IF Ok() & ~ValueMatches(expected, val) THEN Fail("value of an unexpected type", e.line, e.col) END
	END RequireValue;

	(* --- куча: операции ------------------------------------------------------ *)

	PROCEDURE^ (v: Verifier) FreshQ (): Str, NEW;

	PROCEDURE (v: Verifier) ExtArray (r: T.Record): Str, NEW;
	(* ext_array: (Array Int Bool), какие id типов — расширения r *)
		VAR b: Builder; x: ANYPTR; name: Str; i: INTEGER; o: T.Record;
	BEGIN
		b := ObvStr.NewBuilder(); b.Int(TypeId(r));
		IF TypeId(r) = 0 THEN b.Char("|"); b.AddStr(r.name) END;	(* тип вне раскладки (IS из контракта заглушки): свой массив *)
		x := v.extArr.Get(b.Done()^);
		IF x # NIL THEN RETURN x(T.Name).s END;
		name := v.b.Declare(Cat("ext_", r.name^, "", "", "")^, "(Array Int Bool)");
		v.extArr.Put(b.Done()^, T.Box(name));
		FOR i := 0 TO layout.records.len - 1 DO
			o := layout.records.Get(i)(T.Record);
			b := ObvStr.NewBuilder(); b.Add("(= (select "); b.AddStr(name); b.Char(" "); b.Int(i + 1); b.Add(") ");
			b.AddStr(S.Bool(o.Extends(r))); b.Char(")");
			v.AddFact(name, b.Done())
		END;
		RETURN name
	END ExtArray;

	PROCEDURE (v: Verifier) TagTerm (env: Map): Str, NEW;
		VAR x: ANYPTR;
	BEGIN
		x := env.Get(tagVar);
		IF (x # NIL) & (x IS HeapVal) THEN RETURN x(HeapVal).term END;
		RETURN v.tagEntry
	END TagTerm;

	PROCEDURE (v: Verifier) TypeTestTerm (ptr: Str; r: T.Record; env: Map): Str, NEW;
		VAR tag: Str; b: Builder;
		x: ANYPTR;
	BEGIN
		tag := v.TagTerm(env);
		IF ~layout.hasHeap & (env.Get(tagVar) = NIL) THEN
			(* куча без записей (IS только из контракта вызываемой): динамический тип объекта по адресу — неизвестная, но
				неизменная в процедуре функция (кучи нет — объекты не создаются) *)
			x := v.extArr.Get("|notag");
			IF x = NIL THEN x := T.Box(v.b.Declare("notag", "(Array Int Int)")); v.extArr.Put("|notag", x) END;
			tag := x(T.Name).s
		END;
		b := ObvStr.NewBuilder(); b.Add("(and (not (= "); b.AddStr(ptr); b.Add(" 0)) (select "); b.AddStr(v.ExtArray(r));
		b.Add(" (select "); b.AddStr(tag); b.Char(" "); b.AddStr(ptr); b.Add(")))");
		RETURN b.Done()
	END TypeTestTerm;

	PROCEDURE (v: Verifier) PointerFacts (term: Str; pt: T.Pointer; env: Map; entry: BOOLEAN; out: Names), NEW;
		VAR tag: Str; b: Builder;
	BEGIN
		out.Add(Cat("(>= ", term^, " 0)", "", ""));
		IF entry THEN out.Add(Cat("(< ", term^, " ", v.heapTop^, ")")) END;
		IF (pt.target # NIL) & layout.hasHeap & (TypeId(pt.target) > 0) THEN
			tag := v.TagTerm(env);
			b := ObvStr.NewBuilder(); b.Add("(=> (not (= "); b.AddStr(term); b.Add(" 0)) (select "); b.AddStr(v.ExtArray(pt.target));
			b.Add(" (select "); b.AddStr(tag); b.Char(" "); b.AddStr(term); b.Add(")))");
			out.Add(b.Done())
		END
	END PointerFacts;

	PROCEDURE HeapMap (env: Map; key: Str): HeapVal;
		VAR x: ANYPTR;
	BEGIN
		x := env.Get(key^);
		IF (x = NIL) & layoutGrew THEN	(* холостая попытка (Activate): карта появится в повторе *)
			x := NewHeap(key, SortOfKey(key^)); env.Put(key^, x)
		END;
		IF (x = NIL) OR ~(x IS HeapVal) THEN
			Fail(Cat("internal: heap field map ", key^, " missing", "", "")^, 0, 0); RETURN NewHeap(New("false"), New("Int"))
		END;
		RETURN x(HeapVal)
	END HeapMap;

	PROCEDURE (v: Verifier) HavocClosed (env: Map), NEW;
	(* TASK.md 16: после вызова флаг closed может только вырасти (вызываемая могла упаковать объекты; Unpack флаг не
		сбрасывает) *)
		VAR i: INTEGER; key, fresh: Str; hm: HeapVal; b: Builder;
	BEGIN
		IF packedInvs = NIL THEN RETURN END;
		FOR i := 0 TO packedInvs.len - 1 DO
			key := ClosedKey(packedInvs.Get(i)(Sm.ObjectInvariant));
			IF env.Has(key^) THEN
				hm := HeapMap(env, key); fresh := v.b.Declare("closed_call", hm.sort^);
				b := ObvStr.NewBuilder(); b.Add("(forall ((co Int)) (! (=> (select "); b.AddStr(hm.term); b.Add(" co) (select ");
				b.AddStr(fresh); b.Add(" co)) :pattern ((select "); b.AddStr(fresh); b.Add(" co))))");
				v.AddFact(fresh, b.Done());
				env.Put(key^, NewHeap(fresh, hm.sort))
			END
		END
	END HavocClosed;

	PROCEDURE NoField (r: T.Record; IN name: ARRAY OF CHAR; line, col: INTEGER);
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("record "); b.AddStr(r.name); b.Add(" has no field '"); b.Add(name); b.Char("'");
		T.FailB(b, line, col)
	END NoField;

	PROCEDURE (v: Verifier) NilCheck (ptr: Str; line, col: INTEGER; asm: Names; emit: BOOLEAN), NEW;
	BEGIN
		IF emit THEN v.AddObligation(line, col, asm, Cat("(not (= ", ptr^, " 0))", "", ""), New("NIL dereference")) END
	END NilCheck;

	PROCEDURE (v: Verifier) HeapLoadPath (env: Map; decl: T.Record; path: Str; t: T.Type; addr: Str; asm: Names): Value, NEW;
		VAR fl: A.List; i: INTEGER; f: T.Field; fields: Map; key, term, entry, fact: Str; x: ANYPTR; b: Builder;
	BEGIN
		IF ~Ok() THEN RETURN Dummy() END;
		IF t IS T.Record THEN
			fl := Fields(t(T.Record)); fields := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				fields.Put(f.name^, v.HeapLoadPath(env, decl, Cat(path^, ".", f.name^, "", ""), f.type, addr, asm))
			END;
			RETURN NewRec(fields, t, FALSE)
		ELSIF (t IS T.Array) & IsRecordish(t) THEN
			v.RejectInvariantElements(t(T.Array));
			fl := Fields(InnermostRecord(t)); fields := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				fields.Put(f.name^, v.HeapLoadPath(env, decl, Cat(path^, ".", f.name^, "", ""), ReplaceInnermost(t, f.type), addr, asm))
			END;
			RETURN NewRecArr(fields, ArrLen(t(T.Array)), t)
		END;
		key := KeyOf(decl, path^);
		IF key = NIL THEN Fail(Cat("internal: no heap map for ", decl.name^, ".", path^, "")^, 0, 0); RETURN Dummy() END;
		term := Cat("(select ", HeapMap(env, key).term^, " ", addr^, ")");
		IF t IS T.Array THEN RETURN NewArr(term, ArrLen(t(T.Array)), t) END;
		IF t IS T.Pointer THEN
			x := v.heapEntry.Get(key^);
			IF x # NIL THEN
				entry := x(T.Name).s;
				b := ObvStr.NewBuilder(); b.Add("(and (>= (select "); b.AddStr(entry); b.Char(" "); b.AddStr(addr); b.Add(") 0) (< (select ");
				b.AddStr(entry); b.Char(" "); b.AddStr(addr); b.Add(") "); b.AddStr(v.heapTop); b.Add("))");
				asm.Add(b.Done())
			END;
			v.PointerFacts(term, t(T.Pointer), env, FALSE, asm)
		ELSE
			fact := v.ScalarRange(term, t); IF fact # NIL THEN asm.Add(fact) END
		END;
		RETURN NewScalar(term, t)
	END HeapLoadPath;

	PROCEDURE (v: Verifier) HeapLoadField (env: Map; r: T.Record; name: Str; addr: Str; asm: Names; line, col: INTEGER): Value, NEW;
		VAR decl: T.Record;
	BEGIN
		decl := DeclaringRecord(r, name^);
		IF decl = NIL THEN NoField(r, name^, line, col); RETURN Dummy() END;
		RETURN v.HeapLoadPath(env, decl, name, OwnField(decl, name^).type, addr, asm)
	END HeapLoadField;

	PROCEDURE (v: Verifier) HeapLoadRecord (env: Map; r: T.Record; addr: Str; asm: Names; line, col: INTEGER): Value, NEW;
		VAR fl: A.List; i: INTEGER; f: T.Field; fields: Map;
	BEGIN
		fl := Fields(r); fields := ObvMap.New();
		FOR i := 0 TO fl.len - 1 DO
			f := fl.Get(i)(T.Field); fields.Put(f.name^, v.HeapLoadField(env, r, f.name, addr, asm, line, col))
		END;
		RETURN NewRec(fields, r, TRUE)
	END HeapLoadRecord;

	PROCEDURE (v: Verifier) ArrayOf (env: Map; pt: T.Pointer; addr: Str; asm: Names): ArrVal, NEW;
	(* p^ для p: POINTER TO ARRAY (--dialect cp): поле $data носителя длины $len; 0 <= $len <= MAX(INTEGER) —
		NEW(p, n) требует n >= 0 (иначе трап), длина — INTEGER *)
		VAR d, n: Value;
	BEGIN
		d := v.HeapLoadField(env, pt.target, New(T.dataField), addr, asm, 0, 0);
		n := v.HeapLoadField(env, pt.target, New(T.lenField), addr, asm, 0, 0);
		IF ~Ok() OR ~(d IS ArrVal) OR ~(n IS Scalar) THEN Fail("internal: POINTER TO ARRAY layout", 0, 0); RETURN NewArr(New("0"), New("0"), pt.arr) END;
		asm.Add(Cat("(and (>= ", n(Scalar).term^, " 0) (<= ", n(Scalar).term^, " 2147483647))"));
		IF d(ArrVal).cols # NIL THEN RETURN NewRecArr(d(ArrVal).cols, n(Scalar).term, pt.arr) END;	(* массив записей: столбцы *)
		RETURN NewArr(d(ArrVal).term, n(Scalar).term, pt.arr)
	END ArrayOf;

	PROCEDURE ArrayPtr (val: Value): BOOLEAN;
	BEGIN
		RETURN (val IS Scalar) & (val.type IS T.Pointer) & (val.type(T.Pointer).arr # NIL)
	END ArrayPtr;

	PROCEDURE RawKey (r: T.Record; IN key: ARRAY OF CHAR): BOOLEAN;
	(* key — ключ карты поля записи r: "$heap:<имя>#<id>." *)
		VAR b: Builder; pre: Str; i: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(heapPrefix); b.AddStr(r.name); b.Char("#"); b.Int(TypeId(r)); b.Char("."); pre := b.Done();
		i := 0; WHILE (pre[i] # 0X) & (key[i] = pre[i]) DO INC(i) END;
		RETURN pre[i] = 0X
	END RawKey;

	PROCEDURE RawAny (IN key: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO layout.raw.len - 1 DO IF RawKey(layout.raw.Get(i)(T.Record), key) THEN RETURN TRUE END END;
		RETURN FALSE
	END RawAny;

	PROCEDURE^ (v: Verifier) RawSize (r: T.Record): Str, NEW;
	PROCEDURE^ DisjTerm2 (a, sa, c, sc: Str): Str;

	PROCEDURE (v: Verifier) ForgetAliases (env: Map; decl: T.Record; addr: Str), NEW;
	(* SYSTEM.VAL(P, a) (layout.raw не пуст): объект сырой записи по произвольному адресу может перекрывать объекты
		других записей. После записи в поле записи decl: decl сырая — забываются карты всех остальных записей; decl
		обычная — карты сырых записей. Забыть — свежая константа-карта. Объекты ОДНОЙ записи по разным адресам считаются
		непересекающимися (допущение «типизированной памяти», ADR 0012 п. 57): карты decl не забываются. *)
		VAR j, i: INTEGER; key, fresh: Str; hm: HeapVal; raw: BOOLEAN; oi: Sm.ObjectInvariant; b: Builder;
	BEGIN
		raw := Contains(layout.raw, decl);
		FOR j := 0 TO layout.keyList.len - 1 DO
			key := layout.keyList.Get(j);
			IF env.Has(key^) & (key^ # tagVar) & ~RawKey(decl, key^) & (raw OR RawAny(key^)) THEN
				hm := HeapMap(env, key); fresh := v.b.Declare("rawheap", hm.sort^);
				IF packedInvs # NIL THEN
					(* TASK.md 16: карты записи с packed object invariant сохраняются у объектов, не пересекающихся с записанным
						(запись в [addr, addr + SIZE(decl)) других байт не трогает); без этого инвариант закрытых объектов терялся бы
						после каждой записи в другую сырую запись. Непересечение с закрытыми объектами — обязательство (HeapStoreField) *)
					FOR i := 0 TO packedInvs.len - 1 DO
						oi := packedInvs.Get(i)(Sm.ObjectInvariant);
						IF RawKey(oi.ptype.target, key^) THEN
							b := ObvStr.NewBuilder(); b.Add("(forall ((rb Int)) (! (=> ");
							b.AddStr(DisjTerm2(New("rb"), v.RawSize(oi.ptype.target), addr, v.RawSize(decl)));
							b.Add(" (= (select "); b.AddStr(fresh); b.Add(" rb) (select "); b.AddStr(hm.term); b.Add(" rb))) :pattern ((select ");
							b.AddStr(fresh); b.Add(" rb))))");
							v.AddFact(fresh, b.Done());
							v.AddFact(fresh, v.rawSizes.Get(v.RawSize(oi.ptype.target)^)(T.Name).s);
							v.AddFact(fresh, v.rawSizes.Get(v.RawSize(decl)^)(T.Name).s)
						END
					END
				END;
				env.Put(key^, NewHeap(fresh, hm.sort))
			END
		END
	END ForgetAliases;

	PROCEDURE LeafBound (t: T.Type): LONGINT;
	(* верхняя граница размера раскладки в байтах: каждый лист (основной тип, указатель) с выравниванием — не больше
		8 байт (64-битный BlackBox); -1 — границы нет (открытый массив, длина не известна) *)
		VAR fl: A.List; i: INTEGER; n, k: LONGINT;
	BEGIN
		IF t IS T.Array THEN
			IF t(T.Array).open OR (t(T.Array).length < 0) THEN RETURN -1 END;
			k := LeafBound(t(T.Array).elem); IF k < 0 THEN RETURN -1 END;
			RETURN t(T.Array).length * k
		ELSIF t IS T.Record THEN
			fl := Fields(t(T.Record)); n := 0;
			FOR i := 0 TO fl.len - 1 DO k := LeafBound(fl.Get(i)(T.Field).type); IF k < 0 THEN RETURN -1 END; INC(n, k) END;
			RETURN n
		END;
		RETURN 8
	END LeafBound;

	PROCEDURE (v: Verifier) RawSize (r: T.Record): Str, NEW;
	(* размер раскладки записи r — неизвестная константа 0 < s <= 8 * листья (LeafBound) *)
		VAR b: Builder; key, name, fact: Str; x: ANYPTR; u: LONGINT;
	BEGIN
		IF v.rawSizes = NIL THEN v.rawSizes := ObvMap.New() END;
		b := ObvStr.NewBuilder(); b.AddStr(r.name); b.Char("#"); b.Int(TypeId(r)); key := b.Done();
		x := v.rawSizes.Get(key^); IF x # NIL THEN RETURN x(T.Name).s END;
		name := v.b.Declare("rawsize", "Int"); u := LeafBound(r);
		b := ObvStr.NewBuilder(); b.Add("(and (< 0 "); b.AddStr(name); b.Char(")");
		IF u > 0 THEN b.Add(" (<= "); b.AddStr(name); b.Char(" "); b.Int(u); b.Char(")") END;
		b.Char(")"); fact := b.Done(); v.AddFact(name, fact);
		v.rawSizes.Put(key^, T.Box(name)); v.rawSizes.Put(name^, T.Box(fact));
		RETURN name
	END RawSize;

	PROCEDURE DisjTerm (a, c, s: Str): Str;
	(* объекты размера s по адресам a и c не пересекаются *)
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		b.Add("(or (<= (+ "); b.AddStr(a); b.Char(" "); b.AddStr(s); b.Add(") "); b.AddStr(c); b.Add(") (<= (+ "); b.AddStr(c);
		b.Char(" "); b.AddStr(s); b.Add(") "); b.AddStr(a); b.Add("))");
		RETURN b.Done()
	END DisjTerm;

	PROCEDURE DisjTerm2 (a, sa, c, sc: Str): Str;
	(* объект размера sa по адресу a и объект размера sc по адресу c не пересекаются *)
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		b.Add("(or (<= (+ "); b.AddStr(a); b.Char(" "); b.AddStr(sa); b.Add(") "); b.AddStr(c); b.Add(") (<= (+ "); b.AddStr(c);
		b.Char(" "); b.AddStr(sc); b.Add(") "); b.AddStr(a); b.Add("))");
		RETURN b.Done()
	END DisjTerm2;

	PROCEDURE (v: Verifier) RawFrame (env: Map; decl: T.Record; addr: Str), NEW;
	(* запись в поле объекта сырой записи decl по адресу addr: объекты decl по другим адресам, пересекающиеся с ним,
		могли измениться — каждая карта decl заменяется свежей, совпадающей со старой только в addr (другие поля того же
		объекта — другие смещения) и по адресам объектов, не пересекающихся с addr (DISJOINT). Без этого — допущение
		«типизированной памяти» (объекты одной записи по разным адресам не пересекаются), которого больше нет. *)
		VAR j: INTEGER; key, fresh, s: Str; hm: HeapVal; b: Builder;
	BEGIN
		s := v.RawSize(decl);
		FOR j := 0 TO layout.keyList.len - 1 DO
			key := layout.keyList.Get(j);
			IF env.Has(key^) & (key^ # tagVar) & RawKey(decl, key^) THEN
				hm := HeapMap(env, key); fresh := v.b.Declare("rawframe", hm.sort^);
				b := ObvStr.NewBuilder(); b.Add("(forall ((rb Int)) (! (=> (or (= rb "); b.AddStr(addr); b.Add(") ");
				b.AddStr(DisjTerm(New("rb"), addr, s)); b.Add(") (= (select "); b.AddStr(fresh); b.Add(" rb) (select ");
				b.AddStr(hm.term); b.Add(" rb))) :pattern ((select "); b.AddStr(fresh); b.Add(" rb))))");
				v.AddFact(fresh, b.Done());
				v.AddFact(fresh, v.rawSizes.Get(s^)(T.Name).s);	(* граница размера — вместе с рамкой (факты не транзитивны) *)
				env.Put(key^, NewHeap(fresh, hm.sort))
			END
		END
	END RawFrame;

	PROCEDURE (v: Verifier) EvalPacked (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* PACKED(p) (Formal.Packed, TASK.md 16): призрачный флаг closed объекта p типа с packed object invariant *)
		VAR pv: Value; oi: Sm.ObjectInvariant; x: ANYPTR;
	BEGIN
		IF e.args.len # 1 THEN Fail("PACKED expects one pointer", e.line, e.col); RETURN Dummy() END;
		pv := v.Eval(e.args.Get(0)(A.Expr), env, asm, c); IF ~Ok() THEN RETURN Dummy() END;
		IF ~(pv IS Scalar) OR ~(pv.type IS T.Pointer) OR (pv.type(T.Pointer).target = NIL) THEN
			Fail("PACKED expects a pointer to a record with a packed object invariant", e.line, e.col); RETURN Dummy()
		END;
		oi := PackedFor(pv.type(T.Pointer).target);
		IF oi = NIL THEN Fail("PACKED: the record has no packed object invariant (Formal.PackedObjectInv)", e.line, e.col); RETURN Dummy() END;
		x := env.Get(ClosedKey(oi)^);
		IF (x = NIL) OR ~(x IS HeapVal) THEN Fail("PACKED: no closed map here", e.line, e.col); RETURN Dummy() END;
		RETURN NewScalar(Cat("(select ", x(HeapVal).term^, " ", pv(Scalar).term^, ")"), T.boolT)
	END EvalPacked;

	PROCEDURE (v: Verifier) EvalDisjoint (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* DISJOINT(p, q) (Formal.Disjoint): объекты записи T (тип p) по адресам p и q не пересекаются:
		p + SIZE(T) <= q или q + SIZE(T) <= p (SIZE — константа RawSize). В requires — обязательство вызывающего. *)
		VAR pv, qv: Value; r: T.Record;
	BEGIN
		IF e.args.len # 2 THEN Fail("DISJOINT expects two pointers", e.line, e.col); RETURN Dummy() END;
		pv := v.Eval(e.args.Get(0)(A.Expr), env, asm, c); IF ~Ok() THEN RETURN Dummy() END;
		qv := v.Eval(e.args.Get(1)(A.Expr), env, asm, c); IF ~Ok() THEN RETURN Dummy() END;
		IF ~(pv IS Scalar) OR ~(pv.type IS T.Pointer) OR (pv.type(T.Pointer).target = NIL) OR (pv.type(T.Pointer).arr # NIL)
			OR ~(qv IS Scalar) OR ~(qv.type IS T.Pointer) OR (qv.type(T.Pointer).target # pv.type(T.Pointer).target) THEN
			Fail("DISJOINT expects two pointers to the same record type", e.line, e.col); RETURN Dummy()
		END;
		r := pv.type(T.Pointer).target;
		RETURN NewScalar(DisjTerm(pv(Scalar).term, qv(Scalar).term, v.RawSize(r)), T.boolT)
	END EvalDisjoint;

	PROCEDURE (v: Verifier) HeapStorePath (env: Map; decl: T.Record; path: Str; t: T.Type; addr: Str; val: Value), NEW;
		VAR fl: A.List; i: INTEGER; f: T.Field; key: Str; hm: HeapVal; b: Builder;
	BEGIN
		IF ~Ok() THEN RETURN END;
		IF t IS T.Record THEN
			IF ~(val IS RecVal) THEN Fail("internal: record value expected for a heap store", 0, 0); RETURN END;
			fl := Fields(t(T.Record));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				v.HeapStorePath(env, decl, Cat(path^, ".", f.name^, "", ""), f.type, addr, Get(val(RecVal).fields, f.name^))
			END;
			RETURN
		ELSIF (t IS T.Array) & IsRecordish(t) THEN
			IF ~((val IS ArrVal) & (val(ArrVal).cols # NIL)) THEN Fail("internal: array-of-records value expected for a heap store", 0, 0); RETURN END;
			fl := Fields(InnermostRecord(t));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				v.HeapStorePath(env, decl, Cat(path^, ".", f.name^, "", ""), ReplaceInnermost(t, f.type), addr, Get(val(ArrVal).cols, f.name^))
			END;
			RETURN
		END;
		IF Inactive(decl, path^) THEN	(* карту не читают *)
			IF layout.raw.len > 0 THEN v.ForgetAliases(env, decl, addr) END;
			IF Contains(layout.raw, decl) THEN v.RawFrame(env, decl, addr) END;
			RETURN
		END;
		key := KeyOf(decl, path^);
		IF key = NIL THEN Fail(Cat("internal: no heap map for ", decl.name^, ".", path^, "")^, 0, 0); RETURN END;
		IF layout.raw.len > 0 THEN v.ForgetAliases(env, decl, addr) END;
		IF Contains(layout.raw, decl) THEN v.RawFrame(env, decl, addr) END;
		hm := HeapMap(env, key);
		b := ObvStr.NewBuilder(); b.Add("(store "); b.AddStr(hm.term); b.Char(" "); b.AddStr(addr); b.Char(" "); b.AddStr(TermOf(val)); b.Char(")");
		env.Put(key^, NewHeap(b.Done(), hm.sort))
	END HeapStorePath;

	PROCEDURE^ (v: Verifier) ObjectInvariantTerm (oi: Sm.ObjectInvariant; addr: Str; env: Map; asm: Names): Str, NEW;

	PROCEDURE (v: Verifier) PackedStoreChecks (env: Map; r, decl: T.Record; name: Str; addr: Str; line, col: INTEGER), NEW;
	(* TASK.md 16, запись в поле name объекта addr (статический тип r, поле объявлено в decl):
		- поле читает packed object invariant типа объекта: объект открыт — в окне Unpack (адрес окна) или ни разу не упакован;
		- сырые записи: запись не задевает закрытые объекты записи с packed object invariant по другим адресам *)
		VAR i: INTEGER; oi: Sm.ObjectInvariant; asm, names: Names; x: ANYPTR; hm: HeapVal; b: Builder; goal, inv: Str; rt: T.Record;
	BEGIN
		IF (packedInvs = NIL) OR (packedInvs.len = 0) THEN RETURN END;
		asm := v.wasm; IF asm = NIL THEN asm := v.NewAsm() END;
		oi := PackedFor(r);
		IF (oi # NIL) & (oi.reads # NIL) & oi.reads.Has(name^) THEN
			hm := HeapMap(env, ClosedKey(oi));
			b := ObvStr.NewBuilder(); b.Add("(or (not (select "); b.AddStr(hm.term); b.Char(" "); b.AddStr(addr); b.Add("))");
			names := C.SortedKeys(v.open);
			FOR i := 0 TO names.len - 1 DO
				x := env.Get(Cat("$open:", names.Get(i)^, "", "", "")^);
				IF (x # NIL) & (x IS Scalar) THEN b.Add(" (= "); b.AddStr(addr); b.Char(" "); b.AddStr(x(Scalar).term); b.Char(")") END
			END;
			b.Char(")"); goal := b.Done();
			b := ObvStr.NewBuilder(); b.Add("packed object invariant of "); b.AddStr(oi.typeName); b.Add(": field "); b.AddStr(name);
			b.Add(" is written only in an unpacked object (Formal.Unpack)");
			v.AddObligation(line, col, asm, goal, b.Done())
		END;
		IF layout.raw.len = 0 THEN RETURN END;
		FOR i := 0 TO packedInvs.len - 1 DO
			oi := packedInvs.Get(i)(Sm.ObjectInvariant); rt := oi.ptype.target;
			hm := HeapMap(env, ClosedKey(oi));
			IF (decl = rt) & Contains(layout.raw, rt) OR (decl # rt) & (Contains(layout.raw, decl) OR Contains(layout.raw, rt)) THEN
				(* закрытый po удовлетворяет инварианту (он предполагается для всех закрытых): P(po) — в посылке, это даёт
					решателю экземпляр без шаблона по флагу closed *)
				inv := v.ObjectInvariantTerm(oi, New("po"), env, v.NewAsm()); IF ~Ok() THEN RETURN END;
				b := ObvStr.NewBuilder(); b.Add("(forall ((po Int)) (=> (and (> po 0) (select "); b.AddStr(hm.term); b.Add(" po) ");
				b.AddStr(inv);
				IF decl = rt THEN
					b.Add(" (not (= po "); b.AddStr(addr); b.Add("))) "); b.AddStr(DisjTerm(New("po"), addr, v.RawSize(rt)))
				ELSE b.Add(") "); b.AddStr(DisjTerm2(New("po"), v.RawSize(rt), addr, v.RawSize(decl)))
				END;
				b.Add("))")
			ELSE b := NIL
			END;
			IF b # NIL THEN
				goal := b.Done();
				b := ObvStr.NewBuilder(); b.Add("packed object invariant of "); b.AddStr(oi.typeName); b.Add(": write to ");
				b.AddStr(decl.name); b.Char("."); b.AddStr(name); b.Add(" does not overlap a packed object");
				v.AddObligation(line, col, asm, goal, b.Done())
			END
		END
	END PackedStoreChecks;

	PROCEDURE (v: Verifier) HeapStoreField (env: Map; r: T.Record; name: Str; addr: Str; val: Value; line, col: INTEGER), NEW;
		VAR decl: T.Record;
	BEGIN
		decl := DeclaringRecord(r, name^);
		IF decl = NIL THEN NoField(r, name^, line, col); RETURN END;
		v.PackedStoreChecks(env, r, decl, name, addr, line, col); IF ~Ok() THEN RETURN END;
		v.HeapStorePath(env, decl, name, OwnField(decl, name^).type, addr, val)
	END HeapStoreField;

	PROCEDURE (v: Verifier) EvalPointerBase (e: A.Expr; env: Map; asm: Names; c: Ctx; OUT addr: Str; OUT pt: T.Pointer), NEW;
		VAR val: Value;
	BEGIN
		addr := New("0"); pt := T.nilT;
		val := v.Eval(e, env, asm, c);
		IF ~Ok() THEN RETURN END;
		IF ~(val IS Scalar) OR ~(val.type IS T.Pointer) THEN Fail("dereference of a non-pointer value", e.line, e.col); RETURN END;
		IF val.type(T.Pointer).target = NIL THEN Fail("dereference of NIL or of a pointer with an unknown base type", e.line, e.col); RETURN END;
		IF c.emit THEN v.NilCheck(val(Scalar).term, e.line, e.col, asm, TRUE) END;
		addr := val(Scalar).term; pt := val.type(T.Pointer)
	END EvalPointerBase;

	PROCEDURE (v: Verifier) GhostClaims (env: Map; asm: Names; decl: T.Record; name: Str; a, val: Str), NEW;
	(* _ghost_claims: автоматическое обновление поля владельца после a.name := val *)
		VAR i, j: INTEGER; g: Sm.GhostOwner; key, lkey, m, m1, name1, cur, nxt, w: Str; sort: Str; facts: Names; b: Builder;
	BEGIN
		FOR i := 0 TO v.m.ghostOwners.len - 1 DO
			g := v.m.ghostOwners.Get(i)(Sm.GhostOwner);
			key := KeyOf(g.record, g.field^);
			IF (key # NIL) & env.Has(key^) THEN
				m := HeapMap(env, key).term; sort := HeapMap(env, key).sort;
				IF (decl = g.record) & (g.links.Index(name^) >= 0) THEN
					b := ObvStr.NewBuilder();
					b.Add("(store "); b.AddStr(m); b.Char(" "); b.AddStr(val); b.Add(" (ite (and (not (= "); b.AddStr(val); b.Add(" 0)) (= (select ");
					b.AddStr(m); b.Char(" "); b.AddStr(val); b.Add(") 0) (not (= (select "); b.AddStr(m); b.Char(" "); b.AddStr(a);
					b.Add(") 0))) (select "); b.AddStr(m); b.Char(" "); b.AddStr(a); b.Add(") (select "); b.AddStr(m); b.Char(" ");
					b.AddStr(val); b.Add(")))");
					env.Put(key^, NewHeap(b.Done(), sort))
				ELSIF (g.owner.target # NIL) & (decl = DeclaringRecord(g.owner.target, name^)) & (g.roots.Index(name^) >= 0) THEN
					b := ObvStr.NewBuilder();
					b.Add("(store "); b.AddStr(m); b.Char(" "); b.AddStr(val); b.Add(" (ite (and (not (= "); b.AddStr(val); b.Add(" 0)) (= (select ");
					b.AddStr(m); b.Char(" "); b.AddStr(val); b.Add(") 0)) "); b.AddStr(a); b.Add(" (select "); b.AddStr(m); b.Char(" ");
					b.AddStr(val); b.Add(")))");
					m1 := b.Done();
					name1 := v.b.Declare(Cat(v.p.name^, "_own", "", "", "")^, sort^);
					cur := name1; facts := A.NewNames(); facts.Add(Cat("(= ", name1^, " ", m1^, ")"));
					FOR j := 0 TO g.links.len - 1 DO
						lkey := KeyOf(g.record, g.links.Get(j)^);
						IF (lkey # NIL) & env.Has(lkey^) THEN
							w := Cat("(select ", HeapMap(env, lkey).term^, " ", val^, ")");
							nxt := v.b.Declare(Cat(v.p.name^, "_own", "", "", "")^, sort^);
							b := ObvStr.NewBuilder();
							b.Add("(= "); b.AddStr(nxt); b.Add(" (store "); b.AddStr(cur); b.Char(" "); b.AddStr(w);
							b.Add(" (ite (and (not (= "); b.AddStr(w); b.Add(" 0)) (= (select "); b.AddStr(cur); b.Char(" "); b.AddStr(w);
							b.Add(") 0) (= (select "); b.AddStr(cur); b.Char(" "); b.AddStr(val); b.Add(") "); b.AddStr(a); b.Add(")) ");
							b.AddStr(a); b.Add(" (select "); b.AddStr(cur); b.Char(" "); b.AddStr(w); b.Add("))))");
							facts.Add(b.Done());
							cur := nxt
						END
					END;
					AddAll(asm, facts);
					env.Put(key^, NewHeap(cur, sort))
				END
			END
		END
	END GhostClaims;

	PROCEDURE LenKey (IN key: ARRAY OF CHAR): BOOLEAN;
	(* карта длин носителей POINTER TO ARRAY ("...$len"): длина размещённого массива после NEW не меняется, поэтому
		вызов чужого кода её не хавочит (иначе p^ на месте VAR-параметра давал ложное «destination array too short»:
		обратная запись сравнивала прежнюю длину с хавоченной). Хавок цикла карту хавочит (NEW в теле) *)
		VAR n, m, i: INTEGER; lf: ARRAY 8 OF CHAR;
	BEGIN
		lf := T.lenField; n := ObvStr.Len(key); m := ObvStr.Len(lf);
		IF n <= m THEN RETURN FALSE END;
		IF key[n - m - 1] # "." THEN RETURN FALSE END;
		FOR i := 0 TO m - 1 DO IF key[n - m + i] # lf[i] THEN RETURN FALSE END END;
		RETURN TRUE
	END LenKey;

	PROCEDURE (v: Verifier) HavocHeap (env: Map; IN hint: ARRAY OF CHAR; importedOnly: BOOLEAN), NEW;
		VAR i: INTEGER; key: Str; old: HeapVal;
	BEGIN
		FOR i := 0 TO layout.keyList.len - 1 DO
			key := layout.keyList.Get(i);
			IF (~importedOnly OR layout.imported.Has(key^)) & env.Has(key^) & ~LenKey(key^) THEN
				old := HeapMap(env, key);
				env.Put(key^, NewHeap(v.b.Declare(Cat(hint, "_heap", "", "", "")^, old.sort^), old.sort))
			END
		END;
		IF ~importedOnly & env.Has(tagVar) THEN
			old := Get(env, tagVar)(HeapVal);
			env.Put(tagVar, NewHeap(v.b.Declare(Cat(hint, "_tag", "", "", "")^, old.sort^), old.sort))
		END
	END HavocHeap;

	PROCEDURE KeyHits (IN key, fk: ARRAY OF CHAR): BOOLEAN;
	(* карта кучи key ("$heap:" + запись + "#" + id + "." + путь листа) попадает под ключ рамки поля fk
		("$f:" + запись + "." + поле | "*", ObvSema.FieldKey): та же запись (по имени — совпадение имён только
		расширяет рамку) и путь листа начинается полем *)
		VAR i, j, n, kl: INTEGER;
	BEGIN
		n := ObvStr.Len(heapPrefix); kl := ObvStr.Len(key);
		i := n; j := 3;	(* fk: после "$f:" *)
		WHILE (i < kl) & (key[i] # "#") & (fk[j] # 0X) & (key[i] = fk[j]) DO INC(i); INC(j) END;
		IF (i >= kl) OR (key[i] # "#") OR (fk[j] # ".") THEN RETURN FALSE END;
		INC(i); WHILE (i < kl) & (key[i] >= "0") & (key[i] <= "9") DO INC(i) END;
		IF (i >= kl) OR (key[i] # ".") THEN RETURN FALSE END;
		INC(i); INC(j);
		IF (fk[j] = "*") & (fk[j + 1] = 0X) THEN RETURN TRUE END;
		WHILE (i < kl) & (fk[j] # 0X) & (key[i] = fk[j]) DO INC(i); INC(j) END;
		RETURN (fk[j] = 0X) & ((i = kl) OR (key[i] = "."))
	END KeyHits;

	PROCEDURE FieldsHit (IN key: ARRAY OF CHAR; fields: Map): BOOLEAN;
		VAR q: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT;
	BEGIN
		FOR q := 0 TO fields.Slots() - 1 DO
			IF fields.At(q, k, x, n) & C.IsFieldKey(k^) & KeyHits(key, k^) THEN RETURN TRUE END
		END;
		RETURN FALSE
	END FieldsHit;

	PROCEDURE (v: Verifier) HavocFields (env: Map; IN hint: ARRAY OF CHAR; fields: Map), NEW;
	(* рамка по полям (TASK.md 16.6): хавок только карт полей из fields и тега ("$f:$tag") *)
		VAR i: INTEGER; key: Str; old: HeapVal;
	BEGIN
		FOR i := 0 TO layout.keyList.len - 1 DO
			key := layout.keyList.Get(i);
			IF env.Has(key^) & FieldsHit(key^, fields) & ~LenKey(key^) THEN
				old := HeapMap(env, key);
				env.Put(key^, NewHeap(v.b.Declare(Cat(hint, "_heap", "", "", "")^, old.sort^), old.sort))
			END
		END;
		IF fields.Has("$f:$tag") & env.Has(tagVar) THEN
			old := Get(env, tagVar)(HeapVal);
			env.Put(tagVar, NewHeap(v.b.Declare(Cat(hint, "_tag", "", "", "")^, old.sort^), old.sort))
		END
	END HavocFields;

	PROCEDURE NamesField (e: A.Expr; IN name: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.Field DO RETURN (e.name^ = name) OR NamesField(e.base, name)
		| e: A.Index DO RETURN NamesField(e.base, name) OR NamesField(e.index, name)
		| e: A.Deref DO RETURN NamesField(e.base, name)
		| e: A.TypeGuard DO RETURN NamesField(e.base, name)
		| e: A.CallExpr DO
			IF NamesField(e.callee, name) THEN RETURN TRUE END;
			FOR i := 0 TO e.args.len - 1 DO IF NamesField(e.args.Get(i)(A.Expr), name) THEN RETURN TRUE END END;
			RETURN FALSE
		| e: A.BinOp DO RETURN NamesField(e.left, name) OR NamesField(e.right, name)
		| e: A.UnOp DO RETURN NamesField(e.operand, name)
		| e: A.OldExpr DO RETURN NamesField(e.inner, name)
		| e: A.QuantExpr DO RETURN NamesField(e.domain, name) OR NamesField(e.body, name)
		ELSE RETURN FALSE
		END
	END NamesField;

	PROCEDURE ListNamesField (l: A.List; IN name: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN FALSE END;
		FOR i := 0 TO l.len - 1 DO IF (l.Get(i) IS A.Expr) & NamesField(l.Get(i)(A.Expr), name) THEN RETURN TRUE END END;
		RETURN FALSE
	END ListNamesField;

	PROCEDURE (v: Verifier) GhostSpared (IN key: ARRAY OF CHAR; callee: C.ProcInfo): BOOLEAN, NEW;
	(* карта key — призрачное поле заглушки ((*@ ghost field T.f *), TASK.md 16.6), а вызываемый чужой код (callee;
		NIL — процедурное значение, метод без контракта) его не называет в контракте: поле не меняется *)
		VAR q: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT; fname: Str;
	BEGIN
		IF (v.m.stubGhosts = NIL) OR (v.m.stubGhosts.Count() = 0) THEN RETURN FALSE END;
		fname := NIL;
		FOR q := 0 TO v.m.stubGhosts.Slots() - 1 DO
			IF v.m.stubGhosts.At(q, k, x, n) & KeyHits(key, k^) THEN fname := x(T.Name).s END
		END;
		IF fname = NIL THEN RETURN FALSE END;
		IF (callee = NIL) OR (callee.contract = NIL) THEN RETURN TRUE END;
		RETURN ~ListNamesField(callee.contract.requires, fname^) & ~ListNamesField(callee.contract.ensures, fname^)
			& ~ListNamesField(callee.contract.modifies, fname^)
	END GhostSpared;

	PROCEDURE NameIs (IN full, w: ARRAY OF CHAR): BOOLEAN;
	(* full ("M.T_P", "M.P", "P") кончается именем w после ".", "_" или целиком *)
		VAR n, k: INTEGER;
	BEGIN
		n := ObvStr.Len(full); k := ObvStr.Len(w);
		IF (k = 0) OR (k > n) OR (ObvStr.Sub(full, n - k, k)^ # w) THEN RETURN FALSE END;
		RETURN (k = n) OR (full[n - k - 1] = ".") OR (full[n - k - 1] = "_")
	END NameIs;

	PROCEDURE (v: Verifier) InitSpared (IN key: ARRAY OF CHAR; callee: C.ProcInfo): BOOLEAN, NEW;
	(* карта key — поле f- импортной записи с (*@ init field T.f: W1, W2 *) в заглушке её модуля M (TASK.md 16.6):
		код других модулей f не пишет (только чтение), код M — лишь при инициализации процедурами Wi. Вызов чужого
		кода не меняет f, если это не Wi (по имени процедуры или метода), его контракт не называет f, и вызываемое
		известно (процедурная переменная и рамка цикла — только при пустом списке Wi) *)
		VAR q, i, j: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT; ws, fname: Str; w: ARRAY 256 OF CHAR; hit: BOOLEAN;
	BEGIN
		IF (v.m.stubInitFields = NIL) OR (v.m.stubInitFields.Count() = 0) THEN RETURN FALSE END;
		ws := NIL; hit := FALSE;
		FOR q := 0 TO v.m.stubInitFields.Slots() - 1 DO
			IF v.m.stubInitFields.At(q, k, x, n) & KeyHits(key, k^) THEN
				ws := x(T.Name).s; hit := TRUE;
				i := ObvStr.Len(k^); WHILE (i > 0) & (k[i - 1] # ".") DO DEC(i) END;
				fname := ObvStr.Sub(k^, i, ObvStr.Len(k^) - i)
			END
		END;
		IF ~hit THEN RETURN FALSE END;
		IF (callee # NIL) & (callee.contract # NIL) & (ListNamesField(callee.contract.requires, fname^)
			OR ListNamesField(callee.contract.ensures, fname^) OR ListNamesField(callee.contract.modifies, fname^)) THEN RETURN FALSE END;
		IF ws[0] = 0X THEN RETURN TRUE END;
		IF (callee = NIL) & (v.methName = NIL) THEN RETURN FALSE END;
		i := 0;
		WHILE ws[i] # 0X DO
			j := 0; WHILE (ws[i] # 0X) & (ws[i] # ",") DO IF j < LEN(w) - 1 THEN w[j] := ws[i]; INC(j) END; INC(i) END;
			w[j] := 0X; IF ws[i] = "," THEN INC(i) END;
			IF (callee # NIL) & (NameIs(callee.name^, w) OR (callee.sourceName # NIL) & NameIs(callee.sourceName^, w)) THEN RETURN FALSE END;
			IF (callee = NIL) & (v.methName^ = w) THEN RETURN FALSE END
		END;
		RETURN TRUE
	END InitSpared;

	PROCEDURE (v: Verifier) HavocForeign (env: Map; IN hint: ARRAY OF CHAR; importedOnly: BOOLEAN; callee: C.ProcInfo), NEW;
	(* HavocHeap после вызова чужого кода: призрачные поля заглушек, которых он не называет, целы (GhostSpared) *)
		VAR i: INTEGER; key: Str; old: HeapVal;
	BEGIN
		FOR i := 0 TO layout.keyList.len - 1 DO
			key := layout.keyList.Get(i);
			IF (~importedOnly OR layout.imported.Has(key^)) & env.Has(key^) & ~v.GhostSpared(key^, callee) & ~v.InitSpared(key^, callee) & ~LenKey(key^) THEN
				old := HeapMap(env, key);
				env.Put(key^, NewHeap(v.b.Declare(Cat(hint, "_heap", "", "", "")^, old.sort^), old.sort))
			END
		END;
		IF ~importedOnly & env.Has(tagVar) THEN
			old := Get(env, tagVar)(HeapVal);
			env.Put(tagVar, NewHeap(v.b.Declare(Cat(hint, "_tag", "", "", "")^, old.sort^), old.sort))
		END
	END HavocForeign;

	PROCEDURE (v: Verifier) AddHeapForeign (out: Map; importedOnly: BOOLEAN; callee: C.ProcInfo), NEW;
		VAR i: INTEGER; key: Str;
	BEGIN
		FOR i := 0 TO layout.keyList.len - 1 DO
			key := layout.keyList.Get(i);
			IF (~importedOnly OR layout.imported.Has(key^)) & ~v.GhostSpared(key^, callee) & ~v.InitSpared(key^, callee) & ~LenKey(key^) THEN out.Put(key^, NIL) END
		END;
		IF ~importedOnly & layout.hasHeap THEN out.Put(tagVar, NIL) END
	END AddHeapForeign;

	PROCEDURE (v: Verifier) HavocCalleeHeap (env: Map; IN hint: ARRAY OF CHAR; callee: C.ProcInfo), NEW;
	(* куча после вызова своей процедуры: её вычисленная рамка по полям, если место всех записей известно *)
	BEGIN
		IF callee.heapAll OR (callee.heapFields = NIL) THEN v.HavocHeap(env, hint, FALSE)
		ELSE v.HavocFields(env, hint, callee.heapFields)
		END
	END HavocCalleeHeap;

	PROCEDURE AddFields (out: Map; fields: Map);
		VAR i: INTEGER; key: Str;
	BEGIN
		FOR i := 0 TO layout.keyList.len - 1 DO
			key := layout.keyList.Get(i); IF FieldsHit(key^, fields) THEN out.Put(key^, NIL) END
		END;
		IF fields.Has("$f:$tag") & layout.hasHeap THEN out.Put(tagVar, NIL) END
	END AddFields;

	PROCEDURE (v: Verifier) NilPointerLeaves (env: Map; decl: T.Record; path: Str; t: T.Type; addr: Str), NEW;
		VAR fl: A.List; i: INTEGER; f: T.Field; key, fresh, inner: Str; hm: HeapVal; b: Builder;
	BEGIN
		IF t IS T.Record THEN
			fl := Fields(t(T.Record));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field); v.NilPointerLeaves(env, decl, Cat(path^, ".", f.name^, "", ""), f.type, addr)
			END;
			RETURN
		ELSIF (t IS T.Array) & IsRecordish(t) THEN
			fl := Fields(InnermostRecord(t));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field); v.NilPointerLeaves(env, decl, Cat(path^, ".", f.name^, "", ""), ReplaceInnermost(t, f.type), addr)
			END;
			RETURN
		END;
		IF Inactive(decl, path^) THEN RETURN END;	(* карту не читают *)
		key := KeyOf(decl, path^);
		IF key = NIL THEN RETURN END;
		hm := HeapMap(env, key);
		b := ObvStr.NewBuilder(); b.Add("(store "); b.AddStr(hm.term); b.Char(" "); b.AddStr(addr); b.Char(" ");
		IF t IS T.Pointer THEN b.Add("0")
		ELSIF (t IS T.Array) & (t(T.Array).elem IS T.Pointer) THEN b.Add("((as const (Array Int Int)) 0)")
		ELSE
			inner := ObvStr.Sub(hm.sort^, 11, ObvStr.Len(hm.sort^) - 12);	(* "(Array Int X)" -> X *)
			fresh := v.b.Declare(Cat(v.p.name^, "_new", "", "", "")^, inner^);
			IF t IS T.Prim THEN v.AddScalarFact(fresh, t) END;
			b.AddStr(fresh)
		END;
		b.Char(")");
		env.Put(key^, NewHeap(b.Done(), hm.sort))
	END NilPointerLeaves;

	PROCEDURE PointerLeaves (val: Value; terms: Names; types: A.List);
		VAR fl: A.List; i: INTEGER;
	BEGIN
		IF val = NIL THEN RETURN END;
		IF (val IS Scalar) & (val.type IS T.Pointer) THEN terms.Add(val(Scalar).term); types.Add(val.type)
		ELSIF val IS RecVal THEN
			fl := Fields(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO PointerLeaves(Get(val(RecVal).fields, fl.Get(i)(T.Field).name^), terms, types) END
		END
	END PointerLeaves;

	PROCEDURE (v: Verifier) AddPointerFacts (val: Value; env: Map; entry: BOOLEAN; asm: Names), NEW;
		VAR terms: Names; types: A.List; i: INTEGER;
	BEGIN
		terms := A.NewNames(); types := A.NewList(); PointerLeaves(val, terms, types);
		FOR i := 0 TO terms.len - 1 DO v.PointerFacts(terms.Get(i), types.Get(i)(T.Pointer), env, entry, asm) END
	END AddPointerFacts;

	(* --- объектные инварианты ------------------------------------------------ *)

	PROCEDURE (v: Verifier) ObjectGuard (oi: Sm.ObjectInvariant; addr: Str; env: Map): Str, NEW;
		VAR x: ANYPTR; typed, key: Str; i: INTEGER; g: Sm.GhostOwner; b: Builder;
	BEGIN
		IF oi.packed THEN	(* TASK.md 16: инвариант — у закрытых (упакованных) объектов, тег не нужен (сырые записи) *)
			x := env.Get(ClosedKey(oi)^);
			IF (x = NIL) OR ~(x IS HeapVal) THEN Fail(Cat("packed object invariant of ", oi.typeName^, ": no closed map", "", "")^, oi.line, oi.col); RETURN New("false") END;
			RETURN Cat("(and (> ", addr^, " 0) ", Cat("(select ", x(HeapVal).term^, " ", addr^, "))")^, "")
		END;
		x := env.Get(tagVar);
		IF (x = NIL) OR ~(x IS HeapVal) OR (oi.ptype.target = NIL) THEN
			Fail(Cat("object invariant of ", oi.typeName^, ": no heap model", "", "")^, oi.line, oi.col); RETURN New("false")
		END;
		b := ObvStr.NewBuilder(); b.Add("(select "); b.AddStr(v.ExtArray(oi.ptype.target)); b.Add(" (select "); b.AddStr(x(HeapVal).term);
		b.Char(" "); b.AddStr(addr); b.Add("))"); typed := b.Done();
		FOR i := 0 TO v.m.ghostOwners.len - 1 DO
			g := v.m.ghostOwners.Get(i)(Sm.GhostOwner); key := KeyOf(g.record, g.field^);
			IF (oi.ptype.target = g.record) & (key # NIL) & env.Has(key^) THEN
				b := ObvStr.NewBuilder(); b.Add("(or "); b.AddStr(typed); b.Add(" (not (= (select "); b.AddStr(HeapMap(env, key).term);
				b.Char(" "); b.AddStr(addr); b.Add(") 0)))"); typed := b.Done()
			END
		END;
		RETURN Cat("(and (> ", addr^, " 0) ", typed^, ")")
	END ObjectGuard;

	PROCEDURE (v: Verifier) ObjectInvariantTerm (oi: Sm.ObjectInvariant; addr: Str; env: Map; asm: Names): Str, NEW;
		VAR ienv: Map; n: Names; i: INTEGER; x: ANYPTR; saved: Sm.ObjectInvariant; val: Value;
	BEGIN
		n := v.SharedNames(v.p); ienv := ObvMap.New();
		FOR i := 0 TO n.len - 1 DO x := env.Get(n.Get(i)^); IF x # NIL THEN ienv.Put(n.Get(i)^, x) END END;
		x := env.Get(tagVar); IF x # NIL THEN ienv.Put(tagVar, x) END;
		ienv.Put("self", NewScalar(addr, oi.ptype));
		saved := v.objinv; v.objinv := oi;
		val := v.Eval(oi.expr, ienv, asm, SpecCx(NIL, NIL, v.m.constants));
		v.objinv := saved;
		RETURN RequireBool(val, oi.expr)
	END ObjectInvariantTerm;

	PROCEDURE (v: Verifier) ObjInvApply (): BOOLEAN, NEW;
	BEGIN
		RETURN (v.m.objectInvariants.len > 0) & ~irrelevant.Has(v.p.name^)
	END ObjInvApply;

	PROCEDURE FieldReadPattern (n: X.Node; IN bound: ARRAY OF CHAR; avoid: Map): Str;
	(* _field_read_pattern: первое (select M bound), M не упоминает bound и не в avoid *)
		VAR i: INTEGER; r: Str;
	BEGIN
		IF n.atom # NIL THEN RETURN NIL END;
		IF (n.Len() = 3) & n.Kid(0).Is("select") & n.Kid(2).Is(bound) & ~X.Mentions(n.Kid(1), bound)
			& ((avoid = NIL) OR ~avoid.Has(X.ToStr(n.Kid(1))^)) THEN
			RETURN X.ToStr(n)
		END;
		FOR i := 0 TO n.Len() - 1 DO
			r := FieldReadPattern(n.Kid(i), bound, avoid);
			IF r # NIL THEN RETURN r END
		END;
		RETURN NIL
	END FieldReadPattern;

	PROCEDURE AllFieldReads (n: X.Node; IN bound: ARRAY OF CHAR; out: Names);
	(* все (select M bound), M не упоминает bound — по одному шаблону квантора на каждое (packed: инвариант доступен
		по чтению любого поля объекта, без цепочек по указателям — шаблон не порождает новых термов того же вида) *)
		VAR i, j: INTEGER; r: Str; dup: BOOLEAN;
	BEGIN
		IF n.atom # NIL THEN RETURN END;
		IF (n.Len() = 3) & n.Kid(0).Is("select") & n.Kid(2).Is(bound) & ~X.Mentions(n.Kid(1), bound) THEN
			r := X.ToStr(n); dup := FALSE;
			FOR j := 0 TO out.len - 1 DO IF out.Get(j)^ = r^ THEN dup := TRUE END END;
			IF ~dup THEN out.Add(r) END;
			RETURN
		END;
		FOR i := 0 TO n.Len() - 1 DO AllFieldReads(n.Kid(i), bound, out) END
	END AllFieldReads;

	PROCEDURE (v: Verifier) ObjectInvariantAssumptions (env: Map): Names, NEW;
		VAR out, scratch, pats: Names; i, j, nd, ne: INTEGER; oi: Sm.ObjectInvariant; bound, term, pat, key: Str; avoid: Map;
			g: Sm.GhostOwner; node: X.Node; b: Builder;
	BEGIN
		out := A.NewNames();
		FOR i := 0 TO v.m.objectInvariants.len - 1 DO
			oi := v.m.objectInvariants.Get(i)(Sm.ObjectInvariant);
			bound := v.FreshQ();
			nd := v.b.decls.Count(); ne := v.extArr.Count();
			scratch := A.NewNames();
			term := v.ObjectInvariantTerm(oi, bound, env, scratch);
			IF ~Ok() THEN RETURN out END;
			IF v.b.decls.Count() - nd # v.extArr.Count() - ne THEN
				Fail(Cat("object invariant of ", oi.typeName^, " is too complex to quantify (it needs auxiliary constants)", "", "")^,
					oi.line, oi.col);
				RETURN out
			END;
			avoid := ObvMap.New();
			FOR j := 0 TO v.m.ghostOwners.len - 1 DO
				g := v.m.ghostOwners.Get(j)(Sm.GhostOwner); key := KeyOf(g.record, g.field^);
				IF (key # NIL) & env.Has(key^) THEN avoid.Put(HeapMap(env, key).term^, NIL) END
			END;
			node := X.ParseOne(term^); pat := NIL;
			IF node # NIL THEN
				pat := FieldReadPattern(node, bound^, avoid);
				IF pat = NIL THEN pat := FieldReadPattern(node, bound^, NIL) END
			END;
			IF oi.packed & (node # NIL) THEN	(* TASK.md 16: шаблон на каждое чтение поля объекта и на флаг closed *)
				pats := A.NewNames(); AllFieldReads(node, bound^, pats);
				b := ObvStr.NewBuilder();
				FOR j := 0 TO pats.len - 1 DO b.Add(" :pattern ("); b.AddStr(pats.Get(j)); b.Char(")") END;
				IF pats.len = 0 THEN b.Add(" :pattern ((select "); b.AddStr(HeapMap(env, ClosedKey(oi)).term); b.Char(" "); b.AddStr(bound); b.Add("))") END;
				pat := b.Done()
			ELSE
				IF pat = NIL THEN pat := Cat("(select ", Get(env, tagVar)(HeapVal).term^, " ", bound^, ")") END;
				pat := Cat(" :pattern (", pat^, ")", "", "")
			END;
			b := ObvStr.NewBuilder(); b.Add("(forall (("); b.AddStr(bound); b.Add(" Int)) (! (=> "); b.AddStr(v.ObjectGuard(oi, bound, env));
			b.Char(" "); b.AddStr(term); b.Char(")"); b.AddStr(pat); b.Add(" :qid objinv))");
			out.Add(b.Done())
		END;
		RETURN out
	END ObjectInvariantAssumptions;

	PROCEDURE (v: Verifier) AssumeObjectInvariants (st: State), NEW;
	BEGIN
		IF v.ObjInvApply() THEN AddAll(st.asm, v.ObjectInvariantAssumptions(st.env)) END
	END AssumeObjectInvariants;

	PROCEDURE (v: Verifier) CheckObjectInvariants (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
		VAR i: INTEGER; oi: Sm.ObjectInvariant; c, term: Str; asm: Names; b: Builder;
	BEGIN
		IF ~v.ObjInvApply() THEN RETURN END;
		FOR i := 0 TO v.m.objectInvariants.len - 1 DO
			oi := v.m.objectInvariants.Get(i)(Sm.ObjectInvariant);
			IF oi.packed THEN (* TASK.md 16: не видимые состояния — держится по дисциплине записи (окна, Pack) *)
			ELSE
			b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_obj_"); b.AddStr(oi.typeName);
			c := v.b.Declare(b.Done()^, "Int");
			asm := CopyNames(st.asm);
			term := v.ObjectInvariantTerm(oi, c, st.env, asm);
			IF ~Ok() THEN RETURN END;
			b := ObvStr.NewBuilder(); b.Add("object invariant #"); b.Int(i + 1); b.Add(" of "); b.AddStr(oi.typeName); b.Add(" (");
			b.Add(what); b.Char(")");
			v.AddObligation(line, col, asm, Cat("(=> ", v.ObjectGuard(oi, c, st.env)^, " ", term^, ")"), b.Done())
			END
		END
	END CheckObjectInvariants;

	PROCEDURE (v: Verifier) TinvHeap (line, col: INTEGER), NEW;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("type invariant of "); b.AddStr(v.tinv.record.name);
		b.Add(" reads an object in the heap through a pointer: a record invariant may read only its own record ");
		b.Add("(pack/unpack methodology: the record does not own heap objects; use an object invariant)");
		T.FailB(b, line, col)
	END TinvHeap;

	PROCEDURE (v: Verifier) CheckObjinvField (r: T.Record; e: A.Field), NEW;
		VAR decl: T.Record; i: INTEGER; pf: Sm.PrivateField; ok: BOOLEAN; b: Builder;
	BEGIN
		decl := DeclaringRecord(r, e.name^); ok := FALSE;
		IF decl # NIL THEN
			FOR i := 0 TO v.m.privateFields.len - 1 DO
				pf := v.m.privateFields.Get(i)(Sm.PrivateField);
				IF (pf.record = decl) & (pf.name^ = e.name^) THEN ok := TRUE END
			END
		END;
		IF ~ok THEN
			b := ObvStr.NewBuilder(); b.Add("object invariant of "); b.AddStr(v.objinv.typeName); b.Add(" reads field '"); b.AddStr(e.name);
			b.Add("', which is exported or declared in another module (other modules could write it)");
			T.FailB(b, e.line, e.col)
		END
	END CheckObjinvField;

	PROCEDURE (v: Verifier) CheckFreshObjectInvariants (st: State), NEW;
		VAR i, j: INTEGER; oi: Sm.ObjectInvariant; r: T.Record; c, term: Str; env: Map; x: ANYPTR; fl, asm: A.List; f: T.Field;
			a: Names; b: Builder;
	BEGIN
		FOR i := 0 TO v.m.objectInvariants.len - 1 DO
			oi := v.m.objectInvariants.Get(i)(Sm.ObjectInvariant);
			IF oi.clientAllocatable & ~oi.packed THEN	(* packed: новый объект открыт, пока его не упакуют *)
				r := oi.ptype.target;
				c := v.b.Declare(Cat("fresh_obj_", oi.typeName^, "", "", "")^, "Int");
				env := ObvScopes.CopyMap(st.env);
				x := env.Get(tagVar);
				IF (x # NIL) & (x IS HeapVal) THEN
					b := ObvStr.NewBuilder(); b.Add("(store "); b.AddStr(x(HeapVal).term); b.Char(" "); b.AddStr(c); b.Char(" ");
					b.Int(TypeId(r)); b.Char(")");
					env.Put(tagVar, NewHeap(b.Done(), x(HeapVal).sort))
				END;
				fl := Fields(r);
				FOR j := 0 TO fl.len - 1 DO
					f := fl.Get(j)(T.Field); v.NilPointerLeaves(env, DeclaringRecord(r, f.name^), f.name, f.type, c)
				END;
				a := v.NewAsm(); a.Add(Cat("(> ", c^, " 0)", "", ""));
				term := v.ObjectInvariantTerm(oi, c, env, a);
				IF ~Ok() THEN RETURN END;
				b := ObvStr.NewBuilder(); b.Add("object invariant #"); b.Int(i + 1); b.Add(" of "); b.AddStr(oi.typeName); b.Add(" (new object)");
				v.AddObligation(oi.line, oi.col, a, term, b.Done())
			END
		END
	END CheckFreshObjectInvariants;

	PROCEDURE (v: Verifier) AddOverflowT (term: Str; t: T.Type; line, col: INTEGER; asm: Names), NEW;
		VAR x: LONGINT;
	BEGIN
		IF S.LiteralInt(term, x) & ((t = T.longT) OR (x >= intMin) & (x <= intMax)) THEN RETURN END;
		v.AddObligation(line, col, asm, TypeRange(term, t), New("integer overflow"))
	END AddOverflowT;

	PROCEDURE (v: Verifier) Narrow (ty: T.Type; val: Value; line, col: INTEGER; asm: Names; emit: BOOLEAN): Value, NEW;
	(* --dialect cp: значение целого в место типа BYTE/SHORTINT (присваивание, параметр, RETURN). В CP тип b + 1 —
		BYTE, BlackBox хранит младшие биты без трапа; модель считает в INTEGER, поэтому здесь — перенос по модулю
		2^8 (2^16), а в режиме безопасности/переполнения — находка «narrowing wraps» (тихий перенос, как overflow) *)
		VAR term: Str; x: LONGINT;
	BEGIN
		IF cpDialect & (ty = T.longT) & (val # NIL) & (val IS Scalar) & T.IsPrimKind(val.type, T.int) & (val.type # T.longT) THEN
			(* расширение до LONGINT: значение то же, тип места — LONGINT (иначе LONGINT-переменная после
				la := 1 считалась бы INTEGER: 32-битные проверки переполнения, SHORT как к SHORTINT; TASK.md 10.5) *)
			RETURN NewScalar(val(Scalar).term, T.longT)
		END;
		IF cpDialect & T.IsPrimKind(ty, T.real) & (val # NIL) & (val IS Scalar) & T.IsPrimKind(val.type, T.int) THEN
			RETURN v.OpaqueReal()	(* целое в место REAL (совместимость присваивания CP): REAL не моделируется *)
		END;
		IF ~cpDialect OR ~((ty = T.byteT) OR (ty = T.shortT)) OR (val = NIL) OR ~(val IS Scalar)
			OR ~T.IsPrimKind(val.type, T.int) OR (val.type = ty) OR (val.type = T.byteT) THEN RETURN val
		END;
		term := val(Scalar).term;
		IF S.LiteralInt(term, x) & ((ty = T.byteT) & (x >= -128) & (x <= 127) OR (ty = T.shortT) & (x >= -32768) & (x <= 32767)) THEN
			RETURN NewScalar(term, ty)
		END;
		IF emit & v.overflow THEN
			IF ty = T.byteT THEN v.AddWrapObligation(line, col, asm, TypeRange(term, ty), New("narrowing to BYTE wraps"))
			ELSE v.AddWrapObligation(line, col, asm, TypeRange(term, ty), New("narrowing to SHORTINT wraps"))
			END
		END;
		IF ty = T.byteT THEN RETURN NewScalar(Cat("(- (mod (+ ", term^, " 128) 256) 128)", "", ""), ty) END;
		RETURN NewScalar(Cat("(- (mod (+ ", term^, " 32768) 65536) 32768)", "", ""), ty)
	END Narrow;

	PROCEDURE (v: Verifier) AddOverflow (term: Str; line, col: INTEGER; asm: Names), NEW;
		VAR x: LONGINT;
	BEGIN
		IF S.LiteralInt(term, x) & (x >= intMin) & (x <= intMax) THEN RETURN END;
		v.AddObligation(line, col, asm, IntRange(term), New("integer overflow"))
	END AddOverflow;

	PROCEDURE (v: Verifier) AddBounds (arr: ArrVal; idx: Str; line, col: INTEGER; asm: Names), NEW;
		VAR i, n: LONGINT;
	BEGIN
		IF S.LiteralInt(idx, i) & S.LiteralInt(arr.length, n) & (0 <= i) & (i < n) THEN RETURN END;
		v.AddObligation(line, col, asm, Cat("(and (>= ", idx^, " 0) (< ", idx^, Cat(" ", arr.length^, "))", "", "")^),
			New("array bounds"))
	END AddBounds;

	PROCEDURE^ (v: Verifier) FreshQ (): Str, NEW;

	PROCEDURE (v: Verifier) StrEquality (a, b: ArrVal): Str, NEW;
	(* CP: сравнение массивов CHAR — сравнение строк до 0X, длины массивов не важны (ADR 0012 п. 52): есть n, где
		обе строки кончаются (0X) и до n совпадают. Прежнее «LEN и все элементы равны» было ложным для r.name = name
		при LEN(r.name) # LEN(name): путь «равны» становился недостижимым. *)
		VAR n, j: Str; s: Builder;
	BEGIN
		n := v.FreshQ(); j := v.FreshQ();
		s := ObvStr.NewBuilder(); s.Add("(exists (("); s.AddStr(n); s.Add(" Int)) (and (<= 0 "); s.AddStr(n); s.Add(") (< ");
		s.AddStr(n); s.Char(" "); s.AddStr(a.length); s.Add(") (< "); s.AddStr(n); s.Char(" "); s.AddStr(b.length);
		s.Add(") (= (select "); s.AddStr(a.term); s.Char(" "); s.AddStr(n); s.Add(") 0) (= (select "); s.AddStr(b.term); s.Char(" ");
		s.AddStr(n); s.Add(") 0) (forall (("); s.AddStr(j); s.Add(" Int)) (=> (and (<= 0 "); s.AddStr(j); s.Add(") (< "); s.AddStr(j);
		s.Char(" "); s.AddStr(n); s.Add(")) (= (select "); s.AddStr(a.term); s.Char(" "); s.AddStr(j); s.Add(") (select ");
		s.AddStr(b.term); s.Char(" "); s.AddStr(j); s.Add("))))))");
		RETURN s.Done()
	END StrEquality;

	PROCEDURE (v: Verifier) ValueEquality (a, b: Value; e: A.Expr): Str, NEW;
		VAR n: Names; fl: A.List; i: INTEGER; f: T.Field;
	BEGIN
		IF ~Ok() THEN RETURN New("false") END;
		IF ((a IS MemVal) OR (a IS HeapVal)) & ((b IS MemVal) OR (b IS HeapVal)) THEN RETURN S.App("=", TermOf(a), TermOf(b)) END;
		IF (a IS Scalar) & (b IS Scalar) THEN
			IF (a.type IS T.Proc) OR (b.type IS T.Proc) THEN
				IF ~(((a.type IS T.Proc) OR (a.type = T.nilT)) & ((b.type IS T.Proc) OR (b.type = T.nilT))) THEN
					Fail("a procedure value can only be compared with a procedure or NIL", e.line, e.col); RETURN New("false")
				END;
				RETURN S.App("=", a(Scalar).term, b(Scalar).term)
			END;
			IF (a.type IS T.Pointer) & (b.type IS T.Pointer) THEN RETURN S.App("=", a(Scalar).term, b(Scalar).term) END;
			IF a.type.kind # b.type.kind THEN Fail("cannot compare", e.line, e.col); RETURN New("false") END;
			RETURN S.App("=", a(Scalar).term, b(Scalar).term)
		ELSIF (a IS ArrVal) & (b IS ArrVal) & (a(ArrVal).cols # NIL) & (b(ArrVal).cols # NIL) THEN
			n := A.NewNames(); n.Add(S.App("=", a(ArrVal).length, b(ArrVal).length));
			fl := Fields(InnermostRecord(a.type));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				n.Add(v.ValueEquality(Get(a(ArrVal).cols, f.name^), Get(b(ArrVal).cols, f.name^), e))
			END;
			RETURN S.And(n)
		ELSIF (a IS ArrVal) & (b IS ArrVal) & (a(ArrVal).cols = NIL) & (b(ArrVal).cols = NIL) THEN
			IF a.type(T.Array).elem.kind # b.type(T.Array).elem.kind THEN
				Fail("cannot compare arrays of different element types", e.line, e.col); RETURN New("false")
			END;
			RETURN S.And2(S.App("=", a(ArrVal).length, b(ArrVal).length), S.App("=", a(ArrVal).term, b(ArrVal).term))
		ELSIF (a IS RecVal) & (b IS RecVal) THEN
			IF a.type # b.type THEN Fail("cannot compare records of different types", e.line, e.col); RETURN New("false") END;
			fl := Fields(a.type(T.Record)); n := A.NewNames();
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				n.Add(v.ValueEquality(Get(a(RecVal).fields, f.name^), Get(b(RecVal).fields, f.name^), e))
			END;
			RETURN S.And(n)
		END;
		Fail("cannot compare values of different types", e.line, e.col);
		RETURN New("false")
	END ValueEquality;

	PROCEDURE Pow2 (k: INTEGER): LONGINT;
		VAR x: LONGINT;
	BEGIN
		x := 1; WHILE k > 0 DO x := x * 2; DEC(k) END;
		RETURN x
	END Pow2;

	PROCEDURE Wrap32 (t: Str): Str;
	BEGIN
		RETURN Cat("(- (mod (+ ", t^, " 2147483648) 4294967296) 2147483648)", "", "")
	END Wrap32;

	PROCEDURE (v: Verifier) Shift (IN name: ARRAY OF CHAR; first: Str; k: INTEGER; line, col: INTEGER; asm: Names;
		emit: BOOLEAN): Str, NEW;
		VAR prod, uns, rot: Str; b: Builder;
	BEGIN
		IF k = 0 THEN RETURN first END;
		IF name = "ASR" THEN RETURN Cat("(div ", first^, " ", IntStr(Pow2(k))^, ")")
		ELSIF name = "LSL" THEN
			prod := Cat("(* ", first^, " ", IntStr(Pow2(k))^, ")");
			IF v.safety THEN RETURN Wrap32(prod) END;
			IF v.overflow & emit THEN v.AddOverflow(prod, line, col, asm) END;
			RETURN prod
		END;
		uns := Cat("(mod ", first^, " 4294967296)", "", "");
		b := ObvStr.NewBuilder();
		b.Add("(+ (div "); b.AddStr(uns); b.Char(" "); b.Int(Pow2(k)); b.Add(") (* (mod "); b.AddStr(uns); b.Char(" ");
		b.Int(Pow2(k)); b.Add(") "); b.Int(Pow2(32 - k)); b.Add("))");
		rot := b.Done();
		RETURN Wrap32(rot)
	END Shift;

	PROCEDURE (v: Verifier) MinMaxType (e: A.CallExpr; tn: Str): Value, NEW;
	(* MIN(T)/MAX(T) CP *)
		VAR t: T.Type; lo, hi: LONGINT; isMax: BOOLEAN;
	BEGIN
		isMax := e.callee(A.Ident).name^ = "MAX";
		IF tn^ = "LONGINT" THEN t := T.longT; lo := MIN(LONGINT); hi := MAX(LONGINT)
		ELSIF tn^ = "INTEGER" THEN t := T.intT; lo := intMin; hi := intMax
		ELSIF tn^ = "SHORTINT" THEN t := T.shortT; lo := -32768; hi := 32767
		ELSIF tn^ = "BYTE" THEN t := T.byteT; lo := -128; hi := 127
		ELSIF tn^ = "SET" THEN t := T.intT; lo := 0; hi := 31
		ELSIF tn^ = "SHORTCHAR" THEN	(* 0FFX: SHORTCHAR моделируется как CHAR, но MAX — свой *)
			IF isMax THEN RETURN NewScalar(S.Int(255), T.charT) END;
			RETURN NewScalar(S.Int(0), T.charT)
		ELSIF tn^ = "CHAR" THEN
			IF isMax THEN RETURN NewScalar(S.Int(T.charMax), T.charT) END;
			RETURN NewScalar(S.Int(0), T.charT)
		ELSE Fail("MIN/MAX: unsupported type", e.line, e.col); RETURN Dummy()
		END;
		IF isMax THEN RETURN NewScalar(S.Int(hi), t) END;
		RETURN NewScalar(S.Int(lo), t)
	END MinMaxType;

	PROCEDURE (v: Verifier) CpBuiltin (e: A.CallExpr; args: A.List; asm: Names; emit: BOOLEAN): Value, NEW;
	(* LONG, SHORT, ASH, MIN/MAX(a, b), ENTIER, CAP (--dialect cp, ADR 0012). SHORT — усечение без трапа (BlackBox
		не проверяет диапазон): значение по модулю 2^32 (2^16, 2^8); ASH — сдвиг с проверкой переполнения. *)
		VAR name, a, n, term, r: Str; a0: Value; x: LONGINT; k: INTEGER; b: Builder; rt: T.Type;
	BEGIN
		name := e.callee(A.Ident).name;
		IF args.len = 0 THEN Fail("wrong number of arguments", e.line, e.col); RETURN Dummy() END;
		a0 := args.Get(0)(Value);
		IF name^ = "ENTIER" THEN
			b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_entier");
			RETURN v.Fresh(T.longT, b.Done()^, NIL, NIL)
		END;
		IF name^ = "BITS" THEN	(* BITS(i): INTEGER -> SET, те же 32 бита *)
			a := RequireInt(a0, e.args.Get(0)(A.Expr));
			IF ~Ok() THEN RETURN Dummy() END;
			RETURN NewScalar(Cat("((_ int2bv 32) ", a^, ")", "", ""), T.setT)
		END;
		IF name^ = "CAP" THEN
			IF Kind(a0) # T.char THEN Fail("CAP expects a CHAR", e.line, e.col); RETURN Dummy() END;
			a := a0(Scalar).term;
			RETURN NewScalar(Cat("(ite (and (<= 97 ", a^, ") (<= ", a^, Cat(" 122)) (- ", a^, " 32) ", a^, ")")^), T.charT)
		END;
		IF (name^ = "LONG") & (Kind(a0) = T.char) THEN RETURN a0 END;
		IF (name^ = "SHORT") & (Kind(a0) = T.char) THEN
			(* SHORT(CHAR) — SHORTCHAR: младшие 8 бит (CHAR в CP 16-битный); SHORTCHAR в модели — CHAR 0..65535 *)
			a := a0(Scalar).term;
			IF emit & v.overflow THEN
				v.AddWrapObligation(e.line, e.col, asm, Cat("(<= ", a^, " 255)", "", ""), New("SHORT to SHORTCHAR wraps"))
			END;
			RETURN NewScalar(Cat("(mod ", a^, " 256)", "", ""), T.charT)
		END;
		a := RequireInt(a0, e.args.Get(0)(A.Expr));
		IF ~Ok() THEN RETURN Dummy() END;
		IF name^ = "LONG" THEN
			IF a0.type = T.byteT THEN RETURN NewScalar(a, T.shortT)
			ELSIF a0.type = T.shortT THEN RETURN NewScalar(a, T.intT)
			END;
			RETURN NewScalar(a, T.longT)
		ELSIF name^ = "SHORT" THEN
			IF emit & v.overflow THEN
				IF a0.type = T.longT THEN v.AddWrapObligation(e.line, e.col, asm, TypeRange(a, T.intT), New("SHORT to INTEGER wraps"))
				ELSIF a0.type = T.shortT THEN v.AddWrapObligation(e.line, e.col, asm, TypeRange(a, T.byteT), New("SHORT to BYTE wraps"))
				ELSIF a0.type # T.byteT THEN v.AddWrapObligation(e.line, e.col, asm, TypeRange(a, T.shortT), New("SHORT to SHORTINT wraps"))
				END
			END;
			IF a0.type = T.longT THEN RETURN NewScalar(Wrap32(a), T.intT)
			ELSIF a0.type = T.shortT THEN RETURN NewScalar(Cat("(- (mod (+ ", a^, " 128) 256) 128)", "", ""), T.byteT)
			END;
			RETURN NewScalar(Cat("(- (mod (+ ", a^, " 32768) 65536) 32768)", "", ""), T.shortT)
		END;
		IF args.len # 2 THEN Fail("wrong number of arguments", e.line, e.col); RETURN Dummy() END;
		n := RequireInt(args.Get(1)(Value), e.args.Get(1)(A.Expr));
		IF ~Ok() THEN RETURN Dummy() END;
		rt := ArithType(a0, args.Get(1));
		IF (name^ = "MIN") OR (name^ = "MAX") THEN
			IF name^ = "MIN" THEN RETURN NewScalar(Cat("(ite (<= ", a^, " ", n^, Cat(") ", a^, " ", n^, ")")^), rt) END;
			RETURN NewScalar(Cat("(ite (>= ", a^, " ", n^, Cat(") ", a^, " ", n^, ")")^), rt)
		END;
		(* ASH(x, n) *)
		rt := ArithType(a0, NIL);
		IF S.LiteralInt(n, x) & (x >= -62) & (x <= 62) THEN
			IF x >= 0 THEN term := Cat("(* ", a^, " ", IntStr(Pow2(SHORT(x)))^, ")")
			ELSE term := Cat("(div ", a^, " ", IntStr(Pow2(SHORT(-x)))^, ")")
			END
		ELSE
			b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_ash");
			r := v.b.Declare(b.Done()^, "Int");
			FOR k := -62 TO 62 DO
				b := ObvStr.NewBuilder(); b.Add("(=> (= "); b.AddStr(n); b.Char(" "); b.AddStr(S.Int(k)); b.Add(") (= "); b.AddStr(r);
				IF k >= 0 THEN b.Add(" (* ") ELSE b.Add(" (div ") END;
				b.AddStr(a); b.Char(" "); b.AddStr(IntStr(Pow2(ABS(k)))); b.Add(")))");
				asm.Add(b.Done())
			END;
			term := r
		END;
		IF emit & (v.overflow OR v.safety) THEN v.AddOverflowT(term, rt, e.line, e.col, asm) END;
		RETURN NewScalar(term, rt)
	END CpBuiltin;

	PROCEDURE (v: Verifier) Builtin (e: A.CallExpr; args: A.List; asm: Names; emit: BOOLEAN): Value, NEW;
		VAR name: Str; arity, k: INTEGER; a0: Value; first, shift, term: Str; x: LONGINT; lit: BOOLEAN; b: Builder;
	BEGIN
		name := e.callee(A.Ident).name;
		IF cpDialect & ((name^ = "LONG") OR (name^ = "SHORT") OR (name^ = "ASH") OR (name^ = "MIN") OR (name^ = "MAX")
			OR (name^ = "ENTIER") OR (name^ = "CAP") OR (name^ = "BITS")) THEN
			RETURN v.CpBuiltin(e, args, asm, emit)
		END;
		IF (name^ = "ABS") OR (name^ = "ODD") OR (name^ = "ORD") OR (name^ = "CHR") OR (name^ = "FLOOR") OR (name^ = "FLT") THEN arity := 1
		ELSE arity := 2
		END;
		IF args.len # arity THEN Fail("wrong number of arguments", e.line, e.col); RETURN Dummy() END;
		a0 := args.Get(0)(Value);
		IF name^ = "FLT" THEN
			first := RequireInt(a0, e.args.Get(0)(A.Expr));
			IF ~Ok() THEN RETURN Dummy() END;
			RETURN v.OpaqueReal()
		END;
		IF name^ = "FLOOR" THEN
			IF Kind(a0) # T.real THEN Fail("FLOOR expects a REAL argument", e.line, e.col); RETURN Dummy() END;
			b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_floor");
			RETURN v.Fresh(T.intT, b.Done()^, NIL, NIL)
		END;
		IF (name^ = "ABS") & (Kind(a0) = T.real) THEN RETURN v.OpaqueReal() END;
		IF (name^ = "ORD") & (Kind(a0) = T.set) THEN RETURN NewScalar(SetToInt(a0(Scalar).term), T.intT) END;
		IF name^ = "ORD" THEN
			IF Kind(a0) = T.char THEN RETURN NewScalar(a0(Scalar).term, T.intT)
			ELSIF Kind(a0) = T.bool THEN RETURN NewScalar(Cat("(ite ", a0(Scalar).term^, " 1 0)", "", ""), T.intT)
			END;
			Fail("ORD expects a CHAR or BOOLEAN argument", e.line, e.col); RETURN Dummy()
		END;
		first := RequireInt(a0, e.args.Get(0)(A.Expr));
		IF name^ = "CHR" THEN
			IF emit THEN
				IF ~S.LiteralInt(first, x) OR (x < 0) OR (x > T.charMax) THEN
					v.AddObligation(e.line, e.col, asm, CharRange(first), New("CHR range"))
				END
			END;
			RETURN NewScalar(first, T.charT)
		ELSIF name^ = "ODD" THEN RETURN NewScalar(Cat("(= (mod ", first^, " 2) 1)", "", ""), T.boolT)
		ELSIF name^ = "ABS" THEN
			IF v.overflow & emit THEN
				v.AddObligation(e.line, e.col, asm, Cat("(not (= ", first^, " ", S.Int(intMin)^, "))"), New("integer overflow"))
			END;
			RETURN NewScalar(Cat("(ite (< ", first^, " 0) (- ", first^, Cat(") ", first^, ")", "", "")^), T.intT)
		END;
		IF gBitvec THEN Fail(Cat(name^, " is not supported in --bitvec mode", "", "", "")^, e.line, e.col); RETURN Dummy() END;
		shift := RequireInt(args.Get(1)(Value), e.args.Get(1)(A.Expr));
		lit := S.LiteralInt(shift, x);
		IF emit & (~lit OR (x < 0) OR (x > 31)) THEN
			v.AddObligation(e.line, e.col, asm, Cat("(and (<= 0 ", shift^, ") (<= ", shift^, " 31))"), New("shift count"))
		END;
		IF lit & (x >= 0) & (x <= 31) THEN RETURN NewScalar(v.Shift(name^, first, SHORT(x), e.line, e.col, asm, emit), T.intT) END;
		term := v.Shift(name^, first, 31, e.line, e.col, asm, emit);
		FOR k := 30 TO 0 BY -1 DO
			b := ObvStr.NewBuilder(); b.Add("(ite (= "); b.AddStr(shift); b.Char(" "); b.Int(k); b.Add(") ");
			b.AddStr(v.Shift(name^, first, k, e.line, e.col, asm, emit)); b.Char(" "); b.AddStr(term); b.Char(")");
			term := b.Done()
		END;
		RETURN NewScalar(term, T.intT)
	END Builtin;

	PROCEDURE FormalAccepts (f: T.Param; val: Value): BOOLEAN;
	BEGIN
		IF (val = NIL) OR (val.type = NIL) THEN RETURN FALSE END;
		IF (f.byVar OR f.inMode) & (f.type IS T.Record) & (val.type IS T.Record) THEN
			RETURN val.type(T.Record).Extends(f.type(T.Record))
		END;
		RETURN T.ParamAccepts(f.type, val.type)
	END FormalAccepts;

	PROCEDURE ArgTypeFail (f: T.Param; val: Value; line, col: INTEGER);
	(* argument type: формальный и фактический типы в сообщении о пропуске *)
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("argument type: formal ");
		IF f.byVar THEN b.Add("VAR ") ELSIF f.inMode THEN b.Add("IN ") END;
		T.Ref(f.type, b); b.Add(", actual ");
		IF (val = NIL) OR (val.type = NIL) THEN b.Add("<no value>") ELSE T.Ref(val.type, b) END;
		T.FailB(b, line, col)
	END ArgTypeFail;

	PROCEDURE (v: Verifier) AsStringLiteral (e: A.Expr; env: Map; charOk: BOOLEAN): A.StrLit, NEW;
	(* as_string_literal: строковая константа (CONST s = "text") как литерал *)
		VAR x: ANYPTR; cv: C.ConstValue; lit: A.StrLit; ch: ARRAY 2 OF CHAR;
	BEGIN
		IF (e IS A.Ident) & ~env.Has(e(A.Ident).name^) THEN
			x := v.p.consts.Get(e(A.Ident).name^);
			IF x # NIL THEN
				cv := x(C.ConstValue);
				IF cv.type.kind = T.string THEN
					NEW(lit); lit.value := cv.str; A.SetPos(lit, e.line, e.col); RETURN lit
				ELSIF (cv.type.kind = T.char) & charOk THEN
					ch[0] := CHR(cv.int); ch[1] := 0X;
					NEW(lit); lit.value := ObvStr.New(ch); A.SetPos(lit, e.line, e.col); RETURN lit
				END
			END
		END;
		RETURN NIL
	END AsStringLiteral;

	PROCEDURE CharArray (t: T.Type): BOOLEAN;
	BEGIN
		RETURN (t # NIL) & (t IS T.Array) & T.IsPrimKind(t(T.Array).elem, T.char)
	END CharArray;

	(* --- процедурные значения ------------------------------------------------ *)

	PROCEDURE (v: Verifier) ProcValue (name: Str; line, col: INTEGER): Value, NEW;
		VAR callee: C.ProcInfo; x: ANYPTR; n: Names; i: INTEGER; sig: T.Proc; id: LONGINT; nm: Str;
	BEGIN
		callee := v.m.procs.Get(name^)(C.ProcInfo);
		IF (callee.parent # NIL) & (callee.parent^ # "") THEN
			nm := callee.sourceName; IF (nm = NIL) OR (nm^ = "") THEN nm := name END;
			Fail(Cat("local procedure ", nm^, " cannot be used as a value (Oberon-07)", "", "")^, line, col); RETURN Dummy()
		END;
		IF callee.isModuleBody OR v.m.invariantProcs.Has(name^) THEN
			Fail(Cat(name^, " cannot be used as a value", "", "", "")^, line, col); RETURN Dummy()
		END;
		IF procIds = NIL THEN
			procIds := ObvMap.New(); procSigs := ObvMap.New(); n := C.SortedKeys(v.m.procs);
			FOR i := 0 TO n.len - 1 DO procIds.PutInt(n.Get(i)^, i + 1) END
		END;
		x := procSigs.Get(name^);
		IF x = NIL THEN
			sig := T.NewProc(Cat("PROCEDURE ", name^, "", "", ""), callee.params, callee.ret); sig.proc := callee;
			procSigs.Put(name^, sig)
		ELSE sig := x(T.Proc)
		END;
		IF ~procIds.GetInt(name^, id) THEN id := 0 END;
		RETURN NewScalar(IntStr(id), sig)
	END ProcValue;

	PROCEDURE (v: Verifier) CalleeProcType (callee: A.Expr; env: Map): T.Proc, NEW;
		VAR t: T.Type;
	BEGIN
		IF callee IS A.Ident THEN
			IF ~env.Has(callee(A.Ident).name^) THEN RETURN NIL END;
			t := Sm.VariableType(v.m, v.p, callee(A.Ident).name);
			IF (t # NIL) & (t IS T.Proc) THEN RETURN t(T.Proc) END;
			RETURN NIL
		END;
		IF (callee IS A.Field) & (callee(A.Field).base IS A.Ident) & (callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN RETURN NIL END;
		IF ~((callee IS A.Field) OR (callee IS A.Index) OR (callee IS A.Deref) OR (callee IS A.TypeGuard)) THEN RETURN NIL END;
		t := Sm.DesignatorType(v.m, v.p, callee);
		IF (t # NIL) & (t IS T.Proc) THEN RETURN t(T.Proc) END;
		RETURN NIL
	END CalleeProcType;

	PROCEDURE (v: Verifier) EscapingEffects (globals: Map; OUT memory: BOOLEAN), NEW;
	(* _escaping_effects; куча — всегда *)
		VAR i: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT; p: C.ProcInfo; g: Names; j: INTEGER;
	BEGIN
		memory := FALSE;
		FOR i := 0 TO v.m.procs.Slots() - 1 DO
			IF v.m.procs.At(i, k, x, n) THEN
				p := x(C.ProcInfo);
				IF p.escapes THEN
					g := C.Keys(p.modified);
					FOR j := 0 TO g.len - 1 DO IF v.m.globals.Has(g.Get(j)^) THEN globals.Put(g.Get(j)^, NIL) END END;
					memory := memory OR p.writesMemory
				END
			END
		END
	END EscapingEffects;

	PROCEDURE ContractOf (t: T.Proc): A.Contract;
	BEGIN
		IF t.proc # NIL THEN RETURN t.proc(C.ProcInfo).contract END;
		RETURN t.contract
	END ContractOf;

	PROCEDURE (v: Verifier) EmitRefinement (target, src: T.Proc; line, col: INTEGER), NEW;
		VAR tgtReq, tgtEns, srcReq, srcEns, srcParams: A.List; proc: C.ProcInfo; srcConsts, tconsts, world, tgtEnv, srcEnv,
			postSrc, postTgt: Map; srcName, tag, term: Str; asm, g: Names; preVals: A.List; i: INTEGER; prm, prmS: T.Param;
			val, post, res: Value; x: ANYPTR; e: A.Expr; lenOv: Str; b: Builder;
	BEGIN
		tgtReq := A.NewList(); tgtEns := A.NewList();
		IF target.contract # NIL THEN tgtReq := target.contract.requires; tgtEns := target.contract.ensures END;
		proc := NIL; IF src.proc # NIL THEN proc := src.proc(C.ProcInfo) END;
		IF proc # NIL THEN
			srcReq := proc.contract.requires; srcEns := proc.contract.ensures; srcConsts := proc.consts; srcName := proc.name;
			srcParams := proc.params
		ELSE
			srcReq := A.NewList(); srcEns := A.NewList();
			IF src.contract # NIL THEN srcReq := src.contract.requires; srcEns := src.contract.ensures END;
			IF src.consts # NIL THEN srcConsts := src.consts(Map) ELSE srcConsts := v.m.constants END;
			srcName := Cat("type ", src.name^, "", "", ""); srcParams := src.params
		END;
		IF (srcReq.len = 0) & (tgtEns.len = 0) THEN RETURN END;
		IF target.consts # NIL THEN tconsts := target.consts(Map) ELSE tconsts := v.m.constants END;
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_ref"); b.Int(v.refT.len); tag := b.Done();
		asm := v.NewAsm(); preVals := A.NewList();
		FOR i := 0 TO target.params.len - 1 DO
			prm := target.params.Get(i)(T.Param);
			preVals.Add(v.Fresh(prm.type, Cat(tag^, "_", prm.name^, "", "")^, asm, NIL))
		END;
		world := ObvMap.New();
		IF proc # NIL THEN
			g := C.Keys(v.m.globals);
			FOR i := 0 TO g.len - 1 DO
				x := v.m.globals.Get(g.Get(i)^);
				IF ~(x(C.VarInfo).type IS T.Unsupported) THEN
					world.Put(g.Get(i)^, v.Fresh(x(C.VarInfo).type, Cat(tag^, "_", g.Get(i)^, "", "")^, NIL, NIL))
				END
			END
		END;
		tgtEnv := ObvMap.New();
		FOR i := 0 TO target.params.len - 1 DO tgtEnv.Put(target.params.Get(i)(T.Param).name^, preVals.Get(i)) END;
		srcEnv := ObvScopes.CopyMap(world);
		FOR i := 0 TO MIN(srcParams.len, preVals.len) - 1 DO srcEnv.Put(srcParams.Get(i)(T.Param).name^, preVals.Get(i)) END;
		FOR i := 0 TO tgtReq.len - 1 DO
			e := tgtReq.Get(i)(A.Expr); asm.Add(RequireBool(v.Eval(e, tgtEnv, asm, SpecCx(NIL, NIL, tconsts)), e))
		END;
		IF (proc # NIL) & EntryPoint(proc) & (v.m.moduleInvariants.len > 0) THEN
			FOR i := 0 TO v.m.moduleInvariants.len - 1 DO
				e := v.m.moduleInvariants.Get(i)(A.Expr); asm.Add(RequireBool(v.Eval(e, world, asm, SpecCx(NIL, NIL, v.m.constants)), e))
			END
		END;
		FOR i := 0 TO srcReq.len - 1 DO
			e := srcReq.Get(i)(A.Expr);
			term := RequireBool(v.Eval(e, srcEnv, asm, SpecCx(NIL, NIL, srcConsts)), e);
			b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(srcName);
			b.Add(" follows from the contract of "); b.AddStr(target.name);
			v.AddObligation(line, col, asm, term, b.Done());
			asm.Add(term)
		END;
		IF tgtEns.len = 0 THEN RETURN END;
		postSrc := ObvScopes.CopyMap(world); postTgt := ObvMap.New();
		IF proc # NIL THEN
			g := C.Keys(proc.modified);
			FOR i := 0 TO g.len - 1 DO
				IF postSrc.Has(g.Get(i)^) THEN
					postSrc.Put(g.Get(i)^, v.Havoc(Get(postSrc, g.Get(i)^), Cat(tag^, "_", g.Get(i)^, "_post", "")^))
				END
			END
		END;
		FOR i := 0 TO target.params.len - 1 DO
			prm := target.params.Get(i)(T.Param); val := preVals.Get(i)(Value);
			IF prm.byVar THEN
				lenOv := NIL; IF val IS ArrVal THEN lenOv := val(ArrVal).length END;
				post := v.Fresh(val.type, Cat(tag^, "_", prm.name^, "_post", "")^, NIL, lenOv)
			ELSE post := val
			END;
			postTgt.Put(prm.name^, post);
			IF i < srcParams.len THEN prmS := srcParams.Get(i)(T.Param); postSrc.Put(prmS.name^, post) END
		END;
		res := NIL;
		IF target.ret # NIL THEN res := v.Fresh(target.ret, Cat(tag^, "_result", "", "", "")^, NIL, NIL) END;
		FOR i := 0 TO srcEns.len - 1 DO
			e := srcEns.Get(i)(A.Expr); asm.Add(RequireBool(v.Eval(e, postSrc, asm, SpecCx(srcEnv, res, srcConsts)), e))
		END;
		FOR i := 0 TO tgtEns.len - 1 DO
			e := tgtEns.Get(i)(A.Expr);
			term := RequireBool(v.Eval(e, postTgt, asm, SpecCx(tgtEnv, res, tconsts)), e);
			b := ObvStr.NewBuilder(); b.Add("postcondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(target.name);
			b.Add(" follows from the contract of "); b.AddStr(srcName);
			v.AddObligation(line, col, asm, term, b.Done())
		END
	END EmitRefinement;

	PROCEDURE (v: Verifier) CheckProcFlow (target: T.Proc; val: Value; e: A.Expr), NEW;
		VAR src: T.Proc; key: ANYPTR; i: INTEGER; b: Builder;
	BEGIN
		IF ~Ok() THEN RETURN END;
		IF ~(val IS Scalar) THEN Fail(Cat("expected a procedure of type ", target.name^, "", "", "")^, e.line, e.col); RETURN END;
		IF val.type = T.nilT THEN RETURN END;
		IF ~(val.type IS T.Proc) OR ~T.ProcSignatureMatches(target, val.type(T.Proc)) THEN
			b := ObvStr.NewBuilder(); b.Add("procedure of type "); T.Ref(val.type, b); b.Add(" is not compatible with "); T.Ref(target, b);
			b.Add(" (formal parameters and result must match)"); T.FailB(b, e.line, e.col); RETURN
		END;
		src := val.type(T.Proc);
		IF src = target THEN RETURN END;
		IF (src.proc = NIL) & (ContractOf(src) = target.contract) THEN RETURN END;
		IF src.proc # NIL THEN key := src.proc ELSE key := src END;
		FOR i := 0 TO v.refT.len - 1 DO
			IF (v.refT.Get(i) = target) & (v.refS.Get(i) = key) THEN RETURN END
		END;
		v.refT.Add(target); v.refS.Add(key);
		v.EmitRefinement(target, src, e.line, e.col)
	END CheckProcFlow;

	PROCEDURE (v: Verifier) EvalReach (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* eval_reach: Reach(x, y, f) / ListLen(x, y, f) — отрезок списка по полю f (REACH_PREAMBLE) *)
		VAR name, fname, key, m, xt, yt, term: Str; c2: Ctx; xv, yv: Value; pt: T.Pointer; decl: T.Record; f: T.Field; b: Builder;
	BEGIN
		name := e.callee(A.Ident).name;
		IF gBitvec THEN Fail(Cat(name^, " is not supported with --bitvec", "", "", "")^, e.line, e.col); RETURN Dummy() END;
		IF (e.args.len # 3) OR ~(e.args.Get(2) IS A.Ident) THEN
			Fail(Cat(name^, " expects (x, y, field): two pointers and a pointer field name", "", "", "")^, e.line, e.col); RETURN Dummy()
		END;
		c2 := CopyCx(c); c2.emit := FALSE;
		xv := v.Eval(e.args.Get(0)(A.Expr), env, asm, c2);
		yv := v.Eval(e.args.Get(1)(A.Expr), env, asm, c2);
		IF ~Ok() THEN RETURN Dummy() END;
		IF ~(xv IS Scalar) OR ~(xv.type IS T.Pointer) OR ~(yv IS Scalar) OR ~(yv.type IS T.Pointer) THEN
			Fail(Cat(name^, ": the first two arguments must be pointers", "", "", "")^, e.line, e.col); RETURN Dummy()
		END;
		pt := xv.type(T.Pointer);
		IF pt.target = NIL THEN
			Fail(Cat(name^, ": the pointer type of the list is unknown (both arguments NIL?)", "", "", "")^, e.line, e.col); RETURN Dummy()
		END;
		fname := e.args.Get(2)(A.Ident).name;
		decl := DeclaringRecord(pt.target, fname^);
		IF decl = NIL THEN NoField(pt.target, fname^, e.line, e.col); RETURN Dummy() END;
		key := KeyOf(decl, fname^); f := OwnField(decl, fname^);
		IF ~(f.type IS T.Pointer) OR (key = NIL) THEN
			b := ObvStr.NewBuilder(); b.AddStr(name); b.Add(": '"); b.AddStr(fname); b.Add("' is not a pointer field of "); b.AddStr(pt.target.name);
			T.FailB(b, e.line, e.col); RETURN Dummy()
		END;
		m := HeapMap(env, key).term; xt := xv(Scalar).term; yt := yv(Scalar).term;
		b := ObvStr.NewBuilder();
		IF name^ = "Reach" THEN
			term := Cat("(reach_ll ", m^, " ", xt^, Cat(" ", yt^, ")", "", "")^);
			b.Add("(= "); b.AddStr(term); b.Add(" (or (= "); b.AddStr(xt); b.Char(" "); b.AddStr(yt); b.Add(") (and (not (= "); b.AddStr(xt);
			b.Add(" 0)) (reach_ll "); b.AddStr(m); b.Add(" (select "); b.AddStr(m); b.Char(" "); b.AddStr(xt); b.Add(") "); b.AddStr(yt);
			b.Add("))))");
			asm.Add(b.Done());
			RETURN NewScalar(term, T.boolT)
		END;
		term := Cat("(llen_ll ", m^, " ", xt^, Cat(" ", yt^, ")", "", "")^);
		b.Add("(=> (and (reach_ll "); b.AddStr(m); b.Char(" "); b.AddStr(xt); b.Char(" "); b.AddStr(yt); b.Add(") (not (= "); b.AddStr(xt);
		b.Char(" "); b.AddStr(yt); b.Add("))) (= "); b.AddStr(term); b.Add(" (+ 1 (llen_ll "); b.AddStr(m); b.Add(" (select "); b.AddStr(m);
		b.Char(" "); b.AddStr(xt); b.Add(") "); b.AddStr(yt); b.Add("))))");
		asm.Add(b.Done());
		RETURN NewScalar(term, T.intT)
	END EvalReach;

	PROCEDURE GuidText (IN s: ARRAY OF CHAR): BOOLEAN;
	(* "{XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX}": строка GUID компилятора BlackBox (COM.GUID) *)
		VAR i: INTEGER; ch: CHAR;
	BEGIN
		IF (ObvStr.Len(s) # 38) OR (s[0] # "{") OR (s[37] # "}") THEN RETURN FALSE END;
		FOR i := 1 TO 36 DO
			ch := s[i];
			IF (i = 9) OR (i = 14) OR (i = 19) OR (i = 24) THEN
				IF ch # "-" THEN RETURN FALSE END
			ELSIF ~((ch >= "0") & (ch <= "9") OR (CAP(ch) >= "A") & (CAP(ch) <= "F")) THEN RETURN FALSE
			END
		END;
		RETURN TRUE
	END GuidText;

	PROCEDURE UntaggedArrPtr (t: T.Type): BOOLEAN;
	(* формальный POINTER TO ARRAY: CP принимает массив (неявный SYSTEM.ADR, указатель [untagged] привязок C) *)
	BEGIN
		RETURN cpDialect & (t # NIL) & (t IS T.Pointer) & (t(T.Pointer).arr # NIL)
	END UntaggedArrPtr;

	PROCEDURE (v: Verifier) StrArg (str: ArrVal; fa: T.Array; arg: A.Expr; asm: Names; emit: BOOLEAN): Value, NEW;
	(* CP: s$ в параметр-значение ARRAY n OF CHAR (совместимость присваивания, правило 6: Te — String, LEN(e) < n;
		иначе BlackBox трапит при копировании): обязательство «string fits into array», копия — знаки s до 0X
		включительно, остаток неизвестен. str — значение s$ (EvalStrCopy: длина strlen + 1) *)
		VAR fresh: Value; j: Str; b: Builder;
	BEGIN
		IF emit THEN
			v.AddObligation(arg.line, arg.col, asm, Cat("(<= ", str.length^, " ", S.Int(fa.length)^, ")"), New("string fits into array"))
		END;
		asm.Add(Cat("(<= ", str.length^, " ", S.Int(fa.length)^, ")"));
		fresh := v.Fresh(fa, Cat(v.p.name^, "_strarg", "", "", "")^, asm, NIL); j := v.FreshQ();
		b := ObvStr.NewBuilder(); b.Add("(forall (("); b.AddStr(j); b.Add(" Int)) (=> (and (<= 0 "); b.AddStr(j); b.Add(") (< ");
		b.AddStr(j); b.Char(" "); b.AddStr(str.length); b.Add(")) (= (select "); b.AddStr(TermOf(fresh)); b.Char(" "); b.AddStr(j);
		b.Add(") (select "); b.AddStr(str.term); b.Char(" "); b.AddStr(j); b.Add("))))");
		asm.Add(b.Done());
		RETURN fresh
	END StrArg;

	PROCEDURE (v: Verifier) EvalArg (arg: A.Expr; ft: T.Type; env: Map; asm: Names; emit: BOOLEAN; consts: Map): Value, NEW;
		VAR c: Ctx; val: Value; lit: A.StrLit; fa: T.Array; ch: ARRAY 2 OF CHAR;
	BEGIN
		IF ft IS T.Array THEN
			fa := ft(T.Array);
			lit := v.AsStringLiteral(arg, env, T.IsPrimKind(fa.elem, T.char));
			IF lit # NIL THEN arg := lit END;
			IF arg IS A.StrLit THEN
				IF cpDialect & ~fa.open & (fa.length = 16) & (fa.elem = T.byteT) & GuidText(arg(A.StrLit).value^) THEN
					(* COM.GUID = ARRAY 16 OF BYTE из строки GUID: байты строит компилятор, значение неизвестно *)
					RETURN v.Fresh(ft, "guid", asm, NIL)
				END;
				val := v.StringValue(arg(A.StrLit).value, arg.line, arg.col);
				IF Ok() & cpDialect & ~fa.open & T.IsPrimKind(fa.elem, T.char) & (val IS ArrVal)
					& (ObvStr.Len(arg(A.StrLit).value^) < fa.length) THEN
					(* строка в параметр-значение ARRAY n OF CHAR (совместимость присваивания, LEN(s) < n): знаки и 0X
						как в строке, остаток копии неизвестен *)
					val := NewArr(val(ArrVal).term, S.Int(fa.length), ft)
				END;
				RETURN val
			END
		ELSIF UntaggedArrPtr(ft) THEN
			IF arg IS A.CharLit THEN
				IF arg(A.CharLit).value = 0 THEN ch[0] := 0X ELSE ch[0] := CHR(arg(A.CharLit).value) END; ch[1] := 0X;
				NEW(lit); lit.value := ObvStr.New(ch); A.SetPos(lit, arg.line, arg.col)
			ELSIF arg IS A.StrLit THEN lit := arg(A.StrLit)
			ELSE lit := v.AsStringLiteral(arg, env, TRUE)
			END;
			IF (lit # NIL) & T.IsPrimKind(ft(T.Pointer).arr.elem, T.char) THEN
				(* строковая константа в указатель на массив знаков: адрес константы, значение указателя неизвестно *)
				RETURN v.Fresh(ft, "strptr", asm, NIL)
			END
		END;
		c := Cx(emit); c.consts := consts;
		val := v.Eval(arg, env, asm, c);
		IF Ok() & cpDialect & (ft IS T.Array) & ~ft(T.Array).open & T.IsPrimKind(ft(T.Array).elem, T.char)
			& (arg IS A.UnOp) & (arg(A.UnOp).op^ = "$") & (val IS ArrVal) & (val(ArrVal).cols = NIL) THEN
			val := v.StrArg(val(ArrVal), ft(T.Array), arg, asm, emit)
		END;
		IF Ok() THEN val := v.Narrow(ft, val, arg.line, arg.col, asm, emit) END;
		IF (ft IS T.Proc) & emit & Ok() THEN
			v.CheckProcFlow(ft(T.Proc), val, arg);
			IF val IS Scalar THEN val := NewScalar(val(Scalar).term, ft) END
		END;
		RETURN val
	END EvalArg;

	PROCEDURE (v: Verifier) EvalSysVarArg (arg: A.Expr; t: T.Type; env: Map; asm: Names): Value, NEW;
	(* Sm.SysVarArg > 0: значение на входе — свежее типа формального (содержимое по адресу неизвестно); выражения
		внутри (обозначение d в SYSTEM.VAL(T, d), адрес и тег THISRECORD) вычисляются ради их проверок *)
		VAR inner: A.Expr; c: A.CallExpr; i: INTEGER; x: Value; len: Str;
	BEGIN
		c := NIL;
		IF Sm.SysVarArg(arg, inner) = 2 THEN x := v.Eval(inner, env, asm, Cx(TRUE))
		ELSIF arg IS A.CallExpr THEN
			c := arg(A.CallExpr);
			FOR i := 0 TO c.args.len - 1 DO
				IF ~((c.callee(A.Field).name^ = "VAL") & (i = 0)) THEN x := v.Eval(c.args.Get(i)(A.Expr), env, asm, Cx(TRUE)) END;
				IF ~Ok() THEN RETURN Dummy() END
			END
		END;
		IF ~Ok() THEN RETURN Dummy() END;
		IF (c # NIL) & (c.callee(A.Field).name^ = "THISARRAY") & (c.args.len = 2) & (t IS T.Array) & t(T.Array).open THEN
			(* SYSTEM.THISARRAY(a, n): открытый массив длины n над памятью по адресу a — содержимое свежее, n >= 0 *)
			len := RequireInt(v.Eval(c.args.Get(1)(A.Expr), env, asm, Cx(TRUE)), c.args.Get(1)(A.Expr));
			IF ~Ok() THEN RETURN Dummy() END;
			v.AddObligation(arg.line, arg.col, asm, Cat("(>= ", len^, " 0)", "", ""), New("THISARRAY length is non-negative"));
			IF asm # NIL THEN asm.Add(Cat("(>= ", len^, " 0)", "", "")) END;
			RETURN v.Fresh(t, v.Hint("sysarg", "_pre")^, NIL, len)
		END;
		RETURN v.Fresh(t, v.Hint("sysarg", "_pre")^, NIL, NIL)
	END EvalSysVarArg;

	PROCEDURE (v: Verifier) HavocSysVarArg (st: State; arg: A.Expr; IN suffix: ARRAY OF CHAR): BOOLEAN, NEW;
	(* после вызова: Sm.SysVarArg 1 — ничего, 2 — хавок всего корня d (или кучи), 3 — хавок кучи и памяти;
		FALSE — arg обычное обозначение (запись — v.Write) *)
		VAR k: INTEGER; inner: A.Expr; root: A.Ident; x: ANYPTR;
	BEGIN
		IF Sm.RootIdent(arg) # NIL THEN RETURN FALSE END;
		k := Sm.SysVarArg(arg, inner);
		IF k = 2 THEN
			IF Sm.OnHeap(v.m, v.p, inner) THEN v.HavocHeap(st.env, Cat(v.p.name^, suffix, "", "", "")^, FALSE)
			ELSE
				root := Sm.RootIdent(inner); x := st.env.Get(root.name^);
				IF (x # NIL) & (x IS Value) THEN st.env.Put(root.name^, v.Havoc(x(Value), v.Hint(root.name^, suffix)^)) END
			END
		ELSIF k = 3 THEN
			v.HavocHeap(st.env, Cat(v.p.name^, suffix, "", "", "")^, FALSE);
			x := st.env.Get(memoryVar);
			IF (x # NIL) & (x IS Value) THEN st.env.Put(memoryVar, v.Havoc(x(Value), v.Hint("memory", suffix)^)) END
		END;
		RETURN k > 0
	END HavocSysVarArg;

	PROCEDURE (v: Verifier) ExecIndirectCall (calleeE: A.Expr; pt: T.Proc; args: A.List; env: Map; asm: Names;
		line, col: INTEGER): Value, NEW;
	(* exec_indirect_call: вызов через процедурную переменную — контракт её типа *)
		VAR st: State; pv, val, res, fresh: Value; vals, fargs, req, ens: A.List; i: INTEGER; f: T.Param; arg, e: A.Expr; consts, preEnv, postEnv,
			mod: Map; memory: BOOLEAN; names, iv: Names; name, term, lenOv: Str; b: Builder; what: Str; hs: Names; hm, ha: INTEGER;
	BEGIN
		st := NewState(env, asm);
		pv := v.Eval(calleeE, env, asm, Cx(TRUE));
		IF ~Ok() THEN RETURN Dummy() END;
		term := Cat("(not (= ", pv(Scalar).term^, " 0))", "", "");
		v.AddObligation(line, col, asm, term, New("procedure variable is not NIL"));
		asm.Add(term);
		IF args.len # pt.params.len THEN
			b := ObvStr.NewBuilder(); b.Add("procedure of type "); b.AddStr(pt.name); b.Add(" expects "); b.Int(pt.params.len);
			b.Add(" argument(s), got "); b.Int(args.len); T.FailB(b, line, col); RETURN Dummy()
		END;
		vals := A.NewList();
		FOR i := 0 TO pt.params.len - 1 DO
			f := pt.params.Get(i)(T.Param); arg := args.Get(i)(A.Expr);
			IF f.byVar & (Sm.RootIdent(arg) = NIL) & (Sm.SysVarArg(arg, e) > 0) THEN val := v.EvalSysVarArg(arg, f.type, env, asm)
			ELSE
				val := v.EvalArg(arg, f.type, env, asm, TRUE, NIL);
				IF ~Ok() THEN RETURN Dummy() END;
				IF ~FormalAccepts(f, val) THEN ArgTypeFail(f, val, arg.line, arg.col); RETURN Dummy() END;
				IF f.byVar & (Sm.RootIdent(arg) = NIL) THEN Fail("a VAR argument must be a variable designator", arg.line, arg.col); RETURN Dummy() END
			END;
			IF ~Ok() THEN RETURN Dummy() END;
			vals.Add(val)
		END;
		fargs := A.NewList();
		FOR i := 0 TO pt.params.len - 1 DO
			IF pt.params.Get(i)(T.Param).byVar & (Sm.RootIdent(args.Get(i)(A.Expr)) # NIL) THEN fargs.Add(v.Freeze(args.Get(i)(A.Expr), env, asm))
			ELSE fargs.Add(args.Get(i))
			END
		END;
		IF ~Ok() THEN RETURN Dummy() END;
		FOR i := 0 TO vals.len - 1 DO v.AssertInvariantsOfValue(vals.Get(i)(Value), env, asm, line, col, TRUE) END;
		what := Cat("call through a ", pt.name^, "", "", "");
		v.CheckModuleInvariant(st, line, col, what^);
		v.CheckGlobalInvariant(st, line, col, what^);
		IF pt.consts # NIL THEN consts := pt.consts(Map) ELSE consts := v.m.constants END;
		preEnv := ObvMap.New();
		FOR i := 0 TO pt.params.len - 1 DO preEnv.Put(pt.params.Get(i)(T.Param).name^, vals.Get(i)) END;
		req := A.NewList(); ens := A.NewList();
		IF pt.contract # NIL THEN req := pt.contract.requires; ens := pt.contract.ensures END;
		FOR i := 0 TO req.len - 1 DO
			e := req.Get(i)(A.Expr);
			term := RequireBool(v.Eval(e, preEnv, asm, SpecCx(NIL, NIL, consts)), e);
			b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(pt.name);
			v.AddObligation(line, col, asm, term, b.Done())
		END;
		IF ~Ok() THEN RETURN Dummy() END;
		v.HavocBegin(asm, hs, hm, ha); v.HavocClosed(env);
		mod := C.NewSet(); v.EscapingEffects(mod, memory);
		(* CP: значение процедурного типа может быть процедурой другого модуля (крючки, обработчики), а та —
			звать обратно любую процедуру этого модуля: рамка — все свои глобальные, как у импортной без контракта
			(HavocImportedState); раньше хавок ограничивался процедурами модуля, чей адрес берётся, и
			ASSERT(g = 0) после hook(x) доказывался ложно *)
		IF cpDialect THEN C.InclKeys(mod, v.m.globals) END;
		names := C.SortedKeys(mod);
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i);
			IF env.Has(name^) THEN env.Put(name^, v.Havoc(Get(env, name^), v.Hint(name^, "_post_ind")^)) END
		END;
		iv := C.Keys(v.m.importedVars);
		FOR i := 0 TO iv.len - 1 DO
			name := iv.Get(i);
			IF env.Has(name^) THEN env.Put(name^, v.Havoc(Get(env, name^), v.Hint(name^, "_post_ind")^)) END
		END;
		v.HavocForeign(env, Cat(v.p.name^, "_post_ind", "", "", "")^, FALSE, NIL);
		IF memory & env.Has(memoryVar) THEN env.Put(memoryVar, v.Havoc(Get(env, memoryVar), v.Hint("memory", "_post_ind")^)) END;
		IF cpDialect THEN v.HavocMemory(env, "_post_ind") END;
		FOR i := 0 TO names.len - 1 DO
			IF env.Has(names.Get(i)^) THEN v.AddPointerFacts(Get(env, names.Get(i)^), env, FALSE, asm) END
		END;
		postEnv := ObvMap.New();
		FOR i := 0 TO pt.params.len - 1 DO
			f := pt.params.Get(i)(T.Param); val := vals.Get(i)(Value);
			IF ~f.byVar THEN postEnv.Put(f.name^, val)
			ELSE
				lenOv := NIL; IF val IS ArrVal THEN lenOv := val(ArrVal).length END;
				fresh := v.Fresh(val.type, v.Hint(f.name^, "_post_ind")^, NIL, lenOv);
				v.AddPointerFacts(fresh, env, FALSE, asm);
				IF ~v.HavocSysVarArg(st, fargs.Get(i)(A.Expr), "_post_ind") THEN v.Write(st, fargs.Get(i)(A.Expr), fresh, TRUE) END;
				postEnv.Put(f.name^, fresh)
			END;
			IF ~Ok() THEN RETURN Dummy() END
		END;
		res := NIL;
		IF pt.ret # NIL THEN
			res := v.Fresh(pt.ret, Cat(v.p.name^, "_ind_result", "", "", "")^, NIL, NIL);
			v.AddPointerFacts(res, env, FALSE, asm)
		END;
		v.HavocEnd(asm, hs, hm, ha, ObvIvl.hIndirect, pt.name, line, col);
		FOR i := 0 TO ens.len - 1 DO
			e := ens.Get(i)(A.Expr);
			asm.Add(RequireBool(v.Eval(e, postEnv, asm, SpecCx(preEnv, res, consts)), e))
		END;
		v.AssumeModuleInvariant(st);
		v.AssumeGlobalInvariant(st);
		FOR i := 0 TO names.len - 1 DO
			IF env.Has(names.Get(i)^) THEN v.AssumeInvariantsOfValue(Get(env, names.Get(i)^), env, asm) END
		END;
		IF res # NIL THEN v.AssumeInvariantsOfValue(res, env, asm) END;
		RETURN res
	END ExecIndirectCall;

	PROCEDURE (v: Verifier) MethodResultType (name: Str): T.Type, NEW;
	(* --dialect cp: тип результата метода name по процедурам T_name модуля и заглушек (scripts/cp_stubgen.py пишет
		методы импортных типов так же); у переопределений сигнатура та же;
		NIL — нет объявления или типы расходятся *)
		VAR i, j, k, n: INTEGER; key: ObvMap.Key; x: ANYPTR; y: LONGINT; found: T.Type; p: C.ProcInfo; ok: BOOLEAN;
	BEGIN
		found := NIL; n := ObvStr.Len(name^);
		FOR i := 0 TO v.m.procs.Slots() - 1 DO
			IF v.m.procs.At(i, key, x, y) & (x IS C.ProcInfo) THEN
				p := x(C.ProcInfo); k := ObvStr.Len(key^);
				IF (p.ret # NIL) & (p.params.len >= 1) & (k > n + 1) & (key[k - n - 1] = "_") THEN
					ok := TRUE; FOR j := 0 TO n - 1 DO IF key[k - n + j] # name[j] THEN ok := FALSE END END;
					IF ok THEN
						IF (found # NIL) & (found # p.ret) THEN RETURN NIL END;
						found := p.ret
					END
				END
			END
		END;
		RETURN found
	END MethodResultType;

	PROCEDURE (v: Verifier) MethodInExpr (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* --dialect cp, --safety: вызов метода без привязки в выражении — HavocMethodCall и свежий результат *)
		VAR rt: T.Type; st: State; res: Value;
	BEGIN
		rt := v.MethodResultType(e.callee(A.Field).name);
		IF rt = NIL THEN Fail("method calls and imported function calls are not supported in the Phase-1 prototype", e.line, e.col); RETURN Dummy() END;
		IF c.emit THEN
			NEW(st); st.env := env; st.asm := asm;
			v.HavocMethodCall(e.callee, e.args, st, e.line, e.col);
			IF ~Ok() THEN RETURN Dummy() END
		END;
		res := v.Fresh(rt, v.Hint(e.callee(A.Field).name^, "_result")^, NIL, NIL);
		v.AddPointerFacts(res, env, FALSE, asm);
		RETURN res
	END MethodInExpr;

	PROCEDURE (v: Verifier) IndirectInExpr (e: A.CallExpr; pt: T.Proc; env: Map; asm: Names; c: Ctx): Value, NEW;
	BEGIN
		IF ~c.emit THEN Fail("a call through a procedure variable cannot be evaluated here", e.line, e.col); RETURN Dummy() END;
		IF pt.ret = NIL THEN Fail("a proper procedure cannot be called in an expression", e.line, e.col); RETURN Dummy() END;
		RETURN v.ExecIndirectCall(e.callee, pt, e.args, env, asm, e.line, e.col)
	END IndirectInExpr;

	PROCEDURE^ (v: Verifier) ExecImportedCall (callee: C.ProcInfo; args: A.List; env: Map; asm: Names; line, col: INTEGER): Value, NEW;
	PROCEDURE^ (v: Verifier) ExecCall (calleeE: A.Expr; args: A.List; st: State; line, col: INTEGER), NEW;
	PROCEDURE^ (v: Verifier) InlineCall (callee: C.ProcInfo; args: A.List; env: Map; asm: Names; line, col: INTEGER): Value, NEW;

	PROCEDURE^ (v: Verifier) RecursionTermination (callee: C.ProcInfo; vals: A.List; env: Map; asm: Names; line, col: INTEGER), NEW;

	PROCEDURE (v: Verifier) UserCall (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
		VAR callee: C.ProcInfo; x: ANYPTR; i: INTEGER; f: T.Param; vals: A.List; val, res: Value; formalEnv: Map;
			req: A.Expr; term: Str; b: Builder; sc: Ctx; p: C.ProcInfo;
	BEGIN
		IF c.spec THEN Fail("user-defined function calls in specifications are not supported", e.line, e.col); RETURN Dummy() END;
		IF ~(e.callee IS A.Ident) THEN Fail("method calls are not supported", e.line, e.col); RETURN Dummy() END;
		x := v.m.procs.Get(e.callee(A.Ident).name^);
		IF x = NIL THEN
			p := Sm.ResolveProcName(v.m, e.callee(A.Ident).name, e.line, e.col);
			Fail("undefined function", e.line, e.col); RETURN Dummy()
		END;
		callee := x(C.ProcInfo);
		IF callee.ret = NIL THEN Fail("procedure does not return a value", e.line, e.col); RETURN Dummy() END;
		IF callee.isImported THEN
			IF ~c.emit THEN Fail(Cat("imported function ", callee.name^, " cannot be evaluated here", "", "")^, e.line, e.col); RETURN Dummy() END;
			res := v.ExecImportedCall(callee, e.args, env, asm, e.line, e.col);
			IF res = NIL THEN RETURN Dummy() END;
			RETURN res
		END;
		IF v.safety THEN
			res := v.InlineCall(callee, e.args, env, asm, e.line, e.col);
			IF res = NIL THEN RETURN Dummy() END;
			RETURN res
		END;
		FOR i := 0 TO callee.params.len - 1 DO
			IF callee.params.Get(i)(T.Param).byVar THEN Fail("function has VAR parameters", e.line, e.col); RETURN Dummy() END
		END;
		IF callee.modified.Count() > 0 THEN Fail("function may modify module-level variables", e.line, e.col); RETURN Dummy() END;
		IF callee.writesMemory THEN Fail("function may modify SYSTEM memory", e.line, e.col); RETURN Dummy() END;
		IF e.args.len # callee.params.len THEN Fail("wrong number of arguments", e.line, e.col); RETURN Dummy() END;
		vals := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param);
			val := v.EvalArg(e.args.Get(i)(A.Expr), f.type, env, asm, c.emit, c.consts);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ~FormalAccepts(f, val) THEN ArgTypeFail(f, val, e.args.Get(i)(A.Expr).line, e.args.Get(i)(A.Expr).col); RETURN Dummy() END;
			vals.Add(val)
		END;
		v.RecursionTermination(callee, vals, env, asm, e.line, e.col); IF ~Ok() THEN RETURN Dummy() END;
		FOR i := 0 TO vals.len - 1 DO v.AssertInvariantsOfValue(vals.Get(i)(Value), env, asm, e.line, e.col, TRUE) END;
		formalEnv := v.GlobalsWithMemory(env);
		FOR i := 0 TO callee.params.len - 1 DO formalEnv.Put(callee.params.Get(i)(T.Param).name^, vals.Get(i)) END;
		FOR i := 0 TO callee.contract.requires.len - 1 DO
			req := callee.contract.requires.Get(i)(A.Expr);
			term := RequireBool(v.Eval(req, formalEnv, asm, SpecCx(NIL, NIL, callee.consts)), req);
			b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(callee.name);
			v.AddObligation(e.line, e.col, asm, term, b.Done())
		END;
		v.CheckGlobalInvariant(NewState(env, asm), e.line, e.col, Cat("call of ", callee.name^, "", "", "")^);
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Char("_"); b.AddStr(callee.name); b.Add("_expr_result");
		res := v.Fresh(callee.ret, b.Done()^, NIL, NIL);
		FOR i := 0 TO callee.contract.ensures.len - 1 DO
			req := callee.contract.ensures.Get(i)(A.Expr);
			sc := SpecCx(formalEnv, res, callee.consts);
			asm.Add(RequireBool(v.Eval(req, formalEnv, asm, sc), req))
		END;
		v.AssumeInvariantsOfValue(res, env, asm);
		RETURN res
	END UserCall;

	PROCEDURE (v: Verifier) EvalDerivedLoop (fn: C.SpecFunction; bodyEnv: Map; vals: A.List; e: A.CallExpr): Value, NEW;
	(* eval_derived_loop: вызов помощника с одним WHILE — define-fun-rec h_F_loop *)
		VAR loop: ObvHelpers.DerivedLoop; fname, sym, cond, res, body: Str; fnames, fsorts, updates, scratch, args: Names;
			env: Map; i: INTEGER; prm: T.Param; t: T.Type; b: Builder; c: Ctx; val: Value; nParams: INTEGER;

		PROCEDURE Term (x: A.Expr): Str;
			VAR r: Value;
		BEGIN
			r := v.Eval(x, env, scratch, c);
			IF ~Ok() THEN RETURN New("0") END;
			IF ~(r IS Scalar) THEN Fail("derived definition must be scalar", x.line, x.col); RETURN New("0") END;
			RETURN r(Scalar).term
		END Term;

	BEGIN
		IF (fn.derivedLoop = NIL) OR ~(fn.derivedLoop IS ObvHelpers.DerivedLoop) THEN
			Fail("helper has no definition", e.line, e.col); RETURN Dummy()
		END;
		loop := fn.derivedLoop(ObvHelpers.DerivedLoop);
		fname := Cat("h_", fn.name^, "_loop", "", "");
		c := Cx(FALSE); c.spec := TRUE; c.allowSpec := TRUE; c.consts := v.m.constants;
		IF v.b.Fun(fname^) = NIL THEN
			fnames := A.NewNames(); fsorts := A.NewNames(); env := ObvMap.New();
			FOR i := 0 TO fn.params.len - 1 DO
				prm := fn.params.Get(i)(T.Param);
				IF loop.loopParams.Index(prm.name^) >= 0 THEN
					sym := Cat("h_", fn.name^, "_p_", prm.name^, "");
					fnames.Add(sym); fsorts.Add(Sort(prm.type));
					IF prm.type IS T.Array THEN
						fnames.Add(Cat(sym^, "_len", "", "", "")); fsorts.Add(New("Int"));
						env.Put(prm.name^, NewArr(sym, Cat(sym^, "_len", "", "", ""), prm.type))
					ELSE env.Put(prm.name^, NewScalar(sym, prm.type))
					END
				END
			END;
			nParams := fnames.len;
			FOR i := 0 TO loop.loopVars.len - 1 DO
				t := loop.loopVarTypes.Get(i)(T.Type);
				sym := Cat("h_", fn.name^, "_v_", loop.loopVars.Get(i)^, "");
				fnames.Add(sym); fsorts.Add(Sort(t)); env.Put(loop.loopVars.Get(i)^, NewScalar(sym, t))
			END;
			v.b.SetFun(fname^, fnames, fsorts, Sort(fn.ret), New(""));
			scratch := A.NewNames();
			cond := Term(loop.cond);
			updates := A.NewNames();
			FOR i := 0 TO loop.updates.len - 1 DO updates.Add(Term(loop.updates.Get(i)(A.Expr))) END;
			res := Term(loop.result);
			IF ~Ok() THEN RETURN Dummy() END;
			b := ObvStr.NewBuilder(); b.Add("(ite "); b.AddStr(cond); b.Add(" ("); b.AddStr(fname);
			FOR i := 0 TO nParams - 1 DO b.Char(" "); b.AddStr(fnames.Get(i)) END;
			FOR i := 0 TO updates.len - 1 DO b.Char(" "); b.AddStr(updates.Get(i)) END;
			b.Add(") "); b.AddStr(res); b.Char(")");
			body := b.Done();
			v.b.SetFun(fname^, fnames, fsorts, Sort(fn.ret), body)
		END;
		args := A.NewNames();
		FOR i := 0 TO fn.params.len - 1 DO
			prm := fn.params.Get(i)(T.Param);
			IF loop.loopParams.Index(prm.name^) >= 0 THEN
				val := vals.Get(i)(Value);
				IF val IS ArrVal THEN args.Add(val(ArrVal).term); args.Add(val(ArrVal).length)
				ELSE args.Add(TermOf(val))
				END
			END
		END;
		scratch := A.NewNames();
		FOR i := 0 TO loop.init.len - 1 DO
			val := v.Eval(loop.init.Get(i)(A.Expr), bodyEnv, scratch, c);
			IF ~Ok() THEN RETURN Dummy() END;
			args.Add(TermOf(val))
		END;
		b := ObvStr.NewBuilder(); b.Char("("); b.AddStr(fname);
		FOR i := 0 TO args.len - 1 DO b.Char(" "); b.AddStr(args.Get(i)) END;
		b.Char(")");
		RETURN NewScalar(b.Done(), fn.ret)
	END EvalDerivedLoop;

	PROCEDURE NamedTermOf (x: Value): Str;
		VAR t: Str;
	BEGIN
		t := NIL;
		IF x IS Scalar THEN t := x(Scalar).term ELSIF x IS ArrVal THEN t := x(ArrVal).term END;
		RETURN t
	END NamedTermOf;

	PROCEDURE (v: Verifier) RecordNamed (fn: C.SpecFunction; vals: A.List; res: Value), NEW;
	(* _record_named_spec_call: точный встроенный терм -> именованный вызов помощника *)
		VAR key, t, c, ret: Str; args, lens: Names; i: INTEGER; nc: SF.Named; old: ANYPTR;
	BEGIN
		F.Clear;
		IF ~(res IS Scalar) THEN RETURN END;
		key := SF.Canonical(res(Scalar).term^); IF key = NIL THEN F.Clear; RETURN END;
		IF key[0] # "(" THEN RETURN END;
		args := A.NewNames(); lens := A.NewNames();
		FOR i := 0 TO vals.len - 1 DO
			t := NamedTermOf(vals.Get(i)(Value)); IF t = NIL THEN RETURN END;
			args.Add(t);
			IF vals.Get(i) IS ArrVal THEN lens.Add(vals.Get(i)(ArrVal).length) ELSE lens.Add(New("")) END
		END;
		FOR i := 0 TO args.len - 1 DO
			c := SF.Canonical(args.Get(i)^); IF c = NIL THEN F.Clear; RETURN END;
			IF c^ = key^ THEN RETURN END
		END;
		IF ~(fn.ret IS T.Prim) THEN RETURN END;
		IF fn.ret.kind = T.bool THEN ret := New("Bool") ELSE ret := New("Int") END;
		nc := SF.NewNamed(fn.name, ret, args, lens);
		old := v.named.Get(key^);
		IF (old = NIL) OR old(SF.Named).Equal(nc) THEN v.named.Put(key^, nc)
		ELSIF v.named.Delete(key^) THEN	(* один терм от двух разных вызовов: остаётся раскрытая форма *)
		END
	END RecordNamed;

	PROCEDURE (v: Verifier) EvalIte (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* ITE(c, a, b) спецификаций (10.2): (ite c a b) *)
		VAR cond: Str; a, b: Value; bl: Builder;
	BEGIN
		cond := RequireBool(v.Eval(e.args.Get(0)(A.Expr), env, asm, c), e.args.Get(0)(A.Expr));
		a := v.Eval(e.args.Get(1)(A.Expr), env, asm, c); b := v.Eval(e.args.Get(2)(A.Expr), env, asm, c);
		IF ~Ok() THEN RETURN Dummy() END;
		IF ~(a IS Scalar) OR ~(b IS Scalar) OR (Kind(a) # Kind(b)) OR ~((Kind(a) = T.int) OR (Kind(a) = T.bool)) THEN
			Fail("ITE branches must both be INTEGER or both BOOLEAN", e.line, e.col); RETURN Dummy()
		END;
		bl := ObvStr.NewBuilder(); bl.Add("(ite "); bl.AddStr(cond); bl.Char(" "); bl.AddStr(TermOf(a)); bl.Char(" "); bl.AddStr(TermOf(b));
		bl.Char(")");
		RETURN NewScalar(bl.Done(), a.type)
	END EvalIte;

	PROCEDURE (v: Verifier) EvalCount (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* COUNT(a, v, lo, hi) спецификаций (10.11): (cnt_arr A v lo hi), аксиомы — Smt.CountPreamble;
		PERM(a, b, lo, hi) = FORALL x: COUNT(a, x, lo, hi) = COUNT(b, x, lo, hi) (одинаковые мультимножества отрезков) *)
		VAR a, bv: Value; t1, t2, t3: Str; bl: Builder; perm: BOOLEAN;
	BEGIN
		perm := e.callee(A.Ident).name^ = "PERM";
		IF gBitvec THEN Fail("COUNT/PERM are not supported with --bitvec", e.line, e.col); RETURN Dummy() END;
		IF v.safety THEN Unsup("COUNT/PERM in --safety mode", e.line); RETURN Dummy() END;
		a := v.Eval(e.args.Get(0)(A.Expr), env, asm, c);
		IF perm THEN
			bv := v.Eval(e.args.Get(1)(A.Expr), env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ~(bv IS ArrVal) OR (bv(ArrVal).cols # NIL) OR ~(bv.type IS T.Array) OR ~T.IsPrimKind(bv.type(T.Array).elem, T.int) THEN
				Fail("PERM expects two arrays of INTEGER as its first arguments", e.line, e.col); RETURN Dummy()
			END;
			t1 := NIL
		ELSE t1 := RequireInt(v.Eval(e.args.Get(1)(A.Expr), env, asm, c), e.args.Get(1)(A.Expr))
		END;
		t2 := RequireInt(v.Eval(e.args.Get(2)(A.Expr), env, asm, c), e.args.Get(2)(A.Expr));
		t3 := RequireInt(v.Eval(e.args.Get(3)(A.Expr), env, asm, c), e.args.Get(3)(A.Expr));
		IF ~Ok() THEN RETURN Dummy() END;
		IF ~(a IS ArrVal) OR (a(ArrVal).cols # NIL) OR ~(a.type IS T.Array) OR ~T.IsPrimKind(a.type(T.Array).elem, T.int) THEN
			Fail("COUNT expects an array of INTEGER as its first argument", e.line, e.col); RETURN Dummy()
		END;
		bl := ObvStr.NewBuilder();
		IF perm THEN
			bl.Add("(forall ((perm_x Int)) (= (cnt_arr "); bl.AddStr(a(ArrVal).term); bl.Add(" perm_x "); bl.AddStr(t2); bl.Char(" "); bl.AddStr(t3);
			bl.Add(") (cnt_arr "); bl.AddStr(bv(ArrVal).term); bl.Add(" perm_x "); bl.AddStr(t2); bl.Char(" "); bl.AddStr(t3); bl.Add(")))");
			RETURN NewScalar(bl.Done(), T.boolT)
		END;
		bl.Add("(cnt_arr "); bl.AddStr(a(ArrVal).term); bl.Char(" "); bl.AddStr(t1); bl.Char(" ");
		bl.AddStr(t2); bl.Char(" "); bl.AddStr(t3); bl.Char(")");
		RETURN NewScalar(bl.Done(), T.intT)
	END EvalCount;

	PROCEDURE (v: Verifier) EvalRecSpec (fn: C.SpecFunction; vals: A.List; e: A.CallExpr): Value, NEW;
	(* 10.2: рекурсивная спецификационная функция — define-fun-rec sf_F; её мера проверяется отдельным отчётом F
		(MeasureReport), а обязательства, опирающиеся на F, зависят от него (ApplyHelperDependencies) *)
		VAR fname, sym, body, mt: Str; fnames, fsorts, scratch, args: Names; env: Map; i: INTEGER; prm: T.Param; c: Ctx;
			r, val: Value; b: Builder;
	BEGIN
		fname := Cat("sf_", fn.name^, "", "", "");
		c := Cx(FALSE); c.spec := TRUE; c.allowSpec := TRUE; c.consts := v.m.constants;
		IF v.b.Fun(fname^) = NIL THEN
			fnames := A.NewNames(); fsorts := A.NewNames(); env := ObvMap.New();
			FOR i := 0 TO fn.params.len - 1 DO
				prm := fn.params.Get(i)(T.Param);
				sym := Cat("sf_", fn.name^, "_", prm.name^, "");
				fnames.Add(sym); fsorts.Add(Sort(prm.type));
				IF prm.type IS T.Array THEN
					fnames.Add(Cat(sym^, "_len", "", "", "")); fsorts.Add(New("Int"));
					env.Put(prm.name^, NewArr(sym, Cat(sym^, "_len", "", "", ""), prm.type))
				ELSE env.Put(prm.name^, NewScalar(sym, prm.type))
				END
			END;
			v.b.SetFun(fname^, fnames, fsorts, Sort(fn.ret), New("0"));	(* имя видно рекурсивным вызовам тела *)
			scratch := A.NewNames();
			r := v.Eval(fn.body, env, scratch, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ~(r IS Scalar) OR ~ValueMatches(fn.ret, r) THEN Fail("specification function returned an unexpected type", e.line, e.col); RETURN Dummy() END;
			IF scratch.len > 0 THEN Fail("recursive specification function body is too complex (needs auxiliary facts)", fn.line, fn.col); RETURN Dummy() END;
			body := TermOf(r);
			v.b.SetFun(fname^, fnames, fsorts, Sort(fn.ret), body);
			IF fn.measure # NIL THEN
				r := v.Eval(fn.measure, env, scratch, c);
				IF Ok() & (r IS Scalar) & (scratch.len = 0) THEN mt := TermOf(r); F.PutS(gMeasures, fname^, mt) END;
				IF ~Ok() THEN RETURN Dummy() END
			END
		END;
		args := A.NewNames();
		FOR i := 0 TO fn.params.len - 1 DO
			val := vals.Get(i)(Value);
			IF val IS ArrVal THEN args.Add(val(ArrVal).term); args.Add(val(ArrVal).length) ELSE args.Add(TermOf(val)) END
		END;
		b := ObvStr.NewBuilder(); b.Char("("); b.AddStr(fname);
		FOR i := 0 TO args.len - 1 DO b.Char(" "); b.AddStr(args.Get(i)) END;
		b.Char(")");
		RETURN NewScalar(b.Done(), fn.ret)
	END EvalRecSpec;

	PROCEDURE MeasureOf* (IN fname: ARRAY OF CHAR): Str;
	(** терм меры define-fun-rec fname над его параметрами; NIL — нет *)
	BEGIN
		IF gMeasures = NIL THEN RETURN NIL END;
		RETURN F.GetS(gMeasures, fname)
	END MeasureOf;

	PROCEDURE (v: Verifier) LemmaTerm (lm: Sm.Lemma): Str, NEW;
	(* 10.1: формула леммы — (forall ((lm_L_x Int) (lm_L_a (Array Int Int)) (lm_L_a_len Int)) (=> длины>=0 тело)) *)
		VAR env: Map; i: INTEGER; prm: T.Param; sym, body: Str; binders, guard: Builder; guards, scratch: Names; c: Ctx; r: Value;
			b: Builder;
	BEGIN
		env := ObvMap.New(); binders := ObvStr.NewBuilder(); guards := A.NewNames();
		FOR i := 0 TO lm.params.len - 1 DO
			prm := lm.params.Get(i)(T.Param);
			sym := Cat("lm_", lm.name^, "_", prm.name^, "");
			binders.Add(" ("); binders.AddStr(sym); binders.Char(" "); binders.AddStr(Sort(prm.type)); binders.Char(")");
			IF prm.type IS T.Array THEN
				binders.Add(" ("); binders.AddStr(sym); binders.Add("_len Int)");
				guards.Add(Cat("(<= 0 ", sym^, "_len)", "", ""));
				env.Put(prm.name^, NewArr(sym, Cat(sym^, "_len", "", "", ""), prm.type))
			ELSE env.Put(prm.name^, NewScalar(sym, prm.type))
			END
		END;
		c := Cx(FALSE); c.spec := TRUE; c.allowSpec := TRUE; c.consts := v.m.constants;
		scratch := A.NewNames();
		v.lemNoNote := TRUE; body := RequireBool(v.Eval(lm.body, env, scratch, c), lm.body); v.lemNoNote := FALSE;
		IF ~Ok() THEN RETURN New("true") END;
		IF scratch.len > 0 THEN Fail("lemma is too complex to state as one formula (needs auxiliary facts)", lm.line, 1); RETURN New("true") END;
		IF guards.len > 0 THEN body := Cat("(=> ", S.And(guards)^, " ", body^, ")") END;
		IF lm.params.len = 0 THEN RETURN body END;
		b := ObvStr.NewBuilder(); b.Add("(forall ("); b.AddStr(ObvStr.Sub(binders.Done()^, 1, binders.len - 1)); b.Add(") "); b.AddStr(body);
		b.Char(")");
		RETURN b.Done()
	END LemmaTerm;

	PROCEDURE (v: Verifier) LemmaInstance (lm: Sm.Lemma; arr: ArrVal): Str, NEW;
	(* 10.10: экземпляр леммы с единственным параметром-массивом на массиве arr: (=> (<= 0 len) тело[arr]); NIL — не подходит.
		Квантор леммы над массивом и его длиной не даёт Z3 шаблона (длина не входит ни в один терм), поэтому
		экземпляры на массивах процедуры добавляются явно; лемма верна для всех массивов, экземпляр — её следствие. *)
		VAR env: Map; prm: T.Param; scratch: Names; c: Ctx; body, key: Str; x: ANYPTR; bx: StrBox;
	BEGIN
		key := Cat(lm.name^, "|", arr.term^, "", "");
		x := v.lemInst.Get(key^); IF x # NIL THEN RETURN x(StrBox).s END;
		prm := lm.params.Get(0)(T.Param);
		IF ~(prm.type IS T.Array) OR ~(arr.type IS T.Array) OR (Sort(prm.type)^ # Sort(arr.type)^) THEN RETURN NIL END;
		env := ObvMap.New(); env.Put(prm.name^, arr);
		c := Cx(FALSE); c.spec := TRUE; c.allowSpec := TRUE; c.consts := v.m.constants;
		scratch := A.NewNames();
		v.lemNoNote := TRUE; body := RequireBool(v.Eval(lm.body, env, scratch, c), lm.body); v.lemNoNote := FALSE;
		IF ~Ok() OR (scratch.len > 0) THEN RETURN NIL END;
		body := Cat("(=> (<= 0 ", arr.length^, ") ", body^, ")");
		NEW(bx); bx.s := body; v.lemInst.Put(key^, bx);
		RETURN body
	END LemmaInstance;

	PROCEDURE (v: Verifier) LemmaInstanceN (lm: Sm.Lemma; arrs: A.List): Str, NEW;
	(* TASK.md 9 (10.10): общий экземпляр леммы с несколькими параметрами: параметры-массивы — массивы процедуры arrs
		(по порядку параметров-массивов), скалярные параметры остаются под квантором (их термы в теле дают Z3 шаблон);
		(forall (скаляры) (=> (<= 0 len)... тело[arrs])); NIL — не подходит. Следствие леммы, как и LemmaInstance. *)
		VAR env: Map; prm: T.Param; scratch, guards: Names; c: Ctx; body, key, sym: Str; x: ANYPTR; bx: StrBox; i, k: INTEGER;
			arr: ArrVal; binders, kb: Builder;
	BEGIN
		kb := ObvStr.NewBuilder(); kb.AddStr(lm.name); FOR i := 0 TO arrs.len - 1 DO kb.Char("|"); kb.AddStr(arrs.Get(i)(ArrVal).term) END;
		key := kb.Done();
		x := v.lemInst.Get(key^); IF x # NIL THEN RETURN x(StrBox).s END;
		env := ObvMap.New(); guards := A.NewNames(); binders := ObvStr.NewBuilder(); k := 0;
		FOR i := 0 TO lm.params.len - 1 DO
			prm := lm.params.Get(i)(T.Param);
			IF prm.type IS T.Array THEN
				IF k >= arrs.len THEN RETURN NIL END;
				arr := arrs.Get(k)(ArrVal); INC(k);
				IF ~(arr.type IS T.Array) OR (Sort(prm.type)^ # Sort(arr.type)^) THEN RETURN NIL END;
				env.Put(prm.name^, arr); guards.Add(Cat("(<= 0 ", arr.length^, ")", "", ""))
			ELSE
				sym := Cat("lm_", lm.name^, "_", prm.name^, "");
				binders.Add(" ("); binders.AddStr(sym); binders.Char(" "); binders.AddStr(Sort(prm.type)); binders.Char(")");
				env.Put(prm.name^, NewScalar(sym, prm.type))
			END
		END;
		IF k # arrs.len THEN RETURN NIL END;
		c := Cx(FALSE); c.spec := TRUE; c.allowSpec := TRUE; c.consts := v.m.constants;
		scratch := A.NewNames();
		v.lemNoNote := TRUE; body := RequireBool(v.Eval(lm.body, env, scratch, c), lm.body); v.lemNoNote := FALSE;
		IF ~Ok() OR (scratch.len > 0) THEN RETURN NIL END;
		body := Cat("(=> ", S.And(guards)^, " ", body^, ")");
		IF binders.len > 0 THEN body := Cat("(forall (", ObvStr.Sub(binders.Done()^, 1, binders.len - 1)^, ") ", body^, ")") END;
		NEW(bx); bx.s := body; v.lemInst.Put(key^, bx);
		RETURN body
	END LemmaInstanceN;

	PROCEDURE (v: Verifier) AddLemmaInstancesN (lm: Sm.Lemma; asm: Names; term: Str), NEW;
	(* экземпляры LemmaInstanceN на всех наборах массивов процедуры (не больше maxLemInstN на лемму);
		только для лемм без вызовов спецфункций (term — формула леммы): вызов sf_F(a, a_len, ...) уже даёт Z3 шаблон с длиной,
		а лишние экземпляры с кванторами замедляют запросы *)
		CONST maxLemInstN = 16;
		VAR na, np, i, cnt: INTEGER; idx: POINTER TO ARRAY OF INTEGER; l: A.List; inst: Str; done: BOOLEAN;
	BEGIN
		i := 0; WHILE (term[i] # 0X) & (term[i + 1] # 0X) & (term[i + 2] # 0X) & (term[i + 3] # 0X) DO
			IF (term[i] = "(") & (term[i + 1] = "s") & (term[i + 2] = "f") & (term[i + 3] = "_") THEN RETURN END;
			INC(i)
		END;
		np := 0; FOR i := 0 TO lm.params.len - 1 DO IF lm.params.Get(i)(T.Param).type IS T.Array THEN INC(np) END END;
		na := v.lemArrs.len;
		IF (np = 0) OR (na = 0) THEN RETURN END;
		NEW(idx, np); cnt := 0; done := FALSE;
		WHILE ~done & (cnt < maxLemInstN) DO
			l := A.NewList(); FOR i := 0 TO np - 1 DO l.Add(v.lemArrs.Get(idx[i])) END;
			inst := v.LemmaInstanceN(lm, l); IF inst # NIL THEN asm.Add(inst); INC(cnt) END;
			i := np - 1; WHILE (i >= 0) & (idx[i] = na - 1) DO idx[i] := 0; DEC(i) END;
			IF i < 0 THEN done := TRUE ELSE INC(idx[i]) END
		END
	END AddLemmaInstancesN;

	PROCEDURE (v: Verifier) AddLemmaFacts (asm: Names), NEW;
	(* 10.1: доказанные (или ещё нет — тогда зависимость снимет вердикт) леммы модуля — предположения *)
		VAR n, i, j, na: INTEGER; lm: Sm.Lemma; inst: Str;
	BEGIN
		IF v.safety OR (v.m.lemmas = NIL) OR (v.m.lemmas.len = 0) OR (v.lemmaLimit = 0) THEN RETURN END;
		n := v.m.lemmas.len; IF (v.lemmaLimit > 0) & (v.lemmaLimit < n) THEN n := v.lemmaLimit END;
		IF v.lemmaTerms = NIL THEN
			v.lemmaTerms := A.NewNames();
			FOR i := 0 TO n - 1 DO v.lemmaTerms.Add(v.LemmaTerm(v.m.lemmas.Get(i)(Sm.Lemma))) END
		END;
		FOR i := 0 TO n - 1 DO
			lm := v.m.lemmas.Get(i)(Sm.Lemma);
			asm.Add(v.lemmaTerms.Get(i)); v.helpersUsed.Put(lm.name^, NIL)
		END;
		na := v.lemArrs.len;
		FOR i := 0 TO n - 1 DO
			lm := v.m.lemmas.Get(i)(Sm.Lemma);
			IF lm.params.len = 1 THEN
				FOR j := 0 TO na - 1 DO
					inst := v.LemmaInstance(lm, v.lemArrs.Get(j)(ArrVal));
					IF inst # NIL THEN asm.Add(inst) END
				END
			ELSE v.AddLemmaInstancesN(lm, asm, v.lemmaTerms.Get(i))
			END
		END
	END AddLemmaFacts;

	PROCEDURE (v: Verifier) EvalSpecFunction (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* eval_spec_function: подстановка тела (явного или выведенного) или define-fun-rec *)
		VAR fn: C.SpecFunction; x: ANYPTR; i: INTEGER; prm: T.Param; val, res: Value; vals: A.List; bodyEnv: Map;
			arg: A.Expr; bc: Ctx; top: INTEGER;
	BEGIN
		x := v.m.specFunctions.Get(e.callee(A.Ident).name^);
		IF x = NIL THEN Fail("undefined specification function", e.line, e.col); RETURN Dummy() END;
		fn := x(C.SpecFunction);
		IF e.args.len # fn.params.len THEN Fail("specification function: wrong number of arguments", e.line, e.col); RETURN Dummy() END;
		IF ~fn.recursive & (v.specStack.Index(fn.name^) >= 0) THEN
			Fail("recursive specification function is not supported", e.line, e.col); RETURN Dummy()
		END;
		IF (fn.kind^ = "helper") OR fn.recursive THEN v.helpersUsed.Put(fn.name^, NIL) END;
		vals := A.NewList(); bodyEnv := ObvMap.New();
		FOR i := 0 TO fn.params.len - 1 DO
			prm := fn.params.Get(i)(T.Param); arg := e.args.Get(i)(A.Expr);
			val := v.Eval(arg, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ~ValueMatches(prm.type, val) THEN
				Fail("argument of specification function: unexpected type", arg.line, arg.col); RETURN Dummy()
			END;
			vals.Add(val); bodyEnv.Put(prm.name^, val)
		END;
		IF fn.body = NIL THEN RETURN v.EvalDerivedLoop(fn, bodyEnv, vals, e) END;
		IF fn.recursive THEN RETURN v.EvalRecSpec(fn, vals, e) END;
		top := v.specStack.len; v.specStack.Add(fn.name);
		bc := Cx(FALSE); bc.spec := TRUE; bc.allowSpec := TRUE; bc.consts := v.m.constants;
		res := v.Eval(fn.body, bodyEnv, asm, bc);
		v.specStack.Set(top, New(""));	(* pop своей записи (не последней: вложенные вызовы тоже добавляют записи) *)
		IF ~Ok() THEN RETURN Dummy() END;
		IF ~ValueMatches(fn.ret, res) THEN Fail("specification function returned an unexpected type", e.line, e.col); RETURN Dummy() END;
		IF v.namedOn THEN v.RecordNamed(fn, vals, res) END;
		RETURN res
	END EvalSpecFunction;

	PROCEDURE (v: Verifier) EvalStrCopy (e: A.UnOp; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* CP s$ (ADR 0012 п. 52): строка s до 0X — массив CHAR длины strlen(s) + 1 с первыми элементами s; s: POINTER TO
		ARRAY — s^ с проверкой NIL. Обязательство «0X в пределах LEN(s)» (иначе BlackBox трапит), strlen — свежее n:
		s[n] = 0X, s[0..n-1] # 0X. Копия r := s$ — присваивание открытого массива: n + 1 <= LEN(r), хвост r прежний. *)
		VAR val: Value; arr: ArrVal; n, k, j, goal, facts: Str; b: Builder;
	BEGIN
		val := v.Eval(e.operand, env, asm, c);
		IF ~Ok() THEN RETURN Dummy() END;
		IF (val IS Scalar) & (val.type IS T.Pointer) & (val.type(T.Pointer).arr # NIL) THEN
			IF c.emit THEN v.NilCheck(val(Scalar).term, e.line, e.col, asm, TRUE) END;
			val := v.ArrayOf(env, val.type(T.Pointer), val(Scalar).term, asm);
			IF ~Ok() THEN RETURN Dummy() END
		END;
		IF ~(val IS ArrVal) OR (val(ArrVal).cols # NIL) OR ~T.IsPrimKind(val.type(T.Array).elem, T.char) THEN
			Fail("'$' needs an array of CHAR", e.line, e.col); RETURN Dummy()
		END;
		arr := val(ArrVal);
		k := v.FreshQ();
		b := ObvStr.NewBuilder(); b.Add("(exists (("); b.AddStr(k); b.Add(" Int)) (and (<= 0 "); b.AddStr(k); b.Add(") (< ");
		b.AddStr(k); b.Char(" "); b.AddStr(arr.length); b.Add(") (= (select "); b.AddStr(arr.term); b.Char(" "); b.AddStr(k);
		b.Add(") 0)))"); goal := b.Done();
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_strlen"); n := v.b.Declare(b.Done()^, "Int");
		j := v.FreshQ();
		b := ObvStr.NewBuilder(); b.Add("(and (<= 0 "); b.AddStr(n); b.Add(") (< "); b.AddStr(n); b.Char(" "); b.AddStr(arr.length);
		b.Add(") (= (select "); b.AddStr(arr.term); b.Char(" "); b.AddStr(n); b.Add(") 0) (forall (("); b.AddStr(j);
		b.Add(" Int)) (=> (and (<= 0 "); b.AddStr(j); b.Add(") (< "); b.AddStr(j); b.Char(" "); b.AddStr(n); b.Add(")) (not (= (select ");
		b.AddStr(arr.term); b.Char(" "); b.AddStr(j); b.Add(") 0)))))"); facts := b.Done();
		IF c.emit & ~(v.safety & v.assumeTerm) THEN v.AddObligation(e.line, e.col, asm, goal, New("string is 0X-terminated")) END;
		IF c.emit THEN asm.Add(goal); asm.Add(facts)	(* после проверки (или --assume-terminated-strings) *)
		ELSE asm.Add(S.App("=>", goal, facts))	(* без проверки: свойства n — только для строки с 0X *)
		END;
		RETURN NewArr(arr.term, Cat("(+ ", n^, " 1)", "", ""), T.NewArray(TRUE, 0, arr.type(T.Array).elem))
	END EvalStrCopy;

	PROCEDURE (v: Verifier) FreshQ (): Str, NEW;
		VAR b: Builder; n: Str;
	BEGIN
		LOOP
			INC(v.qCounter); b := ObvStr.NewBuilder(); b.Add("q_"); b.Int(v.qCounter); n := b.Done();
			IF ~v.b.decls.Has(n^) THEN S.NoteQuantLine(v.root.name^, n^, 0); RETURN n END
		END
	END FreshQ;

	PROCEDURE (v: Verifier) EvalQuant (e: A.QuantExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
		VAR q, asm2, local, toks: Names; env2, old2, qs: Map; i, j, nd: INTEGER; val: Value; dom, body, term: Str; c2: Ctx; b: Builder;
			bound: BOOLEAN;
	BEGIN
		IF e.vars.len = 0 THEN Fail("quantifier bound variables must be distinct and non-empty", e.line, e.col); RETURN Dummy() END;
		FOR i := 0 TO e.vars.len - 1 DO
			FOR j := i + 1 TO e.vars.len - 1 DO
				IF e.vars.Get(i)^ = e.vars.Get(j)^ THEN Fail("quantifier bound variables must be distinct", e.line, e.col); RETURN Dummy() END
			END
		END;
		q := A.NewNames(); FOR i := 0 TO e.vars.len - 1 DO q.Add(v.FreshQ()); S.NoteQuantLine(v.root.name^, q.Get(i)^, e.line) END;
		env2 := ObvScopes.CopyMap(env); old2 := NIL; IF c.old # NIL THEN old2 := ObvScopes.CopyMap(c.old) END;
		FOR i := 0 TO e.vars.len - 1 DO
			IF v.m.specFunctions.Has(e.vars.Get(i)^) THEN Fail("quantifier variable collides with a specification function", e.line, e.col); RETURN Dummy() END;
			val := NewScalar(q.Get(i), T.intT);
			env2.Put(e.vars.Get(i)^, val); IF old2 # NIL THEN old2.Put(e.vars.Get(i)^, val) END
		END;
		c2 := CopyCx(c); c2.emit := FALSE; c2.old := old2;
		(* факты, порождённые вычислением домена и тела (диапазоны прочитанных значений, рамки кучи), с переменной
			квантора — под квантор (посылкой), остальные — в допущения: связанная q_N не выходит наружу *)
		asm2 := CopyNames(asm); nd := v.b.decls.Count();
		dom := RequireBool(v.Eval(e.domain, env2, asm2, c2), e.domain);
		body := RequireBool(v.Eval(e.body, env2, asm2, c2), e.body);
		local := A.NewNames(); qs := ObvMap.New(); FOR i := 0 TO q.len - 1 DO qs.Put(q.Get(i)^, NIL) END;
		FOR i := asm.len TO asm2.len - 1 DO
			toks := A.NewNames(); Tokens(asm2.Get(i), toks); bound := FALSE;
			FOR j := 0 TO toks.len - 1 DO IF qs.Has(toks.Get(j)^) THEN bound := TRUE END END;
			IF bound THEN local.Add(asm2.Get(i)) ELSE asm.Add(asm2.Get(i)) END
		END;
		IF (local.len > 0) & (v.b.decls.Count() # nd) THEN
			(* свежая константа, определённая через q_N (Shorten, ASH), снаружи квантора смысла не имеет *)
			Fail("quantifier body needs an auxiliary definition over the bound variable (not supported)", e.line, e.col); RETURN Dummy()
		END;
		FOR i := local.len - 1 TO 0 BY -1 DO dom := S.App("and", local.Get(i), dom) END;
		IF e.kind^ = "forall" THEN term := S.App("=>", dom, body) ELSE term := S.App("and", dom, body) END;
		FOR i := q.len - 1 TO 0 BY -1 DO
			b := ObvStr.NewBuilder(); b.Char("("); b.AddStr(e.kind); b.Add(" (("); b.AddStr(q.Get(i)); b.Add(" Int)) ");
			b.AddStr(term); b.Char(")"); term := b.Done()
		END;
		RETURN NewScalar(term, T.boolT)
	END EvalQuant;

	PROCEDURE (v: Verifier) SetElement (val: Value; e: A.Expr; asm: Names; emit: BOOLEAN): Str, NEW;
	(* set_element: обязательство «set element range» *)
		VAR term: Str; x: LONGINT;
	BEGIN
		term := RequireInt(val, e);
		IF ~Ok() THEN RETURN term END;
		IF emit & (~S.LiteralInt(term, x) OR (x < 0) OR (x >= T.setBits)) THEN
			v.AddObligation(e.line, e.col, asm, Cat("(and (<= 0 ", term^, ") (< ", term^, " 32))"), New("set element range"))
		END;
		RETURN term
	END SetElement;

	PROCEDURE (v: Verifier) EvalSetLit (e: A.SetLit; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* eval_set_literal *)
		VAR bits: ARRAY 32 OF BOOLEAN; parts: Names; i, k: INTEGER; el: A.SetElem; a, b, term, part: Str; la, lb, mask: LONGINT;
			x: Builder;
	BEGIN
		FOR i := 0 TO 31 DO bits[i] := FALSE END;
		parts := A.NewNames();
		FOR i := 0 TO e.elements.len - 1 DO
			el := e.elements.Get(i)(A.SetElem);
			a := v.SetElement(v.Eval(el.first, env, asm, c), el.first, asm, c.emit);
			IF ~Ok() THEN RETURN Dummy() END;
			IF el.last = NIL THEN
				IF S.LiteralInt(a, la) & (la >= 0) & (la < 32) THEN bits[SHORT(la)] := TRUE
				ELSE parts.Add(Cat("(bvshl (_ bv1 32) ", BvOf(a)^, ")", "", ""))
				END
			ELSE
				b := v.SetElement(v.Eval(el.last, env, asm, c), el.last, asm, c.emit);
				IF ~Ok() THEN RETURN Dummy() END;
				IF S.LiteralInt(a, la) & S.LiteralInt(b, lb) & (la >= 0) & (la < 32) & (lb >= 0) & (lb < 32) THEN
					FOR k := SHORT(la) TO SHORT(lb) DO bits[k] := TRUE END
				ELSE
					x := ObvStr.NewBuilder(); x.Add("(bvand (bvshl (_ bv4294967295 32) "); x.AddStr(BvOf(a));
					x.Add(") (bvlshr (_ bv4294967295 32) "); x.AddStr(BvOf(Cat("(- 31 ", b^, ")", "", ""))); x.Add("))");
					parts.Add(x.Done())
				END
			END
		END;
		mask := 0; FOR k := 31 TO 0 BY -1 DO mask := mask * 2; IF bits[k] THEN INC(mask) END END;
		x := ObvStr.NewBuilder(); x.Add("(_ bv"); x.Int(mask); x.Add(" 32)"); term := x.Done();
		FOR i := 0 TO parts.len - 1 DO
			part := parts.Get(i);
			IF term^ # "(_ bv0 32)" THEN term := Cat("(bvor ", term^, " ", part^, ")") ELSE term := part END
		END;
		RETURN NewScalar(term, T.setT)
	END EvalSetLit;

	PROCEDURE (v: Verifier) SafetyArith (e: A.BinOp; op, a, b: Str; asm: Names; emit: BOOLEAN; rt: T.Type): Value, NEW;
	(** safety_arith: 32-битная арифметика OBNC; DIV/MOD — ловушка при 0 и MIN DIV -1, отрицательный делитель абстрагирован.
		rt = T.longT (--dialect cp): 64-битный LONGINT *)
		VAR al, bl, x, lo, hi: LONGINT; aok, bok: BOOLEAN; term, smtOp, other, sel: Str; s: Builder;
	BEGIN
		IF rt = T.longT THEN lo := MIN(LONGINT); hi := MAX(LONGINT) ELSE rt := T.intT; lo := intMin; hi := intMax END;
		aok := S.LiteralInt(a, al); bok := S.LiteralInt(b, bl);
		IF (op^ = "+") OR (op^ = "-") OR (op^ = "*") THEN
			term := S.App(op^, a, b);
			IF aok & bok & ((rt # T.longT) OR (al > -80000000L) & (al < 80000000L) & (bl > -80000000L) & (bl < 80000000L)) THEN
				IF op^ = "+" THEN x := al + bl ELSIF op^ = "-" THEN x := al - bl ELSE x := al * bl END;
				IF (x >= lo) & (x <= hi) THEN RETURN NewScalar(S.Int(x), rt) END
			END;
			IF emit THEN v.AddOverflowT(term, rt, e.line, e.col, asm) END;
			RETURN NewScalar(term, rt)
		END;
		IF op^ = "DIV" THEN smtOp := New("div") ELSE smtOp := New("mod") END;
		IF bok & (bl > 0) THEN RETURN NewScalar(S.App(smtOp^, a, b), rt) END;
		IF emit THEN
			IF ~bok OR (bl = 0) THEN v.AddObligation(e.line, e.col, asm, Cat("(not (= ", b^, " 0))", "", ""), New("division by zero")) END;
			IF op^ = "DIV" THEN
				s := ObvStr.NewBuilder(); s.Add("(not (and (= "); s.AddStr(a); s.Char(" "); s.AddStr(S.Int(lo)); s.Add(") (= ");
				s.AddStr(b); s.Add(" (- 1))))");
				v.AddObligation(e.line, e.col, asm, s.Done(), New("integer overflow"))
			END
		END;
		other := v.b.Declare(Cat(v.p.name^, "_", smtOp^, "_negdiv", "")^, "Int"); v.AddScalarFact(other, T.intT);
		s := ObvStr.NewBuilder(); s.AddStr(op); s.Add(" with a negative divisor at line "); s.Int(e.line);
		sel := v.b.NewAbstraction(s.Done()^);
		asm.Add(Cat("(or (> ", b^, " 0) ", sel^, ")"));
		s := ObvStr.NewBuilder(); s.Add("(ite (> "); s.AddStr(b); s.Add(" 0) ("); s.AddStr(smtOp); s.Char(" "); s.AddStr(a); s.Char(" ");
		s.AddStr(b); s.Add(") "); s.AddStr(other); s.Char(")");
		RETURN NewScalar(s.Done(), rt)
	END SafetyArith;

	PROCEDURE (v: Verifier) EvalBinop (e: A.BinOp; l, r: Value; asm: Names; emit: BOOLEAN): Value, NEW;
		VAR op: Str; lk, rk: INTEGER; a, b, term: Str; x: LONGINT; eq: Str; s: Builder;
	BEGIN
		IF ~Ok() THEN RETURN Dummy() END;
		op := e.op; lk := Kind(l); rk := Kind(r);
		IF (lk = T.set) & (rk = T.set) & ((op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "/")) THEN
			a := l(Scalar).term; b := r(Scalar).term;
			IF op^ = "+" THEN term := Cat("(bvor ", a^, " ", b^, ")")
			ELSIF op^ = "-" THEN term := Cat("(bvand ", a^, " (bvnot ", b^, "))")
			ELSIF op^ = "*" THEN term := Cat("(bvand ", a^, " ", b^, ")")
			ELSE term := Cat("(bvxor ", a^, " ", b^, ")")
			END;
			RETURN NewScalar(term, T.setT)
		END;
		IF (lk = T.real) & (rk = T.real)
			OR cpDialect & ((lk = T.real) & (rk = T.int) OR (lk = T.int) & (rk = T.real) OR (lk = T.int) & (rk = T.int) & (op^ = "/")) THEN
			(* CP: целый операнд REAL-выражения приводится к REAL; i / j целых — REAL *)
			IF (op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "/") THEN RETURN v.OpaqueReal() END;
			IF (op^ = "=") OR (op^ = "#") OR (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") THEN RETURN v.OpaqueBool() END
		END;
		IF op^ = "IN" THEN
			IF rk # T.set THEN Fail("right operand of IN must be a SET", e.line, e.col); RETURN Dummy() END;
			a := v.SetElement(l, e.left, asm, emit);
			IF ~Ok() THEN RETURN Dummy() END;
			RETURN NewScalar(Cat("(= ((_ extract 0 0) (bvlshr ", r(Scalar).term^, " ", BvOf(a)^, ")) #b1)"), T.boolT)
		END;
		IF op^ = "/" THEN Fail("'/' is defined for REAL and SET only", e.line, e.col); RETURN Dummy() END;
		IF (op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "DIV") OR (op^ = "MOD") THEN
			a := RequireInt(l, e.left); b := RequireInt(r, e.right);
			IF ~Ok() THEN RETURN Dummy() END;
			IF v.safety & ~((v.objinv # NIL) & v.objinv.packed) THEN RETURN v.SafetyArith(e, op, a, b, asm, emit, ArithType(l, r)) END;
			(* packed object invariant (TASK.md 16) и в --safety — математическая арифметика: квантор без вспомогательных констант *)
			IF (op^ = "DIV") OR (op^ = "MOD") THEN
				IF emit & (~S.LiteralInt(b, x) OR (x <= 0)) THEN
					v.AddObligation(e.line, e.col, asm, Cat("(> ", b^, " 0)", "", ""), New("positive divisor"))
				END;
				IF op^ = "DIV" THEN RETURN NewScalar(S.App("div", a, b), ArithType(l, r)) END;
				RETURN NewScalar(S.App("mod", a, b), ArithType(l, r))
			END;
			term := S.App(op^, a, b);
			IF v.overflow & emit THEN v.AddOverflowT(term, ArithType(l, r), e.line, e.col, asm) END;
			RETURN NewScalar(term, ArithType(l, r))
		ELSIF (op^ = "&") OR (op^ = "|") OR (op^ = "OR") THEN
			a := RequireBool(l, e.left); b := RequireBool(r, e.right);
			IF op^ = "&" THEN RETURN NewScalar(S.And2(a, b), T.boolT) END;
			RETURN NewScalar(S.Or2(a, b), T.boolT)
		ELSIF op^ = "->" THEN
			a := RequireBool(l, e.left); b := RequireBool(r, e.right);
			RETURN NewScalar(S.Or2(S.Not(a), b), T.boolT)
		ELSIF (op^ = "=") OR (op^ = "#") THEN
			IF cpDialect & (l IS ArrVal) & (r IS ArrVal) & (l(ArrVal).cols = NIL) & (r(ArrVal).cols = NIL)
				& T.IsPrimKind(l.type(T.Array).elem, T.char) & T.IsPrimKind(r.type(T.Array).elem, T.char) THEN
				eq := v.StrEquality(l(ArrVal), r(ArrVal))	(* s = t в коде CP — сравнение строк, не массивов *)
			ELSE eq := v.ValueEquality(l, r, e)
			END;
			IF op^ = "#" THEN eq := S.Not(eq) END;
			RETURN NewScalar(eq, T.boolT)
		ELSIF (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") THEN
			IF (lk = T.char) & (rk = T.char) THEN RETURN NewScalar(S.App(op^, l(Scalar).term, r(Scalar).term), T.boolT) END;
			a := RequireInt(l, e.left); b := RequireInt(r, e.right);
			RETURN NewScalar(S.App(op^, a, b), T.boolT)
		END;
		s := ObvStr.NewBuilder(); s.Add("unsupported operator "); s.AddStr(op);
		T.FailB(s, e.line, e.col);
		RETURN Dummy()
	END EvalBinop;

	PROCEDURE^ CollectRecordTypes (m: Sm.ModuleInfo): A.List;

	PROCEDURE (v: Verifier) LookupType (IN name: ARRAY OF CHAR): T.Type, NEW;
		VAR x: ANYPTR;
	BEGIN
		x := v.p.types.Get(name); IF x = NIL THEN x := v.m.types.Get(name) END;
		IF x = NIL THEN RETURN NIL END;
		RETURN x(T.Type)
	END LookupType;

	PROCEDURE (v: Verifier) RecordDynType (val: Value; target: T.Type; line, col: INTEGER): T.Record, NEW;
	(* record_dynamic_type *)
		VAR known: A.List; b: Builder;
	BEGIN
		IF ~(val IS RecVal) OR (target = NIL) OR ~(target IS T.Record) THEN
			Fail("a record type test needs a record variable and a record type", line, col); RETURN NIL
		END;
		IF val(RecVal).inexact THEN
			Fail("type tests and guards on a dereferenced record (p^ passed as a VAR parameter) are not supported", line, col);
			RETURN NIL
		END;
		known := CollectRecordTypes(v.m);
		IF ~Contains(known, target) OR ~Contains(known, val.type) THEN
			b := ObvStr.NewBuilder(); b.Add("record type test with "); b.AddStr(target(T.Record).name);
			b.Add(": type not in this module's closed world"); T.FailB(b, line, col); RETURN NIL
		END;
		RETURN val.type(T.Record)
	END RecordDynType;

	PROCEDURE (v: Verifier) IsGuardCall (e: A.CallExpr; env: Map): BOOLEAN, NEW;
		VAR root: A.Ident; arg: A.Expr;
	BEGIN
		IF e.args.len # 1 THEN RETURN FALSE END;
		root := Sm.RootIdent(e.callee);
		IF root = NIL THEN RETURN FALSE END;
		IF (e.callee IS A.Ident) & v.m.procs.Has(e.callee(A.Ident).name^) THEN RETURN FALSE END;
		IF ~env.Has(root.name^) THEN RETURN FALSE END;
		arg := e.args.Get(0)(A.Expr);
		RETURN (arg IS A.Ident) & v.p.types.Has(arg(A.Ident).name^) & ~env.Has(arg(A.Ident).name^)
	END IsGuardCall;

	PROCEDURE (v: Verifier) EvalTypeGuard (base: A.Expr; IN tname: ARRAY OF CHAR; line, col: INTEGER; env: Map;
		asm: Names; c: Ctx): Value, NEW;
		VAR target: T.Type; val: Value; dyn, st: T.Record; b: Builder;
	BEGIN
		target := v.LookupType(tname);
		IF target = NIL THEN Fail("unknown type in type guard", line, col); RETURN Dummy() END;
		val := v.Eval(base, env, asm, c);
		IF ~Ok() THEN RETURN Dummy() END;
		IF (val IS RecVal) OR (target IS T.Record) THEN
			dyn := v.RecordDynType(val, target, line, col);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ~dyn.Extends(target(T.Record)) THEN
				IF c.emit THEN v.AddObligation(line, col, asm, New("false"), New("type guard")) END;
				b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_guard");
				RETURN v.Fresh(target, b.Done()^, NIL, NIL)
			END;
			RETURN val
		END;
		IF ~((val IS Scalar) & (val.type IS T.Pointer) & (target IS T.Pointer)) THEN
			Fail("type guard needs a pointer variable and a pointer type", line, col); RETURN Dummy()
		END;
		IF target(T.Pointer).target = NIL THEN Fail("type guard with an unresolved pointer type", line, col); RETURN Dummy() END;
		st := val.type(T.Pointer).target;
		IF c.emit & ~((st # NIL) & st.Extends(target(T.Pointer).target)) THEN
			v.AddObligation(line, col, asm, v.TypeTestTerm(val(Scalar).term, target(T.Pointer).target, env), New("type guard"))
		ELSIF c.emit THEN	(* статически верная охрана: p(T) при p = NIL — всё равно RunTimeError (Kutter O5.M.6) *)
			v.AddObligation(line, col, asm, Cat("(not (= ", val(Scalar).term^, " 0))", "", ""), New("type guard"))
		END;
		RETURN NewScalar(val(Scalar).term, target)
	END EvalTypeGuard;

	(* --- SYSTEM (exec_system_statement, eval_system_expr) --------------------- *)

	PROCEDURE (v: Verifier) Memory (env: Map; line, col: INTEGER): MemVal, NEW;
		VAR x: ANYPTR;
	BEGIN
		x := env.Get(memoryVar);
		IF (x = NIL) OR ~(x IS MemVal) THEN
			Fail("SYSTEM memory is not available in this verification context", line, col); RETURN NIL
		END;
		RETURN x(MemVal)
	END Memory;

	PROCEDURE NewMem (term: Str): MemVal;
		VAR mv: MemVal;
	BEGIN
		NEW(mv); mv.term := term; RETURN mv
	END NewMem;

	PROCEDURE (v: Verifier) SystemAvailable (line, col: INTEGER): BOOLEAN, NEW;
	BEGIN
		IF v.m.imports.Index("SYSTEM") < 0 THEN Fail("SYSTEM is not imported in this module", line, col); RETURN FALSE END;
		RETURN TRUE
	END SystemAvailable;

	PROCEDURE (v: Verifier) ResolveTypeName (name: Str; line, col: INTEGER): T.Type, NEW;
		VAR t: T.Type;
	BEGIN
		IF cpDialect & (name^ = "LONGINT") THEN RETURN T.longT
		ELSIF cpDialect & (name^ = "SHORTINT") THEN RETURN T.shortT
		ELSIF cpDialect & (name^ = "BYTE") THEN RETURN T.byteT
		ELSIF cpDialect & (name^ = "SHORTCHAR") THEN RETURN T.charT
		ELSIF name^ = "INTEGER" THEN RETURN T.intT
		ELSIF name^ = "BOOLEAN" THEN RETURN T.boolT
		ELSIF (name^ = "ADDRESS") OR (name^ = "BYTE") OR (name^ = "LONGINT") THEN RETURN T.intT
		ELSIF (name^ = "REAL") OR (name^ = "LONGREAL") THEN RETURN T.realT
		ELSIF name^ = "SET" THEN RETURN T.setT
		ELSIF name^ = "CHAR" THEN RETURN T.charT
		END;
		t := v.LookupType(name^);
		IF t = NIL THEN Fail(Cat("unknown type '", name^, "'", "", "")^, line, col) END;
		RETURN t
	END ResolveTypeName;

	PROCEDURE TypeSize (t: T.Type; line, col: INTEGER): LONGINT;
		VAR fl: A.List; i: INTEGER; n: LONGINT;
	BEGIN
		IF t IS T.Prim THEN RETURN 1
		ELSIF t IS T.Array THEN
			IF t(T.Array).open THEN Fail("SYSTEM.SIZE of an open array is not a constant", line, col); RETURN 0 END;
			IF t(T.Array).length < 0 THEN Fail("SYSTEM.SIZE: array length depends on SIZE of a record", line, col); RETURN 0 END;
			RETURN t(T.Array).length * TypeSize(t(T.Array).elem, line, col)
		ELSIF t IS T.Record THEN
			fl := Fields(t(T.Record)); n := 0;
			FOR i := 0 TO fl.len - 1 DO INC(n, TypeSize(fl.Get(i)(T.Field).type, line, col)) END;
			RETURN n
		END;
		Fail("unsupported type in SYSTEM.SIZE", line, col); RETURN 0
	END TypeSize;

	PROCEDURE (v: Verifier) AddressKey (e: A.Expr; env: Map; line, col: INTEGER): Str, NEW;
		VAR k: Str;
	BEGIN
		IF e IS A.Ident THEN
			IF ~env.Has(e(A.Ident).name^) THEN
				Fail(Cat("SYSTEM.ADR: '", e(A.Ident).name^, "' is not a variable", "", "")^, line, col); RETURN New("")
			END;
			RETURN e(A.Ident).name
		ELSIF e IS A.Field THEN
			k := v.AddressKey(e(A.Field).base, env, line, col);
			RETURN Cat(k^, ".", e(A.Field).name^, "", "")
		END;
		Fail("SYSTEM.ADR supports only a variable or record-field designator", line, col); RETURN New("")
	END AddressKey;

	PROCEDURE (v: Verifier) ConvertSystemValue (target: T.Type; val: Value; line, col: INTEGER): Value, NEW;
		VAR t: T.Type; b: Builder; name: Str;
	BEGIN
		IF val IS Scalar THEN t := val.type ELSE t := NIL END;
		IF T.IsPrimKind(target, T.real) THEN
			IF (Kind(val) = T.real) OR (Kind(val) = T.int) OR (Kind(val) = T.set) THEN RETURN v.OpaqueReal() END;
			Fail("SYSTEM.VAL(REAL, ...) requires a scalar argument", line, col); RETURN Dummy()
		END;
		IF (Kind(val) = T.real) & (T.IsPrimKind(target, T.int) OR T.IsPrimKind(target, T.set)) THEN
			b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_realbits");
			name := v.b.Declare(b.Done()^, Sort(target)^); v.TieReal(name);
			IF T.IsPrimKind(target, T.int) & v.overflow THEN v.AddFact(name, IntRange(name)) END;
			RETURN NewScalar(name, target)
		END;
		IF T.IsPrimKind(target, T.set) THEN
			IF Kind(val) = T.set THEN RETURN val END;
			IF cpDialect & (Kind(val) = T.int) THEN RETURN NewScalar(BvOf(val(Scalar).term), T.setT) END;
			IF (Kind(val) = T.int) OR (Kind(val) = T.char) THEN RETURN NewScalar(Cat("((_ int2bv 32) ", val(Scalar).term^, ")", "", ""), T.setT) END
		END;
		IF T.IsPrimKind(target, T.int) & (Kind(val) = T.set) THEN RETURN NewScalar(SetToInt(val(Scalar).term), T.intT) END;
		IF cpDialect & ((target = T.byteT) OR (target = T.shortT)) & ((Kind(val) = T.int) OR (Kind(val) = T.char)) THEN
			(* SYSTEM.VAL(BYTE, x): младшие биты — намеренное усечение, не находка *)
			IF t = target THEN RETURN val END;
			IF target = T.byteT THEN RETURN NewScalar(Cat("(- (mod (+ ", val(Scalar).term^, " 128) 256) 128)", "", ""), target) END;
			RETURN NewScalar(Cat("(- (mod (+ ", val(Scalar).term^, " 32768) 65536) 32768)", "", ""), target)
		END;
		IF cpDialect & (target = T.intT) & (t = T.longT) THEN RETURN NewScalar(Wrap32(val(Scalar).term), T.intT) END;
		IF target = T.intT THEN
			IF (t = T.intT) OR (t = T.charT) THEN RETURN NewScalar(val(Scalar).term, T.intT)
			ELSIF t = T.boolT THEN RETURN NewScalar(Cat("(ite ", val(Scalar).term^, " 1 0)", "", ""), T.intT)
			END;
			Fail("SYSTEM.VAL(INTEGER, ...) requires an INTEGER or BOOLEAN argument", line, col); RETURN Dummy()
		ELSIF target = T.boolT THEN
			IF t = T.boolT THEN RETURN val
			ELSIF t = T.intT THEN RETURN NewScalar(Cat("(not (= ", val(Scalar).term^, " 0))", "", ""), T.boolT)
			END;
			Fail("SYSTEM.VAL(BOOLEAN, ...) requires a BOOLEAN or INTEGER argument", line, col); RETURN Dummy()
		END;
		IF ValueMatches(target, val) THEN RETURN val END;
		IF cpDialect & (target IS T.Pointer) & (target(T.Pointer).target IS T.Record) & ((Kind(val) = T.int) OR (val.type IS T.Pointer)) THEN
			(* SYSTEM.VAL(P, a), P = POINTER TO RECORD: объект типа P по адресу a (поля — карты кучи P; см. RawStore) *)
			RETURN NewScalar(val(Scalar).term, target)
		END;
		IF cpDialect & (target = T.longT) & (val IS Scalar) & (val.type IS T.Pointer) THEN
			(* SYSTEM.VAL(LONGINT, p): адрес = терм указателя; адрес пользовательского пространства amd64 < 2^47 *)
			IF (v.objinv # NIL) & v.objinv.packed THEN RETURN NewScalar(val(Scalar).term, target) END;	(* квантор инварианта: без констант *)
			name := v.b.Declare("ptraddr", "Int");
			b := ObvStr.NewBuilder(); b.Add("(and (= "); b.AddStr(name); b.Char(" "); b.AddStr(val(Scalar).term);
			b.Add(") (< "); b.AddStr(name); b.Add(" 140737488355328))"); v.AddFact(name, b.Done());
			RETURN NewScalar(name, target)
		END;
		Fail("unsupported SYSTEM.VAL conversion", line, col); RETURN Dummy()
	END ConvertSystemValue;

	PROCEDURE (v: Verifier) Shorten (val: Value; asm: Names): Value, NEW;
	(* --dialect cp: длинный терм скаляра (цепочки SYSTEM.VAL/ROT/LSH удваивают терм) — свежая константа
		с определяющим равенством в asm, иначе рост экспоненциальный (хеши, генераторы) *)
		VAR name, bv: Str; b: Builder;
	BEGIN
		IF ~cpDialect OR ~(val IS Scalar) OR (val(Scalar).term = NIL) OR (ObvStr.Len(val(Scalar).term^) < 400) THEN RETURN val END;
		IF ~((Kind(val) = T.int) OR (Kind(val) = T.set)) THEN RETURN val END;
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_w");
		bv := UnSetToInt(val(Scalar).term);
		IF (Kind(val) = T.int) & (bv # NIL) THEN
			(* ORD(слово): константа — само слово (BitVec 32), без круга int -> bv *)
			name := v.b.Declare(b.Done()^, Sort(T.setT)^);
			asm.Add(Cat("(= ", name^, " ", bv^, ")"));
			RETURN NewScalar(SetToInt(name), val.type)
		END;
		name := v.b.Declare(b.Done()^, Sort(val.type)^);
		asm.Add(Cat("(= ", name^, " ", val(Scalar).term^, ")"));
		RETURN NewScalar(name, val.type)
	END Shorten;

	PROCEDURE (v: Verifier) RotLsh (e: A.CallExpr; name: Str; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* SYSTEM.ROT/LSH над 32-битным словом (ADR 0012): SET — битовый вектор, INTEGER — через int2bv и
		знаковое обратно. ROT(x, n) — поворот влево на n MOD 32; LSH(x, n) — сдвиг влево при n >= 0,
		логический вправо при n < 0; |n| >= 32 даёт 0 (так считает bvshl/bvlshr). *)
		VAR x, n: Value; bx, bn, r: Str; k: LONGINT; b: Builder; isSet: BOOLEAN;
	BEGIN
		IF e.args.len # 2 THEN Fail(Cat("SYSTEM.", name^, " expects two arguments", "", "")^, e.line, e.col); RETURN Dummy() END;
		IF gBitvec THEN Fail(Cat("SYSTEM.", name^, " is not supported in --bitvec mode", "", "")^, e.line, e.col); RETURN Dummy() END;
		x := v.Eval(e.args.Get(0)(A.Expr), env, asm, c); IF ~Ok() THEN RETURN Dummy() END;
		n := v.Eval(e.args.Get(1)(A.Expr), env, asm, c); IF ~Ok() THEN RETURN Dummy() END;
		IF ~(x IS Scalar) OR ~((Kind(x) = T.set) OR (Kind(x) = T.int)) OR (Kind(x) = T.int) & (x.type # T.intT) THEN
			Fail(Cat("SYSTEM.", name^, " expects an INTEGER or SET word", "", "")^, e.line, e.col); RETURN Dummy()
		END;
		IF ~(n IS Scalar) OR (Kind(n) # T.int) THEN Fail(Cat("SYSTEM.", name^, " expects an INTEGER count", "", "")^, e.line, e.col); RETURN Dummy() END;
		isSet := Kind(x) = T.set;
		IF isSet THEN bx := x(Scalar).term ELSE bx := BvOf(x(Scalar).term) END;
		b := ObvStr.NewBuilder();
		IF S.LiteralInt(n(Scalar).term, k) THEN
			IF name^ = "ROT" THEN
				k := k MOD 32;
				IF k = 0 THEN b.AddStr(bx) ELSE b.Add("((_ rotate_left "); b.Int(k); b.Add(") "); b.AddStr(bx); b.Char(")") END
			ELSIF k >= 32 THEN b.Add("(_ bv0 32)")
			ELSIF k >= 0 THEN b.Add("(bvshl "); b.AddStr(bx); b.Add(" (_ bv"); b.Int(k); b.Add(" 32))")
			ELSIF k > -32 THEN b.Add("(bvlshr "); b.AddStr(bx); b.Add(" (_ bv"); b.Int(-k); b.Add(" 32))")
			ELSE b.Add("(_ bv0 32)")
			END
		ELSIF name^ = "ROT" THEN
			bn := Cat("((_ int2bv 32) (mod ", n(Scalar).term^, " 32))", "", "");
			b.Add("(bvor (bvshl "); b.AddStr(bx); b.Char(" "); b.AddStr(bn); b.Add(") (bvlshr "); b.AddStr(bx);
			b.Add(" (bvsub (_ bv32 32) "); b.AddStr(bn); b.Add(")))")
		ELSE
			b.Add("(ite (>= "); b.AddStr(n(Scalar).term); b.Add(" 0) (bvshl "); b.AddStr(bx); b.Add(" ((_ int2bv 32) (ite (> ");
			b.AddStr(n(Scalar).term); b.Add(" 32) 32 "); b.AddStr(n(Scalar).term); b.Add("))) (bvlshr "); b.AddStr(bx);
			b.Add(" ((_ int2bv 32) (ite (< "); b.AddStr(n(Scalar).term); b.Add(" (- 32)) 32 (- "); b.AddStr(n(Scalar).term); b.Add(")))))")
		END;
		r := b.Done();
		IF isSet THEN RETURN v.Shorten(NewScalar(r, T.setT), asm) END;
		RETURN v.Shorten(NewScalar(SetToInt(r), T.intT), asm)
	END RotLsh;

	PROCEDURE (v: Verifier) EvalSystem (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
		VAR name, addr, key: Str; mem: MemVal; t: T.Type; val: Value; c2: Ctx; i: INTEGER;
	BEGIN
		name := e.callee(A.Field).name;
		IF ~v.SystemAvailable(e.line, e.col) THEN RETURN Dummy() END;
		IF name^ = "GET" THEN
			IF e.args.len # 1 THEN Fail("SYSTEM.GET in an expression expects one address argument", e.line, e.col); RETURN Dummy() END;
			addr := RequireInt(v.Eval(e.args.Get(0)(A.Expr), env, asm, c), e.args.Get(0)(A.Expr));
			IF ~Ok() THEN RETURN Dummy() END;
			mem := v.Memory(env, e.line, e.col);
			IF mem = NIL THEN RETURN Dummy() END;
			RETURN NewScalar(Cat("(select ", mem.term^, " ", addr^, ")"), T.intT)
		ELSIF name^ = "SIZE" THEN
			IF (e.args.len # 1) OR ~(e.args.Get(0) IS A.Ident) THEN Fail("SYSTEM.SIZE expects a type name", e.line, e.col); RETURN Dummy() END;
			t := v.ResolveTypeName(e.args.Get(0)(A.Ident).name, e.line, e.col);
			IF ~Ok() THEN RETURN Dummy() END;
			RETURN NewScalar(S.Int(TypeSize(t, e.line, e.col)), T.intT)
		ELSIF name^ = "VAL" THEN
			IF (e.args.len # 2) OR ~(e.args.Get(0) IS A.Ident) THEN
				Fail("SYSTEM.VAL expects a type name and an expression", e.line, e.col); RETURN Dummy()
			END;
			t := v.ResolveTypeName(e.args.Get(0)(A.Ident).name, e.line, e.col);
			IF ~Ok() THEN RETURN Dummy() END;
			val := v.Eval(e.args.Get(1)(A.Expr), env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			RETURN v.Shorten(v.ConvertSystemValue(t, val, e.line, e.col), asm)
		ELSIF name^ = "ADR" THEN
			IF e.args.len # 1 THEN Fail("SYSTEM.ADR expects one argument", e.line, e.col); RETURN Dummy() END;
			IF e.args.Get(0) IS A.Index THEN Fail("SYSTEM.ADR of an array element is not supported in the prototype", e.line, e.col); RETURN Dummy() END;
			key := v.AddressKey(e.args.Get(0)(A.Expr), env, e.line, e.col);
			IF ~Ok() THEN RETURN Dummy() END;
			IF e.args.Get(0) IS A.Field THEN
				c2 := CopyCx(c); c2.emit := FALSE; val := v.Eval(e.args.Get(0)(A.Expr), env, asm, c2);
				IF ~Ok() THEN RETURN Dummy() END
			END;
			i := v.addrKeys.Index(key^);
			IF i < 0 THEN
				addr := v.b.Declare(Cat("addr_", key^, "", "", "")^, "Int");
				v.addrKeys.Add(key); v.addrNames.Add(addr);
				asm.Add(Cat("(>= ", addr^, " 0)", "", ""));
				FOR i := 0 TO v.addrNames.len - 2 DO asm.Add(Cat("(not (= ", addr^, " ", v.addrNames.Get(i)^, "))")) END;
				RETURN NewScalar(addr, T.intT)
			END;
			RETURN NewScalar(v.addrNames.Get(i), T.intT)
		END;
		IF (name^ = "ROT") OR (name^ = "LSH") THEN RETURN v.RotLsh(e, name, env, asm, c) END;
		Fail(Cat("SYSTEM.", name^, " cannot be used in an expression", "", "")^, e.line, e.col); RETURN Dummy()
	END EvalSystem;

	PROCEDURE Offset (base: Str; d: INTEGER): Str;
	BEGIN
		IF d = 0 THEN RETURN base END;
		RETURN Cat("(+ ", base^, " ", S.Int(d)^, ")")
	END Offset;

	PROCEDURE (v: Verifier) ExecSystem (s: A.CallStmt; st: State), NEW;
		VAR name, addr, val, src, dst, len, nm: Str; mem: MemVal; n: LONGINT; i: INTEGER; args: A.List; b: Builder;
	BEGIN
		name := s.callee(A.Field).name; args := s.args;
		IF ~v.SystemAvailable(s.line, s.col) THEN RETURN END;
		IF name^ = "PUT" THEN
			IF args.len # 2 THEN Fail("SYSTEM.PUT expects two arguments", s.line, s.col); RETURN END;
			addr := RequireInt(v.Eval(args.Get(0)(A.Expr), st.env, st.asm, Cx(TRUE)), args.Get(0)(A.Expr)); IF ~Ok() THEN RETURN END;
			val := RequireInt(v.Eval(args.Get(1)(A.Expr), st.env, st.asm, Cx(TRUE)), args.Get(1)(A.Expr)); IF ~Ok() THEN RETURN END;
			mem := v.Memory(st.env, s.line, s.col); IF mem = NIL THEN RETURN END;
			b := ObvStr.NewBuilder(); b.Add("(store "); b.AddStr(mem.term); b.Char(" "); b.AddStr(addr); b.Char(" "); b.AddStr(val); b.Char(")");
			st.env.Put(memoryVar, NewMem(b.Done()))
		ELSIF (name^ = "MOVE") OR (name^ = "COPY") THEN
			IF args.len # 3 THEN Fail("SYSTEM.MOVE expects three arguments", s.line, s.col); RETURN END;
			src := RequireInt(v.Eval(args.Get(0)(A.Expr), st.env, st.asm, Cx(TRUE)), args.Get(0)(A.Expr)); IF ~Ok() THEN RETURN END;
			dst := RequireInt(v.Eval(args.Get(1)(A.Expr), st.env, st.asm, Cx(TRUE)), args.Get(1)(A.Expr)); IF ~Ok() THEN RETURN END;
			len := RequireInt(v.Eval(args.Get(2)(A.Expr), st.env, st.asm, Cx(TRUE)), args.Get(2)(A.Expr)); IF ~Ok() THEN RETURN END;
			IF ~S.LiteralInt(len, n) THEN Fail("SYSTEM.MOVE requires a constant length in the Phase-4 prototype", s.line, s.col); RETURN END;
			IF (n < 0) OR (n > 4096) THEN Fail("SYSTEM.MOVE length must be between 0 and 4096 in the prototype", s.line, s.col); RETURN END;
			mem := v.Memory(st.env, s.line, s.col); IF mem = NIL THEN RETURN END;
			nm := mem.term;
			FOR i := 0 TO SHORT(n) - 1 DO
				b := ObvStr.NewBuilder(); b.Add("(store "); b.AddStr(nm); b.Char(" "); b.AddStr(Offset(dst, i)); b.Add(" (select ");
				b.AddStr(mem.term); b.Char(" "); b.AddStr(Offset(src, i)); b.Add("))"); nm := b.Done()
			END;
			st.env.Put(memoryVar, NewMem(nm))
		ELSIF name^ = "GET" THEN
			IF args.len = 2 THEN
				addr := RequireInt(v.Eval(args.Get(0)(A.Expr), st.env, st.asm, Cx(TRUE)), args.Get(0)(A.Expr)); IF ~Ok() THEN RETURN END;
				mem := v.Memory(st.env, s.line, s.col); IF mem = NIL THEN RETURN END;
				v.Write(st, args.Get(1)(A.Expr), NewScalar(Cat("(select ", mem.term^, " ", addr^, ")"), T.intT), FALSE);
				v.CheckAssignmentInvariants(st, args.Get(1)(A.Expr))
			ELSIF args.len = 1 THEN
				addr := RequireInt(v.Eval(args.Get(0)(A.Expr), st.env, st.asm, Cx(TRUE)), args.Get(0)(A.Expr)); IF ~Ok() THEN RETURN END;
				mem := v.Memory(st.env, s.line, s.col)
			ELSE Fail("SYSTEM.GET expects one or two arguments", s.line, s.col)
			END
		ELSIF (name^ = "SIZE") OR (name^ = "VAL") OR (name^ = "ADR") THEN
			Fail(Cat("SYSTEM.", name^, " must be used in an expression, not as a statement", "", "")^, s.line, s.col)
		ELSE Fail(Cat("unknown SYSTEM procedure '", name^, "'", "", "")^, s.line, s.col)
		END
	END ExecSystem;

	PROCEDURE (v: Verifier) AssumeImportInvariants (name: Str; env: Map; asm: Names), NEW;
	(* чтение импортной переменной M.x: инварианты M, видимые клиенту ((*@ exported invariant *) заглушки, formal-module.md,
		раздел 18), верны в каждой точке, где исполняется код клиента — модуль M проинициализирован до него, а M проверяет
		инвариант перед чужим кодом, который может войти обратно; M.x клиент не пишет (x-) *)
		VAR i, j: INTEGER; ii: Sm.ImportInvariant; ok: BOOLEAN; term: Str;
	BEGIN
		FOR i := 0 TO v.m.importInvariants.len - 1 DO
			ii := v.m.importInvariants.Get(i)(Sm.ImportInvariant);
			IF ii.vars.Index(name^) >= 0 THEN
				ok := TRUE; FOR j := 0 TO ii.vars.len - 1 DO IF ~env.Has(ii.vars.Get(j)^) THEN ok := FALSE END END;
				IF ok THEN
					v.inImpInv := TRUE;
					term := RequireBool(v.Eval(ii.expr, env, asm, SpecCx(NIL, NIL, v.m.constants)), ii.expr);
					v.inImpInv := FALSE;
					IF Ok() & (asm.Index(term^) < 0) THEN asm.Add(term) END
				END
			END
		END
	END AssumeImportInvariants;

	PROCEDURE (v: Verifier) Eval (e: A.Expr; env: Map; asm: Names; c: Ctx): Value, NEW;
		VAR dyn: T.Record; tt: T.Type; x: ANYPTR; cv: C.ConstValue; val, base, idx: Value; name, term, g: Str; f: T.Field; consts: Map;
			pt: T.Pointer; ptp: T.Proc;
			c2: Ctx; sub, extra: Names; start, i: INTEGER; args: A.List; ix: LONGINT; n: LONGINT; s: Builder;
			left, right: Value;
	BEGIN
		IF ~Ok() THEN RETURN Dummy() END;
		IF c.consts = NIL THEN c := CopyCx(c); c.consts := v.p.consts END;
		consts := c.consts;
		WITH e: Frozen DO RETURN e.value
		| e: A.IntLit DO
			IF cpDialect & ((e.value < intMin) OR (e.value > intMax)) THEN RETURN NewScalar(S.Int(e.value), T.longT) END;
			RETURN NewScalar(S.Int(e.value), T.intT)
		| e: A.BoolLit DO RETURN NewScalar(S.Bool(e.value), T.boolT)
		| e: A.CharLit DO RETURN NewScalar(IntStr(e.value), T.charT)
		| e: A.NilLit DO RETURN NewScalar(New("0"), T.nilT)
		| e: A.Deref DO
			IF v.tinv # NIL THEN v.TinvHeap(e.line, e.col); RETURN Dummy() END;
			v.EvalPointerBase(e.base, env, asm, c, term, pt);
			IF ~Ok() THEN RETURN Dummy() END;
			IF pt.arr # NIL THEN RETURN v.ArrayOf(env, pt, term, asm) END;
			RETURN v.HeapLoadRecord(env, pt.target, term, asm, e.line, e.col)
		| e: A.StrLit DO
			IF (ObvStr.Len(e.value^) = 1) & (ORD(e.value[0]) <= T.charMax) THEN RETURN NewScalar(IntStr(ORD(e.value[0])), T.charT) END;
			RETURN v.StringValue(e.value, e.line, e.col)
		| e: A.RealLit DO RETURN v.OpaqueReal()
		| e: A.SetLit DO RETURN v.EvalSetLit(e, env, asm, c)
		| e: A.Ident DO
			name := e.name;
			x := env.Get(name^);
			IF x # NIL THEN
				IF (v.m.importInvariants.len > 0) & ~v.inImpInv & (asm # NIL) THEN v.AssumeImportInvariants(name, env, asm) END;
				IF (x IS ArrVal) & ~v.lemNoNote & (v.m.lemmas # NIL) & (v.m.lemmas.len > 0) & (x(ArrVal).cols = NIL) & ~v.lemArrKeys.Has(x(ArrVal).term^) THEN
					v.lemArrKeys.Put(x(ArrVal).term^, NIL); v.lemArrs.Add(x)
				END;
				RETURN x(Value)
			END;
			x := consts.Get(name^);
			IF x # NIL THEN
				cv := x(C.ConstValue);
				IF cpDialect & (cv.type.kind = T.int) & ((cv.int < intMin) OR (cv.int > intMax)) THEN RETURN NewScalar(S.Int(cv.int), T.longT)
				ELSIF cv.type.kind = T.int THEN RETURN NewScalar(S.Int(cv.int), cv.type)
				ELSIF cv.type.kind = T.char THEN RETURN NewScalar(S.Int(cv.int), cv.type)
				ELSIF cv.type.kind = T.bool THEN RETURN NewScalar(S.Bool(cv.int # 0), cv.type)
				ELSIF cv.type.kind = T.string THEN RETURN v.StringValue(cv.str, e.line, e.col)
				ELSIF cv.type.kind = T.set THEN
					s := ObvStr.NewBuilder(); s.Add("(_ bv"); s.Int(cv.int); s.Add(" 32)"); RETURN NewScalar(s.Done(), cv.type)
				ELSIF cv.type.kind = T.real THEN RETURN v.OpaqueReal()
				END;
				Fail("unsupported constant", e.line, e.col); RETURN Dummy()
			END;
			IF v.m.procs.Has(name^) & ~v.m.specFunctions.Has(name^) THEN RETURN v.ProcValue(name, e.line, e.col) END;
			x := v.m.globals.Get(name^);
			IF (x # NIL) & (x(C.VarInfo).type IS T.Unsupported) THEN Fail("module variable has an unsupported type", e.line, e.col); RETURN Dummy() END;
			Fail("undefined variable", e.line, e.col); RETURN Dummy()
		| e: A.QuantExpr DO RETURN v.EvalQuant(e, env, asm, c)
		| e: A.ResultExpr DO
			IF (c.res = NIL) & env.Has("result") & ~c.inOld THEN RETURN Get(env, "result") END;
			IF c.res = NIL THEN Fail("'result' is only available when checking a function's return", e.line, e.col); RETURN Dummy() END;
			IF c.inOld THEN Fail("'result' cannot appear inside 'old(...)'", e.line, e.col); RETURN Dummy() END;
			RETURN c.res
		| e: A.OldExpr DO
			IF c.old = NIL THEN Fail("'old' is only available in postconditions", e.line, e.col); RETURN Dummy() END;
			c2 := CopyCx(c); c2.emit := FALSE; c2.res := NIL; c2.spec := TRUE; c2.inOld := TRUE;
			RETURN v.Eval(e.inner, c.old, asm, c2)
		| e: A.Field DO
			base := v.Eval(e.base, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF (base IS Scalar) & (base.type IS T.Pointer) THEN
				IF base.type(T.Pointer).target = NIL THEN Fail("field selection on NIL", e.line, e.col); RETURN Dummy() END;
				IF c.emit THEN v.NilCheck(base(Scalar).term, e.base.line, e.base.col, asm, TRUE) END;
				IF v.objinv # NIL THEN v.CheckObjinvField(base.type(T.Pointer).target, e); IF ~Ok() THEN RETURN Dummy() END END;
				IF v.tinv # NIL THEN v.TinvHeap(e.line, e.col); RETURN Dummy() END;
				RETURN v.HeapLoadField(env, base.type(T.Pointer).target, e.name, base(Scalar).term, asm, e.line, e.col)
			END;
			IF ~(base IS RecVal) THEN Fail("field selection on a non-record value", e.line, e.col); RETURN Dummy() END;
			IF v.objinv # NIL THEN v.CheckObjinvField(base.type(T.Record), e); IF ~Ok() THEN RETURN Dummy() END END;
			f := base.type(T.Record).FieldOf(e.name^);
			IF ~T.Ok() THEN RETURN Dummy() END;
			IF f = NIL THEN Fail("record has no such field", e.line, e.col); RETURN Dummy() END;
			RETURN Get(base(RecVal).fields, e.name^)
		| e: A.Index DO
			base := v.Eval(e.base, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ArrayPtr(base) THEN	(* p[i] = p^[i] *)
				IF c.emit THEN v.NilCheck(base(Scalar).term, e.base.line, e.base.col, asm, TRUE) END;
				base := v.ArrayOf(env, base.type(T.Pointer), base(Scalar).term, asm)
			END;
			IF ~(base IS ArrVal) THEN Fail("indexing a non-array value", e.line, e.col); RETURN Dummy() END;
			term := RequireInt(v.Eval(e.index, env, asm, c), e.index);
			IF ~Ok() THEN RETURN Dummy() END;
			IF c.emit THEN v.AddBounds(base(ArrVal), term, e.line, e.col, asm) END;
			RETURN v.Project(base(ArrVal), term, env, asm, c.spec)
		| e: A.CallExpr DO
			IF (e.callee IS A.Field) & (e.callee(A.Field).base IS A.Ident) & (e.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
				RETURN v.EvalSystem(e, env, asm, c)
			END;
			IF ((e.callee IS A.Ident) OR (e.callee IS A.Field) OR (e.callee IS A.Index) OR (e.callee IS A.Deref)
				OR (e.callee IS A.TypeGuard)) & v.IsGuardCall(e, env) THEN
				RETURN v.EvalTypeGuard(e.callee, e.args.Get(0)(A.Ident).name^, e.line, e.col, env, asm, c)
			END;
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "DISJOINT") & ~v.m.procs.Has("DISJOINT") THEN
				RETURN v.EvalDisjoint(e, env, asm, c)
			END;
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "PACKED") & ~v.m.procs.Has("PACKED") THEN
				RETURN v.EvalPacked(e, env, asm, c)
			END;
			IF (e.callee IS A.Ident) & ((e.callee(A.Ident).name^ = "Reach") OR (e.callee(A.Ident).name^ = "ListLen"))
				& ~v.m.procs.Has(e.callee(A.Ident).name^) THEN
				RETURN v.EvalReach(e, env, asm, c)
			END;
			IF ~(e.callee IS A.Ident) THEN
				ptp := NIL; IF ~c.spec THEN ptp := v.CalleeProcType(e.callee, env) END;
				IF (ptp = NIL) & cpDialect & v.safety & ~c.spec & (e.callee IS A.Field) THEN RETURN v.MethodInExpr(e, env, asm, c) END;
				IF ptp = NIL THEN Fail("method calls and imported function calls are not supported in the Phase-1 prototype", e.line, e.col); RETURN Dummy() END;
				RETURN v.IndirectInExpr(e, ptp, env, asm, c)
			END;
			name := e.callee(A.Ident).name;
			IF name^ = "LEN" THEN
				IF e.args.len # 1 THEN Fail("LEN expects exactly one argument", e.line, e.col); RETURN Dummy() END;
				IF (e.args.Get(0) IS A.UnOp) & (e.args.Get(0)(A.UnOp).op^ = "$") THEN	(* LEN(s$) — число знаков до 0X *)
					val := v.EvalStrCopy(e.args.Get(0)(A.UnOp), env, asm, c);
					IF ~Ok() THEN RETURN Dummy() END;
					RETURN NewScalar(Cat("(- ", val(ArrVal).length^, " 1)", "", ""), T.intT)
				END;
				val := v.Eval(e.args.Get(0)(A.Expr), env, asm, c);
				IF ~Ok() THEN RETURN Dummy() END;
				IF ArrayPtr(val) THEN	(* LEN(p) = LEN(p^) *)
					IF c.emit THEN v.NilCheck(val(Scalar).term, e.line, e.col, asm, TRUE) END;
					val := v.ArrayOf(env, val.type(T.Pointer), val(Scalar).term, asm)
				END;
				IF ~(val IS ArrVal) THEN Fail("LEN requires an array argument", e.line, e.col); RETURN Dummy() END;
				RETURN NewScalar(val(ArrVal).length, T.intT)
			END;
			IF cpDialect & ((name^ = "MIN") OR (name^ = "MAX")) & (e.args.len = 1) & (e.args.Get(0) IS A.Ident) THEN
				RETURN v.MinMaxType(e, e.args.Get(0)(A.Ident).name)
			END;
			IF cpDialect & (name^ = "SIZE") & (e.args.len = 1) & (e.args.Get(0) IS A.Ident) THEN
				(* SIZE(T): основной тип — число; запись, массив — свежее значение >= 0 (размер раскладки BlackBox неизвестен) *)
				IF C.SizeOfType(e.args.Get(0)(A.Ident).name, v.p.types, n) THEN RETURN NewScalar(S.Int(n), T.intT) END;
				s := ObvStr.NewBuilder(); s.AddStr(v.p.name); s.Add("_size");
				val := v.Fresh(T.intT, s.Done()^, NIL, NIL);
				asm.Add(Cat("(<= 0 ", val(Scalar).term^, ")", "", ""));
				RETURN val
			END;
			IF C.IsBuiltinFunction(name^, v.m.procs) THEN
				args := A.NewList();
				FOR i := 0 TO e.args.len - 1 DO args.Add(v.Eval(e.args.Get(i)(A.Expr), env, asm, c)) END;
				IF ~Ok() THEN RETURN Dummy() END;
				RETURN v.Builtin(e, args, asm, c.emit)
			END;
			IF (name^ = "ITE") & c.spec & ~v.m.specFunctions.Has(name^) & (e.args.len = 3) THEN RETURN v.EvalIte(e, env, asm, c) END;
			IF ((name^ = "COUNT") OR (name^ = "PERM")) & c.spec & ~v.m.specFunctions.Has(name^) & ~v.m.procs.Has(name^) & (e.args.len = 4) THEN RETURN v.EvalCount(e, env, asm, c) END;
			IF v.m.specFunctions.Has(name^) & (c.allowSpec OR v.m.helperProcs.Has(name^)) THEN
				RETURN v.EvalSpecFunction(e, env, asm, c)
			END;
			ptp := NIL; IF ~c.spec THEN ptp := v.CalleeProcType(e.callee, env) END;
			IF ptp # NIL THEN RETURN v.IndirectInExpr(e, ptp, env, asm, c) END;
			RETURN v.UserCall(e, env, asm, c)
		| e: A.UnOp DO
			IF e.op^ = "$" THEN RETURN v.EvalStrCopy(e, env, asm, c) END;
			val := v.Eval(e.operand, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF (e.op^ = "-") & (Kind(val) = T.set) THEN RETURN NewScalar(Cat("(bvnot ", val(Scalar).term^, ")", "", ""), T.setT) END;
			IF (e.op^ = "-") & (Kind(val) = T.real) THEN RETURN v.OpaqueReal() END;
			IF e.op^ = "-" THEN
				term := Cat("(- ", RequireInt(val, e.operand)^, ")", "", "");
				IF v.overflow & c.emit THEN v.AddOverflowT(term, ArithType(val, NIL), e.line, e.col, asm) END;
				RETURN NewScalar(term, ArithType(val, NIL))
			ELSIF e.op^ = "~" THEN
				RETURN NewScalar(S.Not(RequireBool(val, e.operand)), T.boolT)
			END;
			Fail("unsupported unary operator", e.line, e.col); RETURN Dummy()
		| e: A.BinOp DO
			IF e.op^ = "IS" THEN
				left := v.Eval(e.left, env, asm, c);
				IF ~Ok() THEN RETURN Dummy() END;
				IF ~(e.right IS A.Ident) THEN Fail("IS needs a type name", e.line, e.col); RETURN Dummy() END;
				IF (e.right IS A.TypeRef) & (e.right(A.TypeRef).type # NIL) THEN	(* контракт заглушки: тип её модуля *)
					tt := e.right(A.TypeRef).type(T.Type)
				ELSE tt := v.LookupType(e.right(A.Ident).name^)
				END;
				IF (left IS RecVal) OR ((tt # NIL) & (tt IS T.Record)) THEN
					dyn := v.RecordDynType(left, tt, e.line, e.col);
					IF ~Ok() THEN RETURN Dummy() END;
					RETURN NewScalar(S.Bool(dyn.Extends(tt(T.Record))), T.boolT)
				END;
				IF ~((left IS Scalar) & (left.type IS T.Pointer) & (tt # NIL) & (tt IS T.Pointer) & (tt(T.Pointer).target # NIL)) THEN
					Fail("IS needs a pointer and a pointer type", e.line, e.col); RETURN Dummy()
				END;
				RETURN NewScalar(v.TypeTestTerm(left(Scalar).term, tt(T.Pointer).target, env), T.boolT)
			END;
			left := v.Eval(e.left, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ((e.op^ = "&") OR (e.op^ = "OR")) & c.emit & ~c.spec THEN
				term := RequireBool(left, e.left);
				IF e.op^ = "&" THEN g := term ELSE g := S.Not(term) END;
				sub := CopyNames(asm); sub.Add(g); start := sub.len;
				right := v.Eval(e.right, env, sub, c);
				IF sub.len > start THEN
					extra := A.NewNames(); FOR i := start TO sub.len - 1 DO extra.Add(sub.Get(i)) END;
					asm.Add(S.App("=>", g, S.And(extra)))
				END;
				RETURN v.EvalBinop(e, left, right, asm, c.emit)
			END;
			right := v.Eval(e.right, env, asm, c);
			RETURN v.EvalBinop(e, left, right, asm, c.emit)
		| e: A.TypeGuard DO
			RETURN v.EvalTypeGuard(e.base, e.typeName^, e.line, e.col, env, asm, c)
		ELSE
			Unsup("expression", e.line); RETURN Dummy()
		END
	END Eval;

	(* --- инварианты типов, модуля, глобальные ---------------------------- *)

	PROCEDURE (v: Verifier) InvariantFor (t: T.Type): Sm.InvariantInfo, NEW;
		VAR r: T.Record; i: INTEGER; info: Sm.InvariantInfo;
	BEGIN
		IF (t = NIL) OR ~(t IS T.Record) OR v.safety THEN RETURN NIL END;	(* --safety: не проверки времени выполнения *)
		r := t(T.Record);
		WHILE r # NIL DO
			FOR i := 0 TO v.m.typeInvariants.len - 1 DO
				info := v.m.typeInvariants.Get(i)(Sm.InvariantInfo);
				IF info.record = r THEN RETURN info END
			END;
			r := r.base
		END;
		RETURN NIL
	END InvariantFor;

	PROCEDURE (v: Verifier) Nodes (val: Value; seen, out: A.List), NEW;
		VAR fl: A.List; i: INTEGER;
	BEGIN
		IF (val # NIL) & (val IS RecVal) THEN
			IF Contains(seen, val) THEN RETURN END;
			seen.Add(val);
			IF v.InvariantFor(val.type) # NIL THEN out.Add(val) END;
			fl := Fields(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO v.Nodes(Get(val(RecVal).fields, fl.Get(i)(T.Field).name^), seen, out) END
		END
	END Nodes;

	PROCEDURE (v: Verifier) InvariantNodes (val: Value): A.List, NEW;
		VAR out: A.List;
	BEGIN
		out := A.NewList(); v.Nodes(val, A.NewList(), out);
		RETURN out
	END InvariantNodes;

	PROCEDURE (v: Verifier) EvaluateInvariant (info: Sm.InvariantInfo; node: Value; env: Map; asm: Names): Names, NEW;
	(* 13.5: инвариант читает только свою запись (ObvSema отвергает глобальные и p^; здесь — неявное p.f) *)
		VAR ienv: Map; i: INTEGER; out: Names; pred: A.Expr; saved: Sm.InvariantInfo;
	BEGIN
		ienv := ObvMap.New();
		ienv.Put(info.paramName^, node);
		out := A.NewNames(); saved := v.tinv; v.tinv := info;
		FOR i := 0 TO info.predicates.len - 1 DO
			pred := info.predicates.Get(i)(A.Expr);
			out.Add(RequireBool(v.Eval(pred, ienv, asm, SpecCx(NIL, NIL, info.proc.consts)), pred))
		END;
		v.tinv := saved;
		RETURN out
	END EvaluateInvariant;

	PROCEDURE (v: Verifier) AssertNodesWhy (nodes: A.List; env: Map; asm: Names; line, col: INTEGER;
		assume: BOOLEAN; IN why: ARRAY OF CHAR), NEW;
	(* why — хвост метки (" (Formal.Pack(x))"); "" — прежняя метка "type invariant T" *)
		VAR all, terms: Names; i, j: INTEGER; info: Sm.InvariantInfo; node: Value;
	BEGIN
		all := A.NewNames();
		FOR i := 0 TO nodes.len - 1 DO
			node := nodes.Get(i)(Value); info := v.InvariantFor(node.type);
			IF info # NIL THEN
				terms := v.EvaluateInvariant(info, node, env, asm);
				FOR j := 0 TO terms.len - 1 DO
					v.AddObligation(line, col, asm, terms.Get(j), Cat("type invariant ", info.record.name^, why, "", ""))
				END;
				AddAll(all, terms)
			END
		END;
		IF assume THEN AddAll(asm, all) END
	END AssertNodesWhy;

	PROCEDURE (v: Verifier) AssertInvariantsOfNodes (nodes: A.List; env: Map; asm: Names; line, col: INTEGER;
		assume: BOOLEAN), NEW;
	BEGIN
		v.AssertNodesWhy(nodes, env, asm, line, col, assume, "")
	END AssertInvariantsOfNodes;

	PROCEDURE (v: Verifier) AssertInvariantsOfValue (val: Value; env: Map; asm: Names; line, col: INTEGER;
		assume: BOOLEAN), NEW;
	BEGIN
		v.AssertInvariantsOfNodes(v.InvariantNodes(val), env, asm, line, col, assume)
	END AssertInvariantsOfValue;

	PROCEDURE (v: Verifier) AssumeInvariantsOfValue (val: Value; env: Map; asm: Names), NEW;
		VAR nodes: A.List; i: INTEGER; info: Sm.InvariantInfo; node: Value;
	BEGIN
		nodes := v.InvariantNodes(val);
		FOR i := 0 TO nodes.len - 1 DO
			node := nodes.Get(i)(Value); info := v.InvariantFor(node.type);
			IF info # NIL THEN AddAll(asm, v.EvaluateInvariant(info, node, env, asm)) END
		END
	END AssumeInvariantsOfValue;

	PROCEDURE (v: Verifier) InvTerms (invs: A.List; env: Map; asm: Names): Names, NEW;
		VAR ienv: Map; n: Names; i: INTEGER; x: ANYPTR; out: Names; e: A.Expr;
	BEGIN
		n := v.SharedNames(v.p); ienv := ObvMap.New();
		FOR i := 0 TO n.len - 1 DO x := env.Get(n.Get(i)^); IF x # NIL THEN ienv.Put(n.Get(i)^, x) END END;
		out := A.NewNames();
		FOR i := 0 TO invs.len - 1 DO
			e := invs.Get(i)(A.Expr);
			out.Add(RequireBool(v.Eval(e, ienv, asm, SpecCx(NIL, NIL, v.m.constants)), e))
		END;
		RETURN out
	END InvTerms;

	PROCEDURE (v: Verifier) CheckInvs (invs: A.List; st: State; line, col: INTEGER; IN kind, what: ARRAY OF CHAR), NEW;
		VAR terms: Names; i: INTEGER; b: Builder;
	BEGIN
		IF invs.len = 0 THEN RETURN END;
		terms := v.InvTerms(invs, st.env, st.asm);
		FOR i := 0 TO terms.len - 1 DO
			b := ObvStr.NewBuilder(); b.Add(kind); b.Add(" invariant #"); b.Int(i + 1); b.Add(" ("); b.Add(what); b.Char(")");
			v.AddObligation(line, col, st.asm, terms.Get(i), b.Done())
		END
	END CheckInvs;

	PROCEDURE (v: Verifier) GInvs (): A.List, NEW;
	(* глобальные инварианты для проверки/допущения в текущей процедуре: в теле модуля без Formal.ModuleInvTrusted
		(formal-module.md, раздел 18: тело их не доказывает — ни в конце, ни перед чужим кодом; доверие печатается) *)
		VAR out: A.List; i, j: INTEGER; t: BOOLEAN;
	BEGIN
		IF ~v.p.isModuleBody OR (v.m.trustedInvariants.len = 0) THEN RETURN v.m.globalInvariants END;
		out := A.NewList();
		FOR i := 0 TO v.m.globalInvariants.len - 1 DO
			t := FALSE; FOR j := 0 TO v.m.trustedInvariants.len - 1 DO IF v.m.trustedInvariants.Get(j) = v.m.globalInvariants.Get(i) THEN t := TRUE END END;
			IF ~t THEN out.Add(v.m.globalInvariants.Get(i)) END
		END;
		RETURN out
	END GInvs;

	PROCEDURE^ (v: Verifier) AssertOpenObjs (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;

	PROCEDURE (v: Verifier) CheckGlobalInvariant (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	BEGIN
		IF (what[0] = "c") & (what[1] = "a") THEN v.AssertOpenAtCall(st, line, col, what) END;	(* "call of", "call through" *)
		v.AssertOpenObjs(st, line, col, what);
		v.CheckObjectInvariants(st, line, col, what);
		IF ~v.noGInv THEN v.CheckInvs(v.GInvs(), st, line, col, "global", what) END
	END CheckGlobalInvariant;

	PROCEDURE (v: Verifier) CheckModuleInvariant (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	BEGIN
		v.CheckInvs(v.m.moduleInvariants, st, line, col, "module", what)
	END CheckModuleInvariant;

	PROCEDURE (v: Verifier) AssumeGlobalInvariant (st: State), NEW;
	BEGIN
		IF v.GInvs().len > 0 THEN AddAll(st.asm, v.InvTerms(v.GInvs(), st.env, st.asm)) END;
		v.AssumeObjectInvariants(st)
	END AssumeGlobalInvariant;

	PROCEDURE^ GUseExpr (e: A.Expr; IN g: ARRAY OF CHAR; direct: BOOLEAN; out, calls: A.List);
	PROCEDURE^ GUseStmts (l: A.List; IN g: ARRAY OF CHAR; direct: BOOLEAN; out, calls: A.List);

	PROCEDURE (o: InvOracle) Kind* (name: Str): INTEGER;
		VAR x: ANYPTR; t: T.Type;
	BEGIN
		x := o.m.globals.Get(name^); IF (x = NIL) OR ~(x IS C.VarInfo) THEN RETURN ObvModInv.none END;
		t := x(C.VarInfo).type;
		IF t IS T.Pointer THEN RETURN ObvModInv.ptr
		ELSIF t IS T.Proc THEN RETURN ObvModInv.proc
		ELSIF (t = T.intT) OR (t = T.longT) OR (t = T.shortT) OR (t = T.byteT) THEN RETURN ObvModInv.int
		END;
		RETURN ObvModInv.none
	END Kind;

	PROCEDURE (o: InvOracle) ProcOf (e: A.Expr): C.ProcInfo, NEW;
	(* процедура, которую называет e (имя или L.P), не переменная *)
		VAR x: ANYPTR; b: Builder;
	BEGIN
		IF e IS A.Ident THEN
			IF o.m.globals.Has(e(A.Ident).name^) THEN RETURN NIL END;
			x := o.m.procs.Get(e(A.Ident).name^)
		ELSIF (e IS A.Field) & (e(A.Field).base IS A.Ident) & (o.m.imports.Index(e(A.Field).base(A.Ident).name^) >= 0) THEN
			b := ObvStr.NewBuilder(); b.AddStr(e(A.Field).base(A.Ident).name); b.Char("."); b.AddStr(e(A.Field).name);
			x := o.m.procs.Get(b.Done()^)
		ELSE x := NIL
		END;
		IF (x # NIL) & (x IS C.ProcInfo) & ~x(C.ProcInfo).isModuleBody THEN RETURN x(C.ProcInfo) END;
		RETURN NIL
	END ProcOf;

	PROCEDURE (o: InvOracle) ByRef* (callee: A.Expr; i: INTEGER): BOOLEAN;
		VAR p: C.ProcInfo; prm: T.Param;
	BEGIN
		p := o.ProcOf(callee);
		IF (p = NIL) OR (i >= p.params.len) THEN RETURN TRUE END;
		prm := p.params.Get(i)(T.Param);
		RETURN prm.byVar & ~prm.inMode
	END ByRef;

	PROCEDURE (o: InvOracle) ProcConst* (e: A.Expr): BOOLEAN;
	BEGIN
		RETURN o.ProcOf(e) # NIL
	END ProcConst;

	PROCEDURE (o: InvOracle) ConstInt* (e: A.Expr; OUT val: LONGINT): BOOLEAN;
		VAR x: ANYPTR;
	BEGIN
		val := 0;
		IF e IS A.IntLit THEN val := e(A.IntLit).value; RETURN TRUE
		ELSIF (e IS A.UnOp) & (e(A.UnOp).op^ = "-") & o.ConstInt(e(A.UnOp).operand, val) THEN val := -val; RETURN TRUE
		ELSIF (e IS A.Ident) & ~o.m.globals.Has(e(A.Ident).name^) THEN
			x := o.m.constants.Get(e(A.Ident).name^);
			IF (x # NIL) & (x IS C.ConstValue) & (x(C.ConstValue).type # NIL) & (x(C.ConstValue).type.kind = T.int) THEN
				val := x(C.ConstValue).int; RETURN TRUE
			END
		END;
		RETURN FALSE
	END ConstInt;

	PROCEDURE (v: Verifier) InitOnce (): A.List, NEW;
	(* --dialect cp: выводимые инварианты модуля (ObvModInv; docs/findings/sweep_2026-12-26.md, разделы 2 и 6): глобал без
		экспорта * и без SYSTEM.ADR, каждая запись которого в теле и процедурах модуля сохраняет x # NIL (указатель,
		процедурная переменная) или lo <= x <= hi (целое, записи — константы), и P верно к концу начального отрезка тела
		без вызовов. Тогда P верно в любой точке процедуры модуля (кроме тела модуля и встроенных в него вызовов). *)
		VAR cands: A.Names; g: Names; i: INTEGER; j: INTEGER; k: ObvMap.Key; x: ANYPTR; xi: LONGINT; q: C.ProcInfo;
			bodies: A.List; bd: ObvModInv.Body; o: InvOracle; vi: C.VarInfo; body: A.List;
	BEGIN
		IF v.initOnce # NIL THEN RETURN v.initOnce END;
		v.initOnce := A.NewList();
		IF ~cpDialect THEN RETURN v.initOnce END;
		cands := A.NewNames(); g := C.SortedKeys(v.m.globals);
		FOR i := 0 TO g.len - 1 DO
			vi := v.m.globals.Get(g.Get(i)^)(C.VarInfo);
			IF ~vi.writable & ((v.m.adrTaken = NIL) OR ~v.m.adrTaken.Has(g.Get(i)^)) THEN cands.Add(g.Get(i)) END
		END;
		bodies := A.NewList();
		FOR j := 0 TO v.m.procs.Slots() - 1 DO
			IF v.m.procs.At(j, k, x, xi) & (x # NIL) & (x IS C.ProcInfo) THEN
				q := x(C.ProcInfo);
				IF ~q.isModuleBody & ~q.isImported & (q.body # NIL) THEN NEW(bd); bd.stmts := q.body; bd.shadow := NIL; bodies.Add(bd) END
			END
		END;
		IF v.m.closeBody # NIL THEN NEW(bd); bd.stmts := v.m.closeBody; bd.shadow := NIL; bodies.Add(bd) END;	(* CLOSE: записи тоже должны сохранять P *)
		body := NIL; IF (v.m.moduleBody # NIL) THEN body := v.m.moduleBody.body END;
		NEW(o); o.m := v.m;
		v.initOnce := ObvModInv.Infer(cands, body, bodies, o);
		RETURN v.initOnce
	END InitOnce;

	PROCEDURE (v: Verifier) AssumeInitOnce (st: State), NEW;
		VAR l: A.List; i: INTEGER; inv: ObvModInv.Inv; id: A.Ident; e: A.Expr; nl: A.NilLit; lo, hi: A.IntLit;
	BEGIN
		IF v.p.isModuleBody OR v.bodyRoot THEN RETURN END;	(* тело модуля и вызовы, встроенные в него, — без допущения *)
		l := v.InitOnce();
		FOR i := 0 TO l.len - 1 DO
			inv := l.Get(i)(ObvModInv.Inv);
			IF st.env.Get(inv.name^) # NIL THEN
				id := A.NewIdent(inv.name, v.p.line, v.p.col);
				IF inv.kind = ObvModInv.int THEN
					IF inv.lo = inv.hi THEN	(* одно значение — равенство (два неравенства сбивают z3 в codegen/Push) *)
						NEW(lo); lo.value := inv.lo; A.SetPos(lo, v.p.line, v.p.col); e := A.NewBinOp(New("="), id, lo, v.p.line, v.p.col)
					ELSE
						NEW(lo); lo.value := inv.lo; A.SetPos(lo, v.p.line, v.p.col); NEW(hi); hi.value := inv.hi; A.SetPos(hi, v.p.line, v.p.col);
						e := A.NewBinOp(New("&"), A.NewBinOp(New(">="), id, lo, v.p.line, v.p.col),
							A.NewBinOp(New("<="), A.NewIdent(inv.name, v.p.line, v.p.col), hi, v.p.line, v.p.col), v.p.line, v.p.col)
					END
				ELSE
					NEW(nl); A.SetPos(nl, v.p.line, v.p.col); e := A.NewBinOp(New("#"), id, nl, v.p.line, v.p.col)
				END;
				st.asm.Add(RequireBool(v.Eval(e, st.env, st.asm, SpecCx(NIL, NIL, v.m.constants)), e))
			END
		END
	END AssumeInitOnce;

	PROCEDURE (v: Verifier) AssumeModuleInvariant (st: State), NEW;
	BEGIN
		IF v.m.moduleInvariants.len > 0 THEN AddAll(st.asm, v.InvTerms(v.m.moduleInvariants, st.env, st.asm)) END;
		v.AssumeInitOnce(st)
	END AssumeModuleInvariant;

	PROCEDURE (v: Verifier) CheckExitInvariants (st: State; res: Value; line, col: INTEGER), NEW;
		VAR g: Names; i: INTEGER; x: ANYPTR; prm: T.Param;
	BEGIN
		g := C.Keys(v.m.globals);
		FOR i := 0 TO g.len - 1 DO
			x := st.env.Get(g.Get(i)^);
			IF x # NIL THEN v.AssertInvariantsOfValue(x(Value), st.env, st.asm, line, col, FALSE) END
		END;
		FOR i := 0 TO v.p.params.len - 1 DO
			prm := v.p.params.Get(i)(T.Param); x := st.env.Get(prm.name^);
			IF prm.byVar & (x # NIL) THEN v.AssertInvariantsOfValue(x(Value), st.env, st.asm, line, col, FALSE) END
		END;
		IF res # NIL THEN v.AssertInvariantsOfValue(res, st.env, st.asm, line, col, FALSE) END
	END CheckExitInvariants;

	PROCEDURE StepMarked (e: A.Expr): BOOLEAN;
	(* постусловие уточнения ObvFormal: ITE(TRUE, r, FALSE) *)
		VAR c: A.CallExpr;
	BEGIN
		IF ~(e IS A.CallExpr) THEN RETURN FALSE END;
		c := e(A.CallExpr);
		RETURN (c.callee IS A.Ident) & (c.callee(A.Ident).name^ = "ITE") & (c.args.len = 3)
			& (c.args.Get(0) IS A.BoolLit) & c.args.Get(0)(A.BoolLit).value & (c.args.Get(2) IS A.BoolLit) & ~c.args.Get(2)(A.BoolLit).value
	END StepMarked;

	PROCEDURE LiveMarked (e: A.Expr): BOOLEAN;
	(* постусловие живости ObvFormal: ITE(FALSE, TRUE|FALSE, r) *)
		VAR c: A.CallExpr;
	BEGIN
		IF ~(e IS A.CallExpr) THEN RETURN FALSE END;
		c := e(A.CallExpr);
		RETURN (c.callee IS A.Ident) & (c.callee(A.Ident).name^ = "ITE") & (c.args.len = 3)
			& (c.args.Get(0) IS A.BoolLit) & ~c.args.Get(0)(A.BoolLit).value & (c.args.Get(1) IS A.BoolLit)
	END LiveMarked;

	PROCEDURE (v: Verifier) CheckPostconditions (st: State; res: Value; line, col: INTEGER), NEW;
		VAR what: Str; post: Map; i: INTEGER; ens: A.Expr; term: Str; b: Builder;
	BEGIN
		IF v.p.isModuleBody THEN what := New("module body") ELSE what := Cat("exit of ", v.p.name^, "", "", "") END;
		IF EntryPoint(v.p) OR v.p.isModuleBody THEN v.CheckModuleInvariant(st, line, col, what^) END;
		v.CheckGlobalInvariant(st, line, col, what^);
		post := v.ContractEnv(st.env);
		FOR i := 0 TO v.p.contract.ensures.len - 1 DO
			ens := v.p.contract.ensures.Get(i)(A.Expr);
			(* --safety: только итоговые постусловия (слой аннотаций, выведенные факты результата) *)
			IF v.safety & ~Contains(v.p.contract.summaryEnsures, ens) THEN ens := NIL END;
			IF ens # NIL THEN
			term := RequireBool(v.Eval(ens, post, st.asm, SpecCx(v.oldEnv, res, NIL)), ens);
			IF StepMarked(ens) THEN	(* ObvFormal (Formal.Refines/RefinesModule, TASK.md 16.4): ITE(TRUE, r, FALSE) *)
				b := ObvStr.NewBuilder(); b.Add("machine: refines step "); b.AddStr(v.p.name)
			ELSIF LiveMarked(ens) THEN	(* ObvFormal (Formal.Eventually, TASK.md 16.5): ITE(FALSE, enabled, r) *)
				b := ObvStr.NewBuilder();
				IF ens(A.CallExpr).args.Get(1)(A.BoolLit).value THEN b.Add("machine: liveness enabled after ") ELSE b.Add("machine: liveness progress of ") END;
				b.AddStr(v.p.name)
			ELSE b := ObvStr.NewBuilder(); b.Add("postcondition #"); b.Int(i + 1)
			END;
			v.AddObligation(ens.line, ens.col, st.asm, term, b.Done())
			END
		END;
		IF v.safety THEN RETURN END;
		IF v.p.contract.helperEquivalence # NIL THEN
			ens := v.p.contract.helperEquivalence;
			term := RequireBool(v.Eval(ens, post, st.asm, SpecCx(v.oldEnv, res, NIL)), ens);
			v.AddObligation(ens.line, ens.col, st.asm, term, New("code agrees with explicit definition"))
		END;
		v.CheckExitInvariants(st, res, line, col)
	END CheckPostconditions;

	(* --- присваивание ----------------------------------------------------- *)

	PROCEDURE (v: Verifier) NameLarge (val: Value; asm: Names; IN hint: ARRAY OF CHAR): Value, NEW;
		VAR fl: A.List; fd: T.Field; name: Str; fields: Map; i: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT; nv: Value; same: BOOLEAN; b: Builder;
	BEGIN
		WITH val: HeapVal DO
			IF ObvStr.Len(val.term^) <= compactChars THEN RETURN val END;
			name := v.b.Declare(hint, val.sort^);
			asm.Add(S.App("=", name, val.term));
			RETURN NewHeap(name, val.sort)
		| val: ArrVal DO
			IF val.cols # NIL THEN
				fields := ObvMap.New(); same := TRUE; fl := Fields(InnermostRecord(val.type));
				FOR i := 0 TO fl.len - 1 DO
					fd := fl.Get(i)(T.Field); x := val.cols.Get(fd.name^);
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(fd.name);
					nv := v.NameLarge(x(Value), asm, b.Done()^);
					IF nv # x THEN same := FALSE END;
					fields.Put(fd.name^, nv)
				END;
				IF same THEN RETURN val END;
				RETURN NewRecArr(fields, val.length, val.type)
			END;
			IF ObvStr.Len(val.term^) <= compactChars THEN RETURN val END;
			name := v.b.Declare(hint, Sort(val.type)^);
			asm.Add(S.App("=", name, val.term));
			RETURN NewArr(name, val.length, val.type)
		| val: RecVal DO
			fields := ObvMap.New(); same := TRUE; fl := Fields(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO	(* порядок объявления полей, как dict в Python (ADR 0006) *)
				fd := fl.Get(i)(T.Field); x := val.fields.Get(fd.name^);
				IF x # NIL THEN
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(fd.name);
					nv := v.NameLarge(x(Value), asm, b.Done()^);
					IF nv # x THEN same := FALSE END;
					fields.Put(fd.name^, nv)
				END
			END;
			IF same THEN RETURN val END;
			RETURN NewRec(fields, val.type, val.inexact)
		| val: Scalar DO
			IF ~cpDialect OR (val.term = NIL) OR (ObvStr.Len(val.term^) <= compactScalarChars) THEN RETURN val END;
			RETURN NewScalar(v.Define(val.term, val.type, Sort(val.type)^), val.type)
		ELSE RETURN val
		END
	END NameLarge;

	PROCEDURE (v: Verifier) Compact (st: State; target: A.Expr), NEW;
	(* _compact_after_write: корень цели и все карты кучи *)
		VAR root: A.Ident; val, nv: Value; b: Builder; keys: Names; i: INTEGER; key: Str;
	BEGIN
		keys := A.NewNames();
		root := Sm.RootIdent(target);
		IF (root # NIL) & st.env.Has(root.name^) THEN keys.Add(root.name) END;
		FOR i := 0 TO layout.keyList.len - 1 DO
			IF st.env.Has(layout.keyList.Get(i)^) THEN keys.Add(layout.keyList.Get(i)) END
		END;
		FOR i := 0 TO keys.len - 1 DO
			key := keys.Get(i); val := Get(st.env, key^);
			b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Char("_"); b.AddStr(key); b.Add("_w");
			nv := v.NameLarge(val, st.asm, b.Done()^);
			IF nv # val THEN st.env.Put(key^, nv) END
		END
	END Compact;

	PROCEDURE (v: Verifier) WriteGuarded (st: State; target, base: A.Expr; tname: Str; val: Value; allowOpen: BOOLEAN), NEW;
		VAR gt: T.Type; brec: Value; dyn: T.Record;
	BEGIN
		gt := v.LookupType(tname^);
		IF (gt # NIL) & (gt IS T.Record) & (val IS RecVal) THEN
			brec := v.Eval(base, st.env, st.asm, Cx(FALSE));
			IF ~Ok() THEN RETURN END;
			dyn := v.RecordDynType(brec, gt, target.line, target.col);
			IF ~Ok() THEN RETURN END;
			IF ~dyn.Extends(gt(T.Record)) THEN
				v.AddObligation(target.line, target.col, st.asm, New("false"), New("type guard")); RETURN
			END;
			v.Write(st, base, val, allowOpen); RETURN
		END;
		Fail("assignment to a type-guarded designator is not supported", target.line, target.col)
	END WriteGuarded;

	PROCEDURE (v: Verifier) WriteArrayDeref (st: State; target: A.Expr; pt: T.Pointer; addr: Str; val: Value), NEW;
	(* p^ := a, p: POINTER TO ARRAY (--dialect cp): как присваивание открытому массиву — LEN(a) <= LEN(p^)
		(иначе трап BlackBox), первые LEN(a) элементов из a, остальные прежние *)
		VAR arr, src: ArrVal; goal, name, k: Str; b: Builder; havoc: BOOLEAN;
	BEGIN
		havoc := FALSE;
		IF (val IS Scalar) & (val.type IS T.Pointer) & (val.type(T.Pointer).arr # NIL) THEN
			(* p^ := q$ (q: POINTER TO ARRAY; селектор $ пропущен разбором): q^ с проверкой NIL; LEN(q^) <= LEN(p^)
				сильнее настоящего LEN(q$) + 1 <= LEN(p^) (ложная тревога возможна, ложное доказательство — нет);
				содержимое p^ после копии до 0X — неизвестно (хавок) *)
			v.NilCheck(val(Scalar).term, target.line, target.col, st.asm, TRUE);
			val := v.ArrayOf(st.env, val.type(T.Pointer), val(Scalar).term, st.asm); IF ~Ok() THEN RETURN END;
			havoc := TRUE
		END;
		IF ~(val IS ArrVal) THEN Unsup("assignment to p^ of a POINTER TO ARRAY from a non-array", target.line); RETURN END;
		src := val(ArrVal);
		arr := v.ArrayOf(st.env, pt, addr, st.asm);
		IF ~Ok() THEN RETURN END;
		IF ~T.ElemCompatible(arr.type(T.Array).elem, src.type(T.Array).elem) THEN
			Unsup("assignment to p^ of a POINTER TO ARRAY: element types", target.line); RETURN
		END;
		goal := Cat("(<= ", src.length^, " ", arr.length^, ")");
		v.AddObligation(target.line, target.col, st.asm, goal, New("source array fits into destination"));
		IF havoc OR (src.cols # NIL) OR (arr.cols # NIL) THEN	(* массив записей (по столбцам) или копия строки: содержимое неизвестно *)
			v.HeapStoreField(st.env, pt.target, New(T.dataField), addr, v.Havoc(arr, "pcopy"), target.line, target.col);
			RETURN
		END;
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_pcopy");
		name := v.b.Declare(b.Done()^, Sort(arr.type)^);
		k := v.FreshQ();
		b := ObvStr.NewBuilder(); b.Add("(forall (("); b.AddStr(k); b.Add(" Int)) (= (select "); b.AddStr(name); b.Char(" "); b.AddStr(k);
		b.Add(") (ite (and (<= 0 "); b.AddStr(k); b.Add(") (< "); b.AddStr(k); b.Char(" "); b.AddStr(src.length); b.Add(")) (select ");
		b.AddStr(src.term); b.Char(" "); b.AddStr(k); b.Add(") (select "); b.AddStr(arr.term); b.Char(" "); b.AddStr(k); b.Add("))))");
		st.asm.Add(b.Done());
		v.HeapStoreField(st.env, pt.target, New(T.dataField), addr, NewArr(name, arr.length, arr.type), target.line, target.col)
	END WriteArrayDeref;

	PROCEDURE (v: Verifier) WriteImpl (st: State; target: A.Expr; val: Value; allowOpen: BOOLEAN), NEW;
		VAR cur, base, idx: Value; f: T.Field; fields: Map; term: Str; arr: ArrVal; rec, decl: T.Record; pt: T.Pointer; fl: A.List;
			i, j: INTEGER; ghost: BOOLEAN; g: Sm.GhostOwner; ptr: Scalar;
	BEGIN
		IF ~Ok() THEN RETURN END;
		WITH target: A.Ident DO
			cur := Get(st.env, target.name^);
			IF cur = NIL THEN Fail("cannot assign: not a variable", target.line, target.col); RETURN END;
			IF (cur IS ArrVal) & cur.type(T.Array).open & (val IS ArrVal) & ~allowOpen THEN
				Fail("assignment to a whole open array is not supported", target.line, target.col); RETURN
			END;
			RequireValue(cur.type, val, target);
			IF ~Ok() THEN RETURN END;
			val := v.Narrow(cur.type, val, target.line, target.col, st.asm, TRUE);
			IF (cur.type IS T.Pointer) & (val IS Scalar) THEN val := NewScalar(val(Scalar).term, cur.type) END;
			IF (cur IS RecVal) & (val IS RecVal) & (val(RecVal).inexact # cur(RecVal).inexact) THEN
				val := NewRec(val(RecVal).fields, val.type, cur(RecVal).inexact)
			END;
			st.env.Put(target.name^, val)
		| target: A.Field DO
			base := v.Eval(target.base, st.env, st.asm, Cx(TRUE));
			IF ~Ok() THEN RETURN END;
			IF (base IS Scalar) & (base.type IS T.Pointer) THEN
				rec := base.type(T.Pointer).target;
				IF rec = NIL THEN Fail("field selection on NIL", target.line, target.col); RETURN END;
				v.NilCheck(base(Scalar).term, target.base.line, target.base.col, st.asm, TRUE);
				decl := DeclaringRecord(rec, target.name^);
				IF decl = NIL THEN NoField(rec, target.name^, target.line, target.col); RETURN END;
				RequireValue(OwnField(decl, target.name^).type, val, target);
				IF ~Ok() THEN RETURN END;
				val := v.Narrow(OwnField(decl, target.name^).type, val, target.line, target.col, st.asm, TRUE);
				v.HeapStoreField(st.env, rec, target.name, base(Scalar).term, val, target.line, target.col);
				IF (v.m.ghostOwners.len > 0) & (val IS Scalar) THEN
					v.GhostClaims(st.env, st.asm, decl, target.name, base(Scalar).term, val(Scalar).term)
				END;
				RETURN
			END;
			IF ~(base IS RecVal) THEN Fail("field selection on a non-record value", target.line, target.col); RETURN END;
			f := base.type(T.Record).FieldOf(target.name^);
			IF ~T.Ok() THEN RETURN END;
			IF f = NIL THEN Fail("record has no such field", target.line, target.col); RETURN END;
			RequireValue(f.type, val, target);
			IF ~Ok() THEN RETURN END;
			val := v.Narrow(f.type, val, target.line, target.col, st.asm, TRUE);
			IF (f.type IS T.Pointer) & (val IS Scalar) THEN val := NewScalar(val(Scalar).term, f.type) END;
			fields := ObvScopes.CopyMap(base(RecVal).fields); fields.Put(target.name^, val);
			v.Write(st, target.base, NewRec(fields, base.type, base(RecVal).inexact), allowOpen)
		| target: A.Index DO
			base := v.Eval(target.base, st.env, st.asm, Cx(TRUE));
			IF ~Ok() THEN RETURN END;
			ptr := NIL;
			IF ArrayPtr(base) THEN	(* p[i] := x — запись в $data носителя *)
				ptr := base(Scalar); v.NilCheck(ptr.term, target.base.line, target.base.col, st.asm, TRUE);
				base := v.ArrayOf(st.env, ptr.type(T.Pointer), ptr.term, st.asm)
			END;
			IF ~(base IS ArrVal) THEN Fail("indexing a non-array value", target.line, target.col); RETURN END;
			term := RequireInt(v.Eval(target.index, st.env, st.asm, Cx(TRUE)), target.index);
			IF ~Ok() THEN RETURN END;
			arr := base(ArrVal);
			v.AddBounds(arr, term, target.line, target.col, st.asm);
			IF ~ValueMatches(arr.type(T.Array).elem, val) THEN Fail("array element assignment: wrong type", target.line, target.col); RETURN END;
			val := v.Narrow(arr.type(T.Array).elem, val, target.line, target.col, st.asm, TRUE);
			IF (val IS Scalar) & (arr.type(T.Array).elem IS T.Pointer) THEN val := NewScalar(val(Scalar).term, arr.type(T.Array).elem) END;
			IF ptr # NIL THEN
				v.HeapStoreField(st.env, ptr.type(T.Pointer).target, New(T.dataField), ptr.term, Update(arr, term, val), target.line, target.col)
			ELSE v.Write(st, target.base, Update(arr, term, val), TRUE)
			END
		| target: A.Deref DO
			v.EvalPointerBase(target.base, st.env, st.asm, Cx(TRUE), term, pt);
			IF ~Ok() THEN RETURN END;
			IF pt.arr # NIL THEN v.WriteArrayDeref(st, target, pt, term, val); RETURN END;
			IF ~(val IS RecVal) OR (val.type # pt.target) THEN Fail("assignment to p^ needs a record of the same type", target.line, target.col); RETURN END;
			fl := Fields(pt.target);
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field); decl := DeclaringRecord(pt.target, f.name^); ghost := FALSE;
				FOR j := 0 TO v.m.ghostOwners.len - 1 DO
					g := v.m.ghostOwners.Get(j)(Sm.GhostOwner);
					IF (g.record = decl) & (g.field^ = f.name^) THEN ghost := TRUE END
				END;
				IF ~ghost THEN v.HeapStoreField(st.env, pt.target, f.name, term, Get(val(RecVal).fields, f.name^), target.line, target.col) END
			END
		| target: A.TypeGuard DO v.WriteGuarded(st, target, target.base, target.typeName, val, allowOpen)
		| target: A.CallExpr DO
			IF (target.args.len = 1) & (target.args.Get(0) IS A.Ident) & v.IsGuardCall(target, st.env) THEN
				v.WriteGuarded(st, target, target.callee, target.args.Get(0)(A.Ident).name, val, allowOpen)
			ELSE Unsup("assignment target", target.line)
			END
		ELSE
			Unsup("assignment target", target.line)
		END
	END WriteImpl;

	PROCEDURE (v: Verifier) Write (st: State; target: A.Expr; val: Value; allowOpen: BOOLEAN), NEW;
		VAR saved: Names;
	BEGIN
		saved := v.wasm; v.wasm := st.asm;
		v.WriteImpl(st, target, val, allowOpen);
		v.wasm := saved;
		IF Ok() THEN v.Compact(st, target) END
	END Write;

	PROCEDURE ContainsIndex (e: A.Expr): BOOLEAN;
	BEGIN
		LOOP
			IF e IS A.Index THEN RETURN TRUE
			ELSIF e IS A.Field THEN e := e(A.Field).base
			ELSE RETURN FALSE
			END
		END
	END ContainsIndex;

	PROCEDURE (v: Verifier) PrefixValues (e: A.Expr; st: State; out: A.List), NEW;
		VAR val: Value;
	BEGIN
		IF e IS A.Ident THEN
			val := v.Eval(e, st.env, st.asm, Cx(FALSE));
			IF val IS RecVal THEN out.Add(val) END
		ELSIF e IS A.Field THEN
			v.PrefixValues(e(A.Field).base, st, out);
			IF ~ContainsIndex(e(A.Field).base) THEN
				val := v.Eval(e, st.env, st.asm, Cx(FALSE));
				IF val IS RecVal THEN out.Add(val) END
			END
		ELSIF e IS A.Index THEN v.PrefixValues(e(A.Index).base, st, out)
		END
	END PrefixValues;

	(* --- инварианты записей: pack/unpack (13.5, formal-module.md раздел 13) -------------
		Запись с инвариантом <T>Inv «закрыта» (инвариант верен) или «открыта». Призрачное состояние — по переменным:
		- локальные переменные и параметры процедуры открыты неявно на всё тело (распаковка на входе): присваивание
			их полям инвариант не проверяет; VAR-параметры упаковываются на выходе (CheckExitInvariants), на границе
			итерации цикла (ExecWhile) и при передаче в вызов (аргументы вызова проверяются);
		- глобальные переменные закрыты: каждое присваивание — своё окно (проверка сразу), либо явное окно
			Formal.Unpack(g) .. Formal.Pack(g) в одной последовательности операторов; вызов внутри окна требует
			инварианта g (вызываемая предполагает инварианты глобальных);
		- объекты в куче (p^, p.f) — прежняя проверка при каждом присваивании (без модели «закрыт» для кучи). *)

	PROCEDURE PackKind (s: ANYPTR): INTEGER;
	(* 1 — Formal.Unpack(x), 2 — Formal.Pack(x) (призрачный ASSERT от ObvFormal), 3 — Formal.Unpack(p^), 4 — Formal.Pack(p^)
		(объект в куче, TASK.md 16), 0 — другое *)
	BEGIN
		IF (s # NIL) & (s IS A.Assert) & s(A.Assert).ghost & (s(A.Assert).tag # NIL) & (s(A.Assert).cond IS A.Ident) THEN
			IF s(A.Assert).tag^ = "unpack" THEN RETURN 1 ELSIF s(A.Assert).tag^ = "pack" THEN RETURN 2 END
		ELSIF (s # NIL) & (s IS A.Assert) & s(A.Assert).ghost & (s(A.Assert).tag # NIL) & (s(A.Assert).cond IS A.Deref)
			& (s(A.Assert).cond(A.Deref).base IS A.Ident) THEN
			IF s(A.Assert).tag^ = "unpackobj" THEN RETURN 3 ELSIF s(A.Assert).tag^ = "packobj" THEN RETURN 4 END
		END;
		RETURN 0
	END PackKind;

	PROCEDURE WindowName (s: ANYPTR): Str;
	(* имя окна: x или "p^" *)
	BEGIN
		IF s(A.Assert).cond IS A.Ident THEN RETURN s(A.Assert).cond(A.Ident).name END;
		RETURN Cat(s(A.Assert).cond(A.Deref).base(A.Ident).name^, "^", "", "", "")
	END WindowName;

	PROCEDURE (v: Verifier) ImplicitOpen (IN name: ARRAY OF CHAR): BOOLEAN, NEW;
	BEGIN
		RETURN v.p.locals.Has(name) OR IsParam(v.p, name)
	END ImplicitOpen;

	PROCEDURE (v: Verifier) HeapPath (e: A.Expr): BOOLEAN, NEW;
	(* обозначение проходит через разыменование (явное p^ или неявное p.f, p[i]) *)
		VAR base: A.Expr; t: T.Type;
	BEGIN
		LOOP
			IF e IS A.Deref THEN RETURN TRUE
			ELSIF e IS A.Field THEN base := e(A.Field).base
			ELSIF e IS A.Index THEN base := e(A.Index).base
			ELSIF e IS A.TypeGuard THEN base := e(A.TypeGuard).base
			ELSE RETURN FALSE
			END;
			IF ~(e IS A.TypeGuard) THEN
				t := Sm.DesignatorType(v.m, v.p, base);
				IF ~T.Ok() THEN T.SetErr(NIL); RETURN TRUE END;
				IF (t = NIL) OR (t IS T.Pointer) THEN RETURN TRUE END
			END;
			e := base
		END
	END HeapPath;

	PROCEDURE (v: Verifier) OpenRoot (target: A.Expr): BOOLEAN, NEW;
	(* цель присваивания лежит в открытой записи-переменной: инвариант не проверяется *)
		VAR r: A.Ident;
	BEGIN
		r := Sm.RootIdent(target);
		RETURN (r # NIL) & (v.open.Has(r.name^) OR v.ImplicitOpen(r.name^)) & ~v.HeapPath(target)
	END OpenRoot;

	PROCEDURE (v: Verifier) AssertOpenAtCall (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	(* вызов внутри явного окна глобальной g: вызываемая предполагает инвариант g — обязательство *)
		VAR names: Names; i: INTEGER; name: Str; x: ANYPTR; b: Builder;
	BEGIN
		IF v.safety OR (v.open.Count() = 0) THEN RETURN END;
		names := C.SortedKeys(v.open);
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i);
			IF ~v.ImplicitOpen(name^) & v.m.globals.Has(name^) THEN
				x := st.env.Get(name^);
				IF (x # NIL) & (x IS Value) THEN
					b := ObvStr.NewBuilder(); b.Add(" ("); b.AddStr(name); b.Add(" is unpacked at "); b.Add(what); b.Char(")");
					v.AssertNodesWhy(v.InvariantNodes(x(Value)), st.env, st.asm, line, col, TRUE, b.Done()^)
				END
			END
		END
	END AssertOpenAtCall;

	PROCEDURE (v: Verifier) PackedTerm (oi: Sm.ObjectInvariant; addr: Str; st: State; asm: Names): Str, NEW;
	(* инвариант oi объекта по адресу addr в текущей куче *)
	BEGIN
		RETURN v.ObjectInvariantTerm(oi, addr, st.env, asm)
	END PackedTerm;

	PROCEDURE (v: Verifier) ExecPackObj (s: A.Assert; st: State), NEW;
	(* TASK.md 16: Formal.Unpack(p^) — окно объекта (адрес замораживается в "$open:p^"); Formal.Pack(p^) — инвариант
		объекта окна (или p, если окна нет: первая упаковка) и closed := TRUE *)
		VAR name, wname, addr, term, key: Str; pv: Value; oi: Sm.ObjectInvariant; x: ANYPTR; asm: Names; b: Builder; hm: HeapVal;
	BEGIN
		name := s.cond(A.Deref).base(A.Ident).name; wname := WindowName(s);
		pv := v.Eval(s.cond(A.Deref).base, st.env, st.asm, Cx(FALSE)); IF ~Ok() THEN RETURN END;
		oi := NIL;
		IF (pv IS Scalar) & (pv.type IS T.Pointer) THEN oi := PackedFor(pv.type(T.Pointer).target) END;
		IF oi = NIL THEN
			b := ObvStr.NewBuilder(); b.Add("Formal."); IF PackKind(s) = 3 THEN b.Add("Unpack(") ELSE b.Add("Pack(") END;
			b.AddStr(wname); b.Add("): not an object whose type has a packed object invariant (Formal.PackedObjectInv)");
			v.Violation(st, s, b); RETURN
		END;
		key := Cat("$open:", wname^, "", "", "");
		IF PackKind(s) = 3 THEN
			v.NilCheck(pv(Scalar).term, s.line, s.col, st.asm, TRUE);
			st.env.Put(key^, NewScalar(pv(Scalar).term, pv.type));
			RETURN
		END;
		x := st.env.Get(key^);
		IF v.open.Has(wname^) & (x # NIL) & (x IS Scalar) THEN
			addr := x(Scalar).term;
			b := ObvStr.NewBuilder(); b.Add("Formal.Pack("); b.AddStr(wname); b.Add(") packs the object of Formal.Unpack("); b.AddStr(wname); b.Char(")");
			v.AddObligation(s.line, s.col, st.asm, Cat("(= ", pv(Scalar).term^, " ", addr^, ")"), b.Done())
		ELSE
			addr := pv(Scalar).term; v.NilCheck(addr, s.line, s.col, st.asm, TRUE)
		END;
		asm := CopyNames(st.asm);
		term := v.PackedTerm(oi, addr, st, asm); IF ~Ok() THEN RETURN END;
		b := ObvStr.NewBuilder(); b.Add("packed object invariant of "); b.AddStr(oi.typeName); b.Add(" (Formal.Pack("); b.AddStr(wname); b.Add("))");
		v.AddObligation(s.line, s.col, asm, term, b.Done());
		hm := HeapMap(st.env, ClosedKey(oi));
		st.env.Put(ClosedKey(oi)^, NewHeap(Cat("(store ", hm.term^, " ", addr^, " true)"), hm.sort))
	END ExecPackObj;

	PROCEDURE (v: Verifier) AssertOpenObjs (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	(* TASK.md 16: вызов (вызываемая предполагает инварианты закрытых объектов) или выход внутри окна Unpack(p^):
		инвариант объекта окна — обязательство *)
		VAR names: Names; i: INTEGER; name, term: Str; x: ANYPTR; oi: Sm.ObjectInvariant; asm: Names; b: Builder;
	BEGIN
		IF v.open.Count() = 0 THEN RETURN END;
		names := C.SortedKeys(v.open);
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i);
			x := st.env.Get(Cat("$open:", name^, "", "", "")^);
			IF (x # NIL) & (x IS Scalar) & (x(Scalar).type IS T.Pointer) THEN
				oi := PackedFor(x(Scalar).type(T.Pointer).target);
				IF oi # NIL THEN
					asm := CopyNames(st.asm);
					term := v.PackedTerm(oi, x(Scalar).term, st, asm); IF ~Ok() THEN RETURN END;
					b := ObvStr.NewBuilder(); b.Add("packed object invariant of "); b.AddStr(oi.typeName); b.Add(" ("); b.AddStr(name);
					b.Add(" is unpacked at "); b.Add(what); b.Char(")");
					v.AddObligation(line, col, asm, term, b.Done())
				END
			END
		END
	END AssertOpenObjs;

	PROCEDURE (v: Verifier) ExecPack (s: A.Assert; st: State), NEW;
	(* Formal.Unpack(x) / Formal.Pack(x): окно ведёт ExecBlock; здесь — проверка аргумента и обязательство Pack *)
		VAR name: Str; x: ANYPTR; b: Builder;
	BEGIN
		IF PackKind(s) >= 3 THEN v.ExecPackObj(s, st); RETURN END;
		IF v.safety THEN RETURN END;	(* --safety инвариантов типов не проверяет *)
		name := s.cond(A.Ident).name; x := st.env.Get(name^);
		IF (x = NIL) OR ~(x IS Value) OR (v.InvariantFor(x(Value).type) = NIL) THEN
			b := ObvStr.NewBuilder(); b.Add("Formal."); IF PackKind(s) = 1 THEN b.Add("Unpack(") ELSE b.Add("Pack(") END;
			b.AddStr(name); b.Add("): not a record variable whose type has a type invariant");
			v.Violation(st, s, b); RETURN
		END;
		IF PackKind(s) = 2 THEN
			b := ObvStr.NewBuilder(); b.Add(" (Formal.Pack("); b.AddStr(name); b.Add("))");
			v.AssertNodesWhy(v.InvariantNodes(x(Value)), st.env, st.asm, s.line, s.col, TRUE, b.Done()^)
		END
	END ExecPack;

	PROCEDURE (v: Verifier) Violation (st: State; s: ANYPTR; b: Builder), NEW;
	(* нарушение методики окна — обязательство false (FAIL с понятной меткой), а не отказ: в CP отказ процедуры
		тихо пропускает её (gKeepGoing) *)
	BEGIN
		v.AddObligation(s(A.Stmt).line, s(A.Stmt).col, st.asm, New("false"), b.Done())
	END Violation;

	PROCEDURE (v: Verifier) CheckWindows (stmts: A.List; st: State), NEW;
	(* окна в одной последовательности: Unpack(x) .. Pack(x), без повторного Unpack и Pack без Unpack *)
		VAR i, j, k: INTEGER; n: Str; open: Map; found: BOOLEAN; b: Builder;
	BEGIN
		open := ObvMap.New();
		FOR i := 0 TO stmts.len - 1 DO
			k := PackKind(stmts.Get(i));
			IF v.safety & (k < 3) THEN k := 0 END;	(* --safety: окна записей-переменных не проверяются; окна объектов — да *)
			IF k # 0 THEN
				n := WindowName(stmts.Get(i));
				IF k = 3 THEN k := 1 ELSIF k = 4 THEN k := 2 END;
				IF (k = 2) & ~open.Has(n^) & (PackKind(stmts.Get(i)) = 4) THEN	(* Pack(p^) без окна — первая упаковка *)
				ELSIF (k = 1) & (open.Has(n^) OR v.open.Has(n^)) THEN
					b := ObvStr.NewBuilder(); b.Add("Formal.Unpack("); b.AddStr(n); b.Add("): already unpacked");
					v.Violation(st, stmts.Get(i), b); open.Put(n^, NIL)
				ELSIF k = 1 THEN
					found := FALSE; j := i + 1;
					WHILE ~found & (j < stmts.len) DO
						found := ((PackKind(stmts.Get(j)) = 2) OR (PackKind(stmts.Get(j)) = 4)) & (WindowName(stmts.Get(j))^ = n^); INC(j)
					END;
					IF ~found THEN
						b := ObvStr.NewBuilder(); b.Add("Formal.Unpack("); b.AddStr(n); b.Add(") has no matching Formal.Pack("); b.AddStr(n);
						b.Add(") later in the same statement sequence"); v.Violation(st, stmts.Get(i), b)
					END;
					open.Put(n^, NIL)
				ELSIF ~open.Has(n^) THEN
					b := ObvStr.NewBuilder(); b.Add("Formal.Pack("); b.AddStr(n); b.Add(") without a preceding Formal.Unpack("); b.AddStr(n);
					b.Add(") in the same statement sequence"); v.Violation(st, stmts.Get(i), b)
				ELSE found := open.Delete(n^)
				END
			END
		END
	END CheckWindows;

	PROCEDURE (v: Verifier) CheckAssignmentInvariants (st: State; target: A.Expr), NEW;
		VAR vals, nodes, all: A.List; i, j: INTEGER;
	BEGIN
		IF ~Ok() THEN RETURN END;
		IF v.OpenRoot(target) THEN RETURN END;
		vals := A.NewList(); v.PrefixValues(target, st, vals); all := A.NewList();
		FOR i := 0 TO vals.len - 1 DO
			nodes := v.InvariantNodes(vals.Get(i)(Value));
			FOR j := 0 TO nodes.len - 1 DO IF ~Contains(all, nodes.Get(j)) THEN all.Add(nodes.Get(j)) END END
		END;
		IF all.len > 0 THEN v.AssertInvariantsOfNodes(all, st.env, st.asm, target.line, target.col, TRUE) END
	END CheckAssignmentInvariants;

	(* --- изменяемые переменные -------------------------------------------- *)

	PROCEDURE (v: Verifier) FieldKeys (decl: T.Record; name: Str; out: Map): BOOLEAN, NEW;
	(* карты кучи всех листьев поля decl.name (поле-запись или массив записей — несколько) *)
		VAR f: T.Field; lp: Names; lt: A.List; k: INTEGER; key: Str;
	BEGIN
		f := OwnField(decl, name^); IF f = NIL THEN RETURN FALSE END;
		lp := A.NewNames(); lt := A.NewList(); Leaves(name, f.type, lp, lt);
		IF lp.len = 0 THEN RETURN FALSE END;
		FOR k := 0 TO lp.len - 1 DO
			IF ~Inactive(decl, lp.Get(k)^) THEN	(* неактивную карту не читают: в рамке не нужна *)
				key := KeyOf(decl, lp.Get(k)^); IF key = NIL THEN RETURN FALSE END;
				out.Put(key^, NIL)
			END
		END;
		RETURN TRUE
	END FieldKeys;

	PROCEDURE (v: Verifier) HeapTargetKeys (e: A.Expr; out: Map): BOOLEAN, NEW;
	(** --dialect cp: точные карты кучи, в которые пишет цель в куче (WriteImpl пишет только в карту
		последнего разыменования: поле p.f — карты decl(f).f, элемент p[i] — $data носителя). FALSE —
		не разобрано (p^, охрана типа, вызов): вызывающий берёт все карты. *)
		VAR bt: T.Type; rec, decl: T.Record; base: A.Expr;
	BEGIN
		IF e IS A.Field THEN base := e(A.Field).base
		ELSIF e IS A.Index THEN base := e(A.Index).base
		ELSE RETURN FALSE
		END;
		bt := Sm.DesignatorType(v.m, v.p, base);
		IF ~T.Ok() THEN T.SetErr(NIL); RETURN FALSE END;
		IF bt = NIL THEN RETURN FALSE END;
		IF bt IS T.Pointer THEN
			rec := bt(T.Pointer).target; IF rec = NIL THEN RETURN FALSE END;
			IF e IS A.Field THEN
				IF bt(T.Pointer).arr # NIL THEN RETURN FALSE END;
				decl := DeclaringRecord(rec, e(A.Field).name^); IF decl = NIL THEN RETURN FALSE END;
				RETURN v.FieldKeys(decl, e(A.Field).name, out)
			ELSE
				IF bt(T.Pointer).arr = NIL THEN RETURN FALSE END;
				RETURN v.FieldKeys(rec, New(T.dataField), out)
			END
		ELSIF (e IS A.Field) & (bt IS T.Record) OR (e IS A.Index) & (bt IS T.Array) THEN
			RETURN v.HeapTargetKeys(base, out)
		END;
		RETURN FALSE
	END HeapTargetKeys;

	PROCEDURE (v: Verifier) WriteName (target: A.Expr; out: Map), NEW;
		VAR root: A.Ident; hk: Names; i: INTEGER; inner: A.Expr;
	BEGIN
		IF Sm.RootIdent(target) = NIL THEN	(* Sm.SysVarArg: NIL, SYSTEM.VAL(T, d), THISRECORD *)
			CASE Sm.SysVarArg(target, inner) OF
			| 2: target := inner
			| 3: hk := HeapKeys(); FOR i := 0 TO hk.len - 1 DO out.Put(hk.Get(i)^, NIL) END; out.Put(memoryVar, NIL); RETURN
			ELSE RETURN
			END
		END;
		IF Sm.OnHeap(v.m, v.p, target) THEN
			IF cpDialect & (v.m.ghostOwners.len = 0) & (layout.raw.len = 0) & v.HeapTargetKeys(target, out) THEN RETURN END;
			hk := HeapKeys(); FOR i := 0 TO hk.len - 1 DO out.Put(hk.Get(i)^, NIL) END;
			RETURN
		END;
		root := Sm.RootIdent(target);
		IF root # NIL THEN out.Put(root.name^, NIL) END
	END WriteName;

	PROCEDURE (v: Verifier) AddHeap (out: Map), NEW;
		VAR hk: Names; i: INTEGER;
	BEGIN
		hk := HeapKeys(); FOR i := 0 TO hk.len - 1 DO out.Put(hk.Get(i)^, NIL) END
	END AddHeap;

	PROCEDURE (v: Verifier) AddCalleeHeap (out: Map; callee: C.ProcInfo), NEW;
	BEGIN
		IF callee.heapAll OR (callee.heapFields = NIL) THEN v.AddHeap(out) ELSE AddFields(out, callee.heapFields) END
	END AddCalleeHeap;

	PROCEDURE (v: Verifier) ImportFrame (callee: C.ProcInfo; out: Map), NEW;
	(* куча, которую трогает вызов импорта: без контракта — вся (обратный вызов модуля), со контрактом заглушки — только
		карты импортных типов, как HavocImportedState (ADR 0012 п. 52: рамка цикла с CasHash.Equal); призрачные поля
		заглушек, которых вызываемая не называет, — нет (GhostSpared) *)
	BEGIN
		v.AddHeapForeign(out, cpDialect & ~callee.opaque & (callee.contract # NIL)
			& ((callee.contract.requires.len > 0) OR (callee.contract.ensures.len > 0)), callee)
	END ImportFrame;

	PROCEDURE Framed (callee: C.ProcInfo): BOOLEAN;
	(* вызов хавочит только заявленную рамку: заглушка с modifies или спецификация метода этого модуля с modifies
		(TASK.md 18: переопределения модуля проверены против неё, CheckSpecFrames) *)
	BEGIN
		RETURN (callee.frame # NIL) & (~callee.dynSpec OR callee.ownSpec)
	END Framed;

	PROCEDURE (v: Verifier) FrameEffects (callee: C.ProcInfo; out: Map), NEW;
	(* рамка цикла от импортной с заявленной рамкой (modifies в заглушке): её переменные, карты импортных типов
		("$heap"), память *)
		VAR n: Names; i, j: INTEGER; key: Str;
	BEGIN
		n := C.Keys(callee.frame);
		FOR i := 0 TO n.len - 1 DO
			IF n.Get(i)^ = "$heap" THEN v.AddHeapForeign(out, ~callee.ownSpec, callee)
			ELSIF n.Get(i)^ = memoryVar THEN v.AddMemory(out)
			ELSIF C.IsFieldKey(n.Get(i)^) THEN	(* поле кучи: AddFields ниже *)
			ELSE out.Put(n.Get(i)^, NIL)
			END
		END;
		AddFields(out, callee.frame)
	END FrameEffects;

	PROCEDURE SystemName (callee: A.Expr): Str;
	(* system_callee_name *)
	BEGIN
		IF (callee IS A.Field) & (callee(A.Field).base IS A.Ident) & (callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
			RETURN callee(A.Field).name
		END;
		RETURN NIL
	END SystemName;

	PROCEDURE (v: Verifier) Indirect (callee: A.Expr; args: A.List; out: Map): BOOLEAN, NEW;
	(* indirect(): вызов через процедурную переменную — эффекты exec_indirect_call *)
		VAR t: T.Type; mem: BOOLEAN; pt: T.Proc; i: INTEGER;
	BEGIN
		IF (callee IS A.Ident) & v.m.procs.Has(callee(A.Ident).name^) THEN RETURN FALSE END;
		IF (callee IS A.Field) & (callee(A.Field).base IS A.Ident) THEN
			IF callee(A.Field).base(A.Ident).name^ = "SYSTEM" THEN RETURN FALSE END;
			IF v.m.procs.Has(Cat(callee(A.Field).base(A.Ident).name^, ".", callee(A.Field).name^, "", "")^) THEN RETURN FALSE END
		END;
		t := Sm.DesignatorType(v.m, v.p, callee);
		IF (t = NIL) OR ~(t IS T.Proc) THEN RETURN FALSE END;
		pt := t(T.Proc);
		v.EscapingEffects(out, mem);
		C.InclKeys(out, v.m.importedVars);
		v.AddHeapForeign(out, FALSE, NIL);
		IF mem THEN out.Put(memoryVar, NIL) END;
		IF cpDialect THEN v.AddMemory(out) END;
		FOR i := 0 TO MIN(pt.params.len, args.len) - 1 DO
			IF pt.params.Get(i)(T.Param).byVar THEN v.WriteName(args.Get(i)(A.Expr), out) END
		END;
		RETURN TRUE
	END Indirect;

	PROCEDURE (v: Verifier) CalleeEffects (callee: C.ProcInfo; args: A.List; out: Map), NEW;
		VAR i: INTEGER;
	BEGIN
		IF callee.isImported THEN
			IF Framed(callee) THEN v.FrameEffects(callee, out)
			ELSE C.InclKeys(out, v.m.importedVars); v.ImportFrame(callee, out)
			END;
			IF ~Framed(callee) & cpDialect & ~(callee.noCallback & ~callee.dynSpec) & (callee.opaque OR callee.dynSpec OR (callee.contract # NIL)
				& (callee.contract.requires.len = 0) & (callee.contract.ensures.len = 0)) THEN
				C.InclKeys(out, v.m.globals); v.AddMemory(out); IF callee.dynSpec THEN v.AddHeapForeign(out, FALSE, callee) END	(* обратный вызов модуля и память, ср. HavocImportedState *)
			END;
			IF callee.opaque THEN
				FOR i := 0 TO args.len - 1 DO
					IF Sm.RootIdent(args.Get(i)(A.Expr)) # NIL THEN v.WriteName(args.Get(i)(A.Expr), out) END
				END;
				RETURN
			END
		END;
		C.InclKeys(out, callee.modified);
		IF callee.writesMemory THEN out.Put(memoryVar, NIL) END;
		IF callee.writesHeap THEN v.AddCalleeHeap(out, callee) END;
		FOR i := 0 TO MIN(callee.params.len, args.len) - 1 DO
			IF callee.params.Get(i)(T.Param).byVar THEN v.WriteName(args.Get(i)(A.Expr), out) END
		END
	END CalleeEffects;

	PROCEDURE GUseExpr (e: A.Expr; IN g: ARRAY OF CHAR; direct: BOOLEAN; out, calls: A.List);
	(* D1 (Naumann 2001, правило вызова): обращения выражения e к глобалу g — пути селекторов от корня до первого ^
		(дальше — куча, не g); имена вызываемых — в calls *)
		VAR rev, path: A.List; x: A.Expr; i: INTEGER; u: GUse; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN END;
		IF (e IS A.Field) OR (e IS A.Index) OR (e IS A.TypeGuard) OR (e IS A.Deref) OR (e IS A.Ident) THEN
			rev := A.NewList(); x := e;
			LOOP
				IF x IS A.Index THEN GUseExpr(x(A.Index).index, g, direct, out, calls); rev.Add(x); x := x(A.Index).base
				ELSIF x IS A.Field THEN rev.Add(x); x := x(A.Field).base
				ELSIF x IS A.TypeGuard THEN x := x(A.TypeGuard).base
				ELSIF x IS A.Deref THEN rev := A.NewList(); x := x(A.Deref).base
				ELSE EXIT
				END
			END;
			IF x IS A.Ident THEN
				IF x(A.Ident).name^ = g THEN
					path := A.NewList(); FOR i := rev.len - 1 TO 0 BY -1 DO path.Add(rev.Get(i)) END;
					NEW(u); u.path := path; u.direct := direct; out.Add(u)
				END
			ELSE GUseExpr(x, g, direct, out, calls)
			END
		ELSE
			WITH e: A.CallExpr DO
				calls.Add(e.callee); GUseExpr(e.callee, g, direct, out, calls);
				FOR i := 0 TO e.args.len - 1 DO GUseExpr(e.args.Get(i)(A.Expr), g, direct, out, calls) END
			| e: A.BinOp DO GUseExpr(e.left, g, direct, out, calls); GUseExpr(e.right, g, direct, out, calls)
			| e: A.UnOp DO GUseExpr(e.operand, g, direct, out, calls)
			| e: A.OldExpr DO GUseExpr(e.inner, g, direct, out, calls)
			| e: A.QuantExpr DO GUseExpr(e.domain, g, direct, out, calls); GUseExpr(e.body, g, direct, out, calls)
			| e: A.SetLit DO
				FOR i := 0 TO e.elements.len - 1 DO
					se := e.elements.Get(i)(A.SetElem); GUseExpr(se.first, g, direct, out, calls); GUseExpr(se.last, g, direct, out, calls)
				END
			ELSE
			END
		END
	END GUseExpr;

	PROCEDURE GUseAnn (ann: A.LoopAnnotation; IN g: ARRAY OF CHAR; direct: BOOLEAN; out, calls: A.List);
		VAR i: INTEGER;
	BEGIN
		IF ann = NIL THEN RETURN END;
		FOR i := 0 TO ann.invariants.len - 1 DO GUseExpr(ann.invariants.Get(i)(A.Expr), g, direct, out, calls) END;
		GUseExpr(ann.variant, g, direct, out, calls)
	END GUseAnn;

	PROCEDURE GUseStmts (l: A.List; IN g: ARRAY OF CHAR; direct: BOOLEAN; out, calls: A.List);
		VAR sts: A.List; i, j: INTEGER; s: A.Stmt;
	BEGIN
		IF l = NIL THEN RETURN END;
		sts := ObvScopes.AllStmts(l);
		FOR i := 0 TO sts.len - 1 DO
			s := sts.Get(i)(A.Stmt);
			WITH s: A.Assign DO GUseExpr(s.target, g, direct, out, calls); GUseExpr(s.value, g, direct, out, calls)
			| s: A.CallStmt DO
				calls.Add(s.callee); GUseExpr(s.callee, g, direct, out, calls);
				FOR j := 0 TO s.args.len - 1 DO GUseExpr(s.args.Get(j)(A.Expr), g, direct, out, calls) END
			| s: A.Assert DO GUseExpr(s.cond, g, direct, out, calls)
			| s: A.If DO FOR j := 0 TO s.branches.len - 1 DO GUseExpr(s.branches.Get(j)(A.IfBranch).cond, g, direct, out, calls) END
			| s: A.While DO GUseExpr(s.cond, g, direct, out, calls); GUseAnn(s.loopAnnotation, g, direct, out, calls)
			| s: A.Repeat DO GUseExpr(s.cond, g, direct, out, calls); GUseAnn(s.loopAnnotation, g, direct, out, calls)
			| s: A.Case DO GUseExpr(s.expr, g, direct, out, calls)
			| s: A.For DO
				GUseExpr(s.var, g, direct, out, calls); GUseExpr(s.start, g, direct, out, calls); GUseExpr(s.end, g, direct, out, calls);
				GUseExpr(s.step, g, direct, out, calls); GUseAnn(s.loopAnnotation, g, direct, out, calls)
			| s: A.Return DO GUseExpr(s.value, g, direct, out, calls)
			ELSE
			END
		END
	END GUseStmts;

	PROCEDURE (v: Verifier) GlobalUses (callee: C.ProcInfo; IN g: ARRAY OF CHAR): A.List, NEW;
	(* все обращения вызываемой (транзитивно по своим процедурам) к глобалу g; пути из тел других процедур —
		с непрозрачными индексами (direct = FALSE). Запись g через обратный вызов (callee.modified) без
		синтаксического обращения — обращение ко всему g. *)
		VAR out, part, calls, work: A.List; seen: Map; k, i: INTEGER; q, q2: C.ProcInfo; x: ANYPTR; u: GUse; c: A.Expr;
	BEGIN
		out := A.NewList(); work := A.NewList(); seen := C.NewSet(); work.Add(callee); seen.Put(callee.name^, NIL);
		k := 0;
		WHILE k < work.len DO
			q := work.Get(k)(C.ProcInfo);
			IF ~q.isImported & ~q.isModuleBody THEN
				part := A.NewList(); calls := A.NewList();
				GUseStmts(q.body, g, k = 0, part, calls);
				IF q.contract # NIL THEN
					FOR i := 0 TO q.contract.requires.len - 1 DO GUseExpr(q.contract.requires.Get(i)(A.Expr), g, k = 0, part, calls) END;
					FOR i := 0 TO q.contract.ensures.len - 1 DO GUseExpr(q.contract.ensures.Get(i)(A.Expr), g, k = 0, part, calls) END
				END;
				IF ~q.locals.Has(g) & ~IsParam(q, g) THEN out.AddAll(part) END;
				FOR i := 0 TO calls.len - 1 DO
					c := calls.Get(i)(A.Expr);
					IF c IS A.Ident THEN
						x := v.m.procs.Get(c(A.Ident).name^);
						IF (x # NIL) & (x IS C.ProcInfo) & ~seen.Has(c(A.Ident).name^) THEN
							q2 := x(C.ProcInfo); seen.Put(c(A.Ident).name^, NIL); work.Add(q2)
						END
					END
				END
			END;
			INC(k)
		END;
		IF (out.len = 0) & callee.modified.Has(g) THEN NEW(u); u.path := A.NewList(); u.direct := FALSE; u.cb := TRUE; out.Add(u) END;
		RETURN out
	END GlobalUses;

	PROCEDURE (v: Verifier) ParamCbSafe (q: C.ProcInfo; IN f: ARRAY OF CHAR): BOOLEAN, NEW;
	(* D1, глобал g на месте VAR-параметра f, вызываемая обращается к g только через обратный вызов (GUse.cb): разница
		ссылки и копирования (вход/выход) — лишь в том, что обратный вызов пишет g, а тело q этого не видит. Безопасно, если
		тело читает f только до первого оператора с вызовом (или в обозначении f.p самого этого вызова-оператора — вызов
		через поле-процедуру f, аргументы без f и без вызовов), а после — только присваивает f целиком (p := e, e без f); без RETURN/EXIT/LOOP/WITH и
		вложенных процедур. Тогда q от записей обратного вызова не зависит, а итог g после вызова — значение q или
		записанное обратным вызовом: вызывающая забывает g после вызова (InlineCall0) *)
		VAR top, all, uses, calls, fl: A.List; i, j: INTEGER; s: A.Stmt; seenCall, hasCall, found: BOOLEAN; one: A.List; it: ObvMap.Key;
			x: ANYPTR; xi: LONGINT; e: A.Expr; pt: T.Type;
	BEGIN
		IF (q.body = NIL) OR q.isImported OR q.isModuleBody OR (q.ret # NIL) THEN RETURN FALSE END;
		FOR i := 0 TO v.m.procs.Slots() - 1 DO
			IF v.m.procs.At(i, it, x, xi) & (x # NIL) & (x IS C.ProcInfo) & (x(C.ProcInfo).parent # NIL)
				& (x(C.ProcInfo).parent^ = q.name^) THEN RETURN FALSE END
		END;
		all := ObvScopes.AllStmts(q.body);
		FOR i := 0 TO all.len - 1 DO
			s := all.Get(i)(A.Stmt);
			IF (s IS A.Return) OR (s IS A.Exit) OR (s IS A.Loop) OR (s IS A.With) THEN RETURN FALSE END
		END;
		top := q.body; seenCall := FALSE;
		FOR i := 0 TO top.len - 1 DO
			s := top.Get(i)(A.Stmt); one := A.NewList(); one.Add(s);
			uses := A.NewList(); calls := A.NewList();
			IF (s IS A.Assign) & (s(A.Assign).target IS A.Ident) & (s(A.Assign).target(A.Ident).name^ = f) THEN
				GUseExpr(s(A.Assign).value, f, TRUE, uses, calls)
			ELSE GUseStmts(one, f, TRUE, uses, calls)
			END;
			hasCall := calls.len > 0;
			IF uses.len > 0 THEN
				IF seenCall THEN RETURN FALSE END;
				IF hasCall THEN	(* только f.p(args): вызов через поле-процедуру f, args без f и без вызовов (f не уходит по ссылке) *)
					IF ~(s IS A.CallStmt) THEN RETURN FALSE END;
					uses := A.NewList(); calls := A.NewList();
					FOR j := 0 TO s(A.CallStmt).args.len - 1 DO GUseExpr(s(A.CallStmt).args.Get(j)(A.Expr), f, TRUE, uses, calls) END;
					IF (uses.len > 0) OR (calls.len > 0) THEN RETURN FALSE END;
					e := s(A.CallStmt).callee;
					IF ~((e IS A.Field) & (e(A.Field).base IS A.Ident) & (e(A.Field).base(A.Ident).name^ = f)) THEN RETURN FALSE END;
					pt := NIL;
					FOR j := 0 TO q.params.len - 1 DO
						IF q.params.Get(j)(T.Param).name^ = f THEN pt := q.params.Get(j)(T.Param).type END
					END;
					IF (pt = NIL) OR ~(pt IS T.Record) THEN RETURN FALSE END;
					fl := Fields(pt(T.Record)); found := FALSE;
					FOR j := 0 TO fl.len - 1 DO
						IF (fl.Get(j)(T.Field).name^ = e(A.Field).name^) & (fl.Get(j)(T.Field).type IS T.Proc) THEN found := TRUE END
					END;
					IF ~found THEN RETURN FALSE END
				END
			END;
			IF hasCall THEN seenCall := TRUE END
		END;
		RETURN TRUE
	END ParamCbSafe;

	PROCEDURE ParamWritten (q: C.ProcInfo; IN name: ARRAY OF CHAR): BOOLEAN;
	(* параметр-значение может меняться в теле: присваивание, аргумент вызова (консервативно), переменная FOR *)
		VAR sts: A.List; i, j: INTEGER; s: A.Stmt; t: A.Expr;
	BEGIN
		IF q.body = NIL THEN RETURN FALSE END;
		sts := ObvScopes.AllStmts(q.body);
		FOR i := 0 TO sts.len - 1 DO
			s := sts.Get(i)(A.Stmt);
			WITH s: A.Assign DO
				t := s.target;
				WHILE (t IS A.Field) OR (t IS A.Index) OR (t IS A.TypeGuard) DO
					IF t IS A.Field THEN t := t(A.Field).base ELSIF t IS A.Index THEN t := t(A.Index).base ELSE t := t(A.TypeGuard).base END
				END;
				IF (t IS A.Ident) & (t(A.Ident).name^ = name) THEN RETURN TRUE END
			| s: A.CallStmt DO
				FOR j := 0 TO s.args.len - 1 DO
					t := s.args.Get(j)(A.Expr); IF (t IS A.Ident) & (t(A.Ident).name^ = name) THEN RETURN TRUE END
				END
			| s: A.For DO IF s.var.name^ = name THEN RETURN TRUE END
			ELSE
			END
		END;
		RETURN FALSE
	END ParamWritten;

	PROCEDURE (v: Verifier) StaticIdx (q: C.ProcInfo; e: A.Expr): BOOLEAN, NEW;
	(* индекс в теле вызываемой, который можно вычислить в точке вызова: литералы, константы, неизменяемые
		параметры-значения и арифметика над ними *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.IntLit DO RETURN TRUE
		| e: A.CharLit DO RETURN TRUE
		| e: A.Ident DO
			FOR i := 0 TO q.params.len - 1 DO
				IF q.params.Get(i)(T.Param).name^ = e.name^ THEN
					RETURN ~q.params.Get(i)(T.Param).byVar & ~ParamWritten(q, e.name^)
				END
			END;
			RETURN ~q.locals.Has(e.name^) & (q.consts.Has(e.name^) OR v.m.constants.Has(e.name^))
		| e: A.BinOp DO
			RETURN ((e.op^ = "+") OR (e.op^ = "-") OR (e.op^ = "*")) & v.StaticIdx(q, e.left) & v.StaticIdx(q, e.right)
		| e: A.UnOp DO RETURN (e.op^ = "-") & v.StaticIdx(q, e.operand)
		ELSE RETURN FALSE
		END
	END StaticIdx;

	PROCEDURE ParamByVar (q: C.ProcInfo; IN name: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO q.params.len - 1 DO
			IF q.params.Get(i)(T.Param).name^ = name THEN RETURN q.params.Get(i)(T.Param).byVar END
		END;
		RETURN FALSE
	END ParamByVar;

	PROCEDURE (v: Verifier) HAccess (q: C.ProcInfo; x: A.Expr; OUT kind: INTEGER; OUT rec: T.Record; OUT name: Str;
		OUT ptype: T.Type; OUT base: A.Expr): BOOLEAN, NEW;
	(* x — доступ к объекту в куче: поле p.f / p^.f (kind 1: запись rec, где объявлено поле name) или элемент
		p[i] / p^[i] массива по указателю (kind 2: тип указателя ptype); base — обозначение указателя *)
		VAR bt: T.Type; saved: ObvErrors.Error; b: A.Expr;
	BEGIN
		kind := 0; rec := NIL; name := NIL; ptype := NIL; base := NIL;
		IF x IS A.Field THEN b := x(A.Field).base ELSIF x IS A.Index THEN b := x(A.Index).base ELSE RETURN FALSE END;
		IF b IS A.Deref THEN b := b(A.Deref).base END;
		saved := T.err; bt := Sm.DesignatorType(v.m, q, b); T.SetErr(saved);
		IF (bt = NIL) OR ~(bt IS T.Pointer) THEN RETURN FALSE END;
		IF (x IS A.Field) & (bt(T.Pointer).target # NIL) & (bt(T.Pointer).arr = NIL) THEN
			rec := DeclaringRecord(bt(T.Pointer).target, x(A.Field).name^); IF rec = NIL THEN RETURN FALSE END;
			kind := 1; name := x(A.Field).name; base := b; RETURN TRUE
		ELSIF (x IS A.Index) & (bt(T.Pointer).arr # NIL) THEN kind := 2; ptype := bt; base := b; RETURN TRUE
		END;
		RETURN FALSE
	END HAccess;

	PROCEDURE (v: Verifier) HUseExpr (q: C.ProcInfo; e: A.Expr; direct: BOOLEAN; out, calls: A.List), NEW;
	(* D1 для кучи: доступы выражения e вызываемой q к объектам в куче (каждый узел-доступ цепочки) *)
		VAR x: A.Expr; i: INTEGER; u: HUse; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN END;
		IF (e IS A.Field) OR (e IS A.Index) OR (e IS A.TypeGuard) OR (e IS A.Deref) OR (e IS A.Ident) THEN
			x := e;
			LOOP
				IF (x IS A.Field) OR (x IS A.Index) THEN
					NEW(u);
					IF v.HAccess(q, x, u.kind, u.rec, u.name, u.ptype, u.base) THEN u.direct := direct; u.proc := q; out.Add(u) END;
					IF x IS A.Index THEN v.HUseExpr(q, x(A.Index).index, direct, out, calls); x := x(A.Index).base
					ELSE x := x(A.Field).base
					END
				ELSIF x IS A.TypeGuard THEN x := x(A.TypeGuard).base
				ELSIF x IS A.Deref THEN x := x(A.Deref).base
				ELSE EXIT
				END
			END;
			IF ~(x IS A.Ident) THEN v.HUseExpr(q, x, direct, out, calls) END
		ELSE
			WITH e: A.CallExpr DO
				calls.Add(e.callee); v.HUseExpr(q, e.callee, direct, out, calls);
				FOR i := 0 TO e.args.len - 1 DO v.HUseExpr(q, e.args.Get(i)(A.Expr), direct, out, calls) END
			| e: A.BinOp DO v.HUseExpr(q, e.left, direct, out, calls); v.HUseExpr(q, e.right, direct, out, calls)
			| e: A.UnOp DO v.HUseExpr(q, e.operand, direct, out, calls)
			| e: A.OldExpr DO v.HUseExpr(q, e.inner, direct, out, calls)
			| e: A.QuantExpr DO v.HUseExpr(q, e.domain, direct, out, calls); v.HUseExpr(q, e.body, direct, out, calls)
			| e: A.SetLit DO
				FOR i := 0 TO e.elements.len - 1 DO
					se := e.elements.Get(i)(A.SetElem); v.HUseExpr(q, se.first, direct, out, calls); v.HUseExpr(q, se.last, direct, out, calls)
				END
			ELSE
			END
		END
	END HUseExpr;

	PROCEDURE (v: Verifier) HeapUses (callee: C.ProcInfo): A.List, NEW;
	(* доступы вызываемой (транзитивно по своим процедурам) к куче; из других процедур — direct = FALSE *)
		VAR out, calls, work, sts: A.List; seen: Map; k, i, j: INTEGER; q: C.ProcInfo; x: ANYPTR; c: A.Expr; s: A.Stmt;
			direct: BOOLEAN; ann: A.LoopAnnotation;
	BEGIN
		out := A.NewList(); work := A.NewList(); seen := C.NewSet(); work.Add(callee); seen.Put(callee.name^, NIL);
		k := 0;
		WHILE k < work.len DO
			q := work.Get(k)(C.ProcInfo); direct := k = 0;
			IF ~q.isImported & ~q.isModuleBody THEN
				calls := A.NewList();
				IF q.body # NIL THEN
					sts := ObvScopes.AllStmts(q.body);
					FOR i := 0 TO sts.len - 1 DO
						s := sts.Get(i)(A.Stmt); ann := NIL;
						WITH s: A.Assign DO v.HUseExpr(q, s.target, direct, out, calls); v.HUseExpr(q, s.value, direct, out, calls)
						| s: A.CallStmt DO
							calls.Add(s.callee); v.HUseExpr(q, s.callee, direct, out, calls);
							FOR j := 0 TO s.args.len - 1 DO v.HUseExpr(q, s.args.Get(j)(A.Expr), direct, out, calls) END
						| s: A.Assert DO v.HUseExpr(q, s.cond, direct, out, calls)
						| s: A.If DO FOR j := 0 TO s.branches.len - 1 DO v.HUseExpr(q, s.branches.Get(j)(A.IfBranch).cond, direct, out, calls) END
						| s: A.While DO v.HUseExpr(q, s.cond, direct, out, calls); ann := s.loopAnnotation
						| s: A.Repeat DO v.HUseExpr(q, s.cond, direct, out, calls); ann := s.loopAnnotation
						| s: A.Case DO v.HUseExpr(q, s.expr, direct, out, calls)
						| s: A.For DO
							v.HUseExpr(q, s.start, direct, out, calls); v.HUseExpr(q, s.end, direct, out, calls);
							v.HUseExpr(q, s.step, direct, out, calls); ann := s.loopAnnotation
						| s: A.Return DO v.HUseExpr(q, s.value, direct, out, calls)
						ELSE
						END;
						IF ann # NIL THEN
							FOR j := 0 TO ann.invariants.len - 1 DO v.HUseExpr(q, ann.invariants.Get(j)(A.Expr), direct, out, calls) END;
							v.HUseExpr(q, ann.variant, direct, out, calls)
						END
					END
				END;
				IF q.contract # NIL THEN
					FOR i := 0 TO q.contract.requires.len - 1 DO v.HUseExpr(q, q.contract.requires.Get(i)(A.Expr), direct, out, calls) END;
					FOR i := 0 TO q.contract.ensures.len - 1 DO v.HUseExpr(q, q.contract.ensures.Get(i)(A.Expr), direct, out, calls) END
				END;
				FOR i := 0 TO calls.len - 1 DO
					c := calls.Get(i)(A.Expr);
					IF c IS A.Ident THEN
						x := v.m.procs.Get(c(A.Ident).name^);
						IF (x # NIL) & (x IS C.ProcInfo) & ~seen.Has(c(A.Ident).name^) THEN seen.Put(c(A.Ident).name^, NIL); work.Add(x) END
					END
				END
			END;
			INC(k)
		END;
		RETURN out
	END HeapUses;

	PROCEDURE (v: Verifier) VarHeapObligation (callee: C.ProcInfo; arg: A.Expr; vals: A.List; env: Map; asm: Names;
		line, col: INTEGER), NEW;
	(* D1 для кучи: VAR-аргумент p^.f / p[i] и доступы вызываемой к тому же полю той же записи (тому же массиву по
		указателю того же типа) — обязательство «адреса различны»; адрес доступа вызываемой известен, если это её
		неизменяемый параметр-значение, иначе false (FAIL). Вызываемая, которая пишет кучу через чужой код, — false. *)
		VAR x, ab: A.Expr; akind, k, n: INTEGER; arec: T.Record; aname, at, ut: Str; aptype: T.Type; uses: A.List; u: HUse;
			val: Value; conj: Names; penv: Map; found: BOOLEAN; b: Builder; same: BOOLEAN;
	BEGIN
		x := arg; found := FALSE;
		WHILE ~found & ((x IS A.Field) OR (x IS A.Index) OR (x IS A.TypeGuard)) DO
			IF ((x IS A.Field) OR (x IS A.Index)) & v.HAccess(v.p, x, akind, arec, aname, aptype, ab) THEN found := TRUE
			ELSIF x IS A.Field THEN x := x(A.Field).base
			ELSIF x IS A.Index THEN x := x(A.Index).base
			ELSE x := x(A.TypeGuard).base
			END
		END;
		conj := A.NewNames(); at := NIL;
		IF found THEN
			val := v.Eval(ab, env, asm, Cx(FALSE)); IF ~Ok() THEN RETURN END;
			IF val IS Scalar THEN at := val(Scalar).term END
		END;
		IF callee.writesHeap & callee.callsUnknown THEN conj.Add(New("false"))
		ELSE
			uses := v.HeapUses(callee);
			penv := ObvMap.New();
			FOR k := 0 TO callee.params.len - 1 DO penv.Put(callee.params.Get(k)(T.Param).name^, vals.Get(k)) END;
			FOR n := 0 TO uses.len - 1 DO
				u := uses.Get(n)(HUse);
				IF ~found OR (at = NIL) THEN same := TRUE
				ELSE same := (u.kind = akind) & ((akind = 1) & (u.rec = arec) & (u.name^ = aname^) OR (akind = 2) & (u.ptype = aptype))
				END;
				IF same THEN
					ut := NIL;
					IF found & (at # NIL) & u.direct & (u.base IS A.Ident) & IsParam(callee, u.base(A.Ident).name^)
						& ~ParamByVar(callee, u.base(A.Ident).name^) & ~ParamWritten(callee, u.base(A.Ident).name^) THEN
						val := penv.Get(u.base(A.Ident).name^)(Value);
						IF val IS Scalar THEN ut := val(Scalar).term END
					END;
					IF ut # NIL THEN conj.Add(Cat("(not (= ", at^, " ", ut^, "))")) ELSE conj.Add(New("false")) END
				END
			END
		END;
		IF conj.len > 0 THEN
			b := ObvStr.NewBuilder(); b.Add("VAR argument distinct from heap locations used by callee "); b.AddStr(callee.name);
			IF conj.len = 1 THEN v.AddObligation(line, col, asm, conj.Get(0), b.Done())
			ELSE
				aname := ObvStr.New("(and");
				FOR k := 0 TO conj.len - 1 DO aname := Cat(aname^, " ", conj.Get(k)^, "", "") END;
				v.AddObligation(line, col, asm, Cat(aname^, ")", "", "", ""), b.Done())
			END
		END
	END VarHeapObligation;

	PROCEDURE (v: Verifier) VarGlobalObligations (callee: C.ProcInfo; args, roots, vals: A.List; env: Map; asm: Names;
		line, col: INTEGER; cbOk: BOOLEAN; OUT forget: Names), NEW;
	(* cbOk (InlineCall0): обращение только через обратный вызов при ParamCbSafe — без обязательства, g в forget
		(вызывающая забывает g после вызова).
		D1: VAR-аргумент, обозначающий (часть) глобала g, которым пользуется вызываемая, — обязательство
		«VAR-аргумент не пересекается с g в вызываемой»: для каждого обращения вызываемой — различие индексов на
		общем префиксе пути (разные поля — непересечение без обязательства); весь g или неизвестный индекс без
		другого различия — false (FAIL), не отказ *)
		VAR i, k, n: INTEGER; r: Str; uses, apath, aterms: A.List; u: GUse; a, x: A.Expr; penv: Map; conj, disj: Names;
			ta, tu: Str; val: Value; disjoint: BOOLEAN; b: Builder;
		PROCEDURE Join (l: Names; IN op, unit: ARRAY OF CHAR): Str;
			VAR j: INTEGER; bb: Builder;
		BEGIN
			IF l.len = 0 THEN RETURN New(unit) ELSIF l.len = 1 THEN RETURN l.Get(0) END;
			bb := ObvStr.NewBuilder(); bb.Char("("); bb.Add(op);
			FOR j := 0 TO l.len - 1 DO bb.Char(" "); bb.AddStr(l.Get(j)) END;
			bb.Char(")"); RETURN bb.Done()
		END Join;
	BEGIN
		forget := A.NewNames();
		FOR i := 0 TO roots.len - 1 DO
			IF (roots.Get(i) # NIL) & Ok() THEN
				r := roots.Get(i)(T.Name).s;
				IF r^ = "$heap" THEN v.VarHeapObligation(callee, args.Get(i)(A.Expr), vals, env, asm, line, col) END;
				IF (r^ # "$heap") & v.m.globals.Has(r^) & ~v.p.locals.Has(r^) & ~IsParam(v.p, r^) THEN
					uses := v.GlobalUses(callee, r^);
					IF cbOk & (uses.len = 1) & uses.Get(0)(GUse).cb & v.ParamCbSafe(callee, callee.params.Get(i)(T.Param).name^) THEN
						forget.Add(r); uses := A.NewList()
					END;
					IF uses.len > 0 THEN
						apath := A.NewList(); aterms := A.NewList(); x := args.Get(i)(A.Expr);
						WHILE (x IS A.Field) OR (x IS A.Index) OR (x IS A.TypeGuard) DO
							IF x IS A.Field THEN apath.Add(x); x := x(A.Field).base
							ELSIF x IS A.Index THEN apath.Add(x); x := x(A.Index).base
							ELSE x := x(A.TypeGuard).base
							END
						END;
						FOR k := 0 TO apath.len DIV 2 - 1 DO
							x := apath.Get(k)(A.Expr); apath.Set(k, apath.Get(apath.len - 1 - k)); apath.Set(apath.len - 1 - k, x)
						END;
						FOR k := 0 TO apath.len - 1 DO
							x := apath.Get(k)(A.Expr); ta := NIL;
							IF x IS A.Index THEN
								val := v.Eval(x(A.Index).index, env, asm, Cx(FALSE));
								IF ~Ok() THEN RETURN END;
								IF (val IS Scalar) & (Kind(val) = T.int) THEN ta := val(Scalar).term END
							END;
							aterms.Add(T.Box(ta))
						END;
						penv := ObvMap.New();
						FOR k := 0 TO callee.params.len - 1 DO penv.Put(callee.params.Get(k)(T.Param).name^, vals.Get(k)) END;
						conj := A.NewNames();
						FOR n := 0 TO uses.len - 1 DO
							u := uses.Get(n)(GUse); disj := A.NewNames(); disjoint := FALSE; k := 0;
							WHILE ~disjoint & (k < MIN(apath.len, u.path.len)) DO
								a := apath.Get(k)(A.Expr); x := u.path.Get(k)(A.Expr);
								IF (a IS A.Field) & (x IS A.Field) THEN disjoint := a(A.Field).name^ # x(A.Field).name^
								ELSIF (a IS A.Index) & (x IS A.Index) THEN
									ta := aterms.Get(k)(T.Name).s;
									IF (ta # NIL) & u.direct & v.StaticIdx(callee, x(A.Index).index) THEN
										val := v.Eval(x(A.Index).index, penv, asm, SpecCx(NIL, NIL, callee.consts));
										IF ~Ok() THEN RETURN END;
										IF (val IS Scalar) & (Kind(val) = T.int) THEN
											tu := val(Scalar).term; disj.Add(Cat("(not (= ", ta^, " ", tu^, "))"))
										END
									END
								END;
								INC(k)
							END;
							IF ~disjoint THEN conj.Add(Join(disj, "or", "false")) END
						END;
						IF conj.len > 0 THEN
							b := ObvStr.NewBuilder(); b.Add("VAR argument distinct from global "); b.AddStr(r);
							b.Add(" used by callee "); b.AddStr(callee.name);
							v.AddObligation(line, col, asm, Join(conj, "and", "true"), b.Done())
						END
					END
				END
			END
		END
	END VarGlobalObligations;

	PROCEDURE (mv: MVis) Visit- (e: A.Expr; isCallee: BOOLEAN);
		VAR x: ANYPTR; callee: C.ProcInfo; i: INTEGER;
	BEGIN
		WITH e: A.CallExpr DO
			IF ~((e.callee IS A.Ident) & mv.v.m.procs.Has(e.callee(A.Ident).name^)) THEN
				IF mv.v.Indirect(e.callee, e.args, mv.out) THEN AddClosedOut(mv.out)
				ELSIF cpDialect & (e.callee IS A.Field) THEN	(* метод без привязки: MethodInExpr *)
					AddClosedOut(mv.out);
					C.InclKeys(mv.out, mv.v.m.importedVars); C.InclKeys(mv.out, mv.v.m.globals);
					mv.v.methName := e.callee(A.Field).name; mv.v.AddHeapForeign(mv.out, FALSE, NIL); mv.v.methName := NIL; mv.v.AddMemory(mv.out);
					IF Sm.RootIdent(e.callee(A.Field).base) # NIL THEN mv.v.WriteName(e.callee(A.Field).base, mv.out) END;
					FOR i := 0 TO e.args.len - 1 DO
						IF Sm.RootIdent(e.args.Get(i)(A.Expr)) # NIL THEN mv.v.WriteName(e.args.Get(i)(A.Expr), mv.out) END
					END
				END;
				RETURN
			END;
			x := mv.v.m.procs.Get(e.callee(A.Ident).name^);
			IF x # NIL THEN
				callee := x(C.ProcInfo); AddClosedOut(mv.out);
				IF callee.isImported & Framed(callee) THEN mv.v.FrameEffects(callee, mv.out)
				ELSIF callee.isImported THEN C.InclKeys(mv.out, mv.v.m.importedVars); mv.v.ImportFrame(callee, mv.out)
				END;
				IF callee.isImported & ~Framed(callee) & cpDialect & (callee.opaque OR callee.dynSpec OR (callee.contract # NIL)
					& (callee.contract.requires.len = 0) & (callee.contract.ensures.len = 0)) THEN
					C.InclKeys(mv.out, mv.v.m.globals); mv.v.AddMemory(mv.out); IF callee.dynSpec THEN mv.v.AddHeapForeign(mv.out, FALSE, callee) END
				END;
				C.InclKeys(mv.out, callee.modified);
				IF callee.writesMemory THEN mv.out.Put(memoryVar, NIL) END;
				IF callee.writesHeap THEN mv.v.AddCalleeHeap(mv.out, callee) END;
				FOR i := 0 TO MIN(callee.params.len, e.args.len) - 1 DO
					IF callee.params.Get(i)(T.Param).byVar THEN mv.v.WriteName(e.args.Get(i)(A.Expr), mv.out) END
				END
			END
		ELSE
		END
	END Visit;

	PROCEDURE (v: Verifier) Walk (body: A.List; out: Map), NEW;
		VAR i, j: INTEGER; s: A.Stmt; name, sys: Str; callee: C.ProcInfo;
	BEGIN
		FOR i := 0 TO body.len - 1 DO
			s := body.Get(i)(A.Stmt);
			WITH s: A.Assign DO v.WriteName(s.target, out)
			| s: A.CallStmt DO
				sys := SystemName(s.callee);
				IF (s.callee IS A.Ident) & C.IsBuiltinProcedure(s.callee(A.Ident).name^, v.m.procs) THEN
					name := s.callee(A.Ident).name;
					IF s.args.len > 0 THEN v.WriteName(s.args.Get(0)(A.Expr), out) END;
					IF (name^ = "UNPK") & (s.args.len > 1) THEN v.WriteName(s.args.Get(1)(A.Expr), out) END;
					IF name^ = "NEW" THEN v.AddHeap(out) END
				ELSIF sys # NIL THEN
					IF (sys^ = "PUT") OR (sys^ = "MOVE") OR (sys^ = "COPY") THEN out.Put(memoryVar, NIL) END;
					IF (sys^ = "GET") & (s.args.len >= 2) THEN v.WriteName(s.args.Get(1)(A.Expr), out) END
				ELSIF (s.callee IS A.Ident) & v.m.invariantProcs.Has(s.callee(A.Ident).name^) THEN
				ELSIF v.Indirect(s.callee, s.args, out) THEN AddClosedOut(out)
				ELSIF s.callee IS A.Ident THEN
					callee := Sm.ResolveProcName(v.m, s.callee(A.Ident).name, s.callee.line, s.callee.col);
					IF callee # NIL THEN v.CalleeEffects(callee, s.args, out); AddClosedOut(out) END
				ELSIF cpDialect & (s.callee IS A.Field) THEN	(* метод без привязки: HavocMethodCall *)
					AddClosedOut(out);
					C.InclKeys(out, v.m.importedVars); C.InclKeys(out, v.m.globals);
					v.methName := s.callee(A.Field).name; v.AddHeapForeign(out, FALSE, NIL); v.methName := NIL; v.AddMemory(out);
					IF Sm.RootIdent(s.callee(A.Field).base) # NIL THEN v.WriteName(s.callee(A.Field).base, out) END;
					FOR j := 0 TO s.args.len - 1 DO
						IF Sm.RootIdent(s.args.Get(j)(A.Expr)) # NIL THEN v.WriteName(s.args.Get(j)(A.Expr), out) END
					END
				ELSE Fail("method calls and imported procedure calls are not supported in the Phase-1 prototype", s.callee.line, s.callee.col)
				END
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO v.Walk(s.branches.Get(j)(A.IfBranch).body, out) END;
				v.Walk(s.elseBody, out)
			| s: A.While DO v.Walk(s.body, out)
			| s: A.Case DO
				FOR j := 0 TO s.branches.len - 1 DO v.Walk(s.branches.Get(j)(A.CaseBranch).body, out) END;
				v.Walk(s.elseBody, out)
			| s: A.For DO out.Put(s.var.name^, NIL); v.Walk(s.body, out)
			| s: A.Repeat DO v.Walk(s.body, out)
			| s: A.Assert DO IF PackKind(s) = 4 THEN AddClosedOut(out) END
			ELSE
			END
		END
	END Walk;

	PROCEDURE (v: Verifier) ModifiedVars (stmts: A.List): Map, NEW;
		VAR out: Map; mv: MVis;
	BEGIN
		out := C.NewSet(); v.Walk(stmts, out);
		NEW(mv); mv.v := v; mv.out := out; ObvScopes.VisitStmtExprs(stmts, mv);
		RETURN out
	END ModifiedVars;

	(* --- операторы -------------------------------------------------------- *)

	PROCEDURE^ One (st: State): A.List;
	PROCEDURE^ (v: Verifier) JoinBranches (results: A.List; baseLen: INTEGER; IN hint: ARRAY OF CHAR): A.List, NEW;
	PROCEDURE^ (v: Verifier) MergeStates (states: A.List; baseLen: INTEGER; IN hint: ARRAY OF CHAR; keys: Names): State, NEW;
	PROCEDURE^ (v: Verifier) ExecWhileSafety (s: A.While; st: State; isFor: BOOLEAN): A.List, NEW;

	PROCEDURE (v: Verifier) ExecIf (s: A.If; st: State): A.List, NEW;
		VAR res: A.List; rem, th, rest: State; i: INTEGER; br: A.IfBranch; cond: Str;
	BEGIN
		res := A.NewList(); rem := st;
		FOR i := 0 TO s.branches.len - 1 DO
			br := s.branches.Get(i)(A.IfBranch);
			cond := RequireBool(v.Eval(br.cond, rem.env, rem.asm, Cx(TRUE)), br.cond);
			IF ~Ok() THEN RETURN res END;
			th := Clone(rem); th.asm.Add(cond);
			res.AddAll(v.ExecBlock(br.body, th));
			rest := Clone(rem); rest.asm.Add(S.Not(cond)); rem := rest
		END;
		res.AddAll(v.ExecBlock(s.elseBody, rem));
		RETURN v.JoinBranches(res, st.asm.len, "if")
	END ExecIf;

	PROCEDURE (v: Verifier) LabelConst (e: A.Expr; kind: INTEGER; OUT x: LONGINT): BOOLEAN, NEW;
		VAR cv: C.ConstValue;
	BEGIN
		x := 0;
		cv := C.ConstEval(e, v.p.consts);
		IF ~T.Ok() OR (cv = NIL) THEN RETURN FALSE END;
		IF cv.type.kind # kind THEN Fail("CASE label has the wrong type", e.line, e.col); RETURN FALSE END;
		x := cv.int;
		RETURN TRUE
	END LabelConst;

	PROCEDURE (v: Verifier) ExecCase (s: A.Case; st: State): A.List, NEW;
		VAR val: Value; kind, i, j, k: INTEGER; term: Str; conds, bt, prev: Names; lo, hi, nlo, nhi: POINTER TO ARRAY OF LONGINT;
			nint: INTEGER; br: A.CaseBranch; lab: A.CaseLabel; a, b: LONGINT; res: A.List; bs: State; t: Str;
	BEGIN
		res := A.NewList();
		val := v.Eval(s.expr, st.env, st.asm, Cx(TRUE));
		IF ~Ok() THEN RETURN res END;
		IF ~(val IS Scalar) THEN Fail("CASE expression must be a scalar INTEGER or BOOLEAN", s.expr.line, s.expr.col); RETURN res END;
		kind := Kind(val);
		IF (kind # T.int) & (kind # T.char) THEN Fail("CASE expression must be an INTEGER or CHAR", s.expr.line, s.expr.col); RETURN res END;
		term := val(Scalar).term;
		conds := A.NewNames(); NEW(lo, 256); NEW(hi, 256); nint := 0;
		FOR i := 0 TO s.branches.len - 1 DO
			br := s.branches.Get(i)(A.CaseBranch); bt := A.NewNames();
			FOR j := 0 TO br.labels.len - 1 DO
				lab := br.labels.Get(j)(A.CaseLabel);
				IF ~v.LabelConst(lab.start, kind, a) THEN RETURN res END;
				b := a;
				IF lab.end # NIL THEN
					IF ~v.LabelConst(lab.end, kind, b) THEN RETURN res END;
					IF a > b THEN Fail("empty CASE label range", lab.start.line, lab.start.col); RETURN res END
				END;
				FOR k := 0 TO nint - 1 DO
					IF ~((b < lo[k]) OR (a > hi[k])) THEN Fail("overlapping CASE labels are not allowed", lab.start.line, lab.start.col); RETURN res END
				END;
				IF nint = LEN(lo^) THEN	(* растущие массивы: CASE по CHAR в CP бывает с сотнями меток *)
					NEW(nlo, 2 * nint); NEW(nhi, 2 * nint);
					FOR k := 0 TO nint - 1 DO nlo[k] := lo[k]; nhi[k] := hi[k] END;
					lo := nlo; hi := nhi
				END;
				lo[nint] := a; hi[nint] := b; INC(nint);
				IF lab.end # NIL THEN
					bt.Add(S.And2(Cat("(>= ", term^, " ", S.Int(a)^, ")"), Cat("(<= ", term^, " ", S.Int(b)^, ")")))
				ELSE bt.Add(S.App("=", term, S.Int(a)))
				END
			END;
			IF bt.len = 0 THEN Fail("CASE branch has no labels", br.line, br.col); RETURN res END;
			conds.Add(S.Or(bt))
		END;
		IF ~s.hasElse THEN v.AddObligation(s.line, s.col, st.asm, S.Or(conds), New("CASE exhaustive")) END;
		prev := A.NewNames();
		FOR i := 0 TO s.branches.len - 1 DO
			br := s.branches.Get(i)(A.CaseBranch);
			bs := Clone(st);
			FOR j := 0 TO prev.len - 1 DO bs.asm.Add(S.Not(prev.Get(j))) END;
			t := conds.Get(i); bs.asm.Add(t);
			res.AddAll(v.ExecBlock(br.body, bs));
			prev.Add(t)
		END;
		IF s.hasElse THEN
			bs := Clone(st);
			FOR j := 0 TO prev.len - 1 DO bs.asm.Add(S.Not(prev.Get(j))) END;
			res.AddAll(v.ExecBlock(s.elseBody, bs))
		END;
		RETURN v.JoinBranches(res, st.asm.len, "case")
	END ExecCase;

	PROCEDURE (v: Verifier) Hint (IN name, suffix: ARRAY OF CHAR): Str, NEW;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Char("_"); b.Add(name); b.Add(suffix);
		RETURN b.Done()
	END Hint;

	PROCEDURE (v: Verifier) ExecWhile (s: A.While; st: State): A.List, NEW;
		VAR lc: ObvRoles.LoopContract; err: ObvErrors.Error; i, j: INTEGER; inv: A.Assert; old: Map; term, cond, vh, vf: Str;
			head, exit, body, fin: State; mod: Map; names: Names; name: Str; x: ANYPTR; finals, res: A.List;
			vl, vc: INTEGER; sc: Ctx; b: Builder; forHead: A.Expr; hs: Names; hm, ha: INTEGER;
	BEGIN
		IF v.safety THEN RETURN v.ExecWhileSafety(s, st, s.fromFor) END;
		res := A.NewList(); forHead := v.forHead; v.forHead := NIL;
		ObvRoles.GetLoopContract(s.body, s.loopAnnotation, s.line, s.col, lc, err);
		IF err # NIL THEN IF T.Ok() THEN T.SetErr(err) END; RETURN res END;
		IF (lc.variant = NIL) & (s.loopAnnotation # NIL) & s.loopAnnotation.pureNoVariant THEN
			b := ObvStr.NewBuilder(); b.Int(s.line); b.Char(":"); b.Int(s.col);
			IF ~v.pureTerm.Has(b.Done()^) THEN
				v.pureTerm.Put(b.Done()^, NIL);
				v.AddUnknownObligation(s.line, s.col,
					New("--pure: no ranking function found (tried simple candidates from the loop condition)"),
					New("loop termination"))
			END
		END;
		FOR i := 0 TO lc.invariants.len - 1 DO
			inv := lc.invariants.Get(i)(A.Assert);
			old := NIL; IF inv.ghost THEN old := v.oldEnv END;
			term := RequireBool(v.Eval(inv.cond, st.env, st.asm, SpecCx(old, NIL, NIL)), inv.cond);
			v.AddObligation(inv.line, inv.col, st.asm, term, New("loop invariant entry"))
		END;
		IF ~Ok() THEN RETURN res END;
		head := Clone(st);
		mod := v.ModifiedVars(lc.body); names := C.SortedKeys(mod);
		IF ~Ok() THEN RETURN res END;
		v.HavocBegin(head.asm, hs, hm, ha);
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i); x := head.env.Get(name^);
			IF x # NIL THEN head.env.Put(name^, v.Havoc(x(Value), v.Hint(name^, "_loop")^)) END
		END;
		v.HavocEnd(head.asm, hs, hm, ha, ObvIvl.hLoop, NIL, s.line, s.col);
		v.AssumeInitOnce(head);	(* выводимые инварианты модуля верны в любой точке процедуры: после хавока цикла снова *)
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i); x := head.env.Get(name^);
			IF (x # NIL) & (v.m.globals.Has(name^) OR IsParam(v.p, name^)) & ~v.open.Has(name^) THEN v.AssumeInvariantsOfValue(x(Value), head.env, head.asm) END
		END;
		FOR i := 0 TO lc.invariants.len - 1 DO
			inv := lc.invariants.Get(i)(A.Assert);
			old := NIL; IF inv.ghost THEN old := v.oldEnv END;
			head.asm.Add(RequireBool(v.Eval(inv.cond, head.env, head.asm, SpecCx(old, NIL, NIL)), inv.cond))
		END;
		IF forHead # NIL THEN head.asm.Add(RequireBool(v.Eval(forHead, head.env, head.asm, SpecCx(NIL, NIL, NIL)), forHead)) END;
		vh := NIL; vl := s.line; vc := s.col;
		IF lc.variant # NIL THEN
			IF lc.variantLine > 0 THEN vl := lc.variantLine; vc := lc.variantCol END;
			sc := Cx(FALSE);
			vh := RequireInt(v.Eval(lc.variant, head.env, head.asm, sc), lc.variant)
		END;
		cond := RequireBool(v.Eval(s.cond, head.env, head.asm, Cx(TRUE)), s.cond);
		IF ~Ok() THEN RETURN res END;
		exit := Clone(head); exit.asm.Add(S.Not(cond));
		body := Clone(head); body.asm.Add(cond);
		IF vh # NIL THEN v.AddObligation(vl, vc, body.asm, Cat("(>= ", vh^, " 0)", "", ""), New("loop variant non-negative")) END;
		finals := v.ExecBlock(lc.body, body);
		FOR j := 0 TO finals.len - 1 DO
			fin := finals.Get(j)(State);
			FOR i := 0 TO names.len - 1 DO
				name := names.Get(i); x := fin.env.Get(name^);
				IF (x # NIL) & (v.m.globals.Has(name^) OR IsParam(v.p, name^)) & ~v.open.Has(name^) THEN
					v.AssertInvariantsOfValue(x(Value), fin.env, fin.asm, s.line, s.col, TRUE)
				END
			END;
			FOR i := 0 TO lc.invariants.len - 1 DO
				inv := lc.invariants.Get(i)(A.Assert);
				old := NIL; IF inv.ghost THEN old := v.oldEnv END;
				term := RequireBool(v.Eval(inv.cond, fin.env, fin.asm, SpecCx(old, NIL, NIL)), inv.cond);
				v.AddObligation(inv.line, inv.col, fin.asm, term, New("loop invariant preservation"))
			END;
			IF vh # NIL THEN
				vf := RequireInt(v.Eval(lc.variant, fin.env, fin.asm, Cx(FALSE)), lc.variant);
				term := S.App("<", vf, vh);
				IF cpDialect THEN	(* досрочный RETURN/EXIT (флаг CpLower): цикл кончается, мера не обязана убывать *)
					cond := v.FlagGuard(s.cond, fin);
					IF cond # NIL THEN term := S.App("or", S.Not(cond), term) END
				END;
				v.AddObligation(vl, vc, fin.asm, term, New("loop variant decreases"))
			END
		END;
		res.Add(exit);
		RETURN res
	END ExecWhile;

	PROCEDURE NewIdent (IN name: ARRAY OF CHAR; line, col: INTEGER): A.Ident;
	BEGIN
		RETURN A.NewIdent(ObvStr.New(name), line, col)
	END NewIdent;

	PROCEDURE (v: Verifier) StableForEnd (e: A.Expr; mod: Map): BOOLEAN, NEW;
	(* Oberon-07 (отчёт 9.8, ORP: метка цикла до выражения TO) вычисляет конец FOR на каждой итерации,
		BlackBox CP (отчёт CP 9.8, DevCPP: temp := end) — один раз. Модель вычисляет один раз; для o7 это
		верно, если тело не может изменить значение конца: имена конца не пишутся телом, вызовы — только
		встроенные функции, обращения через индекс/поле/разыменование — только если тело не пишет кучу и память
		(ключи "$..."). Консервативно. *)
		VAR i: INTEGER; keys: Names; heap: BOOLEAN; k: Str;
	BEGIN
		keys := C.SortedKeys(mod); heap := FALSE;
		FOR i := 0 TO keys.len - 1 DO k := keys.Get(i); IF k[0] = "$" THEN heap := TRUE END END;
		WITH e: A.IntLit DO RETURN TRUE
		| e: A.CharLit DO RETURN TRUE
		| e: A.BoolLit DO RETURN TRUE
		| e: A.Ident DO RETURN ~mod.Has(e.name^)
		| e: A.BinOp DO RETURN v.StableForEnd(e.left, mod) & v.StableForEnd(e.right, mod)
		| e: A.UnOp DO RETURN v.StableForEnd(e.operand, mod)
		| e: A.Index DO RETURN ~heap & v.StableForEnd(e.base, mod) & v.StableForEnd(e.index, mod)
		| e: A.Field DO RETURN ~heap & v.StableForEnd(e.base, mod)
		| e: A.Deref DO RETURN ~heap & v.StableForEnd(e.base, mod)
		| e: A.TypeGuard DO RETURN ~heap & v.StableForEnd(e.base, mod)
		| e: A.CallExpr DO
			IF ~(e.callee IS A.Ident) OR ~C.IsBuiltinFunction(e.callee(A.Ident).name^, v.m.procs) THEN RETURN FALSE END;
			FOR i := 0 TO e.args.len - 1 DO
				IF ~v.StableForEnd(e.args.Get(i)(A.Expr), mod) THEN RETURN FALSE END
			END;
			RETURN TRUE
		ELSE RETURN FALSE
		END
	END StableForEnd;

	PROCEDURE (v: Verifier) ExecFor (s: A.For; st: State): A.List, NEW;
		VAR ctrl: Str; cur: Value; mod: Map; startT, endT: Str; step: LONGINT; cv: C.ConstValue; b: Builder;
			sname, ename: Str; cond: A.BinOp; inv, last: A.Assert; inc: A.Assign; lit, lit2: A.IntLit; w: A.While; exits: A.List;
			i: INTEGER; out: State; op1, op2: ARRAY 4 OF CHAR;
	BEGIN
		exits := A.NewList();
		ctrl := s.var.name; cur := Get(st.env, ctrl^);
		IF cur = NIL THEN Fail("FOR control variable is not a variable", s.var.line, s.var.col); RETURN exits END;
		IF Kind(cur) # T.int THEN Fail("FOR control variable must have type INTEGER", s.var.line, s.var.col); RETURN exits END;
		mod := v.ModifiedVars(s.body);
		IF mod.Has(ctrl^) THEN Fail("the FOR control variable must not be modified inside the loop body", s.var.line, s.var.col); RETURN exits END;
		IF ~cpDialect & ~v.StableForEnd(s.end, mod) THEN
			Fail("the FOR end bound may change in the loop body (Oberon-07 re-evaluates it on every iteration); use WHILE or a temporary", s.end.line, s.end.col);
			RETURN exits
		END;
		startT := RequireInt(v.Eval(s.start, st.env, st.asm, Cx(TRUE)), s.start);
		endT := RequireInt(v.Eval(s.end, st.env, st.asm, Cx(TRUE)), s.end);
		IF ~Ok() THEN RETURN exits END;
		IF s.step = NIL THEN step := 1
		ELSE
			cv := C.ConstEval(s.step, v.p.consts);
			IF ~T.Ok() THEN RETURN exits END;
			IF cv.type.kind # T.int THEN Fail("FOR BY step must be an INTEGER constant", s.step.line, s.step.col); RETURN exits END;
			step := cv.int;
			IF step = 0 THEN Fail("FOR BY step must not be zero", s.step.line, s.step.col); RETURN exits END
		END;
		INC(v.forCounter);
		b := ObvStr.NewBuilder(); b.Add("$for_start_"); b.Int(v.forCounter); sname := b.Done();
		b := ObvStr.NewBuilder(); b.Add("$for_end_"); b.Int(v.forCounter); ename := b.Done();
		st.env.Put(sname^, NewScalar(startT, T.intT));
		st.env.Put(ename^, NewScalar(endT, T.intT));
		st.env.Put(ctrl^, NewScalar(startT, T.intT));
		IF step > 0 THEN op1 := "<="; op2 := ">=" ELSE op1 := ">="; op2 := "<=" END;
		cond := A.NewBinOp(ObvStr.New(op1), NewIdent(ctrl^, s.var.line, s.var.col), NewIdent(ename^, s.line, s.col), s.line, s.col);
		NEW(inv); inv.cond := A.NewBinOp(ObvStr.New(op2), NewIdent(ctrl^, s.var.line, s.var.col), NewIdent(sname^, s.line, s.col), s.line, s.col);
		inv.trap := NIL; inv.tag := ObvStr.New("loop invariant"); inv.ghost := FALSE; A.SetPos(inv, s.line, s.col);
		NEW(lit); lit.value := step; A.SetPos(lit, s.line, s.col);
		NEW(inc); inc.target := NewIdent(ctrl^, s.var.line, s.var.col);
		inc.value := A.NewBinOp(ObvStr.New("+"), NewIdent(ctrl^, s.var.line, s.var.col), lit, s.line, s.col); A.SetPos(inc, s.line, s.col);
		(* инвариант последнего шага (TASK.md 10.9): v = start OR v - step <= end (для шага < 0: >=).
			Отчёт Oberon-07 (9.8) определяет FOR как v := beg; WHILE v <= end DO S; v := v + inc END,
			поэтому значение v после цикла определено: на выходе v > end и (v = start или v - step <= end),
			при шаге 1 и start <= end + 1 это v = end + 1. *)
		NEW(lit2); lit2.value := step; A.SetPos(lit2, s.line, s.col);
		NEW(last); last.cond := A.NewBinOp(ObvStr.New("OR"),
			A.NewBinOp(ObvStr.New("="), NewIdent(ctrl^, s.var.line, s.var.col), NewIdent(sname^, s.line, s.col), s.line, s.col),
			A.NewBinOp(ObvStr.New(op1), A.NewBinOp(ObvStr.New("-"), NewIdent(ctrl^, s.var.line, s.var.col), lit2, s.line, s.col),
				NewIdent(ename^, s.line, s.col), s.line, s.col), s.line, s.col);
		last.trap := NIL; last.tag := ObvStr.New("loop invariant"); last.ghost := FALSE; A.SetPos(last, s.line, s.col);
		IF v.safety THEN
			(* инвариант диапазона — единственный инвариант абстракции; тело (с его ASSERT) — код;
				переменная цикла после выхода хавочится (как раньше) *)
			NEW(w); w.cond := cond; w.body := A.NewList(); w.body.AddAll(s.body); w.body.Add(inc);
			NEW(w.loopAnnotation); w.loopAnnotation.invariants := A.NewList(); w.loopAnnotation.invariants.Add(inv.cond);
			w.loopAnnotation.variant := NIL; A.SetPos(w, s.line, s.col);
			exits := v.ExecWhileSafety(w, st, TRUE);
			FOR i := 0 TO exits.len - 1 DO
				out := exits.Get(i)(State);
				IF out.env.Has(ctrl^) THEN out.env.Put(ctrl^, v.Fresh(T.intT, v.Hint(ctrl^, "_for_post")^, NIL, NIL)) END
			END
		ELSE
			(* инвариант последнего шага верен по построению (тело не меняет v, шаг — после v <= end):
				предполагается в голове без обязательства; v после цикла не хавочится *)
			NEW(w); w.cond := cond; w.body := A.NewList(); w.body.Add(inv); w.body.AddAll(s.body); w.body.Add(inc);
			w.loopAnnotation := s.loopAnnotation; A.SetPos(w, s.line, s.col);
			IF ~gBitvec THEN v.forHead := last.cond END;	(* --bitvec: v - step может переполниться *)
			exits := v.ExecWhile(w, st)
		END;
		RETURN exits
	END ExecFor;

	PROCEDURE (v: Verifier) ExecRepeat (s: A.Repeat; st: State): A.List, NEW;
		VAR w: A.While; lc: ObvRoles.LoopContract; err: ObvErrors.Error; firsts, res: A.List; i: INTEGER;
	BEGIN
		res := A.NewList();
		NEW(w); w.cond := A.NewUnOp(ObvStr.New("~"), s.cond, s.cond.line, s.cond.col); w.body := s.body;
		w.loopAnnotation := s.loopAnnotation; A.SetPos(w, s.line, s.col);
		IF v.safety THEN
			(* REPEAT: первая итерация — всё тело как код, затем WHILE ~C *)
			firsts := v.ExecBlock(s.body, st);
			IF (firsts.len > 1) & Ok() THEN firsts := One(v.MergeStates(firsts, st.asm.len, "repeat", NIL)) END
		ELSE
			ObvRoles.GetLoopContract(w.body, w.loopAnnotation, w.line, w.col, lc, err);
			IF err # NIL THEN IF T.Ok() THEN T.SetErr(err) END; RETURN res END;
			firsts := v.ExecBlock(lc.body, st)
		END;
		FOR i := 0 TO firsts.len - 1 DO res.AddAll(v.ExecWhile(w, firsts.Get(i)(State))) END;
		RETURN res
	END ExecRepeat;

	PROCEDURE ChainOf (e: A.Expr; OUT root: Str; chain: Names): BOOLEAN;
		VAR rev: Names; i: INTEGER;
	BEGIN
		rev := A.NewNames();
		LOOP
			IF e IS A.Index THEN rev.Add(ObvStr.New("[]")); e := e(A.Index).base
			ELSIF e IS A.Field THEN rev.Add(e(A.Field).name); e := e(A.Field).base
			ELSIF e IS A.TypeGuard THEN e := e(A.TypeGuard).base
			ELSE EXIT
			END
		END;
		IF ~(e IS A.Ident) THEN root := NIL; RETURN FALSE END;
		root := e(A.Ident).name;
		FOR i := rev.len - 1 TO 0 BY -1 DO chain.Add(rev.Get(i)) END;
		RETURN TRUE
	END ChainOf;

	PROCEDURE ChainsAlias (ra: Str; ca: Names; rb: Str; cb: Names): BOOLEAN;
		VAR i: INTEGER; a, b: Str;
	BEGIN
		IF ra^ # rb^ THEN RETURN FALSE END;
		FOR i := 0 TO MIN(ca.len, cb.len) - 1 DO
			a := ca.Get(i); b := cb.Get(i);
			IF (a^ # b^) & (a^ # "[]") & (b^ # "[]") THEN RETURN FALSE END
		END;
		RETURN TRUE
	END ChainsAlias;

	PROCEDURE VarDistinct (a, b: A.Expr): Str;
	(* TASK.md 18: условие, при котором замороженные (Freeze) VAR-аргументы a и b не пересекаются; NIL — пересекаются
		всегда (одно обозначение или одно содержит другое). Разные поля — разная память (и разных объектов: типизированная
		память, ADR 0012 п. 57); a[i] и b[j] — i # j или основания не пересекаются; p^ и q^, p.f и q.f — p # q *)
		VAR d: Str;
		PROCEDURE Ptr (e: A.Expr): Str;
		BEGIN
			IF (e IS Frozen) & (e(Frozen).value IS Scalar) & (e(Frozen).value.type IS T.Pointer) THEN RETURN e(Frozen).value(Scalar).term END;
			RETURN NIL
		END Ptr;
		PROCEDURE Ne (x, y: Str): Str;
		BEGIN
			RETURN S.Not(S.App("=", x, y))
		END Ne;
		PROCEDURE Or (x, y: Str): Str;
		BEGIN
			IF y = NIL THEN RETURN x END;
			RETURN Cat("(or ", x^, " ", y^, ")")
		END Or;
	BEGIN
		IF a IS A.TypeGuard THEN RETURN VarDistinct(a(A.TypeGuard).base, b) END;
		IF b IS A.TypeGuard THEN RETURN VarDistinct(a, b(A.TypeGuard).base) END;
		IF (a IS A.Ident) & (b IS A.Ident) THEN
			IF a(A.Ident).name^ = b(A.Ident).name^ THEN RETURN NIL END;
			RETURN New("true")
		ELSIF (a IS A.Field) & (b IS A.Field) THEN
			IF a(A.Field).name^ # b(A.Field).name^ THEN RETURN New("true") END;
			IF (Ptr(a(A.Field).base) # NIL) & (Ptr(b(A.Field).base) # NIL) THEN RETURN Ne(Ptr(a(A.Field).base), Ptr(b(A.Field).base)) END;
			RETURN VarDistinct(a(A.Field).base, b(A.Field).base)
		ELSIF (a IS A.Index) & (b IS A.Index) & (a(A.Index).index IS Frozen) & (b(A.Index).index IS Frozen)
				& (a(A.Index).index(Frozen).value IS Scalar) & (b(A.Index).index(Frozen).value IS Scalar) THEN
			d := VarDistinct(a(A.Index).base, b(A.Index).base);
			RETURN Or(Ne(a(A.Index).index(Frozen).value(Scalar).term, b(A.Index).index(Frozen).value(Scalar).term), d)
		ELSIF (a IS A.Deref) & (b IS A.Deref) & (Ptr(a(A.Deref).base) # NIL) & (Ptr(b(A.Deref).base) # NIL) THEN
			RETURN Ne(Ptr(a(A.Deref).base), Ptr(b(A.Deref).base))
		END;
		RETURN NIL
	END VarDistinct;

	PROCEDURE (v: Verifier) Freeze (e: A.Expr; env: Map; asm: Names): A.Expr, NEW;
		VAR f: A.Field; ix: A.Index; fr: Frozen; base: A.Expr; val: Value; dr: A.Deref; tg: A.TypeGuard;
	BEGIN
		IF (e IS A.Ident) OR (e IS Frozen) THEN RETURN e END;
		IF e IS A.Field THEN
			base := v.Freeze(e(A.Field).base, env, asm);
			val := v.Eval(base, env, asm, Cx(FALSE));
			IF (val IS Scalar) & (val.type IS T.Pointer) THEN
				NEW(fr); fr.value := val; A.SetPos(fr, e(A.Field).base.line, e(A.Field).base.col); base := fr
			END;
			NEW(f); f.base := base; f.name := e(A.Field).name; A.SetPos(f, e.line, e.col);
			RETURN f
		ELSIF e IS A.Index THEN
			base := v.Freeze(e(A.Index).base, env, asm);
			NEW(fr); fr.value := v.Eval(e(A.Index).index, env, asm, Cx(FALSE)); A.SetPos(fr, e(A.Index).index.line, e(A.Index).index.col);
			NEW(ix); ix.base := base; ix.index := fr; A.SetPos(ix, e.line, e.col);
			RETURN ix
		ELSIF e IS A.Deref THEN
			NEW(fr); fr.value := v.Eval(e(A.Deref).base, env, asm, Cx(FALSE)); A.SetPos(fr, e(A.Deref).base.line, e(A.Deref).base.col);
			NEW(dr); dr.base := fr; A.SetPos(dr, e.line, e.col);
			RETURN dr
		ELSIF e IS A.TypeGuard THEN
			NEW(tg); tg.base := v.Freeze(e(A.TypeGuard).base, env, asm); tg.typeName := e(A.TypeGuard).typeName; A.SetPos(tg, e.line, e.col);
			RETURN tg
		END;
		RETURN e
	END Freeze;

	PROCEDURE (v: Verifier) VarAliasObligation (fargs: A.List; i, j: INTEGER; asm: Names; callee: C.ProcInfo), NEW;
	(* TASK.md 18: два VAR-аргумента, которые могут обозначать одну память (тот же корень, ObvVc.ChainsAlias), —
		обязательство «VAR arguments #i and #j of P are distinct» вместо отказа; дальше вызов проверяется при условии
		непересечения (допущение) *)
		VAR d: Str; b: Builder; e: A.Expr;
	BEGIN
		d := VarDistinct(fargs.Get(i)(A.Expr), fargs.Get(j)(A.Expr)); IF d = NIL THEN d := New("false") END;
		e := fargs.Get(j)(A.Expr);
		b := ObvStr.NewBuilder(); b.Add("VAR arguments #"); b.Int(i + 1); b.Add(" and #"); b.Int(j + 1); b.Add(" of ");
		b.AddStr(callee.name); b.Add(" are distinct (no aliasing)");
		v.AddObligation(e.line, e.col, asm, d, b.Done());
		asm.Add(d)
	END VarAliasObligation;

	PROCEDURE RootIdent (e: A.Expr): A.Ident;
	(* root_ident *)
	BEGIN
		LOOP
			IF e IS A.Field THEN e := e(A.Field).base
			ELSIF e IS A.Index THEN e := e(A.Index).base
			ELSIF e IS A.Deref THEN e := e(A.Deref).base
			ELSIF e IS A.TypeGuard THEN e := e(A.TypeGuard).base
			ELSE EXIT
			END
		END;
		IF e IS A.Ident THEN RETURN e(A.Ident) END;
		RETURN NIL
	END RootIdent;

	PROCEDURE (v: Verifier) HavocMemory (env: Map; IN suffix: ARRAY OF CHAR), NEW;
	(* чужой код мог писать по любому адресу: память SYSTEM (GET/PUT) и переменные, чей адрес брался SYSTEM.ADR
		(буфер внешнего read: ADR 0012 п. 39) *)
		VAR x: ANYPTR; i: INTEGER; k: ObvMap.Key; v2: ANYPTR; x2: LONGINT;
	BEGIN
		x := env.Get(memoryVar);
		IF (x # NIL) & (x IS Value) THEN env.Put(memoryVar, v.Havoc(x(Value), v.Hint("memory", suffix)^)) END;
		IF v.m.adrTaken # NIL THEN
			FOR i := 0 TO v.m.adrTaken.Slots() - 1 DO
				IF v.m.adrTaken.At(i, k, v2, x2) THEN
					x := env.Get(k^);
					IF (x # NIL) & (x IS Value) & ~(x IS HeapVal) & ~(x IS MemVal) THEN env.Put(k^, v.Havoc(x(Value), v.Hint(k^, suffix)^)) END
				END
			END
		END
	END HavocMemory;

	PROCEDURE (v: Verifier) AddMemory (out: Map), NEW;
	(* рамка цикла: то, что забывает HavocMemory *)
	BEGIN
		out.Put(memoryVar, NIL);
		IF v.m.adrTaken # NIL THEN C.InclKeys(out, v.m.adrTaken) END
	END AddMemory;

	PROCEDURE (v: Verifier) CallbackWrites (IN g: ARRAY OF CHAR): BOOLEAN, NEW;
	(* свою глобальную g может изменить обратный вызов из чужого кода: её пишет процедура, доступная чужому коду
		(ObvSema.ComputeEffects, callbackGlobals), или она экспортирована для записи *)
		VAR x: ANYPTR;
	BEGIN
		IF v.m.callbackGlobals = NIL THEN RETURN TRUE END;
		x := v.m.globals.Get(g);
		RETURN v.m.callbackGlobals.Has(g) OR (x # NIL) & (x IS C.VarInfo) & x(C.VarInfo).writable
	END CallbackWrites;

	PROCEDURE (v: Verifier) HavocImportedState (env: Map; callee: C.ProcInfo), NEW;
	(* _havoc_imported_state *)
		VAR n: Names; i: INTEGER; x: ANYPTR;
	BEGIN
		IF Framed(callee) THEN	(* заглушка с modifies: только заявленное (рамку проверил модуль-источник); спецификация
				метода этого модуля с modifies — свои глобальные из рамки и вся куча при HEAP (TASK.md 18) *)
			n := C.SortedKeys(callee.frame);
			FOR i := 0 TO n.len - 1 DO
				x := env.Get(n.Get(i)^);
				IF (x # NIL) & (x IS Value) & (v.m.importedVars.Has(n.Get(i)^) OR callee.ownSpec & v.m.globals.Has(n.Get(i)^)) THEN
					env.Put(n.Get(i)^, v.Havoc(x(Value), v.Hint(n.Get(i)^, "_post")^))
				END
			END;
			IF callee.frame.Has("$heap") THEN v.HavocForeign(env, Cat(v.p.name^, "_post_", callee.name^, "", "")^, ~callee.ownSpec, callee) END;
			v.HavocFields(env, Cat(v.p.name^, "_post_", callee.name^, "", "")^, callee.frame);	(* поля кучи из modifies заглушки *)
			IF callee.frame.Has(memoryVar) THEN v.HavocMemory(env, Cat("_post_", callee.name^, "", "", "")^) END;
			RETURN
		END;
		n := C.Keys(v.m.importedVars);
		FOR i := 0 TO n.len - 1 DO
			x := env.Get(n.Get(i)^);
			IF x # NIL THEN env.Put(n.Get(i)^, v.Havoc(x(Value), v.Hint(n.Get(i)^, "_post")^)) END
		END;
		IF cpDialect & ~callee.dynSpec & callee.noCallback & (callee.opaque OR (callee.contract.requires.len = 0) & (callee.contract.ensures.len = 0)) THEN
			(* nocallback (раздел 17): обратно не зовёт — свои глобальные целы; куча и память — как у вызова без контракта *)
			v.HavocForeign(env, Cat(v.p.name^, "_post_", callee.name^, "", "")^, FALSE, callee);
			v.HavocMemory(env, Cat("_post_", callee.name^, "", "", "")^)
		ELSIF cpDialect & (callee.opaque OR callee.dynSpec OR (callee.contract.requires.len = 0) & (callee.contract.ensures.len = 0)) THEN
			(* CP: импортный код без контракта может звать обратно этот модуль (методы, крючки, процедурные
				переменные) — хавок своих глобальных переменных и всей кучи. Заглушка с контрактом заявляет и рамку. *)
			n := C.Keys(v.m.globals);
			FOR i := 0 TO n.len - 1 DO
				x := env.Get(n.Get(i)^);
				IF (x # NIL) & (x IS Value) & v.CallbackWrites(n.Get(i)^) THEN env.Put(n.Get(i)^, v.Havoc(x(Value), v.Hint(n.Get(i)^, "_post")^)) END
			END;
			v.HavocForeign(env, Cat(v.p.name^, "_post_", callee.name^, "", "")^, FALSE, callee);
			v.HavocMemory(env, Cat("_post_", callee.name^, "", "", "")^)	(* буфер через SYSTEM.ADR (п. 39) *)
		ELSE v.HavocForeign(env, Cat(v.p.name^, "_post_", callee.name^, "", "")^, TRUE, callee)
		END
	END HavocImportedState;

	PROCEDURE (v: Verifier) Reentrant (): BOOLEAN, NEW;
	(* вызов чужого кода может войти в модуль снова: есть процедура, ушедшая значением (обработчик, метод, хук);
		импорт ацикличен, поэтому экспортированную процедуру без такого пути импортный модуль не вызовет *)
		VAR i: INTEGER; x: ANYPTR;
	BEGIN
		FOR i := 0 TO v.m.procOrder.len - 1 DO
			x := v.m.procs.Get(v.m.procOrder.Get(i)^);
			IF (x # NIL) & ~x(C.ProcInfo).isImported & x(C.ProcInfo).escapes THEN RETURN TRUE END
		END;
		RETURN FALSE
	END Reentrant;

	PROCEDURE (v: Verifier) ForeignKeepsGlobals (base: A.Expr; args: A.List): BOOLEAN, NEW;
	(* чужой код не пишет напрямую глобальные модуля, которые упоминает инвариант: ни приёмник, ни аргумент не начинается с них
		(VAR неизвестен), ни у одной глобальной не взят адрес (SYSTEM.ADR) *)
		VAR i: INTEGER; r: A.Ident; g: Names; nv: NameVis;
	BEGIN
		IF v.invNames = NIL THEN	(* имена в инвариантах модуля (глобальные, которые они упоминают) *)
			NEW(nv); nv.names := ObvMap.New();
			FOR i := 0 TO v.m.moduleInvariants.len - 1 DO ObvScopes.VisitExpr(v.m.moduleInvariants.Get(i)(A.Expr), nv, FALSE) END;
			FOR i := 0 TO v.m.globalInvariants.len - 1 DO ObvScopes.VisitExpr(v.m.globalInvariants.Get(i)(A.Expr), nv, FALSE) END;
			v.invNames := nv.names
		END;
		IF base # NIL THEN r := RootIdent(base); IF (r # NIL) & v.invNames.Has(r.name^) & v.m.globals.Has(r.name^) THEN RETURN FALSE END END;
		FOR i := 0 TO args.len - 1 DO
			IF ~(args.Get(i) IS A.StrLit) THEN
				r := RootIdent(args.Get(i)(A.Expr)); IF (r # NIL) & v.invNames.Has(r.name^) & v.m.globals.Has(r.name^) THEN RETURN FALSE END
			END
		END;
		IF v.m.adrTaken # NIL THEN
			g := C.Keys(v.m.globals);
			FOR i := 0 TO g.len - 1 DO IF v.m.adrTaken.Has(g.Get(i)^) & v.invNames.Has(g.Get(i)^) THEN RETURN FALSE END END
		END;
		RETURN TRUE
	END ForeignKeepsGlobals;

	(* --- обратный вызов из импорта: какие конъюнкты инварианта он может прочитать (formal-module.md, раздел 17) --- *)

	PROCEDURE FootStmts (l: A.List; nv: NameVis; VAR unknown: BOOLEAN);
	(* имена в операторах l (как ObvScopes.VisitStmtExprs, но и LOOP, WITH, переменная FOR); неизвестный оператор — unknown *)
		VAR i, j: INTEGER; s: A.Stmt; br: A.IfBranch; wb: A.WithBranch;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i)(A.Stmt);
			WITH s: A.Assign DO ObvScopes.VisitExpr(s.target, nv, FALSE); ObvScopes.VisitExpr(s.value, nv, FALSE)
			| s: A.CallStmt DO
				ObvScopes.VisitExpr(s.callee, nv, TRUE);
				FOR j := 0 TO s.args.len - 1 DO ObvScopes.VisitExpr(s.args.Get(j)(A.Expr), nv, FALSE) END
			| s: A.Assert DO ObvScopes.VisitExpr(s.cond, nv, FALSE)
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO
					br := s.branches.Get(j)(A.IfBranch); ObvScopes.VisitExpr(br.cond, nv, FALSE); FootStmts(br.body, nv, unknown)
				END;
				FootStmts(s.elseBody, nv, unknown)
			| s: A.While DO ObvScopes.VisitExpr(s.cond, nv, FALSE); FootStmts(s.body, nv, unknown)
			| s: A.Repeat DO ObvScopes.VisitExpr(s.cond, nv, FALSE); FootStmts(s.body, nv, unknown)
			| s: A.Case DO
				ObvScopes.VisitExpr(s.expr, nv, FALSE);
				FOR j := 0 TO s.branches.len - 1 DO FootStmts(s.branches.Get(j)(A.CaseBranch).body, nv, unknown) END;
				FootStmts(s.elseBody, nv, unknown)
			| s: A.For DO
				ObvScopes.VisitExpr(s.var, nv, FALSE);
				ObvScopes.VisitExpr(s.start, nv, FALSE); ObvScopes.VisitExpr(s.end, nv, FALSE); ObvScopes.VisitExpr(s.step, nv, FALSE);
				FootStmts(s.body, nv, unknown)
			| s: A.Return DO ObvScopes.VisitExpr(s.value, nv, FALSE)
			| s: A.Loop DO FootStmts(s.body, nv, unknown)
			| s: A.Exit DO
			| s: A.With DO
				FOR j := 0 TO s.branches.len - 1 DO
					wb := s.branches.Get(j)(A.WithBranch); ObvScopes.VisitExpr(wb.var, nv, FALSE); FootStmts(wb.body, nv, unknown)
				END;
				FootStmts(s.elseBody, nv, unknown)
			ELSE unknown := TRUE
			END
		END
	END FootStmts;

	PROCEDURE IsMethodName (IN n: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE n[i] # 0X DO IF n[i] = "_" THEN RETURN TRUE END; INC(i) END;
		RETURN FALSE
	END IsMethodName;

	PROCEDURE (v: Verifier) CallbackFootprint (methods: BOOLEAN; OUT all: BOOLEAN): Map, NEW;
	(* имена (глобальные модуля и не только), которые может прочитать или записать код модуля, исполняемый обратным
		вызовом из импорта: процедуры, ушедшие значением (escapes; как Reentrant), с methods — и методы модуля (вызов
		импорта без контракта, HavocImportedState), и всё, что они зовут по имени (транзитивно). Если кто-то из них
		сам зовёт чужой код (callsUnknown), к корням добавляются методы модуля. all — оценить нельзя *)
		VAR k, i, j, n: INTEGER; key: ObvMap.Key; x: ANYPTR; lx: LONGINT; p, q: C.ProcInfo; work: A.List; seen: Map;
			nv: NameVis; names: Names; own: A.List; again: BOOLEAN;
	BEGIN
		IF methods THEN k := 1 ELSE k := 0 END;
		IF v.cbFoot[k] # NIL THEN all := v.cbAll[k]; RETURN v.cbFoot[k] END;
		own := A.NewList();
		FOR i := 0 TO v.m.procs.Slots() - 1 DO
			IF v.m.procs.At(i, key, x, lx) & (x # NIL) & ~x(C.ProcInfo).isImported & ~x(C.ProcInfo).isModuleBody THEN own.Add(x) END
		END;
		REPEAT
			again := FALSE; all := FALSE;
			NEW(nv); nv.names := ObvMap.New(); seen := ObvMap.New(); work := A.NewList();
			FOR i := 0 TO own.len - 1 DO
				p := own.Get(i)(C.ProcInfo);
				IF p.escapes OR methods & (p.parent = NIL) & IsMethodName(p.name^) THEN work.Add(p); seen.Put(p.name^, NIL) END
			END;
			n := 0;
			WHILE n < work.len DO
				p := work.Get(n)(C.ProcInfo); INC(n);
				IF p.callsUnknown & ~methods THEN methods := TRUE; again := TRUE END;
				FootStmts(p.body, nv, all);
				IF p.contract # NIL THEN
					FOR j := 0 TO p.contract.requires.len - 1 DO ObvScopes.VisitExpr(p.contract.requires.Get(j)(A.Expr), nv, FALSE) END;
					FOR j := 0 TO p.contract.ensures.len - 1 DO ObvScopes.VisitExpr(p.contract.ensures.Get(j)(A.Expr), nv, FALSE) END
				END;
				names := C.Keys(nv.names);
				FOR j := 0 TO own.len - 1 DO	(* вызовы и ссылки по имени (вложенные — и по исходному имени) *)
					q := own.Get(j)(C.ProcInfo);
					IF ~seen.Has(q.name^) & (nv.names.Has(q.name^) OR (q.sourceName # NIL) & nv.names.Has(q.sourceName^)
						OR (q.parent # NIL) & (q.parent^ = p.name^)) THEN
						work.Add(q); seen.Put(q.name^, NIL)
					END
				END
			END
		UNTIL ~again;
		v.cbFoot[k] := nv.names; v.cbAll[k] := all;
		RETURN nv.names
	END CallbackFootprint;

	PROCEDURE (v: Verifier) IndependentConj (e: A.Expr; foot: Map): BOOLEAN, NEW;
	(* конъюнкт инварианта не зависит от обратных вызовов: только глобальные модуля (хотя бы одна) и константы, без
		полей, разыменований, индексов, вызовов (куча и псевдонимы), ни одна глобальная не в foot и без SYSTEM.ADR *)
		VAR cv: ConjVis; n: Names; i, g: INTEGER;
	BEGIN
		NEW(cv); cv.names := ObvMap.New(); cv.heap := FALSE;
		ObvScopes.VisitExpr(e, cv, FALSE);
		IF cv.heap THEN RETURN FALSE END;
		n := C.Keys(cv.names); g := 0;
		FOR i := 0 TO n.len - 1 DO
			IF v.m.globals.Has(n.Get(i)^) THEN
				INC(g);
				IF foot.Has(n.Get(i)^) THEN RETURN FALSE END;
				IF (v.m.adrTaken # NIL) & v.m.adrTaken.Has(n.Get(i)^) THEN RETURN FALSE END
			END
		END;
		RETURN g > 0
	END IndependentConj;

	PROCEDURE SplitConj (e: A.Expr; out: A.List);
	BEGIN
		IF (e IS A.BinOp) & (e(A.BinOp).op^ = "&") THEN SplitConj(e(A.BinOp).left, out); SplitConj(e(A.BinOp).right, out)
		ELSE out.Add(e)
		END
	END SplitConj;

	PROCEDURE (v: Verifier) SplitInvs (invs: A.List; foot: Map; keep, free: A.List), NEW;
		VAR i, j: INTEGER; parts: A.List;
	BEGIN
		FOR i := 0 TO invs.len - 1 DO
			parts := A.NewList(); SplitConj(invs.Get(i)(A.Expr), parts);
			FOR j := 0 TO parts.len - 1 DO
				IF v.IndependentConj(parts.Get(j)(A.Expr), foot) THEN free.Add(parts.Get(j)) ELSE keep.Add(parts.Get(j)) END
			END
		END
	END SplitInvs;

	PROCEDURE (v: Verifier) CheckBeforeForeign (st: State; line, col: INTEGER; what: Str), NEW;
	(* инвариант модуля перед чужим кодом, который может войти в модуль снова (formal-module.md, раздел 17) *)
	BEGIN
		v.CheckModuleInvariant(st, line, col, what^);
		v.CheckInvs(v.GInvs(), st, line, col, "global", what^)
	END CheckBeforeForeign;

	PROCEDURE (v: Verifier) AssumeAfterForeign (st: State; base: A.Expr; args: A.List), NEW;
	(* после чужого кода: вход в модуль — только через его процедуры, а они сохраняют инвариант *)
	BEGIN
		IF v.ForeignKeepsGlobals(base, args) THEN
			v.AssumeModuleInvariant(st);
			IF v.GInvs().len > 0 THEN AddAll(st.asm, v.InvTerms(v.GInvs(), st.env, st.asm)) END
		END
	END AssumeAfterForeign;

	PROCEDURE^ (v: Verifier) ExecImportedCall0 (callee: C.ProcInfo; args: A.List; env: Map; asm: Names; line, col: INTEGER): Value, NEW;

	PROCEDURE (v: Verifier) ExecImportedCall (callee: C.ProcInfo; args: A.List; env: Map; asm: Names; line, col: INTEGER): Value, NEW;
	(* exec_imported_call: контракт заглушки (requires проверяется, ensures предполагается); без заглушки
		или без контракта — селектор абстракции; хавок VAR-аргументов, импортированных переменных и
		импортированных полей кучи. Инвариант модуля (formal-module.md, раздел 17): если чужой код может войти в модуль
		снова (Reentrant; или CP-вызов без контракта и рамки — HavocImportedState считает, что он зовёт обратно), инвариант
		проверяется перед вызовом и предполагается после *)
		VAR st: State; res: Value; reent, split, all: BOOLEAN; foot: Map; keepM, keepG, free: A.List; pre, post: Names; what: Str;
			i: INTEGER; nv: NameVis;
	BEGIN
		NEW(st); st.env := env; st.asm := asm;
		reent := ~callee.dynSpec & ~callee.noCallback & ((v.m.moduleInvariants.len > 0) OR (v.m.globalInvariants.len > 0))	(* nocallback: обратно не зовёт *)
			& (v.m.exportedInvariant OR v.Reentrant() OR cpDialect & (callee.frame = NIL)
				& (callee.opaque OR (callee.contract.requires.len = 0) & (callee.contract.ensures.len = 0)));	(* как HavocImportedState *)
		split := FALSE;
		IF reent THEN	(* только конъюнкты, которые обратный вызов может прочитать *)
			foot := v.CallbackFootprint(cpDialect & (callee.frame = NIL) & (callee.opaque OR (callee.contract.requires.len = 0)
				& (callee.contract.ensures.len = 0)), all);
			IF ~all & v.m.exportedInvariant THEN	(* видимые клиентам конъюнкты читает код клиента: их имена — как прочитанные *)
				foot := ObvScopes.CopyMap(foot); NEW(nv); nv.names := foot;
				FOR i := 0 TO v.m.exportedInvs.len - 1 DO ObvScopes.VisitExpr(v.m.exportedInvs.Get(i)(A.Expr), nv, FALSE) END
			END;
			IF ~all THEN
				keepM := A.NewList(); keepG := A.NewList(); free := A.NewList();
				v.SplitInvs(v.m.moduleInvariants, foot, keepM, free); v.SplitInvs(v.GInvs(), foot, keepG, free);
				split := free.len > 0
			END
		END;
		IF split THEN
			what := Cat("call of ", callee.name^, " (imported; may call back; callback-read part)", "", "");
			v.CheckInvs(keepM, st, line, col, "module", what^); v.CheckInvs(keepG, st, line, col, "global", what^);
			pre := v.InvTerms(free, env, asm)
		ELSIF reent THEN v.CheckBeforeForeign(st, line, col, Cat("call of ", callee.name^, " (imported; may call back)", "", ""))
		END;
		res := v.ExecImportedCall0(callee, args, env, asm, line, col);
		IF split THEN
			IF v.ForeignKeepsGlobals(NIL, args) THEN	(* проверенная часть сохраняется обратными вызовами; остальную они не трогают *)
				IF keepM.len > 0 THEN AddAll(asm, v.InvTerms(keepM, env, asm)) END;
				IF keepG.len > 0 THEN AddAll(asm, v.InvTerms(keepG, env, asm)) END;
				post := v.InvTerms(free, env, asm);
				FOR i := 0 TO pre.len - 1 DO asm.Add(Cat("(=> ", pre.Get(i)^, " ", post.Get(i)^, ")")) END
			END
		ELSIF reent THEN v.AssumeAfterForeign(st, NIL, args)
		END;
		RETURN res
	END ExecImportedCall;

	PROCEDURE (v: Verifier) UntaggedArg (st: State; arg: A.Expr; val: Value; ft: T.Type; callee: C.ProcInfo): Value, NEW;
	(* массив на месте POINTER TO ARRAY процедуры другого модуля (неявный адрес, привязки C): вызываемая может писать
		в массив — он неизвестен после вызова; значение указателя неизвестно *)
		VAR root: A.Ident;
	BEGIN
		root := RootIdent(arg);
		IF (root = NIL) OR ~st.env.Has(root.name^) OR v.m.importedVars.Has(root.name^) THEN
			Fail("an array passed as POINTER TO ARRAY (implicit address) must be a variable of this module", arg.line, arg.col);
			RETURN NIL
		END;
		v.Write(st, arg, v.Havoc(val, Cat(v.p.name^, "_post_", callee.name^, "", "")^), TRUE);
		IF ~Ok() THEN RETURN NIL END;
		RETURN v.Fresh(ft, "adr", st.asm, NIL)
	END UntaggedArg;

	PROCEDURE (v: Verifier) ExecImportedCall0 (callee: C.ProcInfo; args: A.List; env: Map; asm: Names; line, col: INTEGER): Value, NEW;
		VAR st: State; sel, term, lenOv: Str; i: INTEGER; arg: A.Expr; val, fresh, res: Value; root: A.Ident; b: Builder;
			f: T.Param; vals, fargs: A.List; preEnv, postEnv, full: Map; req: A.Expr; hs: Names; hm, ha: INTEGER;
	BEGIN
		NEW(st); st.env := env; st.asm := asm;
		IF callee.opaque THEN
			v.HavocBegin(asm, hs, hm, ha); v.HavocClosed(env);
			b := ObvStr.NewBuilder(); b.Add("call of "); b.AddStr(callee.name); b.Add(" at line "); b.Int(line);
			b.Add(" (no stub: signature and effects unknown)");
			sel := v.b.NewAbstraction(b.Done()^);
			FOR i := 0 TO args.len - 1 DO
				arg := args.Get(i)(A.Expr);
				IF ~(arg IS A.StrLit) THEN
					val := v.Eval(arg, env, asm, Cx(TRUE));
					IF ~Ok() THEN RETURN NIL END;
					root := RootIdent(arg);
					IF (root = NIL) & v.HavocSysVarArg(st, arg, Cat("_post_", callee.name^, "", "", "")^) THEN
					ELSIF (root # NIL) & env.Has(root.name^) & ~v.m.importedVars.Has(root.name^) THEN
						fresh := v.Havoc(val, Cat(v.p.name^, "_post_", callee.name^, "", "")^);
						v.Write(st, arg, fresh, TRUE);
						IF ~Ok() THEN RETURN NIL END
					END
				END
			END;
			asm.Add(sel);
			v.HavocImportedState(env, callee);
			v.HavocEnd(asm, hs, hm, ha, ObvIvl.hImported, callee.name, line, col);
			RETURN NIL
		END;
		IF args.len # callee.params.len THEN Fail("wrong number of arguments", line, col); RETURN NIL END;
		vals := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); arg := args.Get(i)(A.Expr);
			IF f.byVar & (RootIdent(arg) = NIL) & (Sm.SysVarArg(arg, req) > 0) THEN val := v.EvalSysVarArg(arg, f.type, env, asm)
			ELSE
				val := v.EvalArg(arg, f.type, env, asm, TRUE, NIL);
				IF ~Ok() THEN RETURN NIL END;
				IF ~f.byVar & UntaggedArrPtr(f.type) & (val IS ArrVal) & (val.type IS T.Array)
					& T.ElemCompatible(f.type(T.Pointer).arr.elem, val.type(T.Array).elem) THEN
					val := v.UntaggedArg(st, arg, val, f.type, callee); IF ~Ok() THEN RETURN NIL END
				END;
				IF ~FormalAccepts(f, val) THEN ArgTypeFail(f, val, arg.line, arg.col); RETURN NIL END;
				IF f.byVar & (RootIdent(arg) = NIL) THEN Fail("a VAR argument must be a variable designator", arg.line, arg.col); RETURN NIL END
			END;
			IF ~Ok() THEN RETURN NIL END;
			vals.Add(val)
		END;
		fargs := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			IF callee.params.Get(i)(T.Param).byVar & (RootIdent(args.Get(i)(A.Expr)) # NIL) THEN fargs.Add(v.Freeze(args.Get(i)(A.Expr), env, asm))
			ELSE fargs.Add(args.Get(i))
			END
		END;
		IF ~Ok() THEN RETURN NIL END;
		IF callee.dynSpec THEN	(* метод по спецификации: тело — любое переопределение, может войти в модуль снова *)
			v.CheckModuleInvariant(st, line, col, Cat("call of ", callee.name^, "", "", "")^);
			v.CheckGlobalInvariant(st, line, col, Cat("call of ", callee.name^, "", "", "")^)
		END;
		preEnv := ObvScopes.CopyMap(v.GlobalsWithMemory(env));
		FOR i := 0 TO callee.params.len - 1 DO preEnv.Put(callee.params.Get(i)(T.Param).name^, vals.Get(i)) END;
		FOR i := 0 TO callee.contract.requires.len - 1 DO
			req := callee.contract.requires.Get(i)(A.Expr);
			term := RequireBool(v.Eval(req, preEnv, asm, SpecCx(NIL, NIL, callee.consts)), req);
			b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(callee.name);
			v.AddObligation(line, col, asm, term, b.Done())
		END;
		IF ~Ok() THEN RETURN NIL END;
		v.HavocBegin(asm, hs, hm, ha); v.HavocClosed(env);
		IF (callee.contract.requires.len = 0) & (callee.contract.ensures.len = 0) THEN
			b := ObvStr.NewBuilder(); b.Add("call of "); b.AddStr(callee.name); b.Add(" at line "); b.Int(line);
			b.Add(" (stub without contract)");
			asm.Add(v.b.NewAbstraction(b.Done()^))
		END;
		v.HavocImportedState(env, callee);
		postEnv := ObvMap.New();
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); val := vals.Get(i)(Value);
			IF ~f.byVar THEN postEnv.Put(f.name^, val)
			ELSE
				lenOv := NIL; IF val IS ArrVal THEN lenOv := val(ArrVal).length END;
				fresh := v.Fresh(val.type, v.Hint(f.name^, Cat("_post_", callee.name^, "", "", "")^)^, NIL, lenOv);
				v.AddPointerFacts(fresh, env, FALSE, asm);
				IF ~v.HavocSysVarArg(st, fargs.Get(i)(A.Expr), Cat("_post_", callee.name^, "", "", "")^) THEN
					v.Write(st, fargs.Get(i)(A.Expr), fresh, TRUE)
				END;
				IF ~Ok() THEN RETURN NIL END;
				postEnv.Put(f.name^, fresh)
			END
		END;
		res := NIL;
		IF callee.ret # NIL THEN
			res := v.Fresh(callee.ret, v.Hint(callee.name^, "_result")^, NIL, NIL);
			v.AddPointerFacts(res, env, FALSE, asm)
		END;
		v.HavocEnd(asm, hs, hm, ha, ObvIvl.hImported, callee.name, line, col);
		IF callee.contract.ensures.len > 0 THEN
			full := ObvScopes.CopyMap(v.GlobalsWithMemory(env));
			FOR i := 0 TO callee.params.len - 1 DO
				f := callee.params.Get(i)(T.Param); full.Put(f.name^, postEnv.Get(f.name^))
			END;
			FOR i := 0 TO callee.contract.ensures.len - 1 DO
				req := callee.contract.ensures.Get(i)(A.Expr);
				asm.Add(RequireBool(v.Eval(req, full, asm, SpecCx(preEnv, res, callee.consts)), req))
			END
		END;
		IF callee.dynSpec THEN v.AssumeModuleInvariant(st); v.AssumeGlobalInvariant(st) END;
		RETURN res
	END ExecImportedCall0;

	PROCEDURE (v: Verifier) HavocMethodCall (callee: A.Expr; args: A.List; st: State; line, col: INTEGER), NEW;
	(* --dialect cp, --safety: оператор-вызов метода без статической привязки (x.M(…), тип импортный или метод
		открыт). Тело неизвестно: приёмник-указатель не NIL (BlackBox трапит до тела), затем хавок как у вызова
		импортной процедуры без контракта — приёмник и аргументы-обозначения (VAR неизвестен), свои глобальные
		и импортные переменные, вся куча. ObvSema.NoteMethod даёт ту же рамку вызывающим. *)
		VAR base, arg: A.Expr; recv, val, fresh: Value; i: INTEGER; root: A.Ident; n: Names; x: ANYPTR; hint: Str; inv: BOOLEAN;
			hs: Names; hm, ha: INTEGER;
	BEGIN
		base := callee(A.Field).base;
		hint := Cat(v.p.name^, "_post_", callee(A.Field).name^, "", "");
		inv := (v.m.moduleInvariants.len > 0) OR (v.m.globalInvariants.len > 0);
		IF inv THEN v.CheckBeforeForeign(st, line, col, Cat("call of method ", callee(A.Field).name^, " (may call back)", "", "")) END;
		recv := v.Eval(base, st.env, st.asm, Cx(TRUE));
		IF ~Ok() THEN RETURN END;
		IF (recv IS Scalar) & (recv.type IS T.Pointer) THEN v.NilCheck(recv(Scalar).term, base.line, base.col, st.asm, TRUE) END;
		FOR i := 0 TO args.len - 1 DO
			arg := args.Get(i)(A.Expr);
			IF ~(arg IS A.StrLit) THEN val := v.Eval(arg, st.env, st.asm, Cx(TRUE)); IF ~Ok() THEN RETURN END END
		END;
		root := RootIdent(base);
		v.HavocBegin(st.asm, hs, hm, ha); v.HavocClosed(st.env);
		IF (recv IS RecVal) & (root # NIL) & st.env.Has(root.name^) & ~v.m.importedVars.Has(root.name^) THEN
			v.Write(st, base, v.Havoc(recv, hint^), TRUE); IF ~Ok() THEN RETURN END
		END;
		FOR i := 0 TO args.len - 1 DO
			arg := args.Get(i)(A.Expr);
			IF ~(arg IS A.StrLit) & ~(arg IS A.CallExpr) THEN
				root := RootIdent(arg);
				IF (root # NIL) & st.env.Has(root.name^) & ~v.m.importedVars.Has(root.name^) THEN
					val := v.Eval(arg, st.env, st.asm, Cx(FALSE));
					IF ~Ok() THEN RETURN END;
					fresh := v.Havoc(val, hint^);
					v.Write(st, arg, fresh, TRUE);
					IF ~Ok() THEN RETURN END
				END
			END
		END;
		n := C.Keys(v.m.importedVars); AddAll(n, C.Keys(v.m.globals));
		FOR i := 0 TO n.len - 1 DO
			x := st.env.Get(n.Get(i)^);
			IF (x # NIL) & (x IS Value) & (v.m.importedVars.Has(n.Get(i)^) OR v.CallbackWrites(n.Get(i)^)) THEN st.env.Put(n.Get(i)^, v.Havoc(x(Value), v.Hint(n.Get(i)^, "_post")^)) END
		END;
		v.methName := callee(A.Field).name; v.HavocForeign(st.env, hint^, FALSE, NIL); v.methName := NIL;
		v.HavocMemory(st.env, "_post_method");
		st.asm.Add(v.b.NewAbstraction(Cat("call of method ", callee(A.Field).name^, " (dynamic dispatch: body unknown)", "", "")^));
		v.HavocEnd(st.asm, hs, hm, ha, ObvIvl.hMethod, callee(A.Field).name, line, col);
		IF inv THEN	(* приёмник-указатель передан значением: переменную-приёмник чужой код не меняет *)
			IF recv IS RecVal THEN v.AssumeAfterForeign(st, base, args) ELSE v.AssumeAfterForeign(st, NIL, args) END
		END
	END HavocMethodCall;

	PROCEDURE (v: Verifier) ExecCall0 (calleeE: A.Expr; args: A.List; st: State; line, col: INTEGER), NEW;
		VAR callee: C.ProcInfo; vals, chains, roots, fargs: A.List; i, j: INTEGER; f: T.Param; val, res, post: Value; root: Str;
			chain: Names; preG, preEnv, postEnv, oldEnv, postVals: Map; req: A.Expr; term: Str; b: Builder;
			havoc: Map; names, forget: Names; name: Str; x: ANYPTR; arg: A.Expr; lenOv: Str; rb: T.Name; hs: Names; hm, ha: INTEGER;
	BEGIN
		IF ~(calleeE IS A.Ident) THEN Fail("method calls are not supported", calleeE.line, calleeE.col); RETURN END;
		callee := Sm.ResolveProcName(v.m, calleeE(A.Ident).name, calleeE.line, calleeE.col);
		IF ~Ok() OR (callee = NIL) THEN RETURN END;
		IF callee.isImported THEN res := v.ExecImportedCall(callee, args, st.env, st.asm, line, col); RETURN END;
		IF callee.isModuleBody THEN Fail("cannot call the module body", calleeE.line, calleeE.col); RETURN END;
		IF args.len # callee.params.len THEN Fail("wrong number of arguments", line, col); RETURN END;
		vals := A.NewList(); chains := A.NewList(); roots := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); arg := args.Get(i)(A.Expr);
			val := v.EvalArg(arg, f.type, st.env, st.asm, TRUE, NIL);
			IF ~Ok() THEN RETURN END;
			IF ~FormalAccepts(f, val) THEN ArgTypeFail(f, val, arg.line, arg.col); RETURN END;
			IF f.byVar THEN
				chain := A.NewNames();
				IF Sm.OnHeap(v.m, v.p, arg) THEN root := New("$heap")
				ELSIF ~ChainOf(arg, root, chain) THEN Fail("a VAR argument must be a variable designator", arg.line, arg.col); RETURN
				END;
				chains.Add(chain); roots.Add(T.Box(root))
			ELSE chains.Add(NIL); roots.Add(NIL)
			END;
			vals.Add(val)
		END;
		fargs := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			IF callee.params.Get(i)(T.Param).byVar THEN fargs.Add(v.Freeze(args.Get(i)(A.Expr), st.env, st.asm))
			ELSE fargs.Add(args.Get(i))
			END
		END;
		IF ~Ok() THEN RETURN END;
		FOR i := 0 TO callee.params.len - 1 DO
			IF roots.Get(i) # NIL THEN
				FOR j := i + 1 TO callee.params.len - 1 DO
					IF (roots.Get(j) # NIL) & ChainsAlias(roots.Get(i)(T.Name).s, chains.Get(i)(Names),
							roots.Get(j)(T.Name).s, chains.Get(j)(Names)) THEN
						v.VarAliasObligation(fargs, i, j, st.asm, callee); IF ~Ok() THEN RETURN END
					END
				END
			END
		END;
		v.VarGlobalObligations(callee, args, roots, vals, st.env, st.asm, line, col, FALSE, forget); IF ~Ok() THEN RETURN END;
		v.RecursionTermination(callee, vals, st.env, st.asm, line, col); IF ~Ok() THEN RETURN END;
		FOR i := 0 TO vals.len - 1 DO v.AssertInvariantsOfValue(vals.Get(i)(Value), st.env, st.asm, line, col, TRUE) END;
		preG := v.GlobalsWithMemory(st.env);
		IF EntryPoint(callee) THEN v.CheckModuleInvariant(st, line, col, Cat("call of ", callee.name^, "", "", "")^) END;
		v.noGInv := callee.bodyOnly;
		v.CheckGlobalInvariant(st, line, col, Cat("call of ", callee.name^, "", "", "")^);
		v.noGInv := FALSE;
		preEnv := ObvScopes.CopyMap(preG);
		FOR i := 0 TO callee.params.len - 1 DO preEnv.Put(callee.params.Get(i)(T.Param).name^, vals.Get(i)) END;
		FOR i := 0 TO callee.contract.requires.len - 1 DO
			req := callee.contract.requires.Get(i)(A.Expr);
			term := RequireBool(v.Eval(req, preEnv, st.asm, SpecCx(NIL, NIL, callee.consts)), req);
			b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(callee.name);
			v.AddObligation(line, col, st.asm, term, b.Done())
		END;
		IF ~Ok() THEN RETURN END;
		v.HavocBegin(st.asm, hs, hm, ha); v.HavocClosed(st.env);
		havoc := C.NewSet(); C.InclKeys(havoc, callee.modified);
		FOR i := 0 TO callee.params.len - 1 DO
			IF (roots.Get(i) # NIL) & v.m.globals.Has(roots.Get(i)(T.Name).s^) THEN havoc.Put(roots.Get(i)(T.Name).s^, NIL) END
		END;
		names := C.SortedKeys(havoc);
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i); x := v.m.globals.Get(name^);
			b := ObvStr.NewBuilder(); b.Add("_post_"); b.AddStr(callee.name);
			IF x = NIL THEN
				IF name^ = memoryVar THEN (* writes_memory: ниже *)
				ELSIF st.env.Has(name^) & ~v.p.locals.Has(name^) & ~IsParam(v.p, name^) THEN
					st.env.Put(name^, v.Havoc(Get(st.env, name^), v.Hint(name^, b.Done()^)^))
				ELSIF st.env.Has(name^) & callee.outer.Has(name^) THEN
					st.env.Put(name^, v.Havoc(Get(st.env, name^), v.Hint(name^, b.Done()^)^))
				END
			ELSE
				st.env.Put(name^, v.Fresh(x(C.VarInfo).type, v.Hint(name^, b.Done()^)^, NIL, NIL))
			END
		END;
		IF callee.writesHeap THEN v.HavocCalleeHeap(st.env, Cat(v.p.name^, "_post_", callee.name^, "", "")^, callee) END;
		IF callee.writesMemory THEN
			x := st.env.Get(memoryVar);
			IF (x = NIL) OR ~(x IS MemVal) THEN Fail("SYSTEM memory is not available in this verification context", line, col); RETURN END;
			st.env.Put(memoryVar, v.Havoc(x(Value), v.Hint("memory", Cat("_post_", callee.name^, "", "", "")^)^))
		END;
		postVals := ObvMap.New();
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); arg := fargs.Get(i)(A.Expr);
			IF ~f.byVar THEN postVals.Put(f.name^, vals.Get(i))
			ELSE
				root := roots.Get(i)(T.Name).s;
				IF v.m.globals.Has(root^) THEN
					post := v.Eval(arg, st.env, st.asm, Cx(TRUE));
					RequireValue(f.type, post, arg);
					postVals.Put(f.name^, post)
				ELSE
					val := vals.Get(i)(Value); lenOv := NIL;
					IF val IS ArrVal THEN lenOv := val(ArrVal).length END;
					b := ObvStr.NewBuilder(); b.Add("_post_"); b.AddStr(callee.name);
					post := v.Fresh(val.type, v.Hint(f.name^, b.Done()^)^, NIL, lenOv);
					v.Write(st, arg, post, TRUE);
					postVals.Put(f.name^, post)
				END
			END;
			IF ~Ok() THEN RETURN END
		END;
		postEnv := v.GlobalsWithMemory(st.env);
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); postEnv.Put(f.name^, postVals.Get(f.name^))
		END;
		oldEnv := ObvScopes.CopyMap(preG);
		FOR i := 0 TO callee.params.len - 1 DO oldEnv.Put(callee.params.Get(i)(T.Param).name^, vals.Get(i)) END;
		res := NIL;
		IF callee.ret # NIL THEN
			b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Char("_"); b.AddStr(callee.name); b.Add("_result");
			res := v.Fresh(callee.ret, b.Done()^, NIL, NIL)
		END;
		v.HavocEnd(st.asm, hs, hm, ha, ObvIvl.hCall, callee.name, line, col);
		FOR i := 0 TO callee.contract.ensures.len - 1 DO
			req := callee.contract.ensures.Get(i)(A.Expr);
			st.asm.Add(RequireBool(v.Eval(req, postEnv, st.asm, SpecCx(oldEnv, res, callee.consts)), req))
		END;
		IF EntryPoint(callee) THEN v.AssumeModuleInvariant(st) END;
		v.AssumeGlobalInvariant(st);
		FOR i := 0 TO names.len - 1 DO
			x := st.env.Get(names.Get(i)^);
			IF x # NIL THEN v.AssumeInvariantsOfValue(x(Value), st.env, st.asm) END
		END;
		FOR i := 0 TO callee.params.len - 1 DO
			IF callee.params.Get(i)(T.Param).byVar THEN
				root := roots.Get(i)(T.Name).s; chain := chains.Get(i)(Names);
				post := v.Eval(fargs.Get(i)(A.Expr), st.env, st.asm, Cx(FALSE));
				v.AssumeInvariantsOfValue(post, st.env, st.asm);
				IF (chain.len > 0) & ~v.m.globals.Has(root^) & st.env.Has(root^) & ~v.ImplicitOpen(root^) & ~v.open.Has(root^) THEN
					v.AssertInvariantsOfValue(Get(st.env, root^), st.env, st.asm, line, col, TRUE)
				END
			END
		END;
		IF res # NIL THEN v.AssumeInvariantsOfValue(res, st.env, st.asm) END
	END ExecCall0;

	PROCEDURE (v: Verifier) ExecNew (target: A.Expr; pt: T.Pointer; st: State; OUT addr: Str), NEW;
	(* exec_new: новый объект по адресу heap_top + k; поля-указатели NIL, прочие неизвестны *)
		VAR r: T.Record; b: Builder; x: ANYPTR; fl: A.List; i: INTEGER; f: T.Field; oi: Sm.ObjectInvariant; hm: HeapVal;
	BEGIN
		r := pt.target;
		b := ObvStr.NewBuilder(); b.Add("(+ "); b.AddStr(v.heapTop); b.Char(" "); b.Int(v.allocCount); b.Char(")"); addr := b.Done();
		INC(v.allocCount);
		x := st.env.Get(tagVar);
		IF (x # NIL) & (x IS HeapVal) THEN
			b := ObvStr.NewBuilder(); b.Add("(store "); b.AddStr(x(HeapVal).term); b.Char(" "); b.AddStr(addr); b.Char(" "); b.Int(TypeId(r));
			b.Char(")");
			st.env.Put(tagVar, NewHeap(b.Done(), x(HeapVal).sort))
		END;
		fl := Fields(r);
		FOR i := 0 TO fl.len - 1 DO
			f := fl.Get(i)(T.Field); v.NilPointerLeaves(st.env, DeclaringRecord(r, f.name^), f.name, f.type, addr)
		END;
		oi := PackedFor(r);
		IF (oi # NIL) & st.env.Has(ClosedKey(oi)^) THEN	(* TASK.md 16: новый объект открыт (ни разу не упакован) *)
			hm := HeapMap(st.env, ClosedKey(oi));
			st.env.Put(ClosedKey(oi)^, NewHeap(Cat("(store ", hm.term^, " ", addr^, " false)"), hm.sort))
		END;
		v.Write(st, target, NewScalar(addr, pt), FALSE)
	END ExecNew;

	PROCEDURE (v: Verifier) ExplicitInvariantCall (s: A.CallStmt; st: State): BOOLEAN, NEW;
		VAR x: ANYPTR; declared: T.Record; val: Value; info: Sm.InvariantInfo; terms: Names; i: INTEGER;
	BEGIN
		IF v.safety OR ~(s.callee IS A.Ident) THEN RETURN FALSE END;	(* --safety: процедура инварианта — обычный код *)
		x := v.m.invariantProcs.Get(s.callee(A.Ident).name^);
		IF x = NIL THEN RETURN FALSE END;
		IF s.args.len # 1 THEN Fail("type invariant procedure takes exactly one argument", s.line, s.col); RETURN TRUE END;
		declared := x(Sm.InvariantInfo).record;
		val := v.Eval(s.args.Get(0)(A.Expr), st.env, st.asm, Cx(TRUE));
		IF ~Ok() THEN RETURN TRUE END;
		IF ~(val IS RecVal) OR ~val.type(T.Record).Extends(declared) THEN Fail("invariant procedure expects a record", s.line, s.col); RETURN TRUE END;
		info := v.InvariantFor(val.type);
		terms := v.EvaluateInvariant(info, val, st.env, st.asm);
		FOR i := 0 TO terms.len - 1 DO
			v.AddObligation(s.line, s.col, st.asm, terms.Get(i), Cat("type invariant ", info.record.name^, "", "", ""))
		END;
		AddAll(st.asm, terms);
		RETURN TRUE
	END ExplicitInvariantCall;

	PROCEDURE^ (v: Verifier) ExecStmt (s: A.Stmt; st: State): A.List, NEW;

	PROCEDURE One (st: State): A.List;
		VAR l: A.List;
	BEGIN
		l := A.NewList(); l.Add(st);
		RETURN l
	END One;

	PROCEDURE (v: Verifier) ExecReturn (s: A.Return; st: State): A.List, NEW;
		VAR res: Value;
	BEGIN
		IF (v.inlineStack.len > 0) & (s.value # NIL) THEN
			(* встроенная функция: результат — вызывающему *)
			res := v.Eval(s.value, st.env, st.asm, Cx(TRUE));
			IF Ok() THEN RequireValue(v.p.ret, res, s.value) END;
			IF Ok() THEN res := v.Narrow(v.p.ret, res, s.line, s.col, st.asm, TRUE) END;
			st.env.Put(resultVar, res);
			RETURN One(st)
		END;
		IF v.p.isModuleBody THEN Fail("RETURN is not allowed in the module body", s.line, s.col); RETURN A.NewList() END;
		res := NIL;
		IF v.p.ret = NIL THEN
			IF s.value # NIL THEN Fail("procedure has no return type; RETURN must not have a value", s.line, s.col); RETURN A.NewList() END
		ELSE
			IF s.value = NIL THEN Fail("function must return a value", s.line, s.col); RETURN A.NewList() END;
			res := v.Eval(s.value, st.env, st.asm, Cx(TRUE));
			RequireValue(v.p.ret, res, s.value);
			IF Ok() THEN res := v.Narrow(v.p.ret, res, s.line, s.col, st.asm, TRUE) END
		END;
		IF Ok() THEN v.CheckPostconditions(st, res, s.line, s.col) END;
		RETURN A.NewList()
	END ExecReturn;

	PROCEDURE (v: Verifier) ExecStringAssignment (s: A.Assign; target: ArrVal; st: State), NEW;
	(* exec_string_assignment: символы и 0X *)
		VAR text, term, goal: Str; n, i, code: INTEGER; at: T.Array; b: Builder;
	BEGIN
		text := s.value(A.StrLit).value; n := ObvStr.Len(text^); at := target.type(T.Array);
		IF ~T.IsPrimKind(at.elem, T.char) THEN Fail("a string can only be assigned to an ARRAY OF CHAR", s.line, s.col); RETURN END;
		IF at.open THEN
			b := ObvStr.NewBuilder(); b.Add("(<= "); b.Int(n + 1); b.Char(" "); b.AddStr(target.length); b.Char(")"); goal := b.Done();
			v.AddObligation(s.line, s.col, st.asm, goal, New("string fits into array"));
			st.asm.Add(goal)
		ELSIF n + 1 > at.length THEN
			b := ObvStr.NewBuilder(); b.Add("string too long in assignment: "); b.Int(n); b.Add(" + 1 > "); b.Int(at.length);
			T.FailB(b, s.line, s.col); RETURN
		END;
		term := target.term;
		FOR i := 0 TO n DO
			IF i < n THEN code := ORD(text[i]) ELSE code := 0 END;
			IF code > T.charMax THEN Fail("string literal contains a character outside 0X..0FFX", s.line, s.col); RETURN END;
			b := ObvStr.NewBuilder(); b.Add("(store "); b.AddStr(term); b.Char(" "); b.Int(i); b.Char(" "); b.Int(code); b.Char(")");
			term := b.Done()
		END;
		v.Write(st, s.target, NewArr(term, target.length, at), at.open)
	END ExecStringAssignment;

	PROCEDURE (v: Verifier) OpenArrayAssignment (s: A.Assign; val: ArrVal; st: State): Value, NEW;
	(* open_array_assignment: a := b, b — открытый массив *)
		VAR tv: Value; target: ArrVal; goal, name, k: Str; b: Builder;
	BEGIN
		tv := v.Eval(s.target, st.env, st.asm, Cx(FALSE));
		IF ~Ok() OR ~(tv IS ArrVal) OR tv.type(T.Array).open THEN RETURN val END;
		target := tv(ArrVal);
		IF ~T.ElemCompatible(target.type(T.Array).elem, val.type(T.Array).elem) THEN RETURN val END;
		goal := Cat("(<= ", val.length^, " ", target.length^, ")");
		v.AddObligation(s.line, s.col, st.asm, goal, New("source array fits into destination"));
		st.asm.Add(goal);
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_copy");
		name := v.b.Declare(b.Done()^, Sort(target.type)^);
		k := v.FreshQ();
		b := ObvStr.NewBuilder(); b.Add("(forall (("); b.AddStr(k); b.Add(" Int)) (= (select "); b.AddStr(name); b.Char(" "); b.AddStr(k);
		b.Add(") (ite (and (<= 0 "); b.AddStr(k); b.Add(") (< "); b.AddStr(k); b.Char(" "); b.AddStr(val.length); b.Add(")) (select ");
		b.AddStr(val.term); b.Char(" "); b.AddStr(k); b.Add(") (select "); b.AddStr(target.term); b.Char(" "); b.AddStr(k); b.Add("))))");
		st.asm.Add(b.Done());
		RETURN NewArr(name, target.length, target.type)
	END OpenArrayAssignment;

	PROCEDURE TrapCode* (s: A.Assert): INTEGER;
	(** код трапа ASSERT(c, n) CP: из code (после ObvRolesCP) или из литерала trap; 0 — нет *)
	BEGIN
		IF s.code # 0 THEN RETURN s.code END;
		IF (s.trap # NIL) & (s.trap IS A.IntLit) & (s.trap(A.IntLit).value > 0) & (s.trap(A.IntLit).value < 10000) THEN
			RETURN SHORT(s.trap(A.IntLit).value)
		END;
		RETURN 0
	END TrapCode;

	PROCEDURE LeadingPre (body: A.List; s: A.Assert): BOOLEAN;
	(* s — среди ведущих ASSERT тела и с кодом предусловия 20..59 *)
		VAR i, k: INTEGER;
	BEGIN
		k := TrapCode(s);
		IF (body = NIL) OR (k < 20) OR (k > 59) THEN RETURN FALSE END;
		i := 0;
		WHILE (i < body.len) & (body.Get(i) IS A.Assert) DO
			IF body.Get(i) = s THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END LeadingPre;

	PROCEDURE (v: Verifier) ExecSysUpdate (s: A.CallStmt; st: State): A.List, NEW;
	(* --dialect cp: INC/DEC/INCL/EXCL(SYSTEM.VAL(T, d), …) — запись в d через переосмысление (ADR 0012 п. 41):
		временная $sysargN := SYSTEM.VAL(T, d) (значение типа T, как в выражении), над ней — обычный INC/… со всеми
		проверками (переполнение), затем она удаляется, а d забывается (хавок всего корня d или кучи). *)
		VAR tmp: A.Expr; val: Value; b: Builder; name: Str; c: A.CallStmt; i, k: INTEGER; res: A.List; x: State;
	BEGIN
		tmp := s.args.Get(0)(A.Expr);
		val := v.Eval(tmp, st.env, st.asm, Cx(TRUE));
		IF ~Ok() THEN RETURN One(st) END;
		INC(sysTemps); b := ObvStr.NewBuilder(); b.Add("$sysarg"); b.Int(sysTemps); name := b.Done();
		st.env.Put(name^, val);
		NEW(c); c^ := s^; c.args := A.NewList(); c.args.Add(A.NewIdent(name, tmp.line, tmp.col));
		FOR i := 1 TO s.args.len - 1 DO c.args.Add(s.args.Get(i)) END;
		res := v.ExecStmt(c, st);
		IF ~Ok() THEN RETURN res END;
		FOR k := 0 TO res.len - 1 DO
			x := res.Get(k)(State);
			IF x.env.Delete(name^) THEN END;
			IF v.HavocSysVarArg(x, tmp, "_sysupd") THEN END
		END;
		RETURN res
	END ExecSysUpdate;

	PROCEDURE (v: Verifier) ExecStmt (s: A.Stmt; st: State): A.List, NEW;
		VAR val: Value; t: T.Type; role: INTEGER; err: ObvErrors.Error; term: Str; asg: A.Assign; bin: A.BinOp; sysInner: A.Expr;
			amount: A.Expr; ilit: A.IntLit; name: Str; op: ARRAY 2 OF CHAR; c: Ctx; pt: T.Proc; lit: A.StrLit;
			sl: A.SetLit; se: A.SetElem; b: Builder; callee: C.ProcInfo; ap: T.Pointer; lenTerm: Str;
	BEGIN
		IF ~Ok() THEN RETURN A.NewList() END;
		IF gSafety & QueryOver(gProcQ0) THEN Fail("query budget exhausted (--query-budget)", s.line, s.col); RETURN A.NewList() END;
		IF gSafety & WorkOver(gProcW0) THEN Fail("work budget exhausted (--work-budget)", s.line, s.col); RETURN A.NewList() END;
		IF gSafety & ModQueryOver(60) THEN Fail("module budget exhausted (--module-query-budget/--module-work-budget)", s.line, s.col); RETURN A.NewList() END;
		IF gSafety & (OverBudget(gProcStart) OR GenLate()) THEN Fail("time budget exhausted (--budget/--deadline)", s.line, s.col); RETURN A.NewList() END;
		WITH s: A.Assign DO
			lit := v.AsStringLiteral(s.value, st.env, FALSE);
			IF (lit = NIL) & (s.value IS A.Ident) THEN
				t := Sm.DesignatorType(v.m, v.p, s.target);
				IF ~Ok() THEN RETURN One(st) END;
				IF CharArray(t) THEN lit := v.AsStringLiteral(s.value, st.env, TRUE) END
			END;
			IF lit # NIL THEN NEW(asg); asg.target := s.target; asg.value := lit; A.SetPos(asg, s.line, s.col); s := asg END;
			IF s.value IS A.StrLit THEN
				val := v.Eval(s.target, st.env, st.asm, Cx(FALSE));
				IF ~Ok() THEN RETURN One(st) END;
				IF val IS ArrVal THEN v.ExecStringAssignment(s, val(ArrVal), st); RETURN One(st) END
			END;
			val := v.Eval(s.value, st.env, st.asm, Cx(TRUE));
			IF ~Ok() THEN RETURN One(st) END;
			IF (val IS ArrVal) & val.type(T.Array).open THEN val := v.OpenArrayAssignment(s, val(ArrVal), st) END;
			IF ~Ok() THEN RETURN One(st) END;
			IF (val IS Scalar) & ((val.type IS T.Proc) OR (val.type = T.nilT)) THEN
				t := Sm.DesignatorType(v.m, v.p, s.target);
				IF ~Ok() THEN RETURN One(st) END;
				IF t = NIL THEN t := v.Eval(s.target, st.env, st.asm, Cx(FALSE)).type END;
				IF (t # NIL) & (t IS T.Proc) THEN
					v.CheckProcFlow(t(T.Proc), val, s.value);
					val := NewScalar(val(Scalar).term, t)
				END
			END;
			v.Write(st, s.target, val, FALSE);
			v.CheckAssignmentInvariants(st, s.target);
			RETURN One(st)
		| s: A.Assert DO
			IF PackKind(s) # 0 THEN v.ExecPack(s, st); RETURN One(st) END;
			IF s.ghost & (s.tag # NIL) & (s.tag^ = "check") THEN
				(* экземпляр леммы (вызов леммы в IF Formal.check, ObvFormal): лемма — отдельное обязательство, от которого
					зависят все обязательства модуля (AddLemmaFacts); экземпляр предполагается. --safety лемм не знает: пропуск *)
				IF ~v.safety THEN
					c := Cx(FALSE); c.allowSpec := TRUE; c.spec := TRUE;
					term := RequireBool(v.Eval(s.cond, st.env, st.asm, c), s.cond);
					IF Ok() THEN st.asm.Add(term) END
				END;
				RETURN One(st)
			END;
			IF s.ghost & (s.tag # NIL) & (ObvStr.Len(s.tag^) > 10) & (ObvStr.Sub(s.tag^, 0, 10)^ = "ownership:") THEN
				(* владение (ObvFormal, TASK.md 13.10): призрачная проверка права, метка — сама проверка *)
				c := Cx(TRUE); c.allowSpec := TRUE;
				term := RequireBool(v.Eval(s.cond, st.env, st.asm, c), s.cond);
				IF Ok() THEN v.AddObligation(s.line, s.col, st.asm, term, s.tag) END;
				RETURN One(st)
			END;
			IF s.ghost & (s.tag # NIL) & (ObvStr.Len(s.tag^) > 8) & (ObvStr.Sub(s.tag^, 0, 8)^ = "machine:") THEN
				(* машины состояний (ObvFormal, TASK.md 16.4): призрачная проверка (Formal.RefinesInit), метка — тег *)
				c := Cx(TRUE); c.allowSpec := TRUE; c.spec := TRUE;
				term := RequireBool(v.Eval(s.cond, st.env, st.asm, c), s.cond);
				IF Ok() THEN
					v.AddObligation(s.line, s.col, st.asm, term, s.tag);
					IF ~Prefix(s.tag^, "machine: dual") THEN st.asm.Add(term) END	(* двойственность (16.2): FALSE не глушит следующие *)
				END;
				RETURN One(st)
			END;
			IF s.ghost & (s.tag # NIL) & (ObvStr.Len(s.tag^) > 6) & (ObvStr.Sub(s.tag^, 0, 6)^ = "range:") THEN
				(* диапазон (ObvFormal, TASK.md 13.11): запись в обозначение типа с диапазоном — обязательство, затем допущение *)
				c := Cx(TRUE); c.allowSpec := TRUE;
				term := RequireBool(v.Eval(s.cond, st.env, st.asm, c), s.cond);
				IF Ok() THEN v.AddObligation(s.line, s.col, st.asm, term, s.tag); st.asm.Add(term) END;
				RETURN One(st)
			END;
			IF s.ghost & (s.tag # NIL) & (ObvStr.Len(s.tag^) > 15) & (ObvStr.Sub(s.tag^, 0, 15)^ = "ownership-fact:") THEN
				(* владение (ObvFormal, 13.10): допущение на входе (разделяемый и исключительный заёмы — разные объекты) *)
				c := Cx(FALSE); c.allowSpec := TRUE;
				term := RequireBool(v.Eval(s.cond, st.env, st.asm, c), s.cond);
				IF Ok() THEN st.asm.Add(term) END;
				RETURN One(st)
			END;
			IF s.ghost & (s.tag # NIL) & (ObvStr.Len(s.tag^) > 11) & (ObvStr.Sub(s.tag^, 0, 11)^ = "range-fact:") THEN
				(* диапазон: чтение глобальной, поля, элемента типа с диапазоном — допущение (все записи проверены);
					без обязательств самого вычисления (индекс, NIL — проверяет оператор, который читает) *)
				c := Cx(FALSE); c.allowSpec := TRUE;
				term := RequireBool(v.Eval(s.cond, st.env, st.asm, c), s.cond);
				IF Ok() THEN st.asm.Add(term) END;
				RETURN One(st)
			END;
			ObvRoles.AssertRole(s, role, err);
			(* --safety: каждый ASSERT — проверка времени выполнения, и помеченный как инвариант цикла *)
			IF (err # NIL) & ~v.safety THEN IF T.Ok() THEN T.SetErr(err) END; RETURN One(st) END;
			c := Cx(TRUE); c.allowSpec := TRUE;
			val := v.Eval(s.cond, st.env, st.asm, c);
			term := RequireBool(val, s.cond);
			IF cpDialect & v.safety & (v.inlineStack.len = 0) & LeadingPre(v.p.body, s) THEN
				(* предусловие CP: трап здесь — нарушение контракта вызывающим, не ошибка модуля; при встраивании
					вызова (inlineStack # {}) это проверка в точке вызова *)
				IF Ok() THEN st.asm.Add(term) END;
				RETURN One(st)
			END;
			IF s.tag # NIL THEN v.AddObligation(s.line, s.col, st.asm, term, Cat("ASSERT (", s.tag^, ")", "", ""))
			ELSE v.AddObligation(s.line, s.col, st.asm, term, New("ASSERT"))
			END;
			RETURN One(st)
		| s: A.If DO RETURN v.ExecIf(s, st)
		| s: A.While DO RETURN v.ExecWhile(s, st)
		| s: A.Case DO RETURN v.ExecCase(s, st)
		| s: A.For DO RETURN v.ExecFor(s, st)
		| s: A.Repeat DO RETURN v.ExecRepeat(s, st)
		| s: A.CallStmt DO
			IF (s.callee IS A.Ident) & C.IsBuiltinProcedure(s.callee(A.Ident).name^, v.m.procs) THEN
				name := s.callee(A.Ident).name;
				IF name^ = "NEW" THEN
					IF (s.args.len < 1) OR (s.args.len > 2) THEN Fail("NEW expects one argument", s.line, s.col); RETURN One(st) END;
					val := v.Eval(s.args.Get(0)(A.Expr), st.env, st.asm, Cx(FALSE));
					IF ~Ok() THEN RETURN One(st) END;
					IF ~((val IS Scalar) & (val.type IS T.Pointer) & (val.type(T.Pointer).target # NIL)) THEN
						Fail("NEW needs a pointer variable", s.line, s.col); RETURN One(st)
					END;
					ap := val.type(T.Pointer);
					IF ap.arr = NIL THEN
						IF s.args.len # 1 THEN Fail("NEW expects one argument", s.line, s.col); RETURN One(st) END;
						v.ExecNew(s.args.Get(0)(A.Expr), ap, st, term);
						RETURN One(st)
					END;
					(* NEW(p, n), p: POINTER TO ARRAY OF T: n >= 0 (иначе трап), p^ длины n; NEW(p) — массив фиксированной длины *)
					IF ap.arr.open # (s.args.len = 2) THEN Fail("NEW of a POINTER TO ARRAY: wrong number of lengths", s.line, s.col); RETURN One(st) END;
					IF s.args.len = 2 THEN
						term := RequireInt(v.Eval(s.args.Get(1)(A.Expr), st.env, st.asm, Cx(TRUE)), s.args.Get(1)(A.Expr));
						IF ~Ok() THEN RETURN One(st) END;
						v.AddObligation(s.line, s.col, st.asm, Cat("(>= ", term^, " 0)", "", ""), New("NEW length is non-negative"));
						st.asm.Add(Cat("(>= ", term^, " 0)", "", ""))
					ELSE term := ArrLen(ap.arr)
					END;
					lenTerm := term;
					v.ExecNew(s.args.Get(0)(A.Expr), ap, st, term);
					IF Ok() THEN v.HeapStoreField(st.env, ap.target, New(T.lenField), term, NewScalar(lenTerm, T.intT), s.line, s.col) END;
					RETURN One(st)
				END;
				IF cpDialect & ((name^ = "INC") OR (name^ = "DEC") OR (name^ = "INCL") OR (name^ = "EXCL")) & (s.args.len > 0)
					& (RootIdent(s.args.Get(0)(A.Expr)) = NIL) & (Sm.SysVarArg(s.args.Get(0)(A.Expr), sysInner) = 2) THEN
					RETURN v.ExecSysUpdate(s, st)
				END;
				IF (name^ = "INCL") OR (name^ = "EXCL") THEN
					IF s.args.len # 2 THEN Fail(Cat(name^, " expects two arguments", "", "", "")^, s.line, s.col); RETURN One(st) END;
					val := v.Eval(s.args.Get(0)(A.Expr), st.env, st.asm, Cx(FALSE));
					IF ~Ok() THEN RETURN One(st) END;
					IF Kind(val) # T.set THEN Fail(Cat("first argument of ", name^, " must be a SET variable", "", "")^, s.line, s.col); RETURN One(st) END;
					NEW(se); se.first := s.args.Get(1)(A.Expr); se.last := NIL;
					NEW(sl); sl.elements := A.NewList(); sl.elements.Add(se); A.SetPos(sl, s.line, s.col);
					IF name^ = "INCL" THEN op := "+" ELSE op := "-" END;
					bin := A.NewBinOp(ObvStr.New(op), s.args.Get(0)(A.Expr), sl, s.line, s.col);
					NEW(asg); asg.target := s.args.Get(0)(A.Expr); asg.value := bin; A.SetPos(asg, s.line, s.col);
					RETURN v.ExecStmt(asg, st)
				END;
				IF (name^ = "PACK") OR (name^ = "UNPK") THEN
					IF s.args.len # 2 THEN Fail(Cat(name^, " expects two arguments", "", "", "")^, s.line, s.col); RETURN One(st) END;
					v.Write(st, s.args.Get(0)(A.Expr), v.OpaqueReal(), FALSE);
					IF ~Ok() THEN RETURN One(st) END;
					val := v.Eval(s.args.Get(1)(A.Expr), st.env, st.asm, Cx(TRUE));
					IF ~Ok() THEN RETURN One(st) END;
					IF name^ = "UNPK" THEN
						b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_unpk");
						v.Write(st, s.args.Get(1)(A.Expr), v.Fresh(T.intT, b.Done()^, NIL, NIL), FALSE)
					ELSE term := RequireInt(val, s.args.Get(1)(A.Expr))
					END;
					RETURN One(st)
				END;
				IF (name^ # "INC") & (name^ # "DEC") THEN
					Fail(Cat("predeclared procedure ", name^, " is not supported", "", "")^, s.line, s.col); RETURN One(st)
				END;
				IF (s.args.len < 1) OR (s.args.len > 2) THEN Fail("INC/DEC expects one or two arguments", s.line, s.col); RETURN One(st) END;
				val := v.Eval(s.args.Get(0)(A.Expr), st.env, st.asm, Cx(FALSE));
				term := RequireInt(val, s.args.Get(0)(A.Expr));
				IF ~Ok() THEN RETURN One(st) END;
				IF s.args.len = 2 THEN amount := s.args.Get(1)(A.Expr)
				ELSE NEW(ilit); ilit.value := 1; A.SetPos(ilit, s.line, s.col); amount := ilit
				END;
				IF name^ = "INC" THEN op := "+" ELSE op := "-" END;
				bin := A.NewBinOp(ObvStr.New(op), s.args.Get(0)(A.Expr), amount, s.line, s.col);
				NEW(asg); asg.target := s.args.Get(0)(A.Expr); asg.value := bin; A.SetPos(asg, s.line, s.col);
				RETURN v.ExecStmt(asg, st)
			END;
			IF v.ExplicitInvariantCall(s, st) THEN RETURN One(st) END;
			IF (s.callee IS A.Field) & (s.callee(A.Field).base IS A.Ident) & (s.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
				v.ExecSystem(s, st); RETURN One(st)
			END;
			pt := v.CalleeProcType(s.callee, st.env);
			IF ~Ok() THEN RETURN One(st) END;
			IF pt # NIL THEN
				val := v.ExecIndirectCall(s.callee, pt, s.args, st.env, st.asm, s.line, s.col);
				RETURN One(st)
			END;
			IF v.safety THEN
				IF cpDialect & (s.callee IS A.Field) THEN v.HavocMethodCall(s.callee, s.args, st, s.line, s.col); RETURN One(st) END;
				IF ~(s.callee IS A.Ident) THEN Fail("method calls are not supported", s.callee.line, s.callee.col); RETURN One(st) END;
				callee := Sm.ResolveProcName(v.m, s.callee(A.Ident).name, s.callee.line, s.callee.col);
				IF Ok() & (callee # NIL) THEN val := v.InlineCall(callee, s.args, st.env, st.asm, s.line, s.col) END;
				RETURN One(st)
			END;
			v.ExecCall(s.callee, s.args, st, s.line, s.col);
			RETURN One(st)
		| s: A.Return DO RETURN v.ExecReturn(s, st)
		ELSE
			Fail("unsupported statement", s.line, s.col); RETURN A.NewList()
		END
	END ExecStmt;

	PROCEDURE (v: Verifier) ExecBlock (stmts: A.List; st: State): A.List, NEW;
		VAR states, next: A.List; i, j, k: INTEGER; saved: Map; ok: BOOLEAN;
	BEGIN
		states := One(st);
		v.CheckWindows(stmts, st); IF ~Ok() THEN RETURN states END;
		saved := ObvScopes.CopyMap(v.open);
		FOR i := 0 TO stmts.len - 1 DO
			k := PackKind(stmts.Get(i));
			IF (k = 1) OR (k = 3) THEN v.open.Put(WindowName(stmts.Get(i))^, NIL) END;
			next := A.NewList();
			FOR j := 0 TO states.len - 1 DO next.AddAll(v.ExecStmt(stmts.Get(i)(A.Stmt), states.Get(j)(State))) END;
			states := next;
			IF (k = 2) OR (k = 4) THEN ok := v.open.Delete(WindowName(stmts.Get(i))^) END;
			IF (states.len = 0) OR ~Ok() THEN v.open := saved; RETURN states END
		END;
		v.open := saved;
		RETURN states
	END ExecBlock;


	(* --- режим --safety (ADR 0009): слияние путей, циклы, Houdini, встраивание --------- *)

	PROCEDURE StatementCount (body: A.List): INTEGER;
	(* statement_count: число операторов с вложенными *)
		VAR i, j, n: INTEGER; x: ANYPTR;
	BEGIN
		n := 0;
		FOR i := 0 TO body.len - 1 DO
			x := body.Get(i); INC(n);
			WITH x: A.If DO
				FOR j := 0 TO x.branches.len - 1 DO INC(n, StatementCount(x.branches.Get(j)(A.IfBranch).body)) END;
				INC(n, StatementCount(x.elseBody))
			| x: A.Case DO
				FOR j := 0 TO x.branches.len - 1 DO INC(n, StatementCount(x.branches.Get(j)(A.CaseBranch).body)) END;
				INC(n, StatementCount(x.elseBody))
			| x: A.While DO INC(n, StatementCount(x.body))
			| x: A.Repeat DO INC(n, StatementCount(x.body))
			| x: A.For DO INC(n, StatementCount(x.body))
			ELSE
			END
		END;
		RETURN n
	END StatementCount;

	PROCEDURE^ TypeEq (a, b: T.Type): BOOLEAN;

	PROCEDURE SameArrayType* (a, b: T.Type): BOOLEAN;
	BEGIN
		RETURN TypeEq(a, b)
	END SameArrayType;

	PROCEDURE AllFieldsOf* (r: T.Record): A.List;
	(** all_fields: поля записи с базовыми *)
	BEGIN
		RETURN Fields(r)
	END AllFieldsOf;

	PROCEDURE TypeEq (a, b: T.Type): BOOLEAN;
	(* равенство dataclass Python: массивы — по длине и элементу, прочее — тождество *)
	BEGIN
		IF a = b THEN RETURN TRUE END;
		IF (a # NIL) & (b # NIL) & (a IS T.Array) & (b IS T.Array) THEN
			RETURN (a(T.Array).open = b(T.Array).open) & (a(T.Array).length = b(T.Array).length) & TypeEq(a(T.Array).elem, b(T.Array).elem)
		END;
		RETURN FALSE
	END TypeEq;

	PROCEDURE ValEq (a, b: Value): BOOLEAN;
	(* a == b для значений (dataclass) *)
		VAR fl: A.List; i: INTEGER; f: T.Field; x, y: ANYPTR;
	BEGIN
		IF a = b THEN RETURN TRUE END;
		IF (a = NIL) OR (b = NIL) THEN RETURN FALSE END;
		IF (a IS Scalar) & (b IS Scalar) THEN RETURN (a(Scalar).term^ = b(Scalar).term^) & TypeEq(a.type, b.type)
		ELSIF (a IS MemVal) & (b IS MemVal) THEN RETURN a(MemVal).term^ = b(MemVal).term^
		ELSIF (a IS HeapVal) & (b IS HeapVal) THEN RETURN (a(HeapVal).term^ = b(HeapVal).term^) & (a(HeapVal).sort^ = b(HeapVal).sort^)
		ELSIF (a IS ArrVal) & (b IS ArrVal) THEN
			IF (a(ArrVal).length^ # b(ArrVal).length^) OR ~TypeEq(a.type, b.type) THEN RETURN FALSE END;
			IF (a(ArrVal).cols = NIL) # (b(ArrVal).cols = NIL) THEN RETURN FALSE END;
			IF a(ArrVal).cols = NIL THEN RETURN a(ArrVal).term^ = b(ArrVal).term^ END;
			fl := Fields(InnermostRecord(a.type));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				IF ~ValEq(Get(a(ArrVal).cols, f.name^), Get(b(ArrVal).cols, f.name^)) THEN RETURN FALSE END
			END;
			RETURN TRUE
		ELSIF (a IS RecVal) & (b IS RecVal) THEN
			IF (a.type # b.type) OR (a(RecVal).inexact # b(RecVal).inexact) THEN RETURN FALSE END;
			fl := Fields(a.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				x := a(RecVal).fields.Get(f.name^); y := b(RecVal).fields.Get(f.name^);
				IF (x = NIL) OR (y = NIL) THEN IF x # y THEN RETURN FALSE END
				ELSIF ~ValEq(x(Value), y(Value)) THEN RETURN FALSE
				END
			END;
			RETURN TRUE
		END;
		RETURN FALSE
	END ValEq;

	PROCEDURE (v: Verifier) FreshLike (val: Value; IN hint: ARRAY OF CHAR): Value, NEW;
	(* fresh_like: свежие константы той же формы, без фактов *)
		VAR fl: A.List; i: INTEGER; f: T.Field; fields: Map; b: Builder; mv: MemVal; x: ANYPTR;
	BEGIN
		WITH val: HeapVal DO RETURN NewHeap(v.b.Declare(hint, val.sort^), val.sort)
		| val: Scalar DO RETURN NewScalar(v.b.Declare(hint, Sort(val.type)^), val.type)
		| val: MemVal DO NEW(mv); mv.term := v.b.Declare(hint, "(Array Int Int)"); RETURN mv
		| val: ArrVal DO
			IF val.cols # NIL THEN
				fl := Fields(InnermostRecord(val.type)); fields := ObvMap.New();
				FOR i := 0 TO fl.len - 1 DO
					f := fl.Get(i)(T.Field);
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
					fields.Put(f.name^, v.FreshLike(Get(val.cols, f.name^), b.Done()^))
				END;
				RETURN NewRecArr(fields, val.length, val.type)
			END;
			RETURN NewArr(v.b.Declare(hint, Sort(val.type)^), val.length, val.type)
		| val: RecVal DO
			fl := Fields(val.type(T.Record)); fields := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field); x := val.fields.Get(f.name^);
				IF x # NIL THEN
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
					fields.Put(f.name^, v.FreshLike(x(Value), b.Done()^))
				END
			END;
			RETURN NewRec(fields, val.type, val.inexact)
		ELSE
			Fail("unsupported value in a join", 0, 0); RETURN Dummy()
		END
	END FreshLike;

	PROCEDURE (v: Verifier) MergeStates (states: A.List; baseLen: INTEGER; IN hint: ARRAY OF CHAR; keys: Names): State, NEW;
	(** merge_states: одно состояние с дизъюнкцией путей; различающиеся значения — свежие константы *)
		VAR first, st: State; names, diff, parts, disj, asm: Names; env, fresh: Map; i, j, k: INTEGER; name: Str; x: ANYPTR;
			all: BOOLEAN; dummy: A.Ident; b: Builder;
	BEGIN
		first := states.Get(0)(State);
		IF states.len = 1 THEN RETURN first END;
		IF keys # NIL THEN names := keys
		ELSE
			names := A.NewNames(); keys := C.SortedKeys(first.env);
			FOR i := 0 TO keys.len - 1 DO
				all := TRUE;
				FOR j := 1 TO states.len - 1 DO IF ~states.Get(j)(State).env.Has(keys.Get(i)^) THEN all := FALSE END END;
				IF all THEN names.Add(keys.Get(i)) END
			END
		END;
		env := ObvMap.New(); diff := A.NewNames(); fresh := ObvMap.New();
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i); x := first.env.Get(name^);
			IF x # NIL THEN
				env.Put(name^, x);
				all := TRUE;
				FOR j := 1 TO states.len - 1 DO
					IF ~ValEq(Get(states.Get(j)(State).env, name^), x(Value)) THEN all := FALSE END
				END;
				IF ~all THEN
					diff.Add(name);
					b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Char("_"); b.AddStr(name); b.Char("_"); b.Add(hint);
					fresh.Put(name^, v.FreshLike(x(Value), b.Done()^)); env.Put(name^, fresh.Get(name^))
				END
			END
		END;
		dummy := NewIdent("join", v.p.line, v.p.col);
		disj := A.NewNames();
		FOR j := 0 TO states.len - 1 DO
			st := states.Get(j)(State); parts := A.NewNames();
			FOR k := baseLen TO st.asm.len - 1 DO parts.Add(v.Shrink(st.asm.Get(k))) END;
			FOR i := 0 TO diff.len - 1 DO
				name := diff.Get(i);
				parts.Add(v.Shrink(v.ValueEquality(Get(fresh, name^), Get(st.env, name^), dummy)))
			END;
			disj.Add(v.Shrink(S.And(parts)));
			IF ~Ok() THEN RETURN first END
		END;
		asm := PrefixNames(first.asm, baseLen);	(* курсор: слияние — новый узел под точкой ветвления *)
		name := S.Or(disj);
		(* CP: дизъюнкция путей вложенных циклов и ветвлений растёт (CityMap: NEW в ObvStr.Builder давал NIL) —
			имя с определением вместо копии в каждом следующем слиянии *)
		IF cpDialect & (ObvStr.Len(name^) > compactJoinChars) THEN name := v.Define(name, T.boolT, "Bool") END;
		asm.Add(name);
		RETURN NewState(env, asm)
	END MergeStates;

	PROCEDURE SameKeys (a, b: Map): BOOLEAN;
		VAR ka: Names; i: INTEGER;
	BEGIN
		IF a.Count() # b.Count() THEN RETURN FALSE END;
		ka := C.Keys(a);
		FOR i := 0 TO ka.len - 1 DO IF ~b.Has(ka.Get(i)^) THEN RETURN FALSE END END;
		RETURN TRUE
	END SameKeys;

	PROCEDURE (v: Verifier) JoinBranches (results: A.List; baseLen: INTEGER; IN hint: ARRAY OF CHAR): A.List, NEW;
	(** join_branches: --safety сливает пути после IF/CASE в одно состояние *)
		VAR i: INTEGER; first: State;
	BEGIN
		IF ~v.safety OR (results.len < 2) OR ~Ok() THEN RETURN results END;
		first := results.Get(0)(State);
		FOR i := 1 TO results.len - 1 DO IF ~SameKeys(first.env, results.Get(i)(State).env) THEN RETURN results END END;
		FOR i := 0 TO results.len - 1 DO IF results.Get(i)(State).asm.len < baseLen THEN RETURN results END END;
		RETURN One(v.MergeStates(results, baseLen, hint, NIL))
	END JoinBranches;

	PROCEDURE NewSafeInv (cond: A.Expr; line, col: INTEGER; ghost: BOOLEAN; key: Str): SafeInv;
		VAR i: SafeInv;
	BEGIN
		NEW(i); i.cond := cond; i.line := line; i.col := col; i.ghost := ghost; i.key := key; i.proved := FALSE;
		RETURN i
	END NewSafeInv;

	PROCEDURE (v: Verifier) MarkVariantCandidate (sc: SafeContract; count: INTEGER), NEW;
		VAR o: Obligation;
	BEGIN
		IF (sc.vkey # NIL) & (v.obligations.len > count) THEN
			o := v.obligations.Get(v.obligations.len - 1)(Obligation);
			o.candKey := sc.vkey; o.candKeep := TRUE;
			o.label := Cat(o.label^, " (inferred decreases ", sc.vtext^, ")", "")
		END
	END MarkVariantCandidate;

	PROCEDURE (v: Verifier) InvTerm (inv: SafeInv; env: Map; asm: Names): Str, NEW;
		VAR old: Map;
	BEGIN
		old := NIL; IF inv.ghost THEN old := v.oldEnv END;
		RETURN RequireBool(v.Eval(inv.cond, env, asm, SpecCx(old, NIL, NIL)), inv.cond)
	END InvTerm;

	PROCEDURE Conj (e: A.Expr; out: A.List);
	BEGIN
		IF (e IS A.BinOp) & (e(A.BinOp).op^ = "&") THEN Conj(e(A.BinOp).left, out); Conj(e(A.BinOp).right, out)
		ELSE out.Add(e)
		END
	END Conj;

	PROCEDURE (v: Verifier) FlagGuard (cond: A.Expr; st: State): Str, NEW;
	(** --dialect cp: конъюнкция флагов условия цикла (b, ~b; так CpLower сводит досрочный RETURN и EXIT) в
		состоянии st, NIL — флагов нет. Ложный флаг после тела — выход из цикла, поэтому вариант обязан убывать
		только при истинных флагах (условие в целом может быть истинно лишь тогда). *)
		VAR parts: A.List; i: INTEGER; e, id: A.Expr; x: ANYPTR; t, out: Str;
	BEGIN
		parts := A.NewList(); out := NIL;
		IF (cond IS A.BinOp) & (cond(A.BinOp).op^ = "&") THEN Conj(cond, parts) ELSE parts.Add(cond) END;
		FOR i := 0 TO parts.len - 1 DO
			e := parts.Get(i)(A.Expr); id := e;
			IF (e IS A.UnOp) & (e(A.UnOp).op^ = "~") THEN id := e(A.UnOp).operand END;
			IF id IS A.Ident THEN
				x := st.env.Get(id(A.Ident).name^);
				IF (x # NIL) & (x IS Scalar) & (Kind(x(Value)) = T.bool) THEN
					t := RequireBool(v.Eval(e, st.env, st.asm, Cx(FALSE)), e);
					IF ~Ok() THEN RETURN NIL END;
					IF out = NIL THEN out := t ELSE out := S.App("and", out, t) END
				END
			END
		END;
		RETURN out
	END FlagGuard;

	PROCEDURE (v: Verifier) ExecWhileContractS (s: A.While; st: State; sc: SafeContract): A.List, NEW;
	(** exec_while_contract режима --safety: инварианты с candidate_key, доказанные Houdini пропускаются *)
		VAR i, j, count, vl, vc: INTEGER; inv: SafeInv; term, cond, vh, vf, flags: Str; head, exit, body, fin: State; mod: Map;
			names: Names; name: Str; x: ANYPTR; finals, res: A.List; lbl: Str; hs: Names; hm, ha: INTEGER;
	BEGIN
		res := A.NewList();
		FOR i := 0 TO sc.invs.len - 1 DO
			inv := sc.invs.Get(i)(SafeInv);
			IF ~inv.proved THEN
				term := v.InvTerm(inv, st.env, st.asm);
				IF inv.key = NIL THEN lbl := New("loop invariant entry") ELSE lbl := Cat("inferred loop invariant entry ", inv.key^, "", "", "") END;
				count := v.obligations.len;
				v.AddObligation(inv.line, inv.col, st.asm, term, lbl);
				IF (inv.key # NIL) & (v.obligations.len > count) THEN v.obligations.Get(count)(Obligation).candKey := inv.key END
			END
		END;
		IF ~Ok() THEN RETURN res END;
		head := Clone(st);
		mod := v.ModifiedVars(sc.body); names := C.SortedKeys(mod);
		IF ~Ok() THEN RETURN res END;
		v.HavocBegin(head.asm, hs, hm, ha);
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i); x := head.env.Get(name^);
			IF x # NIL THEN head.env.Put(name^, v.Havoc(x(Value), v.Hint(name^, "_loop")^)) END
		END;
		v.HavocEnd(head.asm, hs, hm, ha, ObvIvl.hLoop, NIL, s.line, s.col);
		v.AssumeInitOnce(head);	(* выводимые инварианты модуля верны в любой точке процедуры: после хавока цикла снова *)
		FOR i := 0 TO sc.invs.len - 1 DO head.asm.Add(v.InvTerm(sc.invs.Get(i)(SafeInv), head.env, head.asm)) END;
		vh := NIL; vl := s.line; vc := s.col;
		IF sc.variant # NIL THEN
			IF sc.vl > 0 THEN vl := sc.vl; vc := sc.vc END;
			vh := RequireInt(v.Eval(sc.variant, head.env, head.asm, Cx(FALSE)), sc.variant)
		END;
		cond := RequireBool(v.Eval(s.cond, head.env, head.asm, Cx(TRUE)), s.cond);
		IF ~Ok() THEN RETURN res END;
		exit := Clone(head); exit.asm.Add(S.Not(cond));
		body := Clone(head); body.asm.Add(cond);
		IF vh # NIL THEN
			count := v.obligations.len;
			v.AddObligation(vl, vc, body.asm, Cat("(>= ", vh^, " 0)", "", ""), New("loop variant non-negative"));
			v.MarkVariantCandidate(sc, count)
		END;
		finals := v.ExecBlock(sc.body, body);
		FOR j := 0 TO finals.len - 1 DO
			fin := finals.Get(j)(State);
			FOR i := 0 TO sc.invs.len - 1 DO
				inv := sc.invs.Get(i)(SafeInv);
				IF ~inv.proved THEN
					term := v.InvTerm(inv, fin.env, fin.asm);
					IF inv.key = NIL THEN lbl := New("loop invariant preservation")
					ELSE lbl := Cat("inferred loop invariant preservation ", inv.key^, "", "", "")
					END;
					count := v.obligations.len;
					v.AddObligation(inv.line, inv.col, fin.asm, term, lbl);
					IF (inv.key # NIL) & (v.obligations.len > count) THEN v.obligations.Get(count)(Obligation).candKey := inv.key END
				END
			END;
			IF vh # NIL THEN
				vf := RequireInt(v.Eval(sc.variant, fin.env, fin.asm, Cx(FALSE)), sc.variant);
				term := S.App("<", vf, vh);
				IF cpDialect THEN
					flags := v.FlagGuard(s.cond, fin);
					IF flags # NIL THEN term := S.App("or", S.Not(flags), term) END
				END;
				count := v.obligations.len;
				v.AddObligation(vl, vc, fin.asm, term, New("loop variant decreases"));
				v.MarkVariantCandidate(sc, count)
			END
		END;
		res.Add(exit);
		RETURN res
	END ExecWhileContractS;

	PROCEDURE (v: Verifier) ProvedAll (asms: A.List; goals: Names; ok: POINTER TO ARRAY OF BOOLEAN), NEW;
	(* _proved_all: quick_valid, последовательно *)
		VAR i, t: INTEGER;
	BEGIN
		t := houdiniQueryMs; IF (gSolver.timeoutMs > 0) & (gSolver.timeoutMs < t) THEN t := gSolver.timeoutMs END;
		FOR i := 0 TO goals.len - 1 DO ok[i] := gSolver.QuickValid(v.b, asms.Get(i)(Names), goals.Get(i), t) END
	END ProvedAll;

	PROCEDURE (v: Verifier) EntryHolds (st: State; cands: A.List): A.List, NEW;
		VAR i: INTEGER; c: SafeInv; asm, q: Names; term: Str; kept, asms, out: A.List; goals: Names; ok: POINTER TO ARRAY OF BOOLEAN;
	BEGIN
		kept := A.NewList(); asms := A.NewList(); goals := A.NewNames(); out := A.NewList();
		FOR i := 0 TO cands.len - 1 DO
			c := cands.Get(i)(SafeInv);
			asm := CopyNames(st.asm);
			term := RequireBool(v.Eval(c.cond, st.env, asm, SpecCx(NIL, NIL, NIL)), c.cond);
			IF T.Ok() THEN
				q := v.RelevantFacts(asm, term); AddAll(q, asm);
				asms.Add(q); goals.Add(term); kept.Add(c)
			ELSE T.SetErr(NIL)	(* SemanticError кандидата: кандидат отброшен *)
			END
		END;
		IF goals.len = 0 THEN RETURN out END;
		NEW(ok, goals.len); v.ProvedAll(asms, goals, ok);
		FOR i := 0 TO kept.len - 1 DO IF ok[i] THEN out.Add(kept.Get(i)) END END;
		RETURN out
	END EntryHolds;

	PROCEDURE NewBin (IN op: ARRAY OF CHAR; l, r: A.Expr; line, col: INTEGER): A.BinOp;
	BEGIN
		RETURN A.NewBinOp(ObvStr.New(op), l, r, line, col)
	END NewBin;

	PROCEDURE NilAt (line, col: INTEGER): A.NilLit;
		VAR n: A.NilLit;
	BEGIN
		NEW(n); A.SetPos(n, line, col);
		RETURN n
	END NilAt;

	PROCEDURE ExprKey (e: A.Expr): Str;
		VAR b: Builder; err: ObvErrors.Error;
	BEGIN
		b := ObvStr.NewBuilder(); ObvPrinter.ExprToSource(e, b, err);
		IF (err # NIL) & (e IS A.NilLit) THEN RETURN New("NIL") END;
		RETURN b.Done()
	END ExprKey;

	PROCEDURE (v: Verifier) IsLocal (IN name: ARRAY OF CHAR): BOOLEAN, NEW;
	BEGIN
		RETURN v.p.locals.Has(name) OR IsParam(v.p, name)
	END IsLocal;

	PROCEDURE (v: Verifier) PointerWalks (s: A.While; vs, fs: Names; ends: A.List), NEW;
	(* _pointer_walks: обход списка v := v.f по локальному указателю; концы — NIL и X из «v # X» условия.
		Отступление: концы из Reach объектных инвариантов (_object_invariant_ends) не добавляются. *)
		VAR all, conj, todo: A.List; i, j, k: INTEGER; x: ANYPTR; asg: A.Assign; base: A.Expr; wv, wf: Names; c: A.BinOp;
			e: A.Expr; seen: BOOLEAN; key: Str;
	BEGIN
		IF v.m.procs.Has("Reach") THEN RETURN END;
		all := ObvScopes.AllStmts(s.body); wv := A.NewNames(); wf := A.NewNames();
		FOR i := 0 TO all.len - 1 DO
			x := all.Get(i);
			IF (x IS A.Assign) & (x(A.Assign).target IS A.Ident) & (x(A.Assign).value IS A.Field) THEN
				asg := x(A.Assign);
				IF v.IsLocal(asg.target(A.Ident).name^) THEN
					base := asg.value(A.Field).base;
					IF base IS A.Deref THEN base := base(A.Deref).base END;
					IF (base IS A.Ident) & (base(A.Ident).name^ = asg.target(A.Ident).name^) THEN
						seen := FALSE;
						FOR k := 0 TO wv.len - 1 DO
							IF (wv.Get(k)^ = asg.target(A.Ident).name^) & (wf.Get(k)^ = asg.value(A.Field).name^) THEN seen := TRUE END
						END;
						IF ~seen THEN wv.Add(asg.target(A.Ident).name); wf.Add(asg.value(A.Field).name) END
					END
				END
			END
		END;
		IF wv.len = 0 THEN RETURN END;
		conj := A.NewList(); todo := A.NewList(); todo.Add(s.cond);
		WHILE todo.len > 0 DO
			e := todo.Pop()(A.Expr);
			IF (e IS A.BinOp) & (e(A.BinOp).op^ = "&") THEN todo.Add(e(A.BinOp).left); todo.Add(e(A.BinOp).right)
			ELSE conj.Add(e)
			END
		END;
		FOR k := 0 TO wv.len - 1 DO
			vs.Add(wv.Get(k)); fs.Add(wf.Get(k)); ends.Add(NilAt(s.line, s.col));
			FOR j := 0 TO conj.len - 1 DO
				IF (conj.Get(j) IS A.BinOp) & (conj.Get(j)(A.BinOp).op^ = "#") THEN
					c := conj.Get(j)(A.BinOp);
					IF (c.left IS A.Ident) & (c.left(A.Ident).name^ = wv.Get(k)^) & ~(c.right IS A.NilLit) THEN
						vs.Add(wv.Get(k)); fs.Add(wf.Get(k)); ends.Add(c.right)
					ELSIF (c.right IS A.Ident) & (c.right(A.Ident).name^ = wv.Get(k)^) & ~(c.left IS A.NilLit) THEN
						vs.Add(wv.Get(k)); fs.Add(wf.Get(k)); ends.Add(c.left)
					END
				END
			END
		END
	END PointerWalks;

	PROCEDURE Call3 (IN fn: ARRAY OF CHAR; a, b, c: A.Expr; line, col: INTEGER): A.CallExpr;
		VAR e: A.CallExpr;
	BEGIN
		NEW(e); e.callee := NewIdent(fn, line, col); e.args := A.NewList(); e.args.Add(a); e.args.Add(b); e.args.Add(c);
		A.SetPos(e, line, col);
		RETURN e
	END Call3;

	PROCEDURE Call1 (IN fn: ARRAY OF CHAR; a: A.Expr; line, col: INTEGER): A.CallExpr;
		VAR e: A.CallExpr;
	BEGIN
		NEW(e); e.callee := NewIdent(fn, line, col); e.args := A.NewList(); e.args.Add(a);
		A.SetPos(e, line, col);
		RETURN e
	END Call1;

	PROCEDURE KeyStr (line, col: INTEGER; IN kind, a, b, c: ARRAY OF CHAR): Str;
	(* candidate_key: «строка:колонка:вид:...» (в Python — кортеж) *)
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.Int(line); s.Char(":"); s.Int(col); s.Char(":"); s.Add(kind);
		IF a # "" THEN s.Char(":"); s.Add(a) END;
		IF b # "" THEN s.Char(":"); s.Add(b) END;
		IF c # "" THEN s.Char(":"); s.Add(c) END;
		RETURN s.Done()
	END KeyStr;

	PROCEDURE (v: Verifier) VariantCandidates (s: A.While; st: State): A.List, NEW;
	(** variant_candidates: функции ранжирования из условия цикла (как --pure) и ListLen обходов списка *)
		VAR written: Map; texts, vs, fs: Names; ends, out: A.List; i: INTEGER; e: A.Expr; err: ObvErrors.Error; val: Value;
			vr: Variant; b: Builder;
	BEGIN
		out := A.NewList();
		written := v.ModifiedVars(s.body);
		texts := ObvPure.RankingCandidates(s.cond, FALSE, written);
		vs := A.NewNames(); fs := A.NewNames(); ends := A.NewList();
		IF ~gBitvec THEN v.PointerWalks(s, vs, fs, ends) END;
		FOR i := 0 TO vs.len - 1 DO
			NEW(vr); vr.expr := Call3("ListLen", NewIdent(vs.Get(i)^, s.line, s.col), ends.Get(i)(A.Expr), NewIdent(fs.Get(i)^, s.line, s.col), s.line, s.col);
			b := ObvStr.NewBuilder(); b.Add("ListLen("); b.AddStr(vs.Get(i)); b.Add(", "); b.AddStr(ExprKey(ends.Get(i)(A.Expr)));
			b.Add(", "); b.AddStr(fs.Get(i)); b.Char(")"); vr.text := b.Done();
			vr.key := KeyStr(s.line, s.col, "variant", vr.text^, "", ""); out.Add(vr)
		END;
		FOR i := 0 TO texts.len - 1 DO
			IF i < 3 THEN
				ObvO7Parse.ParseSpecExpression(texts.Get(i), s.line, e, err);
				IF err = NIL THEN
					val := v.Eval(e, st.env, CopyNames(st.asm), Cx(FALSE));
					IF ~T.Ok() THEN T.SetErr(NIL)
					ELSIF (val IS Scalar) & (Kind(val) = T.int) THEN
						NEW(vr); vr.expr := e; vr.text := texts.Get(i); vr.key := KeyStr(s.line, s.col, "variant", vr.text^, "", "");
						out.Add(vr)
					END
				END
			END
		END;
		RETURN out
	END VariantCandidates;

	PROCEDURE CandSafe (e: A.Expr): BOOLEAN;
	(* выражение для кандидата: без вызовов, кроме LEN *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN TRUE END;
		WITH e: A.Ident DO RETURN TRUE
		| e: A.IntLit DO RETURN TRUE
		| e: A.CharLit DO RETURN TRUE
		| e: A.Field DO RETURN CandSafe(e.base)
		| e: A.Deref DO RETURN CandSafe(e.base)
		| e: A.Index DO RETURN CandSafe(e.base) & CandSafe(e.index)
		| e: A.BinOp DO RETURN CandSafe(e.left) & CandSafe(e.right)
		| e: A.UnOp DO RETURN CandSafe(e.operand)
		| e: A.CallExpr DO
			IF ~((e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "LEN")) THEN RETURN FALSE END;
			FOR i := 0 TO e.args.len - 1 DO IF ~CandSafe(e.args.Get(i)(A.Expr)) THEN RETURN FALSE END END;
			RETURN TRUE
		ELSE RETURN FALSE
		END
	END CandSafe;

	PROCEDURE IntLitAt (x: LONGINT; line, col: INTEGER): A.IntLit;
		VAR lit: A.IntLit;
	BEGIN
		NEW(lit); lit.value := x; A.SetPos(lit, line, col);
		RETURN lit
	END IntLitAt;

	PROCEDURE (v: Verifier) AddCand (out: A.List; e: A.Expr; s: A.While; IN kind: ARRAY OF CHAR), NEW;
		VAR i: INTEGER; key: Str;
	BEGIN
		key := KeyStr(s.line, s.col, kind, ExprKey(e)^, "", "");
		FOR i := 0 TO out.len - 1 DO IF out.Get(i)(SafeInv).key^ = key^ THEN RETURN END END;
		out.Add(NewSafeInv(e, s.line, s.col, FALSE, key))
	END AddCand;

	PROCEDURE (v: Verifier) GuardCandidates (s: A.While; mod: Map; out: A.List), NEW;
	(** границы из условия цикла: x < E — x <= E, x <= E — x <= E + 1, x # E — x <= E и x >= E (и зеркально);
		x — изменяемая в теле переменная, E — не зависит от изменяемых. Кандидаты проверяет Houdini. *)
		VAR parts: A.List; i: INTEGER; c: A.BinOp; x, e: A.Expr; op: ARRAY 4 OF CHAR; fi: Map; L, C: INTEGER;
	BEGIN
		parts := A.NewList(); Conj(s.cond, parts); L := s.line; C := s.col;
		FOR i := 0 TO parts.len - 1 DO
			IF parts.Get(i) IS A.BinOp THEN
				c := parts.Get(i)(A.BinOp); op := c.op^$; x := NIL; e := NIL;
				IF (c.left IS A.Ident) & mod.Has(c.left(A.Ident).name^) THEN x := c.left; e := c.right
				ELSIF (c.right IS A.Ident) & mod.Has(c.right(A.Ident).name^) THEN
					x := c.right; e := c.left;
					IF op = "<" THEN op := ">" ELSIF op = ">" THEN op := "<" ELSIF op = "<=" THEN op := ">=" ELSIF op = ">=" THEN op := "<=" END
				END;
				IF (x # NIL) & CandSafe(e) THEN
					fi := ObvPure.FreeIdents(e);
					IF ~ObvPure.Meets(fi, mod) THEN
						IF op = "<" THEN v.AddCand(out, NewBin("<=", x, e, L, C), s, "guard")
						ELSIF op = "<=" THEN v.AddCand(out, NewBin("<=", x, NewBin("+", e, IntLitAt(1, L, C), L, C), L, C), s, "guard")
						ELSIF op = ">" THEN v.AddCand(out, NewBin(">=", x, e, L, C), s, "guard")
						ELSIF op = ">=" THEN v.AddCand(out, NewBin(">=", x, NewBin("-", e, IntLitAt(1, L, C), L, C), L, C), s, "guard")
						ELSIF op = "#" THEN
							v.AddCand(out, NewBin("<=", x, e, L, C), s, "guard"); v.AddCand(out, NewBin(">=", x, e, L, C), s, "guard")
						END
					END
				END
			END
		END
	END GuardCandidates;

	PROCEDURE (v: Verifier) PreCandidates (s: A.While; mod: Map; out: A.List), NEW;
	(** конъюнкты ведущих ASSERT процедуры (предусловия CP), зависящие от изменяемых в цикле *)
		VAR i, j: INTEGER; parts: A.List; e: A.Expr;
	BEGIN
		IF v.p.body = NIL THEN RETURN END;
		i := 0;
		WHILE (i < v.p.body.len) & (v.p.body.Get(i) IS A.Assert) DO
			parts := A.NewList(); Conj(v.p.body.Get(i)(A.Assert).cond, parts);
			FOR j := 0 TO parts.len - 1 DO
				e := parts.Get(j)(A.Expr);
				IF CandSafe(e) & ObvPure.Meets(ObvPure.FreeIdents(e), mod) THEN v.AddCand(out, e, s, "pre") END
			END;
			INC(i)
		END
	END PreCandidates;

	PROCEDURE StepOf (st: A.Stmt; OUT name: Str; OUT c: LONGINT): BOOLEAN;
	(* INC(x[, c]), DEC(x[, c]), x := x + c, x := x - c с целым литералом c *)
		VAR cs: A.CallStmt; a: A.Assign; b: A.BinOp; n: Str;
	BEGIN
		name := NIL; c := 0;
		IF st IS A.CallStmt THEN
			cs := st(A.CallStmt);
			IF (cs.callee IS A.Ident) & (cs.args.len >= 1) & (cs.args.Get(0) IS A.Ident) THEN
				n := cs.callee(A.Ident).name;
				IF (n^ = "INC") OR (n^ = "DEC") THEN
					IF cs.args.len = 1 THEN c := 1
					ELSIF cs.args.Get(1) IS A.IntLit THEN c := cs.args.Get(1)(A.IntLit).value
					ELSE RETURN FALSE
					END;
					IF n^ = "DEC" THEN c := -c END;
					name := cs.args.Get(0)(A.Ident).name; RETURN TRUE
				END
			END
		ELSIF st IS A.Assign THEN
			a := st(A.Assign);
			IF (a.target IS A.Ident) & (a.value IS A.BinOp) THEN
				b := a.value(A.BinOp);
				IF (b.left IS A.Ident) & (b.left(A.Ident).name^ = a.target(A.Ident).name^) & (b.right IS A.IntLit)
					& ((b.op^ = "+") OR (b.op^ = "-")) THEN
					c := b.right(A.IntLit).value; IF b.op^ = "-" THEN c := -c END;
					name := a.target(A.Ident).name; RETURN TRUE
				END
			END
		END;
		RETURN FALSE
	END StepOf;

	PROCEDURE SnapPrefix (s: A.While): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("$lent_"); b.Int(s.line); b.Char("_"); b.Int(s.col); b.Char("_");
		RETURN b.Done()
	END SnapPrefix;

	PROCEDURE^ (v: Verifier) ScanCandidates (s: A.While; mod: Map; x, x0: Str; step: LONGINT; out: A.List), NEW;
	PROCEDURE^ (v: Verifier) FillCandidates (s: A.While; mod: Map; x, x0: Str; step: LONGINT; out: A.List), NEW;

	PROCEDURE (v: Verifier) CounterCandidates (s: A.While; st: State; out: A.List), NEW;
	(** счётчики с постоянным шагом в теле (на верхнем уровне): x >= x0 / x <= x0 и для пар
		cy * (x - x0) = cx * (y - y0); x0 — значение на входе в абстракцию (снимок $lent_… в st.env,
		тело его не меняет; вызывающий убирает снимки из выходов) *)
		VAR i, j, n: INTEGER; name: Str; c: LONGINT; names: Names; steps: POINTER TO ARRAY OF LONGINT; x: ANYPTR;
			pre: Str; L, C: INTEGER; snap: Names; e, dx, dy: A.Expr;
	BEGIN
		names := A.NewNames(); NEW(steps, 8); n := 0; L := s.line; C := s.col;
		FOR i := 0 TO s.body.len - 1 DO
			IF StepOf(s.body.Get(i)(A.Stmt), name, c) & (c # 0) & (n < 8) & (names.Index(name^) < 0) THEN
				x := st.env.Get(name^);
				IF (x # NIL) & (x IS Scalar) & (Kind(x(Value)) = T.int) THEN names.Add(name); steps[n] := c; INC(n) END
			END
		END;
		IF n = 0 THEN RETURN END;
		pre := SnapPrefix(s); snap := A.NewNames();
		FOR i := 0 TO n - 1 DO
			snap.Add(Cat(pre^, names.Get(i)^, "", "", ""));
			st.env.Put(snap.Get(i)^, st.env.Get(names.Get(i)^))
		END;
		FOR i := 0 TO n - 1 DO
			IF (ABS(steps[i]) = 1) & (v.p.contract # NIL) & (v.p.contract.ensures.len > 0) THEN
				(* кванторные кандидаты — только под постусловие: FORALL в допущениях лишает z3 модели (sat -> unknown),
					и FAIL прочих процедур становились UNKNOWN (CryptoBase64) *)
				v.ScanCandidates(s, v.ModifiedVars(s.body), names.Get(i), snap.Get(i), steps[i], out);
				v.FillCandidates(s, v.ModifiedVars(s.body), names.Get(i), snap.Get(i), steps[i], out)
			END;
			IF steps[i] > 0 THEN e := NewBin(">=", NewIdent(names.Get(i)^, L, C), NewIdent(snap.Get(i)^, L, C), L, C)
			ELSE e := NewBin("<=", NewIdent(names.Get(i)^, L, C), NewIdent(snap.Get(i)^, L, C), L, C)
			END;
			v.AddCand(out, e, s, "mono");
			FOR j := i + 1 TO n - 1 DO
				dx := NewBin("-", NewIdent(names.Get(i)^, L, C), NewIdent(snap.Get(i)^, L, C), L, C);
				dy := NewBin("-", NewIdent(names.Get(j)^, L, C), NewIdent(snap.Get(j)^, L, C), L, C);
				e := NewBin("=", NewBin("*", IntLitAt(steps[j], L, C), dx, L, C), NewBin("*", IntLitAt(steps[i], L, C), dy, L, C), L, C);
				v.AddCand(out, e, s, "linear")
			END
		END
	END CounterCandidates;

	PROCEDURE SubstId (e: A.Expr; IN name: ARRAY OF CHAR; by: A.Expr): A.Expr;
	(* копия выражения-кандидата (CandSafe) с заменой имени name на by *)
		VAR f: A.Field; ix: A.Index; d: A.Deref; ce: A.CallExpr; i: INTEGER;
	BEGIN
		WITH e: A.Ident DO IF e.name^ = name THEN RETURN by END; RETURN e
		| e: A.Field DO NEW(f); f^ := e^; f.base := SubstId(e.base, name, by); RETURN f
		| e: A.Deref DO NEW(d); d^ := e^; d.base := SubstId(e.base, name, by); RETURN d
		| e: A.Index DO NEW(ix); ix^ := e^; ix.base := SubstId(e.base, name, by); ix.index := SubstId(e.index, name, by); RETURN ix
		| e: A.BinOp DO RETURN A.NewBinOp(e.op, SubstId(e.left, name, by), SubstId(e.right, name, by), e.line, e.col)
		| e: A.UnOp DO RETURN A.NewUnOp(e.op, SubstId(e.operand, name, by), e.line, e.col)
		| e: A.CallExpr DO
			NEW(ce); ce^ := e^; ce.args := A.NewList();
			FOR i := 0 TO e.args.len - 1 DO ce.args.Add(SubstId(e.args.Get(i)(A.Expr), name, by)) END;
			RETURN ce
		ELSE RETURN e
		END
	END SubstId;

	PROCEDURE (v: Verifier) ScanCandidates (s: A.While; mod: Map; x, x0: Str; step: LONGINT; out: A.List), NEW;
	(** поиск по массиву (ADR 0012 п. 52): конъюнкт P(x) условия цикла, где x — счётчик с шагом +-1, а прочие
		изменяемые в теле в P не входят, верен на всех пройденных: FORALL k: x0 <= k < x -> P(k) (шаг -1: x < k <= x0).
		Так CasHash.Equal: WHILE (i < size) & (a[i] = b[i]) — FORALL k: 0 <= k < i -> a[k] = b[k]. *)
		VAR parts: A.List; i, j: INTEGER; p, dom, k: A.Expr; fi: Map; keys: Names; ok: BOOLEAN; q: A.QuantExpr; ln, cl: INTEGER;
	BEGIN
		parts := A.NewList(); Conj(s.cond, parts); ln := s.line; cl := s.col;
		FOR i := 0 TO parts.len - 1 DO
			p := parts.Get(i)(A.Expr);
			IF CandSafe(p) & ~((p IS A.BinOp) & ((p(A.BinOp).left IS A.Ident) OR (p(A.BinOp).right IS A.Ident))) THEN
				fi := ObvPure.FreeIdents(p); keys := C.Keys(fi); ok := fi.Has(x^);
				IF ok THEN
					ok := TRUE;
					FOR j := 0 TO keys.len - 1 DO IF mod.Has(keys.Get(j)^) & (keys.Get(j)^ # x^) THEN ok := FALSE END END
				END;
				IF ok THEN
					k := NewIdent("$scan", ln, cl);
					IF step > 0 THEN
						dom := NewBin("&", NewBin(">=", k, NewIdent(x0^, ln, cl), ln, cl), NewBin("<", k, NewIdent(x^, ln, cl), ln, cl), ln, cl)
					ELSE
						dom := NewBin("&", NewBin(">", k, NewIdent(x^, ln, cl), ln, cl), NewBin("<=", k, NewIdent(x0^, ln, cl), ln, cl), ln, cl)
					END;
					NEW(q); A.SetPos(q, ln, cl); q.kind := New("forall"); q.vars := A.NewNames(); q.vars.Add(New("$scan"));
					q.domain := dom; q.body := SubstId(p, x^, k);
					v.AddCand(out, q, s, "scan");
					(* то же от 0: развёрнутые итерации до абстракции (снимок x0 — после них) *)
					k := NewIdent("$scan", ln, cl);
					IF step > 0 THEN
						dom := NewBin("&", NewBin(">=", k, IntLitAt(0, ln, cl), ln, cl), NewBin("<", k, NewIdent(x^, ln, cl), ln, cl), ln, cl)
					ELSE
						dom := NewBin("&", NewBin(">", k, NewIdent(x^, ln, cl), ln, cl), NewBin("<=", k, IntLitAt(0, ln, cl), ln, cl), ln, cl)
					END;
					NEW(q); A.SetPos(q, ln, cl); q.kind := New("forall"); q.vars := A.NewNames(); q.vars.Add(New("$scan"));
					q.domain := dom; q.body := SubstId(p, x^, k);
					v.AddCand(out, q, s, "scan")
				END
			END
		END
	END ScanCandidates;

	PROCEDURE (v: Verifier) FillCandidates (s: A.While; mod: Map; x, x0: Str; step: LONGINT; out: A.List), NEW;
	(** заполнение массива (ADR 0012 п. 52): оператор тела верхнего уровня a[x] := E, x — счётчик с шагом +-1, E не
		зависит от изменяемых в теле: FORALL k: x0 <= k < x -> a[k] = E (шаг -1: x < k <= x0). CasHash.Clear. *)
		VAR i, j: INTEGER; st: A.Stmt; a: A.Assign; ix: A.Index; fi: Map; keys: Names; ok: BOOLEAN; q: A.QuantExpr;
			k, dom: A.Expr; ln, cl: INTEGER;
	BEGIN
		ln := s.line; cl := s.col;
		FOR i := 0 TO s.body.len - 1 DO
			st := s.body.Get(i)(A.Stmt);
			IF (st IS A.Assign) & (st(A.Assign).target IS A.Index) THEN
				a := st(A.Assign); ix := a.target(A.Index);
				IF (ix.base IS A.Ident) & (ix.index IS A.Ident) & (ix.index(A.Ident).name^ = x^) & CandSafe(a.value) THEN
					fi := ObvPure.FreeIdents(a.value); keys := C.Keys(fi); ok := TRUE;
					FOR j := 0 TO keys.len - 1 DO IF mod.Has(keys.Get(j)^) THEN ok := FALSE END END;
					IF ok THEN
						k := NewIdent("$scan", ln, cl);
						IF step > 0 THEN
							dom := NewBin("&", NewBin(">=", k, NewIdent(x0^, ln, cl), ln, cl), NewBin("<", k, NewIdent(x^, ln, cl), ln, cl), ln, cl)
						ELSE
							dom := NewBin("&", NewBin(">", k, NewIdent(x^, ln, cl), ln, cl), NewBin("<=", k, NewIdent(x0^, ln, cl), ln, cl), ln, cl)
						END;
						NEW(q); A.SetPos(q, ln, cl); q.kind := New("forall"); q.vars := A.NewNames(); q.vars.Add(New("$scan"));
						q.domain := dom; q.body := NewBin("=", SubstId(ix, x^, k), a.value, ln, cl);
						v.AddCand(out, q, s, "fill");
					(* то же от 0: развёрнутые итерации до абстракции (снимок x0 — после них) *)
					k := NewIdent("$scan", ln, cl);
						IF step > 0 THEN
							dom := NewBin("&", NewBin(">=", k, IntLitAt(0, ln, cl), ln, cl), NewBin("<", k, NewIdent(x^, ln, cl), ln, cl), ln, cl)
						ELSE
							dom := NewBin("&", NewBin(">", k, NewIdent(x^, ln, cl), ln, cl), NewBin("<=", k, IntLitAt(0, ln, cl), ln, cl), ln, cl)
						END;
						NEW(q); A.SetPos(q, ln, cl); q.kind := New("forall"); q.vars := A.NewNames(); q.vars.Add(New("$scan"));
						q.domain := dom; q.body := NewBin("=", SubstId(ix, x^, k), a.value, ln, cl);
						v.AddCand(out, q, s, "fill")
					END
				END
			END
		END
	END FillCandidates;

	PROCEDURE DropSnapshots (s: A.While; states: A.List);
		VAR pre: Str; i, j: INTEGER; keys: Names; env: Map; dummy: BOOLEAN;
	BEGIN
		pre := SnapPrefix(s);
		FOR i := 0 TO states.len - 1 DO
			env := states.Get(i)(State).env; keys := C.Keys(env);
			FOR j := 0 TO keys.len - 1 DO IF Prefix(keys.Get(j)^, pre^) THEN dummy := env.Delete(keys.Get(j)^) END END
		END
	END DropSnapshots;

	PROCEDURE ResLits (body: A.List; res: Map);
	(* присваивания cpRes… := литерал в теле (рекурсивно): res[имя] — литерал (A.Expr) или NIL, если их несколько разных *)
		VAR i, j: INTEGER; st: A.Stmt; a: A.Assign; n: Str; x: ANYPTR; lit: BOOLEAN;
	BEGIN
		IF body = NIL THEN RETURN END;
		FOR i := 0 TO body.len - 1 DO
			st := body.Get(i)(A.Stmt);
			WITH st: A.Assign DO
				a := st;
				IF (a.target IS A.Ident) & Prefix(a.target(A.Ident).name^, "cpRes") THEN
					n := a.target(A.Ident).name;
					lit := (a.value IS A.IntLit) OR (a.value IS A.BoolLit) OR (a.value IS A.NilLit) OR (a.value IS A.CharLit);
					IF ~lit THEN res.Put(n^, NIL)
					ELSIF ~res.Has(n^) THEN res.Put(n^, a.value)
					ELSE
						x := res.Get(n^);
						IF (x # NIL) & (ExprKey(x(A.Expr))^ # ExprKey(a.value)^) THEN res.Put(n^, NIL) END
					END
				END
			| st: A.If DO
				FOR j := 0 TO st.branches.len - 1 DO ResLits(st.branches.Get(j)(A.IfBranch).body, res) END;
				ResLits(st.elseBody, res)
			| st: A.While DO ResLits(st.body, res)
			| st: A.Repeat DO ResLits(st.body, res)
			| st: A.For DO ResLits(st.body, res)
			| st: A.Case DO
				FOR j := 0 TO st.branches.len - 1 DO ResLits(st.branches.Get(j)(A.CaseBranch).body, res) END;
				ResLits(st.elseBody, res)
			ELSE
			END
		END
	END ResLits;

	PROCEDURE (v: Verifier) FlagCandidates (s: A.While; mod: Map; out: A.List), NEW;
	(** досрочный RETURN литерала в цикле (CpLower: cpRes := L; cpRet := TRUE): cpRet -> cpRes = L, если в теле
		cpRes получает только L (ValidRef: RETURN FALSE) — иначе после абстракции результат на этом выходе неизвестен *)
		VAR res: Map; keys, flags: Names; i, j: INTEGER; x: ANYPTR; e: A.Expr; ln, cl: INTEGER;
	BEGIN
		res := ObvMap.New(); ResLits(s.body, res);
		keys := C.SortedKeys(res); flags := C.SortedKeys(mod); ln := s.line; cl := s.col;
		FOR i := 0 TO keys.len - 1 DO
			x := res.Get(keys.Get(i)^);
			IF (x # NIL) & v.IsLocal(keys.Get(i)^) THEN
				FOR j := 0 TO flags.len - 1 DO
					IF Prefix(flags.Get(j)^, "cpRet") & v.IsLocal(flags.Get(j)^) THEN
						e := NewBin("OR", A.NewUnOp(New("~"), NewIdent(flags.Get(j)^, ln, cl), ln, cl),
							NewBin("=", NewIdent(keys.Get(i)^, ln, cl), x(A.Expr), ln, cl), ln, cl);
						v.AddCand(out, e, s, "flag")
					END
				END
			END
		END
	END FlagCandidates;

	PROCEDURE (v: Verifier) LoopCandidates (s: A.While; st: State; body: A.List): A.List, NEW;
	(** loop_candidates: v # NIL, v >= 0 для изменяемых локальных, Reach обходов, глобальные инварианты.
		Отступление: кандидаты владения (ghost owner) и объектных инвариантов не предлагаются. *)
		VAR mod, shadow: Map; names, vs, fs, keys: Names; ends, out: A.List; i: INTEGER; name: Str; x: ANYPTR; val: Value;
			touches: BOOLEAN; e: A.Expr; lit: A.IntLit; b: Builder;
	BEGIN
		out := A.NewList();
		mod := v.ModifiedVars(body); names := C.SortedKeys(mod);
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i);
			IF v.IsLocal(name^) THEN
				x := st.env.Get(name^);
				IF (x # NIL) & (x IS Scalar) THEN
					val := x(Value);
					IF val.type IS T.Pointer THEN
						e := NewBin("#", NewIdent(name^, s.line, s.col), NilAt(s.line, s.col), s.line, s.col);
						out.Add(NewSafeInv(e, s.line, s.col, FALSE, KeyStr(s.line, s.col, "nonnil", name^, "", "")));
						IF (val.type(T.Pointer).target # NIL) & (PackedFor(val.type(T.Pointer).target) # NIL) THEN	(* TASK.md 16: обход упакованных объектов *)
							e := Call1("PACKED", NewIdent(name^, s.line, s.col), s.line, s.col);
							out.Add(NewSafeInv(e, s.line, s.col, FALSE, KeyStr(s.line, s.col, "packed", name^, "", "")))
						END
					ELSIF Kind(val) = T.int THEN
						NEW(lit); lit.value := 0; A.SetPos(lit, s.line, s.col);
						e := NewBin(">=", NewIdent(name^, s.line, s.col), lit, s.line, s.col);
						out.Add(NewSafeInv(e, s.line, s.col, FALSE, KeyStr(s.line, s.col, "nonneg", name^, "", "")))
					END
				END
			END
		END;
		IF cpDialect THEN	(* ADR 0012 п. 7: границы из условия, предусловия, счётчики *)
			v.GuardCandidates(s, mod, out); v.PreCandidates(s, mod, out); v.CounterCandidates(s, st, out);
			v.FlagCandidates(s, mod, out)
		END;
		vs := A.NewNames(); fs := A.NewNames(); ends := A.NewList();
		v.PointerWalks(s, vs, fs, ends);
		FOR i := 0 TO vs.len - 1 DO
			e := Call3("Reach", NewIdent(vs.Get(i)^, s.line, s.col), ends.Get(i)(A.Expr), NewIdent(fs.Get(i)^, s.line, s.col), s.line, s.col);
			out.Add(NewSafeInv(e, s.line, s.col, FALSE, KeyStr(s.line, s.col, "reach", vs.Get(i)^, fs.Get(i)^, ExprKey(ends.Get(i)(A.Expr))^)))
		END;
		IF v.m.globalInvariants.len > 0 THEN
			shadow := C.NewSet();
			keys := C.Keys(v.p.locals); AddAll(keys, C.Keys(v.p.outer)); AddAll(keys, C.Keys(v.p.consts));
			FOR i := 0 TO v.p.params.len - 1 DO keys.Add(v.p.params.Get(i)(T.Param).name) END;
			FOR i := 0 TO keys.len - 1 DO
				name := keys.Get(i);
				IF (v.m.globals.Has(name^) OR v.m.constants.Has(name^))
					& ~(v.p.consts.Has(name^) & (v.p.consts.Get(name^) = v.m.constants.Get(name^))) THEN
					shadow.Put(name^, NIL)
				END
			END;
			touches := FALSE;
			FOR i := 0 TO names.len - 1 DO
				IF v.m.globals.Has(names.Get(i)^) OR Prefix(names.Get(i)^, heapPrefix) OR (names.Get(i)^ = tagVar) THEN touches := TRUE END
			END;
			IF (shadow.Count() = 0) & touches THEN
				FOR i := 0 TO v.m.globalInvariants.len - 1 DO
					e := v.m.globalInvariants.Get(i)(A.Expr);
					b := ObvStr.NewBuilder(); b.Int(i);
					out.Add(NewSafeInv(e, s.line, s.col, FALSE, KeyStr(s.line, s.col, "global", b.Done()^, "", "")))
				END
			END
		END;
		RETURN out
	END LoopCandidates;

	PROCEDURE MakeContract (base, cands: A.List; vr: Variant; sc: SafeContract; s: A.While): SafeContract;
		VAR out: SafeContract;
	BEGIN
		NEW(out); out.invs := base.Copy(); out.invs.AddAll(cands); out.body := sc.body;
		IF vr # NIL THEN out.variant := vr.expr; out.vl := s.line; out.vc := s.col; out.vkey := vr.key; out.vtext := vr.text
		ELSE out.variant := sc.variant; out.vl := sc.vl; out.vc := sc.vc; out.vkey := NIL; out.vtext := NIL
		END;
		RETURN out
	END MakeContract;

	PROCEDURE (v: Verifier) HoudiniContract (s: A.While; st: State; sc: SafeContract; needVariant: BOOLEAN): SafeContract, NEW;
	(** houdini_contract: кандидаты, верные на входе и сохраняемые пробной итерацией (Houdini), и угаданный вариант *)
		VAR where: Str; b: Builder; cands, variants, keep, trialObs, checked, proved, asms: A.List; memo: HMemo; x: ANYPTR;
			i, step, mark, spent, alloc: INTEGER; hou, broke, badVariant: BOOLEAN; trial: SafeContract; bad: Map; goals: Names;
			ok: POINTER TO ARRAY OF BOOLEAN; o: Obligation; c, pc: SafeInv; obs: A.List; vr: Variant;
	BEGIN
		b := ObvStr.NewBuilder(); b.Int(s.line); b.Char(":"); b.Int(s.col); where := b.Done();
		cands := v.LoopCandidates(s, st, sc.body);
		IF needVariant THEN variants := v.VariantCandidates(s, st) ELSE variants := A.NewList() END;
		IF ~Ok() THEN RETURN sc END;
		x := v.hMemo.Get(where^);
		IF x # NIL THEN
			memo := x(HMemo); keep := A.NewList();
			FOR i := 0 TO cands.len - 1 DO IF memo.keys.Has(cands.Get(i)(SafeInv).key^) THEN keep.Add(cands.Get(i)) END END;
			cands := keep; keep := A.NewList();
			FOR i := 0 TO variants.len - 1 DO
				IF (memo.vkey # NIL) & (variants.Get(i)(Variant).key^ = memo.vkey^) THEN keep.Add(variants.Get(i)) END
			END;
			variants := keep
		END;
		cands := v.EntryHolds(st, cands);
		broke := FALSE; step := 0;
		WHILE ~broke & (step < maxHoudiniSteps) & Ok() DO
			INC(step);
			IF (cands.len = 0) & (variants.len = 0) THEN broke := TRUE
			ELSE
				IF variants.len > 0 THEN vr := variants.Get(0)(Variant) ELSE vr := NIL END;
				trial := MakeContract(sc.invs, cands, vr, sc, s);
				mark := v.obligations.len; spent := v.inlineSpent; alloc := v.allocCount; hou := v.houdini;
				INC(v.houdiniDepth); v.houdini := v.houdiniDepth < houdiniMaxDepth;
				obs := v.ExecWhileContractS(s, Clone(st), trial);
				trialObs := A.NewList(); obs := A.NewList();
				FOR i := 0 TO v.obligations.len - 1 DO
					IF i < mark THEN obs.Add(v.obligations.Get(i)) ELSE trialObs.Add(v.obligations.Get(i)) END
				END;
				v.obligations := obs; v.inlineSpent := spent; v.allocCount := alloc; v.houdini := hou; DEC(v.houdiniDepth);
				IF ~Ok() THEN RETURN sc END;
				checked := A.NewList(); asms := A.NewList(); goals := A.NewNames();
				FOR i := 0 TO trialObs.len - 1 DO
					o := trialObs.Get(i)(Obligation);
					IF (o.candKey # NIL) & (o.kind^ # "candidate_entry") THEN checked.Add(o); asms.Add(o.asm); goals.Add(o.goal) END
				END;
				bad := C.NewSet(); badVariant := FALSE;
				IF goals.len > 0 THEN
					NEW(ok, goals.len); v.ProvedAll(asms, goals, ok);
					FOR i := 0 TO checked.len - 1 DO
						o := checked.Get(i)(Obligation);
						IF ~ok[i] THEN
							IF o.candKeep THEN badVariant := TRUE ELSE bad.Put(o.candKey^, NIL) END
						END
					END
				END;
				IF bad.Count() > 0 THEN
					keep := A.NewList();
					FOR i := 0 TO cands.len - 1 DO IF ~bad.Has(cands.Get(i)(SafeInv).key^) THEN keep.Add(cands.Get(i)) END END;
					cands := keep
				ELSIF badVariant & (variants.len > 0) THEN
					keep := A.NewList(); FOR i := 1 TO variants.len - 1 DO keep.Add(variants.Get(i)) END; variants := keep
				ELSE broke := TRUE
				END
			END
		END;
		IF ~broke THEN cands := A.NewList(); variants := A.NewList() END;	(* for ... else *)
		NEW(memo); memo.keys := C.NewSet(); memo.vkey := NIL;
		FOR i := 0 TO cands.len - 1 DO memo.keys.Put(cands.Get(i)(SafeInv).key^, NIL) END;
		IF variants.len > 0 THEN memo.vkey := variants.Get(0)(Variant).key END;
		v.hMemo.Put(where^, memo);
		proved := A.NewList();
		FOR i := 0 TO cands.len - 1 DO
			c := cands.Get(i)(SafeInv);
			pc := NewSafeInv(c.cond, c.line, c.col, FALSE, c.key); pc.proved := TRUE; proved.Add(pc)
		END;
		IF variants.len > 0 THEN vr := variants.Get(0)(Variant) ELSE vr := NIL END;
		RETURN MakeContract(sc.invs, proved, vr, sc, s)
	END HoudiniContract;

	PROCEDURE (v: Verifier) ExecWhileSafety (s: A.While; st: State; isFor: BOOLEAN): A.List, NEW;
	(** exec_while_safety: unroll точных итераций, затем абстракция под селектором (+ Houdini); выходы сливаются *)
		VAR sc: SafeContract; ann: A.LoopAnnotation; i, baseLen, prefix, k, budget, qbudget: INTEGER; e: A.Expr; needVariant, hou: BOOLEAN;
			exits, finals: A.List; current, ex, bs: State; cond, sel: Str; b: Builder;
	BEGIN
		ann := s.loopAnnotation;
		NEW(sc); sc.invs := A.NewList(); sc.body := s.body; sc.variant := NIL; sc.vl := 0; sc.vc := 0; sc.vkey := NIL;
		IF isFor & (ann # NIL) THEN
			FOR i := 0 TO ann.invariants.len - 1 DO
				e := ann.invariants.Get(i)(A.Expr); sc.invs.Add(NewSafeInv(e, e.line, e.col, FALSE, NIL))
			END
		END;
		IF ann # NIL THEN sc.variant := ann.variant; sc.vl := ann.variantLine; sc.vc := ann.variantCol END;
		needVariant := ~isFor & (sc.variant = NIL);
		budget := houdiniSeconds; qbudget := houdiniQueries; IF cpDialect THEN budget := cpHoudiniSeconds; qbudget := cpHoudiniQueries END;
		hou := v.houdini & (gSolver # NIL) & (S.queries - v.houdiniQ0 < qbudget);
		IF hou & (Services.Ticks() - v.houdiniStart >= LONG(budget) * 1000) THEN hou := FALSE; S.NoteWallCap(S.capHoudini) END;	(* страховка по часам *)
		IF ~hou & cpDialect & v.houdini & (gSolver # NIL) THEN
			(* срок Houdini процедуры вышел, но этот цикл уже разбирался (встроенный вызов той же процедуры):
				кандидаты из памяти перепроверяются здесь же — одна-две пробные итерации, не полный перебор *)
			b := ObvStr.NewBuilder(); b.Int(s.line); b.Char(":"); b.Int(s.col);
			hou := v.hMemo.Has(b.Done()^)
		END;
		IF needVariant & ~hou THEN
			v.AddUnknownObligation(s.line, s.col, New("no (*@ decreases: V *) hint: termination is not checked"), New("loop termination"))
		END;
		baseLen := st.asm.len; exits := A.NewList(); current := st;
		k := 0;
		WHILE (current # NIL) & (k < v.unroll) & Ok() DO
			INC(k);
			cond := RequireBool(v.Eval(s.cond, current.env, current.asm, Cx(TRUE)), s.cond);
			IF ~Ok() THEN RETURN A.NewList() END;
			ex := Clone(current); ex.asm.Add(S.Not(cond)); exits.Add(ex);
			bs := Clone(current); bs.asm.Add(cond); prefix := bs.asm.len;
			finals := v.ExecBlock(sc.body, bs);
			IF ~Ok() THEN RETURN A.NewList() END;
			IF finals.len = 0 THEN current := NIL ELSE current := v.MergeStates(finals, prefix, "iter", NIL) END
		END;
		IF ~Ok() THEN RETURN A.NewList() END;
		IF current # NIL THEN
			b := ObvStr.NewBuilder(); b.Add("loop at line "); b.Int(s.line); b.Add(" abstracted after "); b.Int(v.unroll);
			b.Add(" unrolled iteration(s)");
			sel := v.b.NewAbstraction(b.Done()^);
			current.asm.Add(sel);
			IF hou THEN
				sc := v.HoudiniContract(s, current, sc, needVariant);
				IF needVariant & (sc.variant = NIL) THEN
					v.AddUnknownObligation(s.line, s.col,
						New("no (*@ decreases: V *) hint, and no ranking function guessed from the loop condition was proved: termination is not checked"),
						New("loop termination"))
				END
			END;
			finals := v.ExecWhileContractS(s, current, sc);
			DropSnapshots(s, finals);
			exits.AddAll(finals)
		END;
		IF (exits.len = 0) OR ~Ok() THEN RETURN A.NewList() END;
		RETURN One(v.MergeStates(exits, baseLen, "loopexit", NIL))
	END ExecWhileSafety;

	PROCEDURE (v: Verifier) PushSite (line, col: INTEGER), NEW;
		VAR p: Pos;
	BEGIN
		NEW(p); p.line := line; p.col := col; v.callSites.Add(p)
	END PushSite;

	PROCEDURE (v: Verifier) InStack (name: Str): BOOLEAN, NEW;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO v.inlineStack.len - 1 DO IF v.inlineStack.Get(i)(T.Name).s^ = name^ THEN RETURN TRUE END END;
		RETURN FALSE
	END InStack;

	PROCEDURE HasSummaryInvariants (m: Sm.ModuleInfo): BOOLEAN;
	BEGIN
		RETURN (m.globalInvariants.len > 0) OR (m.objectInvariants.len > 0)
	END HasSummaryInvariants;

	PROCEDURE ValueType (val: Value): T.Type;
	BEGIN
		RETURN val.type
	END ValueType;

	(* --- завершаемость рекурсии процедур (TASK.md 13.9) --------------------------------- *)

	PROCEDURE Reachable (m: Sm.ModuleInfo; from: C.ProcInfo): Map;
	(* процедуры модуля, достижимые из from по одному и более прямым вызовам (граф вызовов по телам: вызовы по
		имени, в операторах и выражениях); вызовы через процедурные переменные и методы — не рёбра *)
		VAR set: Map; work, calls, dummy: A.List; k, i: INTEGER; q: C.ProcInfo; c: A.Expr; x: ANYPTR;
	BEGIN
		IF (gReach = NIL) OR (gReachMod # m) THEN gReach := ObvMap.New(); gReachMod := m END;
		x := gReach.Get(from.name^); IF x # NIL THEN RETURN x(Map) END;
		set := C.NewSet(); work := A.NewList(); work.Add(from); k := 0;
		WHILE k < work.len DO
			q := work.Get(k)(C.ProcInfo);
			IF ~q.isImported & ~q.isModuleBody & (q.body # NIL) THEN
				calls := A.NewList(); dummy := A.NewList();
				GUseStmts(q.body, "", TRUE, dummy, calls);
				FOR i := 0 TO calls.len - 1 DO
					c := calls.Get(i)(A.Expr);
					IF c IS A.Ident THEN
						x := m.procs.Get(c(A.Ident).name^);
						IF (x # NIL) & (x IS C.ProcInfo) & ~set.Has(c(A.Ident).name^) THEN
							set.Put(c(A.Ident).name^, NIL); work.Add(x)
						END
					END
				END
			END;
			INC(k)
		END;
		gReach.Put(from.name^, set);
		RETURN set
	END Reachable;

	PROCEDURE SameScc (m: Sm.ModuleInfo; caller, callee: C.ProcInfo): BOOLEAN;
	(* прямой вызов caller -> callee лежит на цикле графа вызовов: callee = caller или callee достигает caller *)
	BEGIN
		IF caller.isModuleBody OR callee.isModuleBody OR callee.isImported THEN RETURN FALSE END;
		RETURN (caller.name^ = callee.name^) OR Reachable(m, callee).Has(caller.name^)
	END SameScc;

	PROCEDURE Measures (c: A.Contract): INTEGER;
	BEGIN
		IF (c = NIL) OR (c.decreases = NIL) THEN RETURN 0 END;
		RETURN c.decreases.len
	END Measures;

	PROCEDURE (v: Verifier) RecursionTermination (callee: C.ProcInfo; vals: A.List; env: Map; asm: Names; line, col: INTEGER), NEW;
	(* вызов внутри компоненты сильной связности графа вызовов: мера вызываемой на аргументах (кортеж
		decreases) неотрицательна и лексикографически меньше меры вызывающей на входе. Проверяется только в теле
		корневой процедуры: каждая процедура — корень своей проверки, каждое ребро цикла — у своей вызывающей.
		Меры нет ни у одной — частичная корректность (как цикл без decreases в режиме контрактов); --safety —
		обязательство «recursion termination» UNKNOWN. Мера только у одной стороны или разной длины — FAIL. *)
		VAR caller: C.ProcInfo; n, i: INTEGER; cenv: Map; keys, nn, oo, lex, nonneg, alt: Names; f: T.Param; e: A.Expr;
			saved: C.ProcInfo; b: Builder; t: Str;
	BEGIN
		caller := v.p;
		IF ~Ok() OR ~SameScc(v.m, caller, callee) THEN RETURN END;
		n := Measures(caller.contract);
		IF (n = 0) & (Measures(callee.contract) = 0) THEN
			IF v.safety & ((v.callSites.len = 0) OR (v.p.parent # NIL)) THEN	(* у встроенной вызываемой — при её собственной проверке *)
				b := ObvStr.NewBuilder(); b.Add("recursive call of "); b.AddStr(callee.name);
				b.Add(" (a cycle of the call graph) and no (*@ decreases: V *) / Formal.Decreases on the procedure: termination is not checked");
				v.AddUnknownObligation(line, col, b.Done(), New("recursion termination"))
			END;
			RETURN
		END;
		IF n # Measures(callee.contract) THEN	(* FAIL, а не ошибка: в CP ошибка лишь пропустила бы процедуру *)
			b := ObvStr.NewBuilder(); b.Add("recursion measure missing (call of "); b.AddStr(callee.name);
			b.Add("): procedures on a cycle of the call graph need decreases measures with the same number of components");
			v.AddObligation(line, col, v.NewAsm(), New("false"), b.Done()); RETURN
		END;
		IF (v.p # v.root) OR (v.callSites.len > 0) THEN
			IF v.safety & (v.p.parent # NIL) THEN	(* --safety: вложенная процедура проверяется только встроенной — меру не с чем сравнить *)
				v.AddUnknownObligation(line, col, New("recursive call inside an inlined procedure: the decreases measure is checked only in contract mode"),
					New("recursion termination"))
			END;
			RETURN
		END;
		cenv := ObvMap.New(); keys := C.Keys(v.m.globals);
		FOR i := 0 TO keys.len - 1 DO IF env.Has(keys.Get(i)^) THEN cenv.Put(keys.Get(i)^, env.Get(keys.Get(i)^)) END END;
		FOR i := 0 TO callee.params.len - 1 DO f := callee.params.Get(i)(T.Param); cenv.Put(f.name^, vals.Get(i)) END;
		nn := A.NewNames(); oo := A.NewNames();
		saved := v.p; v.p := callee;
		FOR i := 0 TO n - 1 DO
			e := callee.contract.decreases.Get(i)(A.Expr);
			nn.Add(RequireInt(v.Eval(e, cenv, asm, SpecCx(NIL, NIL, callee.consts)), e))
		END;
		v.p := saved;
		IF ~Ok() THEN RETURN END;
		FOR i := 0 TO n - 1 DO
			e := caller.contract.decreases.Get(i)(A.Expr);
			oo.Add(RequireInt(v.Eval(e, v.oldEnv, asm, SpecCx(NIL, NIL, NIL)), e))
		END;
		IF ~Ok() THEN RETURN END;
		nonneg := A.NewNames();
		FOR i := 0 TO n - 1 DO nonneg.Add(Cat("(>= ", nn.Get(i)^, " 0)", "", "")) END;
		v.AddObligation(line, col, asm, S.And(nonneg), Cat("recursion measure non-negative (call of ", callee.name^, ")", "", ""));
		(* лексикографически: n1 < o1 OR n1 = o1 & (n2 < o2 OR ...) *)
		t := S.App("<", nn.Get(n - 1), oo.Get(n - 1));
		FOR i := n - 2 TO 0 BY -1 DO
			alt := A.NewNames(); alt.Add(S.App("<", nn.Get(i), oo.Get(i)));
			lex := A.NewNames(); lex.Add(S.App("=", nn.Get(i), oo.Get(i))); lex.Add(t);
			alt.Add(S.And(lex)); t := S.Or(alt)
		END;
		v.AddObligation(line, col, asm, t, Cat("recursion measure decreases (call of ", callee.name^, ")", "", ""))
	END RecursionTermination;

	PROCEDURE (v: Verifier) AbstractCall (callee: C.ProcInfo; fargs, vals: A.List; st: State; line, col: INTEGER;
		IN why: ARRAY OF CHAR): Value, NEW;
	(** abstract_call: вызов не встроен — хавок всего, что он может изменить, под селектором абстракции *)
		VAR child, pre, oldEnv, postEnv: Map; shared, names: Names; i: INTEGER; saved: C.ProcInfo; terms: Names; req: A.Expr;
			b: Builder; summarised: BOOLEAN; sel, name, lenOv: Str; x: ANYPTR; f: T.Param; val, fresh, res: Value; summary: A.List;
			hs: Names; hm, ha: INTEGER;
	BEGIN
		shared := v.SharedNames(callee);
		IF callee.contract.requires.len > 0 THEN
			child := ObvMap.New();
			FOR i := 0 TO shared.len - 1 DO x := st.env.Get(shared.Get(i)^); IF x # NIL THEN child.Put(shared.Get(i)^, x) END END;
			FOR i := 0 TO callee.params.len - 1 DO child.Put(callee.params.Get(i)(T.Param).name^, vals.Get(i)) END;
			saved := v.p; v.p := callee; terms := A.NewNames();
			FOR i := 0 TO callee.contract.requires.len - 1 DO
				req := callee.contract.requires.Get(i)(A.Expr);
				terms.Add(RequireBool(v.Eval(req, child, st.asm, SpecCx(NIL, NIL, callee.consts)), req))
			END;
			v.p := saved;
			FOR i := 0 TO terms.len - 1 DO
				b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(callee.name);
				v.AddObligation(line, col, st.asm, terms.Get(i), b.Done())
			END
		END;
		summarised := (callee.parent = NIL) & HasSummaryInvariants(v.m);
		v.noGInv := callee.bodyOnly;
		IF summarised THEN v.CheckGlobalInvariant(st, line, col, Cat("call of ", callee.name^, "", "", "")^) END;
		v.noGInv := FALSE;
		pre := ObvMap.New();
		FOR i := 0 TO shared.len - 1 DO x := st.env.Get(shared.Get(i)^); IF x # NIL THEN pre.Put(shared.Get(i)^, x) END END;
		b := ObvStr.NewBuilder(); b.Add("call of "); b.AddStr(callee.name); b.Add(" at line "); b.Int(line); b.Add(" not inlined (");
		b.Add(why); b.Char(")");
		v.HavocBegin(st.asm, hs, hm, ha); v.HavocClosed(st.env);
		IF ~callee.contract.modular THEN sel := v.b.NewAbstraction(b.Done()^); st.asm.Add(sel) END;	(* «calls: contract»: вердикт относительно контракта, не «неизвестно» *)
		names := C.SortedKeys(callee.modified);
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i); x := st.env.Get(name^);
			IF (x # NIL) & (name^ # memoryVar) THEN
				st.env.Put(name^, v.Havoc(x(Value), Cat(v.p.name^, "_", name^, "_post_", callee.name^)^))
			END
		END;
		IF callee.writesHeap THEN v.HavocCalleeHeap(st.env, Cat(v.p.name^, "_post_", callee.name^, "", "")^, callee) END;
		IF callee.writesMemory THEN
			x := st.env.Get(memoryVar);
			IF x # NIL THEN st.env.Put(memoryVar, v.FreshLike(x(Value), Cat(v.p.name^, "_memory_post_", callee.name^, "", "")^)) END
		END;
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param);
			IF f.byVar THEN
				val := vals.Get(i)(Value); lenOv := NIL;
				IF val IS ArrVal THEN lenOv := val(ArrVal).length END;
				fresh := v.Fresh(ValueType(val), Cat(v.p.name^, "_", f.name^, "_post_", callee.name^)^, NIL, lenOv);
				v.Write(st, fargs.Get(i)(A.Expr), fresh, TRUE)
			END
		END;
		IF summarised THEN v.AssumeGlobalInvariant(st) END;
		res := NIL;
		IF callee.ret # NIL THEN res := v.Fresh(callee.ret, Cat(v.p.name^, "_", callee.name^, "_result", "")^, NIL, NIL) END;
		v.HavocEnd(st.asm, hs, hm, ha, ObvIvl.hAbstract, callee.name, line, col);
		summary := callee.contract.summaryEnsures.Copy();
		IF callee.contract.inferredEnsures # NIL THEN summary.AddAll(callee.contract.inferredEnsures) END;
		IF (summary.len > 0) & (callee.parent = NIL) & Ok() THEN
			oldEnv := ObvScopes.CopyMap(pre); postEnv := ObvMap.New();
			FOR i := 0 TO shared.len - 1 DO x := st.env.Get(shared.Get(i)^); IF x # NIL THEN postEnv.Put(shared.Get(i)^, x) END END;
			FOR i := 0 TO callee.params.len - 1 DO
				f := callee.params.Get(i)(T.Param);
				oldEnv.Put(f.name^, vals.Get(i));
				IF f.byVar THEN postEnv.Put(f.name^, v.Eval(fargs.Get(i)(A.Expr), st.env, st.asm, Cx(FALSE)))
				ELSE postEnv.Put(f.name^, vals.Get(i))
				END
			END;
			saved := v.p; v.p := callee;
			FOR i := 0 TO summary.len - 1 DO
				req := summary.Get(i)(A.Expr);
				st.asm.Add(RequireBool(v.Eval(req, postEnv, st.asm, SpecCx(oldEnv, res, callee.consts)), req))
			END;
			v.p := saved
		END;
		RETURN res
	END AbstractCall;

	PROCEDURE (v: Verifier) InlineCall0 (callee: C.ProcInfo; args: A.List; env: Map; asm: Names; line, col: INTEGER): Value, NEW;
	(** inline_call: тело вызываемой процедуры вместо вызова; проверки — в месте внешнего вызова, пути сливаются *)
		VAR vals, chains, roots, fargs, finals: A.List; i, j, size, baseLen: INTEGER; f: T.Param; arg: A.Expr; val, post, res, actual: Value;
			chain: Names; root, name: Str; wrapper, state, merged: State; shared, keys: Names; child: Map; x: ANYPTR;
			saved: C.ProcInfo; base, terms: Names; req: A.Expr; b: Builder; why: Str; lv: C.VarInfo; lnames, forget: Names; inl: BOOLEAN;
	BEGIN
		IF callee.isModuleBody THEN Fail("cannot call the module body", line, col); RETURN NIL END;
		IF callee.isImported THEN RETURN v.ExecImportedCall(callee, args, env, asm, line, col) END;
		IF args.len # callee.params.len THEN
			b := ObvStr.NewBuilder(); b.Add("procedure '"); b.AddStr(callee.name); b.Add("' expects "); b.Int(callee.params.len);
			b.Add(" argument(s), got "); b.Int(args.len); T.FailB(b, line, col); RETURN NIL
		END;
		vals := A.NewList(); chains := A.NewList(); roots := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); arg := args.Get(i)(A.Expr);
			val := v.EvalArg(arg, f.type, env, asm, TRUE, NIL);
			IF ~Ok() THEN RETURN NIL END;
			IF ~FormalAccepts(f, val) THEN ArgTypeFail(f, val, arg.line, arg.col); RETURN NIL END;
			IF f.byVar THEN
				chain := A.NewNames();
				IF Sm.OnHeap(v.m, v.p, arg) THEN root := New("$heap")
				ELSIF ~ChainOf(arg, root, chain) THEN Fail("a VAR argument must be a variable designator", arg.line, arg.col); RETURN NIL
				END;
				chains.Add(chain); roots.Add(T.Box(root))
			ELSE chains.Add(NIL); roots.Add(NIL)
			END;
			vals.Add(val)
		END;
		fargs := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			IF callee.params.Get(i)(T.Param).byVar THEN fargs.Add(v.Freeze(args.Get(i)(A.Expr), env, asm)) ELSE fargs.Add(args.Get(i)) END
		END;
		IF ~Ok() THEN RETURN NIL END;
		FOR i := 0 TO callee.params.len - 1 DO
			IF roots.Get(i) # NIL THEN
				FOR j := i + 1 TO callee.params.len - 1 DO
					IF (roots.Get(j) # NIL) & ChainsAlias(roots.Get(i)(T.Name).s, chains.Get(i)(Names),
							roots.Get(j)(T.Name).s, chains.Get(j)(Names)) THEN
						v.VarAliasObligation(fargs, i, j, asm, callee); IF ~Ok() THEN RETURN NIL END
					END
				END
			END
		END;
		size := StatementCount(callee.body);
		IF callee.parent # NIL THEN size := 0 END;
		inl := ~(callee.contract.modular & (callee.parent = NIL)) & ~v.InStack(callee.name) & (v.inlineStack.len < maxInlineDepth)
			& ~((v.inlineStack.len > 0) & (size > maxInlinedCalleeSize)) & (v.inlineSpent + size <= inlineBudget);
		v.VarGlobalObligations(callee, args, roots, vals, env, asm, line, col, inl, forget); IF ~Ok() THEN RETURN NIL END;
		v.RecursionTermination(callee, vals, env, asm, line, col); IF ~Ok() THEN RETURN NIL END;
		wrapper := NewState(env, asm);
		IF callee.contract.modular & (callee.parent = NIL) THEN	(* слой: «calls: contract» — вызов по контракту (тело проверяется отдельно) *)
			RETURN v.AbstractCall(callee, fargs, vals, wrapper, line, col, "calls: contract")
		END;
		IF v.InStack(callee.name) OR (v.inlineStack.len >= maxInlineDepth) THEN
			RETURN v.AbstractCall(callee, fargs, vals, wrapper, line, col, "recursion or depth limit")
		END;
		size := StatementCount(callee.body);
		IF callee.parent # NIL THEN size := 0 END;
		IF (v.inlineStack.len > 0) & (size > maxInlinedCalleeSize) THEN
			b := ObvStr.NewBuilder(); b.Add("callee too large to inline ("); b.Int(size); b.Add(" statements)"); why := b.Done();
			RETURN v.AbstractCall(callee, fargs, vals, wrapper, line, col, why^)
		END;
		IF v.inlineSpent + size > inlineBudget THEN
			b := ObvStr.NewBuilder(); b.Add("inlining budget of "); b.Int(inlineBudget); b.Add(" statements exhausted"); why := b.Done();
			RETURN v.AbstractCall(callee, fargs, vals, wrapper, line, col, why^)
		END;
		INC(v.inlineSpent, size);
		shared := A.NewNames(); keys := v.SharedNames(callee);
		FOR i := 0 TO keys.len - 1 DO IF env.Has(keys.Get(i)^) THEN shared.Add(keys.Get(i)) END END;
		lnames := C.Keys(callee.outer);
		FOR i := 0 TO lnames.len - 1 DO
			IF ~env.Has(lnames.Get(i)^) THEN
				Fail("internal: variables of enclosing procedures are not available at this call", line, col); RETURN NIL
			END
		END;
		child := ObvMap.New();
		FOR i := 0 TO shared.len - 1 DO child.Put(shared.Get(i)^, env.Get(shared.Get(i)^)) END;
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); val := vals.Get(i)(Value);
			IF (f.type IS T.Pointer) & (val IS Scalar) THEN val := NewScalar(val(Scalar).term, f.type) END;
			IF (f.type IS T.Array) & f.type(T.Array).open & (val IS ArrVal) & ~val.type(T.Array).open THEN
				IF val(ArrVal).cols = NIL THEN val := NewArr(val(ArrVal).term, val(ArrVal).length, T.NewArray(TRUE, 0, val.type(T.Array).elem))
				ELSE val := NewRecArr(val(ArrVal).cols, val(ArrVal).length, T.NewArray(TRUE, 0, val.type(T.Array).elem))
				END
			END;
			child.Put(f.name^, val)
		END;
		base := CopyNames(asm); baseLen := base.len;
		saved := v.p; v.p := callee; v.inlineStack.Add(T.Box(callee.name)); v.PushSite(line, col);
		lnames := C.Keys(callee.locals);
		FOR i := 0 TO lnames.len - 1 DO
			lv := callee.locals.Get(lnames.Get(i)^)(C.VarInfo);
			child.Put(lnames.Get(i)^, v.Fresh(lv.type, Cat(callee.name^, "_", lnames.Get(i)^, "", "")^, NIL, NIL));
			IF cpDialect THEN NilLocalFacts(Get(child, lnames.Get(i)^), FALSE, base) END
		END;
		state := NewState(child, CopyNames(base));
		IF (callee.parent = NIL) & HasSummaryInvariants(v.m) THEN
			v.p := saved; x := v.callSites.Pop();
			v.noGInv := callee.bodyOnly;
			v.CheckGlobalInvariant(state, line, col, Cat("call of ", callee.name^, "", "", "")^);
			v.noGInv := FALSE;
			v.p := callee; v.PushSite(line, col)
		END;
		FOR i := 0 TO callee.contract.requires.len - 1 DO
			req := callee.contract.requires.Get(i)(A.Expr);
			terms := A.NewNames(); terms.Add(RequireBool(v.Eval(req, child, state.asm, SpecCx(NIL, NIL, callee.consts)), req));
			v.p := saved; x := v.callSites.Pop();
			b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(callee.name);
			v.AddObligation(line, col, state.asm, terms.Get(0), b.Done());
			v.p := callee; v.PushSite(line, col)
		END;
		IF Ok() THEN finals := v.ExecBlock(callee.body, state) ELSE finals := A.NewList() END;
		v.p := saved; x := v.inlineStack.Pop(); x := v.callSites.Pop();
		IF ~Ok() THEN RETURN NIL END;
		res := NIL;
		IF finals.len = 0 THEN
			asm.Add(New("false"));
			IF callee.ret # NIL THEN res := v.Fresh(callee.ret, Cat(v.p.name^, "_", callee.name^, "_dead", "")^, NIL, NIL) END;
			RETURN res
		END;
		keys := CopyNames(shared);
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); IF f.byVar THEN keys.Add(f.name) END
		END;
		IF callee.ret # NIL THEN keys.Add(New(resultVar)) END;
		merged := v.MergeStates(finals, baseLen, Cat("ret_", callee.name^, "", "", "")^, keys);
		IF ~Ok() THEN RETURN NIL END;
		FOR i := baseLen TO merged.asm.len - 1 DO asm.Add(merged.asm.Get(i)) END;
		FOR i := 0 TO shared.len - 1 DO
			x := merged.env.Get(shared.Get(i)^); IF x # NIL THEN env.Put(shared.Get(i)^, x) END
		END;
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param);
			IF f.byVar THEN
				post := Get(merged.env, f.name^); actual := vals.Get(i)(Value);
				IF (post IS ArrVal) & (actual IS ArrVal) & ~TypeEq(post.type, actual.type) THEN
					IF post(ArrVal).cols = NIL THEN post := NewArr(post(ArrVal).term, post(ArrVal).length, actual.type)
					ELSE post := NewRecArr(post(ArrVal).cols, post(ArrVal).length, actual.type)
					END
				END;
				v.Write(wrapper, fargs.Get(i)(A.Expr), post, TRUE)
			END
		END;
		FOR i := 0 TO forget.len - 1 DO	(* ParamCbSafe: обратный вызов мог записать g после последней записи параметра *)
			x := env.Get(forget.Get(i)^);
			IF (x # NIL) & (x IS Value) THEN env.Put(forget.Get(i)^, v.Havoc(x(Value), v.Hint(forget.Get(i)^, Cat("_cb_", callee.name^, "", "", "")^)^)) END
		END;
		IF callee.ret # NIL THEN
			x := merged.env.Get(resultVar);
			IF x = NIL THEN Fail("function may complete without RETURN", line, col); RETURN NIL END;
			res := x(Value)
		END;
		RETURN res
	END InlineCall0;


	PROCEDURE (v: Verifier) SysTemps (callee: C.ProcInfo; args: A.List; env: Map; asm: Names; OUT orig: A.List): A.List, NEW;
	(* --dialect cp: SYSTEM.VAL(T, d) или SYSTEM.THISRECORD(…) на месте VAR-параметра своей процедуры (ADR 0012 п. 41):
		временная переменная $sysargN — свежее значение типа формального (запись — с неизвестным динамическим типом:
		проверки типа в вызываемой — «не поддержано», процедура пропускается); после вызова она удаляется, а
		обозначение d (или куча и память SYSTEM) забывается — HavocSysVarArg. orig: пары (имя, исходный аргумент). *)
		VAR out: A.List; i: INTEGER; f: T.Param; arg, inner: A.Expr; val: Value; b: Builder; name: Str;
	BEGIN
		orig := NIL;
		IF ~cpDialect OR callee.isImported OR callee.isModuleBody OR (args.len # callee.params.len) THEN RETURN args END;
		out := A.NewList();
		FOR i := 0 TO args.len - 1 DO
			f := callee.params.Get(i)(T.Param); arg := args.Get(i)(A.Expr);
			IF f.byVar & (RootIdent(arg) = NIL) & ((Sm.SysVarArg(arg, inner) >= 2) OR (Sm.SysVarArg(arg, inner) = 1) & Sm.NilVarOk(callee)) THEN
				(* NIL ([nil], пустое тело, Sm.NilVarOk): временная переменная, запись в неё отбрасывается *)
				val := v.EvalSysVarArg(arg, f.type, env, asm);
				IF ~Ok() THEN RETURN args END;
				IF val IS RecVal THEN val := NewRec(val(RecVal).fields, val.type, TRUE) END;
				INC(sysTemps); b := ObvStr.NewBuilder(); b.Add("$sysarg"); b.Int(sysTemps); name := b.Done();
				env.Put(name^, val);
				IF orig = NIL THEN orig := A.NewList() END;
				orig.Add(T.Box(name)); orig.Add(arg);
				out.Add(A.NewIdent(name, arg.line, arg.col))
			ELSE out.Add(arg)
			END
		END;
		RETURN out
	END SysTemps;

	PROCEDURE (v: Verifier) SysTempsDone (callee: C.ProcInfo; orig: A.List; env: Map; asm: Names), NEW;
		VAR i: INTEGER; st: State;
	BEGIN
		IF orig = NIL THEN RETURN END;
		st := NewState(env, asm);
		FOR i := 0 TO orig.len - 1 BY 2 DO
			IF env.Delete(orig.Get(i)(T.Name).s^) THEN END;
			IF Ok() & v.HavocSysVarArg(st, orig.Get(i + 1)(A.Expr), Cat("_post_", callee.name^, "", "", "")^) THEN END
		END
	END SysTempsDone;

	PROCEDURE (v: Verifier) ExecCall (calleeE: A.Expr; args: A.List; st: State; line, col: INTEGER), NEW;
		VAR callee: C.ProcInfo; orig: A.List;
	BEGIN
		orig := NIL;
		IF cpDialect & (calleeE IS A.Ident) THEN
			callee := Sm.ResolveProcName(v.m, calleeE(A.Ident).name, calleeE.line, calleeE.col);
			IF ~Ok() OR (callee = NIL) THEN RETURN END;
			args := v.SysTemps(callee, args, st.env, st.asm, orig); IF ~Ok() THEN RETURN END
		END;
		v.ExecCall0(calleeE, args, st, line, col);
		IF Ok() THEN v.SysTempsDone(callee, orig, st.env, st.asm) END
	END ExecCall;

	PROCEDURE (v: Verifier) InlineCall (callee: C.ProcInfo; args: A.List; env: Map; asm: Names; line, col: INTEGER): Value, NEW;
		VAR orig: A.List; res: Value;
	BEGIN
		args := v.SysTemps(callee, args, env, asm, orig); IF ~Ok() THEN RETURN NIL END;
		res := v.InlineCall0(callee, args, env, asm, line, col);
		IF Ok() THEN v.SysTempsDone(callee, orig, env, asm) END;
		RETURN res
	END InlineCall;

	(* --- процедура ---------------------------------------------------------- *)

	PROCEDURE NewVerifier (m: Sm.ModuleInfo; p: C.ProcInfo; overflow: BOOLEAN; dyn: Map): Verifier;
		VAR v: Verifier;
	BEGIN
		NEW(v); v.m := m; v.p := p; v.bodyRoot := p.isModuleBody; v.b := S.NewBuilder(); v.ivl := ObvIvl.New(); v.factNames := A.NewNames(); v.factTerms := A.NewNames();
		v.obligations := A.NewList(); v.pureTerm := ObvMap.New(); v.qCounter := 0; v.forCounter := 0; v.overflow := overflow; v.dyn := dyn;
		v.helpersUsed := ObvMap.New(); v.specStack := A.NewNames(); v.open := ObvMap.New(); v.tinv := NIL;
		v.lemArrs := A.NewList(); v.lemArrKeys := ObvMap.New(); v.lemInst := ObvMap.New();
		IF v.dyn = NIL THEN v.dyn := ObvMap.New() END;
		v.extArr := ObvMap.New(); v.heapEntry := ObvMap.New(); v.tagEntry := New("0"); v.heapTop := New("0");
		v.allocCount := 0; v.objinv := NIL; v.refT := A.NewList(); v.refS := A.NewList();
		v.addrKeys := A.NewNames(); v.addrNames := A.NewNames();
		v.safety := gSafety; v.assumeTerm := gAssumeTerm; v.houdini := gHoudini; v.unroll := gUnroll;
		IF v.unroll < 0 THEN v.unroll := 0 END;
		IF v.safety THEN v.overflow := TRUE END;	(* check_overflow or safety *)
		v.inlineSpent := 0; v.houdiniDepth := 0; v.houdiniStart := Services.Ticks(); v.houdiniQ0 := S.queries;
		v.inlineStack := A.NewList(); v.callSites := A.NewList(); v.root := p; v.inputs := A.NewList();
		v.hMemo := ObvMap.New();
		(* spec_named_terms и spec_function_definitions *)
		v.named := ObvMap.New();
		v.specDefs := ObvSpecFol.Definitions(m.specFunctions, m.constants);
		v.namedOn := v.specDefs # NIL; v.lemmaLimit := -1; v.lemmaTerms := NIL;
		IF ~v.namedOn THEN v.specDefs := A.NewList() END;
		IF layout.hasHeap THEN
			v.heapTop := v.b.Declare(Cat(p.name^, "_heap_top", "", "", "")^, "Int");
			v.AddFact(v.heapTop, Cat("(> ", v.heapTop^, " 0)", "", ""))
		END;
		RETURN v
	END NewVerifier;

	PROCEDURE ZeroOf (t: T.Type): Str;
		VAR z: Str;
	BEGIN
		IF t IS T.Array THEN
			z := ZeroOf(t(T.Array).elem); IF z = NIL THEN RETURN NIL END;
			RETURN Cat("((as const ", Sort(t)^, ") ", z^, ")")
		ELSIF Sort(t)^ = "Int" THEN RETURN New("0")
		ELSIF Sort(t)^ = "Bool" THEN RETURN New("false")
		END;
		RETURN NIL
	END ZeroOf;

	PROCEDURE ZeroFacts (val: Value; asm: Names);
		VAR fl: A.List; z: Str; i: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT;
	BEGIN
		IF (val IS ArrVal) & (val(ArrVal).cols # NIL) THEN
			fl := Fields(InnermostRecord(val.type));
			FOR i := 0 TO fl.len - 1 DO ZeroFacts(Get(val(ArrVal).cols, fl.Get(i)(T.Field).name^), asm) END
		ELSIF (val IS Scalar) OR (val IS ArrVal) THEN
			z := ZeroOf(val.type); IF z # NIL THEN asm.Add(S.App("=", TermOf(val), z)) END
		ELSIF val IS RecVal THEN
			fl := Fields(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO
				x := val(RecVal).fields.Get(fl.Get(i)(T.Field).name^); IF x # NIL THEN ZeroFacts(x(Value), asm) END
			END
		END
	END ZeroFacts;

	PROCEDURE ElemOf (t: T.Type): T.Type;
	BEGIN
		WHILE t IS T.Array DO t := t(T.Array).elem END;
		RETURN t
	END ElemOf;

	PROCEDURE NilLocalFacts (val: Value; inRec: BOOLEAN; asm: Names);
	(* --dialect cp: указатели и процедурные переменные в локальных переменных — NIL до тела процедуры (отчёт CP,
		10.1: «Local variables whose types are pointer types or procedure types are initialized to NIL»; BlackBox
		DevCPC486/DevCPCamd64 AllocAndInitPtrs1/FindPtrs при ptrinit: и внутри записей и массивов записей; массив
		процедурных значений вне записи — нет) *)
		VAR fl: A.List; i: INTEGER; x: ANYPTR; et: T.Type;
	BEGIN
		IF (val IS ArrVal) & (val(ArrVal).cols # NIL) THEN
			fl := Fields(InnermostRecord(val.type));
			FOR i := 0 TO fl.len - 1 DO
				x := val(ArrVal).cols.Get(fl.Get(i)(T.Field).name^); IF x # NIL THEN NilLocalFacts(x(Value), TRUE, asm) END
			END
		ELSIF val IS ArrVal THEN
			et := ElemOf(val.type);
			IF (et IS T.Pointer) OR inRec & (et IS T.Proc) THEN asm.Add(S.App("=", TermOf(val), ZeroOf(val.type))) END
		ELSIF val IS Scalar THEN
			IF (val.type IS T.Pointer) OR (val.type IS T.Proc) THEN asm.Add(S.App("=", TermOf(val), New("0"))) END
		ELSIF val IS RecVal THEN
			fl := Fields(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO
				x := val(RecVal).fields.Get(fl.Get(i)(T.Field).name^); IF x # NIL THEN NilLocalFacts(x(Value), TRUE, asm) END
			END
		END
	END NilLocalFacts;

	PROCEDURE (v: Verifier) AddInput (name: Str; t: T.Type; val: Value; byVar, isParam: BOOLEAN), NEW;
		VAR in: Input;
	BEGIN
		NEW(in); in.name := name; in.type := t; in.value := val; in.byVar := byVar; in.isParam := isParam;
		v.inputs.Add(in)
	END AddInput;

	PROCEDURE (v: Verifier) InitialEnv (asm: Names): Map, NEW;
		VAR env: Map; n: Names; i: INTEGER; x: ANYPTR; prm: T.Param; t: T.Type; mv: MemVal; b: Builder; key, sort, name, q: Str;
			val: Value;
	BEGIN
		env := ObvMap.New();
		n := C.Keys(v.m.globals);
		FOR i := 0 TO n.len - 1 DO
			t := v.m.globals.Get(n.Get(i)^)(C.VarInfo).type;
			IF ~(t IS T.Unsupported) THEN env.Put(n.Get(i)^, v.Fresh(t, v.Hint(n.Get(i)^, "")^, NIL, NIL)) END
		END;
		FOR i := 0 TO v.p.params.len - 1 DO
			prm := v.p.params.Get(i)(T.Param); t := prm.type;
			x := v.dyn.Get(prm.name^); IF x # NIL THEN t := x(T.Type) END;
			env.Put(prm.name^, v.Fresh(t, v.Hint(prm.name^, "")^, asm, NIL));
			v.AddInput(prm.name, t, Get(env, prm.name^), prm.byVar, TRUE);
			IF v.safety & v.assumeTerm & (t IS T.Array) & T.IsPrimKind(t(T.Array).elem, T.char) THEN
				val := Get(env, prm.name^); q := v.FreshQ();
				b := ObvStr.NewBuilder(); b.Add("(exists (("); b.AddStr(q); b.Add(" Int)) (and (<= 0 "); b.AddStr(q); b.Add(") (< ");
				b.AddStr(q); b.Char(" "); b.AddStr(val(ArrVal).length); b.Add(") (= (select "); b.AddStr(val(ArrVal).term); b.Char(" ");
				b.AddStr(q); b.Add(") 0)))"); asm.Add(b.Done())
			END
		END;
		n := C.Keys(v.m.globals);
		FOR i := 0 TO n.len - 1 DO
			x := env.Get(n.Get(i)^); IF x # NIL THEN v.AddInput(n.Get(i), x(Value).type, x(Value), TRUE, FALSE) END
		END;
		n := C.Keys(v.m.importedVars);
		FOR i := 0 TO n.len - 1 DO
			env.Put(n.Get(i)^, v.Fresh(v.m.importedVars.Get(n.Get(i)^)(C.VarInfo).type, v.Hint(n.Get(i)^, "")^, NIL, NIL))
		END;
		n := C.Keys(v.p.outer);
		FOR i := 0 TO n.len - 1 DO
			env.Put(n.Get(i)^, v.Fresh(v.p.outer.Get(n.Get(i)^)(C.VarInfo).type, v.Hint(n.Get(i)^, "")^, NIL, NIL))
		END;
		FOR i := 0 TO layout.keyList.len - 1 DO
			key := layout.keyList.Get(i); sort := SortOfKey(key^);
			name := v.b.Declare(v.Hint(key^, "")^, sort^);
			v.heapEntry.Put(key^, T.Box(name)); env.Put(key^, NewHeap(name, sort));
			IF layout.leaf.Get(key^) IS T.Pointer THEN v.b.reachFacts.Add(Cat("(closed_ll ", name^, " ", v.heapTop^, ")")) END
		END;
		IF layout.hasHeap THEN
			v.tagEntry := v.b.Declare(v.Hint("tag", "")^, "(Array Int Int)"); env.Put(tagVar, NewHeap(v.tagEntry, New("(Array Int Int)")))
		END;
		IF packedInvs # NIL THEN	(* TASK.md 16: флаг closed — призрачная карта, как тег *)
			FOR i := 0 TO packedInvs.len - 1 DO
				key := ClosedKey(packedInvs.Get(i)(Sm.ObjectInvariant));
				env.Put(key^, NewHeap(v.b.Declare(v.Hint("closed", "")^, "(Array Int Bool)"), New("(Array Int Bool)")))
			END
		END;
		n := C.Keys(v.m.globals); AddAll(n, C.Keys(v.m.importedVars)); AddAll(n, C.Keys(v.p.outer));
		FOR i := 0 TO v.p.params.len - 1 DO n.Add(v.p.params.Get(i)(T.Param).name) END;
		FOR i := 0 TO n.len - 1 DO
			x := env.Get(n.Get(i)^); IF x # NIL THEN v.AddPointerFacts(x(Value), env, TRUE, asm) END
		END;
		IF v.p.isModuleBody & (v.m.globalInvariants.len > 0) THEN
			n := C.Keys(v.m.globals);
			FOR i := 0 TO n.len - 1 DO x := env.Get(n.Get(i)^); IF x # NIL THEN ZeroFacts(x(Value), asm) END END
		END;
		n := C.Keys(v.p.locals);
		FOR i := 0 TO n.len - 1 DO
			env.Put(n.Get(i)^, v.Fresh(v.p.locals.Get(n.Get(i)^)(C.VarInfo).type, v.Hint(n.Get(i)^, "")^, NIL, NIL));
			IF cpDialect & ~v.p.isModuleBody THEN NilLocalFacts(Get(env, n.Get(i)^), FALSE, asm) END
		END;
		NEW(mv); b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_memory");
		mv.term := v.b.Declare(b.Done()^, "(Array Int Int)"); env.Put(memoryVar, mv);
		RETURN env
	END InitialEnv;

	PROCEDURE (v: Verifier) EmitOverride (env0: Map; asm0: Names), NEW;
	(* CP: переопределение U_M метода со спецификацией S = T_M_Contract (p.refines, ObvCpLower.LinkContracts) —
		поведенческая подтипизация по контрактам (Liskov–Wing, Kassios–Müller): S.pre => U_M.pre и
		old(S.pre) & U_M.post => S.post. Состояние входа — начальное состояние проверки U_M (приёмник уже типа U);
		после — хавок рамки U_M (её глобальные, куча, VAR-параметры). *)
		VAR x: ANYPTR; spec, p: C.ProcInfo; asm: Names; pre, specPre, post, postC, specPost: Map; i: INTEGER; prm: T.Param;
			vals: A.List; val, res: Value; e: A.Expr; term, tag, lenOv: Str; b: Builder; g: Names; sc: Map;
	BEGIN
		p := v.p; x := v.m.procs.Get(p.refines^);
		IF (x = NIL) OR ~(x IS C.ProcInfo) THEN RETURN END;
		spec := x(C.ProcInfo);
		sc := NIL; IF spec.isImported THEN sc := spec.consts END;	(* метод импортного типа: константы заглушки *)
		IF spec.params.len # p.params.len THEN
			Fail(Cat("an overriding method must have the parameters of ", spec.name^, "", "", "")^, p.line, p.col); RETURN
		END;
		tag := Cat(p.name^, "_ovr", "", "", "");
		asm := CopyNames(asm0);
		pre := v.ContractEnv(env0); specPre := ObvScopes.CopyMap(pre); vals := A.NewList();
		FOR i := 0 TO p.params.len - 1 DO vals.Add(pre.Get(p.params.Get(i)(T.Param).name^)) END;
		FOR i := 0 TO spec.params.len - 1 DO
			IF vals.Get(i) # NIL THEN specPre.Put(spec.params.Get(i)(T.Param).name^, vals.Get(i)) END
		END;
		IF spec.isImported & (vals.len > 0) & (vals.Get(0) # NIL) & (vals.Get(0) IS Scalar) & (vals.Get(0)(Value).type IS T.Pointer) THEN
			asm.Add(S.Not(S.App("=", vals.Get(0)(Scalar).term, New("0"))))	(* x.M: приёмник не NIL (как RecvNotNil у своих спецификаций) *)
		END;
		FOR i := 0 TO spec.contract.requires.len - 1 DO
			e := spec.contract.requires.Get(i)(A.Expr); asm.Add(RequireBool(v.Eval(e, specPre, asm, SpecCx(NIL, NIL, sc)), e))
		END;
		IF ~Ok() THEN RETURN END;
		FOR i := 0 TO p.contract.requires.len - 1 DO
			e := p.contract.requires.Get(i)(A.Expr);
			term := RequireBool(v.Eval(e, pre, asm, SpecCx(NIL, NIL, NIL)), e);
			b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(p.name);
			b.Add(" follows from the contract of "); b.AddStr(spec.name);
			v.AddObligation(p.line, p.col, asm, term, b.Done());
			asm.Add(term)
		END;
		IF ~Ok() OR (spec.contract.ensures.len = 0) THEN RETURN END;
		post := ObvScopes.CopyMap(env0);
		g := C.Keys(p.modified);
		FOR i := 0 TO g.len - 1 DO
			IF post.Has(g.Get(i)^) THEN post.Put(g.Get(i)^, v.Havoc(Get(post, g.Get(i)^), Cat(tag^, "_", g.Get(i)^, "", "")^)) END
		END;
		IF p.writesHeap THEN v.HavocCalleeHeap(post, tag^, p) END;
		IF (p.writesMemory OR cpDialect) & post.Has(memoryVar) THEN post.Put(memoryVar, v.Havoc(Get(post, memoryVar), v.Hint("memory", "_ovr")^)) END;
		FOR i := 0 TO p.params.len - 1 DO
			prm := p.params.Get(i)(T.Param);
			IF prm.byVar & post.Has(prm.name^) THEN
				val := Get(post, prm.name^); lenOv := NIL; IF val IS ArrVal THEN lenOv := val(ArrVal).length END;
				val := v.Fresh(val.type, Cat(tag^, "_", prm.name^, "", "")^, NIL, lenOv); v.AddPointerFacts(val, post, FALSE, asm);
				post.Put(prm.name^, val)
			END
		END;
		res := NIL;
		IF p.ret # NIL THEN res := v.Fresh(p.ret, Cat(tag^, "_result", "", "", "")^, NIL, NIL); v.AddPointerFacts(res, post, FALSE, asm) END;
		postC := v.ContractEnv(post);
		FOR i := 0 TO p.contract.ensures.len - 1 DO
			e := p.contract.ensures.Get(i)(A.Expr); asm.Add(RequireBool(v.Eval(e, postC, asm, SpecCx(pre, res, NIL)), e))
		END;
		IF ~Ok() THEN RETURN END;
		specPost := ObvScopes.CopyMap(postC);
		FOR i := 0 TO spec.params.len - 1 DO
			x := postC.Get(p.params.Get(i)(T.Param).name^);
			IF x # NIL THEN specPost.Put(spec.params.Get(i)(T.Param).name^, x) END
		END;
		FOR i := 0 TO spec.contract.ensures.len - 1 DO
			e := spec.contract.ensures.Get(i)(A.Expr);
			term := RequireBool(v.Eval(e, specPost, asm, SpecCx(specPre, res, sc)), e);
			b := ObvStr.NewBuilder(); b.Add("postcondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(spec.name);
			b.Add(" follows from the contract of "); b.AddStr(p.name);
			v.AddObligation(p.line, p.col, asm, term, b.Done())
		END
	END EmitOverride;

	PROCEDURE RecordWide (k: Str): Str;
	(* "$f:R.f" -> "$f:R.*" *)
		VAR i: INTEGER;
	BEGIN
		i := ObvStr.Len(k^) - 1; WHILE (i > 3) & (k[i] # ".") DO DEC(i) END;
		RETURN Cat(ObvStr.Sub(k^, 0, i + 1)^, "*", "", "", "")
	END RecordWide;

	PROCEDURE (v: Verifier) CheckFrameBy (fr: Map; spec: Str), NEW;
	(* заявленная рамка fr (своя — spec = NIL, иначе рамка спецификации метода spec) должна покрывать вычисленную рамку
		v.p (ObvSema.ComputeEffects: глобалы, куча, память); вызов чужого кода (обратный вызов может менять что угодно у
		клиента) рамкой не выражается. Иначе — FAIL. *)
		VAR n: Names; i: INTEGER; fields: BOOLEAN; k: Str;
		PROCEDURE Miss (IN what: ARRAY OF CHAR);
			VAR b: Builder;
		BEGIN
			b := ObvStr.NewBuilder(); b.Add("modifies clause ");
			IF spec # NIL THEN b.Add("of "); b.AddStr(spec); b.Char(" ") END;
			b.Add("covers "); b.Add(what);
			v.AddObligation(v.p.line, v.p.col, v.NewAsm(), New("false"), b.Done())
		END Miss;
	BEGIN
		n := C.SortedKeys(v.p.modified);
		FOR i := 0 TO n.len - 1 DO
			IF (v.m.globals.Has(n.Get(i)^) OR v.m.importedVars.Has(n.Get(i)^)) & ~fr.Has(n.Get(i)^) THEN Miss(n.Get(i)^) END
		END;
		IF v.p.writesHeap & ~fr.Has("$heap") THEN
			n := C.SortedKeys(fr); fields := FALSE;
			FOR i := 0 TO n.len - 1 DO IF C.IsFieldKey(n.Get(i)^) THEN fields := TRUE END END;
			IF v.p.heapAll OR (v.p.heapFields = NIL) OR ~fields THEN Miss("HEAP")
			ELSE	(* рамка по полям: каждое записываемое поле — в рамке (поле или вся запись) *)
				n := C.SortedKeys(v.p.heapFields);
				FOR i := 0 TO n.len - 1 DO
					k := n.Get(i);
					IF ~fr.Has(k^) & ~fr.Has(RecordWide(k)^) THEN Miss(ObvStr.Sub(k^, 3, ObvStr.Len(k^) - 3)^) END
				END
			END
		END;
		IF v.p.writesMemory & ~fr.Has(memoryVar) THEN Miss("MEMORY") END;
		IF v.p.callsUnknown THEN Miss("calls of unknown code (procedure variable, method, imported procedure without contract)") END
	END CheckFrameBy;

	PROCEDURE (v: Verifier) CheckFrame, NEW;
	(* modifies: своя заявленная рамка; метод с телом — и рамки спецификаций выше (TASK.md 18): вызов x.M по
		спецификации S с modifies хавочит только рамку S, поэтому каждое тело M этого модуля, куда он может попасть,
		меняет не больше (FAIL «modifies clause of S covers X»). Переопределения из других модулей доверены. *)
		VAR i: INTEGER; x: ANYPTR;
	BEGIN
		IF v.p.isModuleBody THEN RETURN END;
		IF v.p.frame # NIL THEN v.CheckFrameBy(v.p.frame, NIL) END;
		IF v.p.frameSpecs # NIL THEN
			FOR i := 0 TO v.p.frameSpecs.len - 1 DO
				x := v.m.procs.Get(v.p.frameSpecs.Get(i)^);
				IF (x # NIL) & (x IS C.ProcInfo) & x(C.ProcInfo).ownSpec & (x(C.ProcInfo).frame # NIL) THEN
					v.CheckFrameBy(x(C.ProcInfo).frame, x(C.ProcInfo).name)
				END
			END
		END
	END CheckFrame;

	PROCEDURE (v: Verifier) CheckNoCallback, NEW;
	(* nocallback (formal-module.md, раздел 17): процедура и всё, что она зовёт по имени, не зовут процедурные значения,
		методы без привязки и импортные процедуры без nocallback (ObvSema.ComputeEffects: foreignCalls). Иначе — FAIL *)
	BEGIN
		IF v.p.noCallback & ~v.p.isImported & ~v.p.isModuleBody & v.p.foreignCalls THEN
			v.AddObligation(v.p.line, v.p.col, v.NewAsm(), New("false"),
				Cat("nocallback: ", v.p.name^, " calls no code that may call back (procedure variable, method, imported procedure without nocallback)", "", ""))
		END
	END CheckNoCallback;

	PROCEDURE (v: Verifier) Verify, NEW;
		VAR asm: Names; env: Map; st: State; pre: Map; i: INTEGER; req: A.Expr; n: Names; x: ANYPTR; prm: T.Param;
			states: A.List; s: State;
	BEGIN
		asm := v.NewAsm(); env := v.InitialEnv(asm);
		IF ~Ok() THEN RETURN END;
		v.CheckFrame; v.CheckNoCallback;
		IF v.p.refines # NIL THEN v.EmitOverride(ObvScopes.CopyMap(env), CopyNames(asm)); IF ~Ok() THEN RETURN END END;
		st := NewState(env, CopyNames(asm));
		v.oldEnv := v.ContractEnv(st.env); pre := v.ContractEnv(st.env);
		FOR i := 0 TO v.p.contract.requires.len - 1 DO
			req := v.p.contract.requires.Get(i)(A.Expr);
			st.asm.Add(RequireBool(v.Eval(req, pre, st.asm, SpecCx(NIL, NIL, NIL)), req))
		END;
		IF EntryPoint(v.p) THEN v.AssumeModuleInvariant(st) ELSE v.AssumeInitOnce(st) END;
		IF ~v.p.isModuleBody & v.p.bodyOnly THEN v.AssumeObjectInvariants(st)
		ELSIF ~v.p.isModuleBody THEN v.AssumeGlobalInvariant(st)
		ELSIF v.m.objectInvariants.len > 0 THEN
			v.CheckFreshObjectInvariants(NewState(ObvScopes.CopyMap(st.env), A.NewNames()));
			v.AssumeObjectInvariants(st)
		END;
		n := C.Keys(v.m.globals);
		FOR i := 0 TO n.len - 1 DO
			x := st.env.Get(n.Get(i)^); IF x # NIL THEN v.AssumeInvariantsOfValue(x(Value), st.env, st.asm) END
		END;
		FOR i := 0 TO v.p.params.len - 1 DO
			prm := v.p.params.Get(i)(T.Param); x := st.env.Get(prm.name^);
			IF x # NIL THEN v.AssumeInvariantsOfValue(x(Value), st.env, st.asm) END
		END;
		IF ~Ok() THEN RETURN END;
		states := v.ExecBlock(v.p.body, st);
		IF ~Ok() THEN RETURN END;
		FOR i := 0 TO states.len - 1 DO
			s := states.Get(i)(State);
			IF ~v.p.isModuleBody & (v.p.ret # NIL) THEN
				v.AddObligation(v.p.line, v.p.col, s.asm, New("false"), New("missing return"))
			ELSE v.CheckPostconditions(s, NIL, v.p.line, v.p.col)
			END
		END
	END Verify;

	(* --- модуль -------------------------------------------------------------- *)

	PROCEDURE AddRecord (t: T.Type; out: A.List);
		VAR i: INTEGER; r: T.Record;
	BEGIN
		IF t = NIL THEN RETURN END;
		IF t IS T.Record THEN
			r := t(T.Record);
			IF Contains(out, r) THEN RETURN END;
			out.Add(r);
			IF r.base # NIL THEN AddRecord(r.base, out) END;
			FOR i := 0 TO r.fields.len - 1 DO AddRecord(r.fields.Get(i)(T.Field).type, out) END
		ELSIF t IS T.Array THEN AddRecord(t(T.Array).elem, out)
		END
	END AddRecord;

	PROCEDURE AddMapTypes (m: Map; vars: BOOLEAN; out: A.List);
		VAR i: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT;
	BEGIN
		FOR i := 0 TO m.Slots() - 1 DO
			IF m.At(i, k, x, n) & (x # NIL) THEN
				IF vars THEN AddRecord(x(C.VarInfo).type, out)
				ELSIF x IS T.Type THEN AddRecord(x(T.Type), out)
				END
			END
		END
	END AddMapTypes;

	PROCEDURE CollectRecordTypes (m: Sm.ModuleInfo): A.List;
		VAR out: A.List; i, j: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT; p: C.ProcInfo;
	BEGIN
		out := A.NewList();
		AddMapTypes(m.types, FALSE, out); AddMapTypes(m.globals, TRUE, out);
		FOR i := 0 TO m.procs.Slots() - 1 DO
			IF m.procs.At(i, k, x, n) THEN
				p := x(C.ProcInfo);
				IF ~p.isImported THEN
					FOR j := 0 TO p.params.len - 1 DO AddRecord(p.params.Get(j)(T.Param).type, out) END;
					AddRecord(p.ret, out); AddMapTypes(p.locals, TRUE, out); AddMapTypes(p.types, FALSE, out)
				END
			END
		END;
		AddMapTypes(m.moduleBody.types, FALSE, out);
		RETURN out
	END CollectRecordTypes;

	PROCEDURE NewReport (name: Str; body: BOOLEAN; v: Verifier): Report;
		VAR r: Report;
	BEGIN
		NEW(r); r.name := name; r.moduleBody := body; r.obligations := v.obligations; r.builder := v.b;
		r.procName := v.p.name; r.helpersUsed := v.helpersUsed;
		r.proc := v.p; r.inputs := v.inputs; r.heapEntry := v.heapEntry; r.tagEntry := v.tagEntry;
		r.named := v.named; r.specDefs := v.specDefs; r.ivl := v.ivl;
		RETURN r
	END NewReport;

	PROCEDURE (d: BDecls) Sort (IN name: ARRAY OF CHAR): Str;
	BEGIN
		RETURN d.b.DeclSort(name)
	END Sort;

	PROCEDURE ReportDecls* (r: Report): SF.Decls;
	(** builder.declarations отчёта для моста ObvSmtFol *)
		VAR d: BDecls;
	BEGIN
		NEW(d); d.b := r.builder; RETURN d
	END ReportDecls;

	PROCEDURE RunVerifier (VAR v: Verifier; m: Sm.ModuleInfo; p: C.ProcInfo; overflow: BOOLEAN; dyn: Map);
	(* одна попытка; layoutGrew — прочтена неактивная карта кучи (ADR 0012 п. 55): ошибка снята, нужен повтор *)
		VAR uns: Str;
	BEGIN
		uns := unsupported; layoutGrew := FALSE; S.dryRun := FALSE;
		v := NewVerifier(m, p, overflow, dyn);
		v.Verify;
		IF layoutGrew THEN T.SetErr(NIL); unsupported := uns; S.dryRun := FALSE END
	END RunVerifier;

	PROCEDURE VerifyOne (m: Sm.ModuleInfo; p: C.ProcInfo; name: Str; dyn: Map; body, overflow: BOOLEAN; res: Result);
		VAR v: Verifier; b: Builder;
	BEGIN
		gProcStart := Services.Ticks(); gProcQ0 := S.queries; gProcW0 := Work();
		IF gSafety & gKeepGoing & ModQueryOver(60) THEN
			b := ObvStr.NewBuilder(); b.AddStr(name); b.Add(": module budget exhausted (--module-query-budget/--module-work-budget)"); res.skipped.Add(b.Done());
			RETURN
		END;
		IF gSafety & gKeepGoing & (gGenDeadline > 0) & (gProcStart > gGenDeadline) THEN
			S.NoteWallCap(S.capDeadline);
			b := ObvStr.NewBuilder(); b.AddStr(name); b.Add(": time budget exhausted (--deadline)"); res.skipped.Add(b.Done());
			RETURN
		END;
		Trace("proc", name^);
		REPEAT RunVerifier(v, m, p, overflow, dyn) UNTIL ~layoutGrew;
		IF Ok() THEN res.reports.Add(NewReport(name, body, v))
		ELSIF gKeepGoing & (unsupported = NIL) THEN
			b := ObvStr.NewBuilder(); b.AddStr(name); b.Add(": "); b.AddStr(T.err.msg);
			IF T.err.line > 0 THEN b.Add(" (line "); b.Int(T.err.line); b.Char(")") END;
			res.skipped.Add(b.Done()); T.SetErr(NIL)
		END
	END VerifyOne;

	PROCEDURE GuardedX (e: A.Expr; IN x: ARRAY OF CHAR; tt: A.Names): BOOLEAN;
	(* e = x или x(T1)(T2)…: TRUE, типы охран — в tt *)
		VAR g: A.Names; i: INTEGER;
	BEGIN
		g := A.NewNames();
		WHILE e IS A.TypeGuard DO g.Add(e(A.TypeGuard).typeName); e := e(A.TypeGuard).base END;
		IF (e IS A.Ident) & (e(A.Ident).name^ = x) THEN
			FOR i := 0 TO g.len - 1 DO tt.Add(g.Get(i)) END;
			RETURN TRUE
		END;
		RETURN FALSE
	END GuardedX;

	PROCEDURE DynTestExpr (e: A.Expr; IN x: ARRAY OF CHAR; callee: BOOLEAN; tt: A.Names): BOOLEAN;
	(* DynTests: обращения к параметру x в e — только x(T)…, x(T)… IS T, x(T)….f (поле, не вызов метода); иначе FALSE *)
		VAR i: INTEGER; ok: BOOLEAN; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN TRUE END;
		WITH e: A.Ident DO RETURN e.name^ # x
		| e: A.Field DO
			IF GuardedX(e.base, x, tt) THEN RETURN ~callee END;	(* вызов метода x.M: привязка по динамическому типу *)
			RETURN DynTestExpr(e.base, x, FALSE, tt)
		| e: A.TypeGuard DO
			IF GuardedX(e, x, tt) THEN RETURN TRUE END;
			RETURN DynTestExpr(e.base, x, FALSE, tt)
		| e: A.Deref DO RETURN DynTestExpr(e.base, x, FALSE, tt)
		| e: A.Index DO RETURN DynTestExpr(e.base, x, FALSE, tt) & DynTestExpr(e.index, x, FALSE, tt)
		| e: A.CallExpr DO
			ok := DynTestExpr(e.callee, x, TRUE, tt);
			FOR i := 0 TO e.args.len - 1 DO ok := ok & DynTestExpr(e.args.Get(i)(A.Expr), x, FALSE, tt) END;
			RETURN ok
		| e: A.BinOp DO
			IF (e.op^ = "IS") & (e.right IS A.Ident) & GuardedX(e.left, x, tt) THEN tt.Add(e.right(A.Ident).name); RETURN TRUE END;
			RETURN DynTestExpr(e.left, x, FALSE, tt) & DynTestExpr(e.right, x, FALSE, tt)
		| e: A.UnOp DO RETURN DynTestExpr(e.operand, x, FALSE, tt)
		| e: A.OldExpr DO RETURN DynTestExpr(e.inner, x, FALSE, tt)
		| e: A.QuantExpr DO RETURN DynTestExpr(e.domain, x, FALSE, tt) & DynTestExpr(e.body, x, FALSE, tt)
		| e: A.SetLit DO
			ok := TRUE;
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); ok := ok & DynTestExpr(se.first, x, FALSE, tt) & DynTestExpr(se.last, x, FALSE, tt)
			END;
			RETURN ok
		ELSE RETURN TRUE
		END
	END DynTestExpr;

	PROCEDURE DynTestStmts (l: A.List; IN x: ARRAY OF CHAR; tt: A.Names): BOOLEAN;
		VAR i, j: INTEGER; s: A.Stmt; ok: BOOLEAN; br: A.WithBranch;
	BEGIN
		IF l = NIL THEN RETURN TRUE END;
		ok := TRUE; i := 0;
		WHILE ok & (i < l.len) DO
			s := l.Get(i)(A.Stmt);
			WITH s: A.Assign DO ok := DynTestExpr(s.target, x, FALSE, tt) & DynTestExpr(s.value, x, FALSE, tt)
			| s: A.CallStmt DO
				ok := DynTestExpr(s.callee, x, TRUE, tt);
				FOR j := 0 TO s.args.len - 1 DO ok := ok & DynTestExpr(s.args.Get(j)(A.Expr), x, FALSE, tt) END
			| s: A.Assert DO ok := DynTestExpr(s.cond, x, FALSE, tt)
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO
					ok := ok & DynTestExpr(s.branches.Get(j)(A.IfBranch).cond, x, FALSE, tt) & DynTestStmts(s.branches.Get(j)(A.IfBranch).body, x, tt)
				END;
				ok := ok & DynTestStmts(s.elseBody, x, tt)
			| s: A.While DO ok := DynTestExpr(s.cond, x, FALSE, tt) & DynTestStmts(s.body, x, tt) & (s.loopAnnotation = NIL)
			| s: A.Repeat DO ok := DynTestExpr(s.cond, x, FALSE, tt) & DynTestStmts(s.body, x, tt) & (s.loopAnnotation = NIL)
			| s: A.Case DO
				ok := DynTestExpr(s.expr, x, FALSE, tt);
				FOR j := 0 TO s.branches.len - 1 DO ok := ok & DynTestStmts(s.branches.Get(j)(A.CaseBranch).body, x, tt) END;
				ok := ok & DynTestStmts(s.elseBody, x, tt)
			| s: A.For DO
				ok := (s.var.name^ # x) & DynTestExpr(s.start, x, FALSE, tt) & DynTestExpr(s.end, x, FALSE, tt)
					& DynTestExpr(s.step, x, FALSE, tt) & DynTestStmts(s.body, x, tt) & (s.loopAnnotation = NIL)
			| s: A.Return DO ok := DynTestExpr(s.value, x, FALSE, tt)
			| s: A.Loop DO ok := DynTestStmts(s.body, x, tt)
			| s: A.Exit DO
			| s: A.With DO
				FOR j := 0 TO s.branches.len - 1 DO
					br := s.branches.Get(j)(A.WithBranch);
					IF br.var.name^ = x THEN tt.Add(br.typeName) END;
					ok := ok & DynTestStmts(br.body, x, tt)
				END;
				ok := ok & DynTestStmts(s.elseBody, x, tt)
			ELSE ok := FALSE
			END;
			INC(i)
		END;
		RETURN ok
	END DynTestStmts;

	PROCEDURE DynTests (m: Sm.ModuleInfo; p: C.ProcInfo; IN x: ARRAY OF CHAR; OUT tt: A.Names): BOOLEAN;
	(* Variants: динамический тип параметра-записи x виден телу p только через проверки x(T), x IS T, WITH x: T (типы — tt;
		прочие обращения — поля x.f): тогда два динамических типа с одинаковым ответом «расширяет T» для каждого T из tt
		неразличимы, и достаточно одного варианта на класс. Иначе (x целиком: аргумент, присваивание, вызов метода; вложенные
		процедуры; контракт процедуры; аннотации циклов) — FALSE, перебор всех расширений *)
		VAR i: INTEGER; k: ObvMap.Key; x2: ANYPTR; xi: LONGINT;
	BEGIN
		tt := A.NewNames();
		IF (p.body = NIL) OR (p.contract # NIL) & ((p.contract.requires.len > 0) OR (p.contract.ensures.len > 0)) THEN RETURN FALSE END;
		FOR i := 0 TO m.procs.Slots() - 1 DO
			IF m.procs.At(i, k, x2, xi) & (x2 # NIL) & (x2 IS C.ProcInfo) & (x2(C.ProcInfo).parent # NIL)
				& (x2(C.ProcInfo).parent^ = p.name^) THEN RETURN FALSE END
		END;
		RETURN DynTestStmts(p.body, x, tt)
	END DynTests;

	PROCEDURE Variants (m: Sm.ModuleInfo; p: C.ProcInfo; recs: A.List; overflow: BOOLEAN; res: Result);
		VAR dp, exts: A.List; i, j, k: INTEGER; prm: T.Param; r, t: T.Record; idx: POINTER TO ARRAY OF INTEGER;
			dyn: Map; b: Builder; first, done: BOOLEAN; e: A.List; tt: A.Names; tr, e2: A.List; known: BOOLEAN; keys: Map;
			kb: Builder; key: Str;
	BEGIN
		dp := A.NewList(); exts := A.NewList();
		FOR i := 0 TO p.params.len - 1 DO
			prm := p.params.Get(i)(T.Param);
			IF (prm.byVar OR prm.inMode) & (prm.type IS T.Record) THEN	(* CP IN: тоже по ссылке, динамический тип сохраняется *)
				e := A.NewList();
				FOR j := 0 TO recs.len - 1 DO
					r := recs.Get(j)(T.Record);
					IF r.Extends(prm.type(T.Record)) THEN
						k := e.len; e.Add(r);
						WHILE (k > 0) & (e.Get(k - 1)(T.Record).name^ > r.name^) DO e.Set(k, e.Get(k - 1)); DEC(k) END;
						e.Set(k, r)
					END
				END;
				IF (e.len > 1) & DynTests(m, p, prm.name^, tt) THEN	(* один представитель на класс по ответам x IS T, T из tt *)
					tr := A.NewList(); known := TRUE;
					FOR j := 0 TO tt.len - 1 DO
						t := NIL; FOR k := 0 TO recs.len - 1 DO IF recs.Get(k)(T.Record).name^ = tt.Get(j)^ THEN t := recs.Get(k)(T.Record) END END;
						IF t = NIL THEN known := FALSE ELSE tr.Add(t) END
					END;
					IF known THEN
						keys := ObvMap.New(); e2 := A.NewList();
						FOR j := 0 TO e.len - 1 DO
							r := e.Get(j)(T.Record); kb := ObvStr.NewBuilder(); kb.Char("k");
							FOR k := 0 TO tr.len - 1 DO IF r.Extends(tr.Get(k)(T.Record)) THEN kb.Char("1") ELSE kb.Char("0") END END;
							key := kb.Done();
							IF ~keys.Has(key^) THEN keys.Put(key^, NIL); e2.Add(r) END
						END;
						IF e2.len < e.len THEN known := FALSE; e := e2; dp.Add(prm); exts.Add(e) END	(* и при одном классе: тип представителя *)
					ELSE known := TRUE
					END
				ELSE known := TRUE
				END;
				IF known & (e.len > 1) THEN dp.Add(prm); exts.Add(e) END
			END
		END;
		IF dp.len = 0 THEN VerifyOne(m, p, p.name, NIL, FALSE, overflow, res); RETURN END;
		NEW(idx, dp.len); FOR i := 0 TO dp.len - 1 DO idx[i] := 0 END;
		done := FALSE;
		WHILE ~done & Ok() DO
			dyn := ObvMap.New(); b := ObvStr.NewBuilder(); b.AddStr(p.name); first := TRUE;
			FOR i := 0 TO dp.len - 1 DO
				prm := dp.Get(i)(T.Param); t := exts.Get(i)(A.List).Get(idx[i])(T.Record);
				dyn.Put(prm.name^, t);
				IF t # prm.type THEN
					IF first THEN b.Add(" [") ELSE b.Add(", ") END; first := FALSE;
					b.AddStr(prm.name); b.Add(": "); b.AddStr(t.name)
				END
			END;
			IF ~first THEN b.Char("]") END;
			VerifyOne(m, p, b.Done(), dyn, FALSE, overflow, res);
			i := dp.len - 1;
			LOOP
				IF i < 0 THEN done := TRUE; EXIT END;
				INC(idx[i]);
				IF idx[i] < exts.Get(i)(A.List).len THEN EXIT END;
				idx[i] := 0; DEC(i)
			END
		END
	END Variants;

	PROCEDURE Strengthening (m: Sm.ModuleInfo; overflow: BOOLEAN; res: Result);
		VAR i, j: INTEGER; d, bi, info: Sm.InvariantInfo; cur: T.Record; p: C.ProcInfo; v: Verifier; env: Map; asm, terms: Names;
			g: Names; name: Str; b: Builder; val: Value;
	BEGIN
		FOR i := 0 TO m.typeInvariants.len - 1 DO
			IF Ok() THEN
				d := m.typeInvariants.Get(i)(Sm.InvariantInfo);
				bi := NIL; cur := d.record.base;
				WHILE (cur # NIL) & (bi = NIL) DO
					FOR j := 0 TO m.typeInvariants.len - 1 DO
						info := m.typeInvariants.Get(j)(Sm.InvariantInfo);
						IF info.record = cur THEN bi := info END
					END;
					cur := cur.base
				END;
				IF bi # NIL THEN
					b := ObvStr.NewBuilder(); b.AddStr(d.record.name); b.Add(" invariant strengthening ("); b.AddStr(d.procName); b.Char(")");
					name := b.Done();
					p := C.NewProcInfo(name, d.line, d.col); p.consts := m.constants; p.types := m.types;
					v := NewVerifier(m, p, overflow, NIL);
					env := ObvMap.New(); asm := v.NewAsm(); g := C.Keys(m.globals);
					FOR j := 0 TO g.len - 1 DO
						b := ObvStr.NewBuilder(); b.AddStr(d.record.name); b.Add("_inv_"); b.AddStr(g.Get(j));
						env.Put(g.Get(j)^, v.Fresh(m.globals.Get(g.Get(j)^)(C.VarInfo).type, b.Done()^, NIL, NIL))
					END;
					FOR j := 0 TO g.len - 1 DO v.AssumeInvariantsOfValue(Get(env, g.Get(j)^), env, asm) END;
					b := ObvStr.NewBuilder(); b.AddStr(d.record.name); b.Add("_inv_value");
					val := v.Fresh(d.record, b.Done()^, NIL, NIL);
					AddAll(asm, v.EvaluateInvariant(d, val, env, asm));
					terms := v.EvaluateInvariant(bi, val, env, asm);
					b := ObvStr.NewBuilder(); b.AddStr(d.record.name); b.Add(" invariant implies "); b.AddStr(bi.record.name); b.Add(" invariant");
					FOR j := 0 TO terms.len - 1 DO v.AddObligation(d.line, d.col, asm, terms.Get(j), b.Done()) END;
					IF Ok() THEN res.reports.Add(NewReport(name, FALSE, v)); res.reports.Get(res.reports.len - 1)(Report).noBuilder := TRUE END
				END
			END
		END
	END Strengthening;

	PROCEDURE CollectRecCalls (e: A.Expr; name: Map; conds: A.List; pos: Names; out: A.List);
	(* вызовы функций цикла name (13.9: взаимная рекурсия) с условиями пути: ITE, правая часть &, OR, -> *)
		VAR i: INTEGER; rc: RecCall; c2: A.List; p2: Names;

		PROCEDURE With (x: A.Expr; IN sign: ARRAY OF CHAR);
		BEGIN
			c2 := conds.Copy(); p2 := A.NewNames(); FOR i := 0 TO pos.len - 1 DO p2.Add(pos.Get(i)) END;
			c2.Add(x); p2.Add(New(sign))
		END With;

	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.CallExpr DO
			IF (e.callee IS A.Ident) & name.Has(e.callee(A.Ident).name^) THEN
				NEW(rc); rc.call := e; rc.conds := conds; rc.pos := pos; out.Add(rc)
			END;
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "ITE") & (e.args.len = 3) THEN
				CollectRecCalls(e.args.Get(0)(A.Expr), name, conds, pos, out);
				With(e.args.Get(0)(A.Expr), "+"); CollectRecCalls(e.args.Get(1)(A.Expr), name, c2, p2, out);
				With(e.args.Get(0)(A.Expr), "-"); CollectRecCalls(e.args.Get(2)(A.Expr), name, c2, p2, out)
			ELSE
				FOR i := 0 TO e.args.len - 1 DO CollectRecCalls(e.args.Get(i)(A.Expr), name, conds, pos, out) END
			END
		| e: A.BinOp DO
			CollectRecCalls(e.left, name, conds, pos, out);
			IF (e.op^ = "&") OR (e.op^ = "->") THEN With(e.left, "+"); CollectRecCalls(e.right, name, c2, p2, out)
			ELSIF (e.op^ = "|") OR (e.op^ = "OR") THEN With(e.left, "-"); CollectRecCalls(e.right, name, c2, p2, out)
			ELSE CollectRecCalls(e.right, name, conds, pos, out)
			END
		| e: A.UnOp DO CollectRecCalls(e.operand, name, conds, pos, out)
		| e: A.Index DO CollectRecCalls(e.base, name, conds, pos, out); CollectRecCalls(e.index, name, conds, pos, out)
		| e: A.Field DO CollectRecCalls(e.base, name, conds, pos, out)
		ELSE
		END
	END CollectRecCalls;

	PROCEDURE MeasureReport (m: Sm.ModuleInfo; fn: C.SpecFunction; overflow: BOOLEAN; res: Result);
	(* 10.2: отчёт F — для каждого рекурсивного вызова F(args) под условиями пути: 0 <= мера(params) и
		мера(args) < мера(params). Пока не доказано, define-fun-rec F может быть противоречивым — обязательства,
		опирающиеся на F, снимаются до unknown (ApplyHelperDependencies) *)
		VAR p: C.ProcInfo; v: Verifier; env, argEnv: Map; asm, asm2: Names; i, j: INTEGER; prm: T.Param; c: Ctx; mt, mc, t, sym: Str;
			calls: A.List; rc: RecCall; x: A.Expr; g: C.SpecFunction;
	BEGIN
		p := C.NewProcInfo(fn.name, fn.line, fn.col); p.consts := m.constants; p.types := m.types;
		v := NewVerifier(m, p, overflow, NIL); v.lemmaLimit := 0;
		env := ObvMap.New(); asm := v.NewAsm();
		FOR i := 0 TO fn.params.len - 1 DO	(* без фактов диапазона: define-fun-rec задана на всех Int, массивах и длинах *)
			prm := fn.params.Get(i)(T.Param); sym := v.b.Declare(Cat(fn.name^, "_", prm.name^, "", "")^, Sort(prm.type)^);
			IF prm.type IS T.Array THEN env.Put(prm.name^, NewArr(sym, v.b.Declare(Cat(sym^, "_len", "", "", "")^, "Int"), prm.type))
			ELSE env.Put(prm.name^, NewScalar(sym, prm.type))
			END
		END;
		c := Cx(FALSE); c.spec := TRUE; c.allowSpec := TRUE; c.consts := m.constants;
		mt := RequireInt(v.Eval(fn.measure, env, asm, c), fn.measure); IF ~Ok() THEN RETURN END;
		calls := A.NewList(); CollectRecCalls(fn.body, fn.cycle, A.NewList(), A.NewNames(), calls);
		FOR i := 0 TO calls.len - 1 DO
			rc := calls.Get(i)(RecCall);
			asm2 := CopyNames(asm);
			FOR j := 0 TO rc.conds.len - 1 DO
				x := rc.conds.Get(j)(A.Expr);
				t := RequireBool(v.Eval(x, env, asm2, c), x); IF ~Ok() THEN RETURN END;
				IF rc.pos.Get(j)^ = "-" THEN t := S.Not(t) END;
				asm2.Add(t)
			END;
			v.AddObligation(rc.call.line, rc.call.col, asm2, Cat("(<= 0 ", mt^, ")", "", ""), New("definition measure non-negative"));
			argEnv := ObvMap.New(); g := m.specFunctions.Get(rc.call.callee(A.Ident).name^)(C.SpecFunction);	(* 13.9: мера вызываемой функции цикла *)
			IF rc.call.args.len # g.params.len THEN Fail("specification function: wrong number of arguments", rc.call.line, rc.call.col); RETURN END;
			FOR j := 0 TO g.params.len - 1 DO
				prm := g.params.Get(j)(T.Param);
				argEnv.Put(prm.name^, v.Eval(rc.call.args.Get(j)(A.Expr), env, asm2, c))
			END;
			IF ~Ok() THEN RETURN END;
			mc := RequireInt(v.Eval(g.measure, argEnv, asm2, c), g.measure); IF ~Ok() THEN RETURN END;
			v.AddObligation(rc.call.line, rc.call.col, asm2, Cat("(< ", mc^, " ", mt^, ")"), New("definition measure decreases"))
		END;
		IF Ok() THEN res.reports.Add(NewReport(fn.name, FALSE, v)) END
	END MeasureReport;

	PROCEDURE LemmaReports (m: Sm.ModuleInfo; overflow: BOOLEAN; res: Result);
	(* 10.1: отчёт на лемму; лемма k предполагает только леммы 0..k-1 *)
		VAR k: INTEGER; lm: Sm.Lemma; p: C.ProcInfo; v: Verifier; r: Report; term: Str;
	BEGIN
		IF m.lemmas = NIL THEN RETURN END;
		FOR k := 0 TO m.lemmas.len - 1 DO
			lm := m.lemmas.Get(k)(Sm.Lemma);
			IF lm.imported THEN (* лемма заглушки доказана модулем-источником (открытая задача 6) *) ELSE
			p := C.NewProcInfo(lm.name, lm.line, 1); p.consts := m.constants; p.types := m.types;
			v := NewVerifier(m, p, overflow, NIL); v.lemmaLimit := k;
			term := v.LemmaTerm(lm); IF ~Ok() THEN RETURN END;
			v.AddObligation(lm.line, 1, v.NewAsm(), term, New("lemma"));
			IF ~Ok() THEN RETURN END;
			r := NewReport(lm.name, FALSE, v); r.lemma := lm; res.reports.Add(r)
			END
		END
	END LemmaReports;

	PROCEDURE DependencyNames (m: Sm.ModuleInfo): Map;
	(* помощники, рекурсивные спецификационные функции (10.2) и леммы (10.1): их непроверенность снимает вердикты *)
		VAR names: Map; i: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT;
	BEGIN
		names := C.NewSet(); C.InclKeys(names, m.helperProcs);
		FOR i := 0 TO m.specFunctions.Slots() - 1 DO
			IF m.specFunctions.At(i, k, x, n) & x(C.SpecFunction).recursive & ~x(C.SpecFunction).imported THEN names.Put(k^, NIL) END
		END;
		IF m.lemmas # NIL THEN
			FOR i := 0 TO m.lemmas.len - 1 DO IF ~m.lemmas.Get(i)(Sm.Lemma).imported THEN names.Put(m.lemmas.Get(i)(Sm.Lemma).name^, NIL) END END
		END;
		RETURN names
	END DependencyNames;

	PROCEDURE ApplyHelperDependencies* (m: Sm.ModuleInfo; res: Result);
	(** _apply_helper_dependencies после решателя: доказанные обязательства процедур,
		опирающихся на непроверенный помощник, становятся unknown (транзитивно). *)
		VAR bad, dn: Map; names: Names; i, j, k: INTEGER; rep: Report; o: Obligation; changed, dep: BOOLEAN;
	BEGIN
		dn := DependencyNames(m);
		IF dn.Count() = 0 THEN RETURN END;
		bad := ObvMap.New(); names := C.Keys(dn);
		FOR i := 0 TO names.len - 1 DO
			FOR j := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(j)(Report);
				IF ~rep.moduleBody & (rep.procName^ = names.Get(i)^) THEN
					FOR k := 0 TO rep.obligations.len - 1 DO
						IF rep.obligations.Get(k)(Obligation).status # S.proved THEN bad.Put(names.Get(i)^, NIL) END
					END
				END
			END
		END;
		changed := TRUE;
		WHILE changed DO
			changed := FALSE;
			FOR j := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(j)(Report);
				dep := FALSE;
				IF rep.helpersUsed # NIL THEN
					FOR i := 0 TO names.len - 1 DO
						IF rep.helpersUsed.Has(names.Get(i)^) & bad.Has(names.Get(i)^) THEN dep := TRUE END
					END
				END;
				IF dep THEN
					FOR k := 0 TO rep.obligations.len - 1 DO
						o := rep.obligations.Get(k)(Obligation);
						IF o.status = S.proved THEN o.status := S.unknown; o.helperDep := TRUE END
					END;
					IF dn.Has(rep.procName^) & ~bad.Has(rep.procName^) THEN
						bad.Put(rep.procName^, NIL); changed := TRUE
					END
				END
			END
		END
	END ApplyHelperDependencies;

	(* --- object_invariant_irrelevant ------------------------------------------ *)

	PROCEDURE (cv: ConjVis) Visit- (e: A.Expr; isCallee: BOOLEAN);
	BEGIN
		WITH e: A.Ident DO cv.names.Put(e.name^, NIL)
		| e: A.Field DO cv.heap := TRUE
		| e: A.Deref DO cv.heap := TRUE
		| e: A.Index DO cv.heap := TRUE
		| e: A.TypeGuard DO cv.heap := TRUE
		| e: A.CallExpr DO cv.heap := TRUE
		ELSE
		END
	END Visit;

	PROCEDURE (nv: NameVis) Visit- (e: A.Expr; isCallee: BOOLEAN);
	BEGIN
		WITH e: A.Field DO nv.names.Put(e.name^, NIL)
		| e: A.Ident DO nv.names.Put(e.name^, NIL)
		ELSE
		END
	END Visit;

	PROCEDURE (hv: HitVis) Call (callee: A.Expr), NEW;
		VAR name: Str; i: INTEGER; isVar: BOOLEAN;
	BEGIN
		IF callee IS A.Ident THEN
			name := callee(A.Ident).name;
			IF name^ = "NEW" THEN hv.hit := TRUE
			ELSIF hv.m.procs.Has(name^) THEN hv.out.Put(name^, NIL)
			ELSE
				isVar := hv.p.locals.Has(name^) OR hv.m.globals.Has(name^);
				FOR i := 0 TO hv.p.params.len - 1 DO IF hv.p.params.Get(i)(T.Param).name^ = name^ THEN isVar := TRUE END END;
				IF isVar THEN hv.hit := TRUE END
			END
		ELSIF ~((callee IS A.Field) & (callee(A.Field).base IS A.Ident)
				& ((hv.m.imports.Index(callee(A.Field).base(A.Ident).name^) >= 0) OR (callee(A.Field).base(A.Ident).name^ = "SYSTEM"))) THEN
			hv.hit := TRUE
		END
	END Call;

	PROCEDURE (hv: HitVis) Visit- (e: A.Expr; isCallee: BOOLEAN);
	BEGIN
		WITH e: A.Field DO IF hv.names.Has(e.name^) THEN hv.hit := TRUE END
		| e: A.CallExpr DO hv.Call(e.callee)
		ELSE
		END
	END Visit;

	PROCEDURE VisitAnn (ann: A.LoopAnnotation; v: ObvScopes.Visitor);
		VAR i: INTEGER;
	BEGIN
		IF ann = NIL THEN RETURN END;
		IF ann.variant # NIL THEN ObvScopes.VisitExpr(ann.variant, v, FALSE) END;
		IF ann.invariants # NIL THEN
			FOR i := 0 TO ann.invariants.len - 1 DO
				IF ann.invariants.Get(i) IS A.Expr THEN ObvScopes.VisitExpr(ann.invariants.Get(i)(A.Expr), v, FALSE) END
			END
		END
	END VisitAnn;

	PROCEDURE ProcHits (m: Sm.ModuleInfo; p: C.ProcInfo; names: Map; out: Map): BOOLEAN;
		VAR hv: HitVis; all: A.List; i: INTEGER; s: A.Stmt;
	BEGIN
		NEW(hv); hv.m := m; hv.p := p; hv.names := names; hv.out := out; hv.hit := FALSE;
		all := ObvScopes.AllStmts(p.body);
		FOR i := 0 TO all.len - 1 DO
			s := all.Get(i)(A.Stmt);
			WITH s: A.Assign DO
				IF (s.target IS A.Deref) OR (s.target IS A.Ident) & names.Has(s.target(A.Ident).name^) THEN hv.hit := TRUE END
			| s: A.CallStmt DO hv.Call(s.callee)
			| s: A.While DO VisitAnn(s.loopAnnotation, hv)
			| s: A.Repeat DO VisitAnn(s.loopAnnotation, hv)
			| s: A.For DO VisitAnn(s.loopAnnotation, hv)
			ELSE
			END
		END;
		ObvScopes.VisitStmtExprs(p.body, hv);
		RETURN hv.hit
	END ProcHits;

	PROCEDURE PackedInvariants (m: Sm.ModuleInfo): A.List;
		VAR out: A.List; i: INTEGER; oi: Sm.ObjectInvariant;
	BEGIN
		out := A.NewList();
		FOR i := 0 TO m.objectInvariants.len - 1 DO
			oi := m.objectInvariants.Get(i)(Sm.ObjectInvariant); IF oi.packed THEN out.Add(oi) END
		END;
		RETURN out
	END PackedInvariants;

	PROCEDURE ComputeIrrelevant (m: Sm.ModuleInfo): Map;
		VAR names, relevant, res: Map; nv: NameVis; i, j: INTEGER; oi: Sm.ObjectInvariant; g: Sm.GhostOwner; pnames: Names;
			calls: A.List; k: ObvMap.Key; x: ANYPTR; n: LONGINT; p: C.ProcInfo; out: Map; changed: BOOLEAN; cn: Names;
	BEGIN
		res := ObvMap.New();
		IF (m.objectInvariants.len = 0) OR (packedInvs.len > 0) THEN RETURN res END;	(* packed: обязательства записи нужны везде *)
		names := ObvMap.New(); NEW(nv); nv.names := names;
		FOR i := 0 TO m.objectInvariants.len - 1 DO
			oi := m.objectInvariants.Get(i)(Sm.ObjectInvariant); ObvScopes.VisitExpr(oi.expr, nv, FALSE)
		END;
		FOR i := 0 TO m.ghostOwners.len - 1 DO
			g := m.ghostOwners.Get(i)(Sm.GhostOwner);
			IF names.Has(g.field^) THEN
				FOR j := 0 TO g.links.len - 1 DO names.Put(g.links.Get(j)^, NIL) END;
				FOR j := 0 TO g.roots.len - 1 DO names.Put(g.roots.Get(j)^, NIL) END
			END
		END;
		pnames := A.NewNames(); calls := A.NewList(); relevant := ObvMap.New();
		FOR i := 0 TO m.procs.Slots() DO
			p := NIL;
			IF i < m.procs.Slots() THEN
				IF m.procs.At(i, k, x, n) THEN p := x(C.ProcInfo) END
			ELSE p := m.moduleBody
			END;
			IF (p # NIL) & ~p.isImported THEN
				out := ObvMap.New();
				IF ProcHits(m, p, names, out) THEN relevant.Put(p.name^, NIL) END;
				pnames.Add(p.name); calls.Add(out)
			END
		END;
		changed := TRUE;
		WHILE changed DO
			changed := FALSE;
			FOR i := 0 TO pnames.len - 1 DO
				IF ~relevant.Has(pnames.Get(i)^) THEN
					cn := C.Keys(calls.Get(i)(Map));
					FOR j := 0 TO cn.len - 1 DO
						IF relevant.Has(cn.Get(j)^) & ~relevant.Has(pnames.Get(i)^) THEN relevant.Put(pnames.Get(i)^, NIL); changed := TRUE END
					END
				END
			END
		END;
		FOR i := 0 TO pnames.len - 1 DO
			IF ~relevant.Has(pnames.Get(i)^) THEN res.Put(pnames.Get(i)^, NIL) END
		END;
		RETURN res
	END ComputeIrrelevant;

	PROCEDURE RecursiveReports (m: Sm.ModuleInfo; overflow: BOOLEAN; res: Result);
		VAR sorted: Names; i: INTEGER; fn: C.SpecFunction;
	BEGIN
		sorted := C.SortedKeys(m.specFunctions);
		FOR i := 0 TO sorted.len - 1 DO
			fn := m.specFunctions.Get(sorted.Get(i)^)(C.SpecFunction);
			IF fn.recursive & ~fn.imported & Ok() THEN MeasureReport(m, fn, overflow, res) END
		END
	END RecursiveReports;

	PROCEDURE VerifyModule* (m: Sm.ModuleInfo; overflow: BOOLEAN): Result;
	(** verify_module без решателя: отчёты с обязательствами в порядке Python. *)
		VAR res: Result; recs: A.List; i: INTEGER; p: C.ProcInfo; x: ANYPTR;
	BEGIN
		unsupported := NIL; T.SetErr(NIL); gMeasures := ObvMap.New();
		NEW(res); res.reports := A.NewList(); res.skipped := A.NewNames();
		gSafety := FALSE; gAssumeTerm := FALSE; gHoudini := FALSE; gUnroll := 3; gSolver := NIL; gKeepGoing := cpDialect;	(* CP: неподдержанная процедура пропускается (ADR 0012) *)
		procIds := NIL; procSigs := NIL;
		packedInvs := PackedInvariants(m); layout := BuildLayout(m); irrelevant := ComputeIrrelevant(m);
		recs := CollectRecordTypes(m);
		i := 0;
		WHILE Ok() & (i < m.procOrder.len) DO
			x := m.procs.Get(m.procOrder.Get(i)^); p := x(C.ProcInfo);
			Variants(m, p, recs, overflow, res);
			INC(i)
		END;
		IF Ok() & ((m.moduleBody.body.len > 0) OR (m.objectInvariants.len > 0)) THEN VerifyOne(m, m.moduleBody, m.moduleBody.name, NIL, TRUE, overflow, res) END;
		IF Ok() THEN Strengthening(m, overflow, res) END;
		IF Ok() THEN RecursiveReports(m, overflow, res) END;
		IF Ok() THEN LemmaReports(m, overflow, res) END;
		res.err := T.err; res.unsupported := unsupported;
		IF res.err # NIL THEN res.reports := A.NewList() END;
		RETURN res
	END VerifyModule;

	PROCEDURE CopyContract (c: A.Contract): A.Contract;
		VAR r: A.Contract;
	BEGIN
		r := C.NewContract(); r.requires := c.requires.Copy(); r.ensures := c.ensures.Copy();
		r.summaryEnsures := c.summaryEnsures.Copy(); r.helperEquivalence := c.helperEquivalence; r.modular := c.modular;
		r.modifies := c.modifies; r.decreases := c.decreases;
		IF c.inferredEnsures # NIL THEN r.inferredEnsures := c.inferredEnsures.Copy() ELSE r.inferredEnsures := A.NewList() END;
		RETURN r
	END CopyContract;

	PROCEDURE InferReturnFacts (m: Sm.ModuleInfo; solver: S.Solver);
	(** infer_return_facts: «result # NIL» для функций с указателем-результатом, если каждый RETURN его даёт;
		отдельный прогон --safety без Houdini, факт принят, только если все обязательства unsat *)
		VAR i, j, n: INTEGER; p: C.ProcInfo; x: ANYPTR; cand: A.Expr; err: ObvErrors.Error; saved, trial: A.Contract;
			v: Verifier; ok, hou: BOOLEAN; o: Obligation; b: Builder; lbl: Str;
	BEGIN
		FOR i := 0 TO m.procOrder.len - 1 DO
			x := m.procs.Get(m.procOrder.Get(i)^);
			IF ModQueryOver(30) THEN x := NIL END;	(* --module-query-budget: остальные без факта (честно) *)
			IF (x # NIL) & (gInferDeadline > 0) & (Services.Ticks() > gInferDeadline) THEN x := NIL; S.NoteWallCap(S.capDeadline) END;	(* срок: остальные без факта (честно) *)
			IF x # NIL THEN
				p := x(C.ProcInfo);
				IF (p.parent = NIL) & (p.ret # NIL) & (p.ret IS T.Pointer) & (StatementCount(p.body) <= returnFactMaxSize) THEN
					ObvO7Parse.ParseSpecExpression(New("result # NIL"), p.line, cand, err);
					IF err = NIL THEN
						saved := p.contract; trial := CopyContract(saved);
						trial.ensures.Add(cand); trial.summaryEnsures.Add(cand);
						p.contract := trial;
						hou := gHoudini; gHoudini := FALSE;
						REPEAT RunVerifier(v, m, p, FALSE, NIL) UNTIL ~layoutGrew;
						gHoudini := hou;
						ok := Ok();
						IF ok THEN
							b := ObvStr.NewBuilder(); b.Add("postcondition #"); b.Int(trial.ensures.len); lbl := b.Done();
							n := 0;
							FOR j := 0 TO v.obligations.len - 1 DO
								o := v.obligations.Get(j)(Obligation);
								IF (o.kind^ = "postcondition") & (o.label^ = lbl^) THEN
									INC(n);
									IF ok & ((o.forced # NIL) OR (solver.Check(v.b, o.asm, o.goal) # S.proved)) THEN ok := FALSE END
								END
							END;
							ok := ok & (n > 0)
						ELSIF unsupported = NIL THEN T.SetErr(NIL)
						END;
						p.contract := saved;
						IF ok THEN p.contract := CopyContract(saved); p.contract.inferredEnsures.Add(cand) END
					END
				END
			END
		END
	END InferReturnFacts;

	PROCEDURE VerifySafety* (m: Sm.ModuleInfo; solver: S.Solver; unroll: INTEGER; assumeTerminated, keepGoing: BOOLEAN): Result;
	(** verify_module(safety=True): только ошибки времени выполнения; вызовы встраиваются, циклы — unroll
		итераций, затем абстракция с выводом инвариантов (Houdini); вложенные процедуры — только встроенными.
		Решатель нужен уже здесь (Houdini, выведенные факты результата). ADR 0009. *)
		VAR res: Result; recs: A.List; i: INTEGER; p: C.ProcInfo; x: ANYPTR;
	BEGIN
		unsupported := NIL; T.SetErr(NIL); gMeasures := ObvMap.New();
		NEW(res); res.reports := A.NewList(); res.skipped := A.NewNames();
		gSafety := TRUE; gAssumeTerm := assumeTerminated; gHoudini := TRUE; gUnroll := unroll; gSolver := solver;
		gKeepGoing := keepGoing;
		procIds := NIL; procSigs := NIL;
		packedInvs := PackedInvariants(m); layout := BuildLayout(m); irrelevant := ComputeIrrelevant(m);
		recs := CollectRecordTypes(m);
		solver.timeoutMs := 10000;
		InferReturnFacts(m, solver);
		i := 0;
		WHILE Ok() & (i < m.procOrder.len) DO
			x := m.procs.Get(m.procOrder.Get(i)^); p := x(C.ProcInfo);
			IF (p.parent = NIL) & ~p.isImported THEN Variants(m, p, recs, FALSE, res) END;	(* CP [code]: тела нет *)
			INC(i)
		END;
		IF Ok() & ((m.moduleBody.body.len > 0) OR (m.objectInvariants.len > 0)) THEN VerifyOne(m, m.moduleBody, m.moduleBody.name, NIL, TRUE, FALSE, res) END;
		gSafety := FALSE;
		IF Ok() THEN RecursiveReports(m, FALSE, res) END;	(* меры рекурсивных функций спецификаций (открытая задача 6): обязательства, опирающиеся на них, зависят от отчёта *)
		res.err := T.err; res.unsupported := unsupported;
		IF res.err # NIL THEN res.reports := A.NewList() END;
		gSolver := NIL; gKeepGoing := FALSE;
		RETURN res
	END VerifySafety;

	PROCEDURE WpGoal* (rep: Report; min: INTEGER; OUT facts: Names): Str;
	(** TASK.md 13.6: слабейшее предусловие программы IVL процедуры (пассивная форма, ObvIvl.WpOf по проверкам
		обязательств отчёта, кроме принудительных UNKNOWN) и объединение фактов определений и лемм этих обязательств;
		NIL — отчёт леммы, без программы или фактов (нет --ivl-wp/--lean-wp), проверок меньше min *)
		VAR i, j, k: INTEGER; o: Obligation; nodes: A.List; seen: Map;
	BEGIN
		facts := NIL;
		IF (rep.ivl = NIL) OR (rep.lemma # NIL) OR noIvl THEN RETURN NIL END;
		nodes := A.NewList(); facts := A.NewNames(); seen := ObvMap.New(); k := 0;
		FOR i := 0 TO rep.obligations.len - 1 DO
			o := rep.obligations.Get(i)(Obligation);
			IF o.forced = NIL THEN
				IF (o.node = NIL) OR (o.facts = NIL) THEN facts := NIL; RETURN NIL END;
				nodes.Add(o.node); INC(k);
				FOR j := 0 TO o.facts.len - 1 DO
					IF ~seen.Has(o.facts.At(j)^) THEN seen.Put(o.facts.At(j)^, NIL); facts.Add(o.facts.At(j)) END
				END
			END
		END;
		IF k < min THEN facts := NIL; RETURN NIL END;
		RETURN rep.ivl.WpOf(nodes)
	END WpGoal;

	PROCEDURE SolveWp* (rep: Report; solver: S.Solver): BOOLEAN;
	(** TASK.md 13.6, этап 3 (--ivl-wp; этап 4 — и --safety): одно условие слабейшего предусловия программы IVL
		процедуры (WpGoal) при объединении фактов определений и лемм всех обязательств. unsat — все обязательства
		PROVED одним запросом (TRUE; принудительные UNKNOWN — UNKNOWN); иначе FALSE — вердикты по обязательствам как
		обычно (запрос проверки — WP программы из одной проверки, то есть путь => цель). Отчёты лемм, без программы и
		с одной проверкой — FALSE. *)
		VAR i: INTEGER; o: Obligation; facts: Names; goal: Str; st: INTEGER;
	BEGIN
		goal := WpGoal(rep, 2, facts);
		IF goal = NIL THEN RETURN FALSE END;
		INC(wpTried);
		(* ускоритель: короткий срок (неизвестно — обычные запросы по обязательствам, вердикты те же) *)
		solver.timeoutMs := wpTimeoutMs; st := solver.Check(rep.builder, facts, goal); solver.timeoutMs := 10000;
		IF st # S.proved THEN RETURN FALSE END;
		INC(wpProved);
		FOR i := 0 TO rep.obligations.len - 1 DO
			o := rep.obligations.Get(i)(Obligation);
			IF o.forced # NIL THEN o.SetStatus(S.unknown) ELSE o.SetResult(S.proved, FALSE, NIL) END
		END;
		RETURN TRUE
	END SolveWp;

END ObvVc.
