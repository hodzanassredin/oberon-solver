MODULE ObvSmt;
(** Построитель SMT-LIB (smt.py, M4): термы — строки, объявления констант
	с санитизацией имён (SMTBuilder.declare), выбор используемых имён по
	словам текста (used_names) и сборка запроса build_query (без
	reach-преамбулы, define-fun-rec и --bitvec — их нет в подмножестве M4).
	Решатель — постоянный сеанс z3 -in через ObvProc, как Z3Session:
	(reset), скрипт, (echo маркер); по сроку процесс убивается, ответ unknown.
	Solver.Check — SolverBackend.check целиком (ADR 0008): ступени объектных
	инвариантов (лёгкий запрос, наземные экземпляры, закреплённая модель,
	конечная вселенная) и поиск контрпримера Reach глубины 6. *)

	IMPORT ObvStr, ObvMap, ObvBuf, ObvProc, ObvJsonIo, A := ObvAst, X := ObvSexp, Services;

	CONST
		proved* = 0; failed* = 1; unknown* = 2;
		sentinel = "@@oberon-verifier-end@@";
		fallbackFactor* = 30;
		(* ADR 0012 п. 55: при :rlimit запрос ограничен и числом выделений памяти z3 (memory_max_alloc_count — счётчик
			процесса, unsigned int; только --dialect cp): T * rlimitPerMs * allocPerRlimit, не больше allocCap без запаса
			(процесс z3 перезапускается, когда предел не помещается под allocCap). Решённые запросы тратят
			20..520 выделений на единицу rlimit; целочисленный решатель z3 4.8 (сечения Гомори с длинными числами)
			— до 20000 и почти не двигает rlimit (MLKEM, Ants, AosPipes висели вне :rlimit). Превышение — z3
			выходит с «Maximal allocation counts … exceeded»: unknown, детерминированно. *)
		allocPerRlimit = 500; allocCap = 4200000000;
		maxQueryChars* = 4000000;	(** trackWork: запрос длиннее — unknown без z3 *)
		capZ3* = 0; capDeadline* = 1; capHoudini* = 2;	(** rlimitPerMs > 0: страховочный :timeout — во столько раз дольше срока *)
		(* TASK.md открытая задача 21: конечная вселенная больше fuMaxNodes термов не строится. На PO Texts из 931
			запросов конечной вселенной ни один с |U| > 32 не дал sat (единственный полезный ответ — sat, настоящий
			контрпример; на срезе Write/WriteRealFix — до |U| = 40), а 983 запроса с |U| > 48 стоили 9.6 млрд
			rlimit без единого sat *)
		fuMaxNodes = 48;

	CONST
		CntBody = "(ite (<= hi lo) 0 (+ (cnt_arr a v lo (- hi 1)) (ite (= (select a (- hi 1)) v) 1 0)))";	(* lean/CountAxioms.lean: cnt_arr *)

	TYPE
		Str* = ObvStr.Str;
		Builder = ObvStr.Builder;

		Box = POINTER TO RECORD s: Str END;

		FunDef* = POINTER TO RECORD
		(** fun_definitions[name] = (formals, ret_sort, body) *)
			name-: Str;
			fnames-, fsorts-: A.Names;
			ret-, body-: Str
		END;

		SmtBuilder* = POINTER TO RECORD
			decls-: ObvMap.Map;	(** имя -> сорт (Box) в порядке объявления *)
			funs-: A.List;	(** FunDef в порядке вставки (как dict в Python) *)
			reachFacts*: A.Names;	(** reach_facts: замкнутость входных карт кучи *)
			abstractions-: A.Names;	(** abstraction_selectors: имена в порядке объявления *)
			absDesc-: ObvMap.Map;	(** имя -> описание (Box) *)
			trace*: A.Names;	(** TASK.md 13.6: не NIL — Declare дописывает сюда новые имена (команды havoc IVL) *)
			counter: INTEGER
		END;

		Solver* = POINTER TO RECORD
			path: ARRAY 1024 OF CHAR;
			p: ObvProc.Process;
			timeoutMs*: INTEGER;
			output-: Str;	(** QueryResult.output последней проверки (модель при failed) *)
			reason-: Str;	(** причина особого вердикта: "finite-universe model", "bounded reachability (depth 6)" или NIL *)
			timedOut: BOOLEAN;	(* последний Exchange: срок чтения по часам (а не конец вывода z3) *)
			allocs: LONGINT	(* :num-allocs процесса z3 после последнего запроса (счёт с начала процесса) *)
		END;

		Universe = POINTER TO RECORD	(* упорядоченный dict: текст терма -> терм *)
			keys: A.Names; nodes: A.List; map: ObvMap.Map
		END;

	VAR
		bvWidth-: INTEGER;	(** --bitvec: ширина, 0 — выключено *)
		liftInt2bv*: BOOLEAN;	(** --dialect cp (ADR 0012): Query выносит ((_ int2bv 32) x) в свежую константу-слово *)
		liftOff: BOOLEAN;	(* CheckPlain: первая короткая попытка без выноса *)
		cntRec: BOOLEAN;	(* CountPreamble: cnt_arr — define-fun-rec по определению (перепроверка 13.8), а не аксиомы *)
		unfoldDepth*: INTEGER;	(** TASK.md 13.8, --unfold-depth K: глубина развёртки рекурсивных функций спецификаций в поиске
			контрпримера при unknown (UnfoldedQuery + PinnedFullQuery); 0 — выключено *)
		rlimitPerMs*: INTEGER;	(** ADR 0012 п. 53: > 0 — срок запроса T мс задаётся счётчиком ресурсов z3 (:rlimit T * rlimitPerMs,
			не зависит от загрузки машины), а :timeout — лишь страховка (T * fallbackFactor); 0 — только :timeout T *)
		wallCaps-: INTEGER;
		hangDir*: ARRAY 256 OF CHAR;	(** --dump-hangs DIR: запрос, на котором сработали часы z3, — DIR/hangN.smt2 *)
		hangN: INTEGER;
		crashes-: INTEGER;	(** сбои z3 с повтором запроса *)
		allocStops-: INTEGER;	(** запросы, остановленные пределом выделений памяти z3 *)
		dryRun*: BOOLEAN;	(** ObvVc: холостая попытка процедуры (ADR 0012 п. 55) — RunText отвечает unknown без z3 и без счёта *)
		queryDir*: ARRAY 256 OF CHAR;	(** --dump-queries DIR: каждый запрос — DIR/qN.smt2 с ответом и rlimit (отладка детерминизма) *)
		queryN: INTEGER;
		capKinds-: ARRAY 3 OF INTEGER;	(** по видам: capZ3 — :timeout z3 / срок процесса, capDeadline — --budget/--deadline и
			его доли, capHoudini — срок Houdini процедуры *)	(** срабатывания страховок по часам (:timeout z3, срок процесса, --budget/--deadline, сроки Houdini):
			> 0 — итог зависит от загрузки машины (ADR 0012 п. 54) *)
		brBound: INTEGER; brSide: A.Names;	(* BoundRewrite: глубина кванторов, условия точности ExactReach *)
		zwork-: LONGINT;	(** trackWork: сумма :rlimit z3 по запросам (get-info :rlimit) — детерминированная мера работы решателя *)
		trackWork*: BOOLEAN;
		bigQueries-: INTEGER;	(** запросов, не посланных из-за maxQueryChars *)
		queries-: LONGINT;	(** число запросов к решателю (RunText) с запуска: детерминированный бюджет, ObvVc.QueryOver *)
		bvError*: Str;	(** первая ошибка перевода в битовые векторы (ValueError Python) или NIL *)
		qidModule*: ARRAY 128 OF CHAR;	(** TASK.md 13.7: модуль для имён :qid (ObvCli) *)
		qidCtx-: ARRAY 256 OF CHAR;	(** контекст имён :qid — Mod.Proc.L<строка> обязательства; "" — aux *)
		qiTraceDir*: ARRAY 256 OF CHAR;	(** --qi-trace DIR: запрос обязательства — DIR/<ctx>_N.smt2 и отдельный прогон z3
			с trace=true (DIR/..log для Axiom Profiler), smt.qi.profile=true (DIR/..qi) и -st (DIR/..out); вердикт не меняется *)
		qiMatch*: ARRAY 256 OF CHAR;	(** --qi-match S: трассировать только запросы, чей контекст :qid содержит S *)
		qiTraceN: INTEGER;
		qN: INTEGER; axN: ARRAY 4 OF INTEGER;	(* Qids: номер квантора в запросе; счётчики аксиом преамбул *)
		qLines: ObvMap.Map; qidProc: ARRAY 256 OF CHAR;	(* q_N квантора спецификации -> строка исходника (NoteQuantLine) *)

	(* --- термы ---------------------------------------------------------- *)

	(* --- --bitvec (smt.py: translate_bv_sort / translate_bv_term, M7) ------------- *)

	PROCEDURE BCat (a, b: Str): Str;
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.AddStr(a); s.AddStr(b); RETURN s.Done()
	END BCat;

	PROCEDURE SetBitvec* (width: INTEGER);
	(** ширина битовых векторов INTEGER для Query/Check; 0 — математические целые *)
	BEGIN
		ASSERT((width >= 0) & (width <= 62), 20);
		bvWidth := width
	END SetBitvec;

	PROCEDURE BvFail (msg: Str);
	BEGIN
		IF bvError = NIL THEN bvError := msg END
	END BvFail;

	PROCEDURE BvSortOf (n: X.Node; s: Builder);
		VAR b: Builder;
	BEGIN
		IF n.atom # NIL THEN
			IF n.atom^ = "Int" THEN s.Add("(_ BitVec "); s.Int(bvWidth); s.Char(")")
			ELSIF n.atom^ = "Bool" THEN s.Add("Bool")
			ELSIF (ObvStr.Len(n.atom^) >= 9) & (ObvStr.Sub(n.atom^, 0, 9)^ = "(_ BitVec") THEN s.AddStr(n.atom)
			ELSE b := ObvStr.NewBuilder(); b.Add("cannot translate sort "); b.Repr(n.atom^); b.Add(" to bitvectors"); BvFail(b.Done())
			END
		ELSIF (n.Len() = 3) & n.Kid(0).Is("Array") THEN
			s.Add("(Array "); BvSortOf(n.Kid(1), s); s.Char(" "); BvSortOf(n.Kid(2), s); s.Char(")")
		ELSIF (n.Len() = 3) & n.Kid(0).Is("_") & n.Kid(1).Is("BitVec") THEN X.Print(n, s)
		ELSE BvFail(ObvStr.New("cannot translate sort to bitvectors"))
		END
	END BvSortOf;

	PROCEDURE BvSort* (IN text: ARRAY OF CHAR): Str;
	(** translate_bv_sort; ошибка — bvError *)
		VAR l: A.List; s: Builder;
	BEGIN
		l := X.Parse(text);
		IF l.len # 1 THEN BvFail(ObvStr.New("expected one S-expression")); RETURN ObvStr.New(text) END;
		s := ObvStr.NewBuilder(); BvSortOf(l.Get(0)(X.Node), s);
		RETURN s.Done()
	END BvSort;

	PROCEDURE BvLit (IN a: ARRAY OF CHAR; s: Builder);
	(* _bv_literal(int(a)) *)
		VAR i: INTEGER; x, m: LONGINT; neg: BOOLEAN;
	BEGIN
		i := 0; neg := a[0] = "-"; IF neg THEN i := 1 END; x := 0;
		m := 1; m := ASH(m, bvWidth);
		WHILE a[i] # 0X DO x := (x * 10 + ORD(a[i]) - ORD("0")) MOD m; INC(i) END;
		IF neg THEN x := (m - x) MOD m END;
		s.Add("(_ bv"); s.Int(x); s.Char(" "); s.Int(bvWidth); s.Char(")")
	END BvLit;

	PROCEDURE IsIntAtom (IN a: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; IF a[0] = "-" THEN i := 1 END;
		IF a[i] = 0X THEN RETURN FALSE END;
		WHILE a[i] # 0X DO IF (a[i] < "0") OR (a[i] > "9") THEN RETURN FALSE END; INC(i) END;
		RETURN TRUE
	END IsIntAtom;

	PROCEDURE SignedInt (bv: Str; s: Builder);
	(* _signed_int_term *)
		VAR m: LONGINT;
	BEGIN
		m := 1; m := ASH(m, bvWidth);
		s.Add("(ite (bvslt "); s.AddStr(bv); s.Add(" (_ bv0 "); s.Int(bvWidth); s.Add(")) (- (bv2int "); s.AddStr(bv);
		s.Add(") "); s.Int(m); s.Add(") (bv2int "); s.AddStr(bv); s.Add("))")
	END SignedInt;

	PROCEDURE Fold (IN op: ARRAY OF CHAR; args: A.Names): Str;
		VAR r: Str; i: INTEGER;
	BEGIN
		IF args.len = 0 THEN BvFail(BCat(ObvStr.New(op), ObvStr.New(" needs at least one argument"))); RETURN ObvStr.New("") END;
		r := args.Get(0);
		FOR i := 1 TO args.len - 1 DO r := BCat(BCat(ObvStr.New("("), ObvStr.New(op)), BCat(BCat(ObvStr.New(" "), r), BCat(BCat(ObvStr.New(" "), args.Get(i)), ObvStr.New(")")))) END;
		RETURN r
	END Fold;

	PROCEDURE PyRepr (n: X.Node; s: Builder);
		VAR i: INTEGER;
	BEGIN
		IF n.atom # NIL THEN s.Repr(n.atom^)
		ELSE s.Char("["); FOR i := 0 TO n.Len() - 1 DO IF i > 0 THEN s.Add(", ") END; PyRepr(n.Kid(i), s) END; s.Char("]")
		END
	END PyRepr;

	PROCEDURE BvTermOf (n: X.Node): Str;
		VAR s: Builder; op: Str; args: A.Names; i: INTEGER; l, r: Str; b: X.Node;
	BEGIN
		IF n.atom # NIL THEN
			IF IsIntAtom(n.atom^) THEN s := ObvStr.NewBuilder(); BvLit(n.atom^, s); RETURN s.Done() END;
			RETURN n.atom
		END;
		IF n.Len() = 0 THEN BvFail(ObvStr.New("cannot translate term node []")); RETURN ObvStr.New("") END;
		IF n.Kid(0).atom = NIL THEN
			(* Python: список-оператор не хешируется (TypeError) *)
			s := ObvStr.NewBuilder(); s.Add("unhashable type: 'list' (operator "); PyRepr(n.Kid(0), s); s.Char(")");
			BvFail(s.Done()); RETURN ObvStr.New("")
		END;
		op := n.Kid(0).atom;
		IF (op^ = "forall") OR (op^ = "exists") THEN
			IF (n.Len() # 3) OR (n.Kid(1).atom # NIL) THEN BvFail(BCat(op, ObvStr.New(" expects binders and a body"))); RETURN ObvStr.New("") END;
			s := ObvStr.NewBuilder(); s.Char("("); s.AddStr(op); s.Add(" (");
			FOR i := 0 TO n.Kid(1).Len() - 1 DO
				b := n.Kid(1).Kid(i);
				IF (b.atom # NIL) OR (b.Len() # 2) OR (b.Kid(1).atom = NIL) THEN BvFail(BCat(ObvStr.New("unsupported binder in "), op)); RETURN ObvStr.New("") END;
				IF i > 0 THEN s.Char(" ") END;
				s.Char("("); X.Print(b.Kid(0), s); s.Char(" "); s.AddStr(BvSort(b.Kid(1).atom^)); s.Char(")")
			END;
			s.Add(") "); s.AddStr(BvTermOf(n.Kid(2))); s.Char(")");
			RETURN s.Done()
		END;
		args := A.NewNames();
		FOR i := 1 TO n.Len() - 1 DO args.Add(BvTermOf(n.Kid(i))) END;
		s := ObvStr.NewBuilder();
		IF op^ = "+" THEN RETURN Fold("bvadd", args)
		ELSIF op^ = "*" THEN RETURN Fold("bvmul", args)
		ELSIF op^ = "-" THEN
			IF args.len = 1 THEN s.Add("(bvneg "); s.AddStr(args.Get(0)); s.Char(")"); RETURN s.Done() END;
			RETURN Fold("bvsub", args)
		ELSIF (op^ = "div") OR (op^ = "mod") THEN
			IF args.len # 2 THEN BvFail(BCat(op, ObvStr.New(" expects two arguments"))); RETURN ObvStr.New("") END;
			s.Add("((_ int2bv "); s.Int(bvWidth); s.Add(") ("); s.AddStr(op); s.Char(" ");
			SignedInt(args.Get(0), s); s.Char(" "); SignedInt(args.Get(1), s); s.Add("))");
			RETURN s.Done()
		ELSIF (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") THEN
			IF args.len # 2 THEN BvFail(BCat(op, ObvStr.New(" expects two arguments"))); RETURN ObvStr.New("") END;
			IF op^ = "<" THEN s.Add("(bvslt ") ELSIF op^ = "<=" THEN s.Add("(bvsle ") ELSIF op^ = ">" THEN s.Add("(bvsgt ") ELSE s.Add("(bvsge ") END;
			s.AddStr(args.Get(0)); s.Char(" "); s.AddStr(args.Get(1)); s.Char(")");
			RETURN s.Done()
		END;
		s.Char("("); s.AddStr(op);
		IF args.len = 0 THEN s.Char(" ") END;
		FOR i := 0 TO args.len - 1 DO s.Char(" "); s.AddStr(args.Get(i)) END;
		s.Char(")");
		RETURN s.Done()
	END BvTermOf;

	PROCEDURE BvTerm* (IN text: ARRAY OF CHAR): Str;
	(** translate_bv_term; ошибка — bvError *)
		VAR l: A.List;
	BEGIN
		l := X.Parse(text);
		IF l.len # 1 THEN BvFail(ObvStr.New("expected one S-expression")); RETURN ObvStr.New(text) END;
		RETURN BvTermOf(l.Get(0)(X.Node))
	END BvTerm;

	PROCEDURE Int* (x: LONGINT): Str;
	(** smt_int *)
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		IF x >= 0 THEN b.Int(x)
		ELSIF x = MIN(LONGINT) THEN b.Add("(- 9223372036854775808)")
		ELSE b.Add("(- "); b.Int(-x); b.Char(")")
		END;
		RETURN b.Done()
	END Int;

	PROCEDURE Bool* (x: BOOLEAN): Str;
	BEGIN
		IF x THEN RETURN ObvStr.New("true") END;
		RETURN ObvStr.New("false")
	END Bool;

	PROCEDURE Join (IN op, empty: ARRAY OF CHAR; terms: A.Names): Str;
		VAR b: Builder; i: INTEGER;
	BEGIN
		IF terms.len = 0 THEN RETURN ObvStr.New(empty) END;
		IF terms.len = 1 THEN RETURN terms.Get(0) END;
		b := ObvStr.NewBuilder(); b.Char("("); b.Add(op);
		FOR i := 0 TO terms.len - 1 DO b.Char(" "); b.AddStr(terms.Get(i)) END;
		b.Char(")");
		RETURN b.Done()
	END Join;

	PROCEDURE And* (terms: A.Names): Str;
	BEGIN
		RETURN Join("and", "true", terms)
	END And;

	PROCEDURE Or* (terms: A.Names): Str;
	BEGIN
		RETURN Join("or", "false", terms)
	END Or;

	PROCEDURE And2* (a, b: Str): Str;
		VAR n: A.Names;
	BEGIN
		n := A.NewNames(); n.Add(a); n.Add(b);
		RETURN And(n)
	END And2;

	PROCEDURE Or2* (a, b: Str): Str;
		VAR n: A.Names;
	BEGIN
		n := A.NewNames(); n.Add(a); n.Add(b);
		RETURN Or(n)
	END Or2;

	PROCEDURE Not* (t: Str): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("(not "); b.AddStr(t); b.Char(")");
		RETURN b.Done()
	END Not;

	PROCEDURE App* (IN op: ARRAY OF CHAR; a, c: Str): Str;
	(** (op a c) *)
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Char("("); b.Add(op); b.Char(" "); b.AddStr(a); b.Char(" "); b.AddStr(c); b.Char(")");
		RETURN b.Done()
	END App;

	PROCEDURE LiteralInt* (t: Str; OUT x: LONGINT): BOOLEAN;
	(** literal_int: "-?\d+" или "(- \d+)" (после strip) *)
		VAR i, n, j: INTEGER; neg, paren: BOOLEAN; s: Str;
	BEGIN
		x := 0; i := 0; n := ObvStr.Len(t^);
		WHILE (i < n) & ObvStr.IsSpace(t[i]) DO INC(i) END;
		WHILE (n > i) & ObvStr.IsSpace(t[n - 1]) DO DEC(n) END;
		s := ObvStr.Sub(t^, i, n - i); n := n - i; i := 0;
		neg := FALSE; paren := FALSE;
		IF (n >= 4) & (s[0] = "(") & (s[1] = "-") & (s[2] = " ") & (s[n - 1] = ")") THEN
			paren := TRUE; neg := TRUE; i := 3; DEC(n)
		ELSIF (n >= 1) & (s[0] = "-") THEN neg := TRUE; i := 1
		END;
		IF i >= n THEN RETURN FALSE END;
		FOR j := i TO n - 1 DO
			IF (s[j] < "0") OR (s[j] > "9") THEN RETURN FALSE END;
			IF x > 100000000000000000 THEN RETURN FALSE END;
			x := x * 10 + (ORD(s[j]) - ORD("0"))
		END;
		IF neg THEN x := -x END;
		RETURN TRUE
	END LiteralInt;

	(* --- построитель ---------------------------------------------------- *)

	PROCEDURE IsWord* (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "a") & (ch <= "z") OR (ch >= "A") & (ch <= "Z") OR (ch >= "0") & (ch <= "9") OR (ch = "_")
	END IsWord;

	PROCEDURE NewBuilder* (): SmtBuilder;
		VAR b: SmtBuilder;
	BEGIN
		NEW(b); b.decls := ObvMap.New(); b.funs := A.NewList(); b.counter := 0; b.reachFacts := A.NewNames();
		b.abstractions := A.NewNames(); b.absDesc := ObvMap.New();
		RETURN b
	END NewBuilder;

	PROCEDURE Sanitize (IN hint: ARRAY OF CHAR): Str;
	(* "v_" + re.sub("_+", "_", re.sub("[^A-Za-z0-9_]", "_", hint)).strip("_") или "v_v" *)
		VAR b: Builder; i: INTEGER; ch: CHAR; t: Str; lo, hi: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); i := 0;
		WHILE (i < LEN(hint)) & (hint[i] # 0X) DO
			ch := hint[i]; IF ~IsWord(ch) THEN ch := "_" END;
			IF (ch # "_") OR (b.len = 0) OR (b.Done()[b.len - 1] # "_") THEN b.Char(ch) END;
			INC(i)
		END;
		t := b.Done(); lo := 0; hi := b.len;
		WHILE (lo < hi) & (t[lo] = "_") DO INC(lo) END;
		WHILE (hi > lo) & (t[hi - 1] = "_") DO DEC(hi) END;
		b := ObvStr.NewBuilder(); b.Add("v_");
		IF hi = lo THEN b.Char("v") ELSE b.Add(ObvStr.Sub(t^, lo, hi - lo)^) END;
		RETURN b.Done()
	END Sanitize;

	PROCEDURE (b: SmtBuilder) Declare* (IN hint, sort: ARRAY OF CHAR): Str, NEW;
		VAR base, name: Str; s: Builder; box: Box;
	BEGIN
		base := Sanitize(hint); name := base;
		WHILE b.decls.Has(name^) DO
			INC(b.counter);
			s := ObvStr.NewBuilder(); s.AddStr(base); s.Char("_"); s.Int(b.counter); name := s.Done()
		END;
		NEW(box); box.s := ObvStr.New(sort); b.decls.Put(name^, box);
		IF b.trace # NIL THEN b.trace.Add(name) END;
		RETURN name
	END Declare;

	PROCEDURE^ Words* (IN text: ARRAY OF CHAR; out: ObvMap.Map);
	PROCEDURE^ Combined (assumptions: A.Names): A.Names;
	PROCEDURE^ AllText (comb: A.Names; goal: Str): Str;

	PROCEDURE (b: SmtBuilder) NewAbstraction* (IN desc: ARRAY OF CHAR): Str, NEW;
	(** new_abstraction: селектор Bool над переаппроксимацией *)
		VAR name: Str; box: Box;
	BEGIN
		name := b.Declare("abs", "Bool"); b.abstractions.Add(name);
		NEW(box); box.s := ObvStr.New(desc); b.absDesc.Put(name^, box);
		RETURN name
	END NewAbstraction;

	PROCEDURE (b: SmtBuilder) AbstractionDesc* (name: Str): Str, NEW;
		VAR x: ANYPTR;
	BEGIN
		x := b.absDesc.Get(name^); IF x = NIL THEN RETURN name END;
		RETURN x(Box).s
	END AbstractionDesc;

	PROCEDURE (b: SmtBuilder) UsedAbstractions* (assumptions: A.Names; goal: Str): A.Names, NEW;
	(** used_abstractions: селекторы, встречающиеся словом в запросе *)
		VAR words: ObvMap.Map; out: A.Names; i: INTEGER;
	BEGIN
		out := A.NewNames();
		IF b.abstractions.len = 0 THEN RETURN out END;
		words := ObvMap.New(); Words(AllText(Combined(assumptions), goal)^, words);
		FOR i := 0 TO b.abstractions.len - 1 DO
			IF words.Has(b.abstractions.Get(i)^) THEN out.Add(b.abstractions.Get(i)) END
		END;
		RETURN out
	END UsedAbstractions;

	PROCEDURE Words* (IN text: ARRAY OF CHAR; out: ObvMap.Map);
	(** word_tokens: максимальные отрезки [A-Za-z0-9_] *)
		VAR i, j: INTEGER;
	BEGIN
		i := 0;
		WHILE (i < LEN(text)) & (text[i] # 0X) DO
			IF IsWord(text[i]) THEN
				j := i; WHILE IsWord(text[j]) DO INC(j) END;
				out.Put(ObvStr.Sub(text, i, j - i)^, NIL); i := j
			ELSE INC(i)
			END
		END
	END Words;

	PROCEDURE SortNames* (n: A.Names);
		VAR i, j: INTEGER; x: Str;
	BEGIN
		FOR i := 1 TO n.len - 1 DO
			x := n.Get(i); j := i;
			WHILE (j > 0) & (n.Get(j - 1)^ > x^) DO n.Set(j, n.Get(j - 1)); DEC(j) END;
			n.Set(j, x)
		END
	END SortNames;

	PROCEDURE (b: SmtBuilder) DeclSort* (IN name: ARRAY OF CHAR): Str, NEW;
	(** builder.declarations[name]: текст сорта или NIL *)
		VAR v: ANYPTR;
	BEGIN
		v := b.decls.Get(name);
		IF v = NIL THEN RETURN NIL END;
		RETURN v(Box).s
	END DeclSort;

	PROCEDURE (b: SmtBuilder) UsedNames* (IN text: ARRAY OF CHAR): A.Names, NEW;
		VAR words: ObvMap.Map; i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; out: A.Names;
	BEGIN
		words := ObvMap.New(); Words(text, words); out := A.NewNames();
		FOR i := 0 TO b.decls.Slots() - 1 DO
			IF b.decls.At(i, k, v, x) & words.Has(k^) THEN out.Add(ObvStr.New(k^)) END
		END;
		SortNames(out);
		RETURN out
	END UsedNames;

	PROCEDURE (b: SmtBuilder) Fun* (IN name: ARRAY OF CHAR): FunDef, NEW;
		VAR i: INTEGER; f: FunDef;
	BEGIN
		FOR i := 0 TO b.funs.len - 1 DO f := b.funs.Get(i)(FunDef); IF f.name^ = name THEN RETURN f END END;
		RETURN NIL
	END Fun;

	PROCEDURE (b: SmtBuilder) SetFun* (IN name: ARRAY OF CHAR; fnames, fsorts: A.Names; ret, body: Str), NEW;
	(** fun_definitions[name] := (...): новое имя — в конец, старое сохраняет место *)
		VAR f: FunDef;
	BEGIN
		f := b.Fun(name);
		IF f = NIL THEN NEW(f); f.name := ObvStr.New(name); b.funs.Add(f) END;
		f.fnames := fnames; f.fsorts := fsorts; f.ret := ret; f.body := body
	END SetFun;

	PROCEDURE (b: SmtBuilder) Visit (IN chunk: ARRAY OF CHAR; seen: ObvMap.Map; out: A.List), NEW;
		VAR words: ObvMap.Map; i: INTEGER; f: FunDef;
	BEGIN
		words := ObvMap.New(); Words(chunk, words);
		FOR i := 0 TO b.funs.len - 1 DO
			f := b.funs.Get(i)(FunDef);
			IF ~seen.Has(f.name^) & words.Has(f.name^) THEN
				seen.Put(f.name^, NIL); b.Visit(f.body^, seen, out); out.Add(f)
			END
		END
	END Visit;

	PROCEDURE (b: SmtBuilder) UsedFunctions* (IN text: ARRAY OF CHAR): A.List, NEW;
	(** used_functions: функции, упомянутые в text, зависимости первыми *)
		VAR out: A.List;
	BEGIN
		out := A.NewList();
		IF b.funs.len > 0 THEN b.Visit(text, ObvMap.New(), out) END;
		RETURN out
	END UsedFunctions;

	PROCEDURE Fallback* (timeoutMs: INTEGER): LONGINT;
	(** страховочный :timeout запроса со сроком T (режим :rlimit): max(fallbackFactor * T, 120 с) — разбор и
		упрощение огромного запроса z3 :rlimit не считает (ADR 0012 п. 54) *)
	BEGIN
		RETURN MAX(LONG(timeoutMs) * fallbackFactor, 120000)
	END Fallback;

	PROCEDURE Header (s: Builder; used: A.Names; b: SmtBuilder; timeoutMs: INTEGER);
		VAR i: INTEGER; v: ANYPTR;
	BEGIN
		s.Add("(set-logic ALL)"); s.Char(0AX); s.Add("(set-option :produce-models true)"); s.Char(0AX);
		IF (timeoutMs > 0) & (rlimitPerMs > 0) THEN
			s.Add("(set-option :rlimit "); s.Int(LONG(timeoutMs) * rlimitPerMs); s.Char(")"); s.Char(0AX);
			s.Add("(set-option :timeout "); s.Int(Fallback(timeoutMs)); s.Char(")"); s.Char(0AX)
		ELSIF timeoutMs > 0 THEN s.Add("(set-option :timeout "); s.Int(timeoutMs); s.Char(")"); s.Char(0AX)
		END;
		FOR i := 0 TO used.len - 1 DO
			v := b.decls.Get(used.Get(i)^);
			s.Add("(declare-const "); s.AddStr(used.Get(i)); s.Char(" ");
			IF bvWidth > 0 THEN s.AddStr(BvSort(v(Box).s^)) ELSE s.AddStr(v(Box).s) END;
			s.Char(")"); s.Char(0AX)
		END
	END Header;

	PROCEDURE Tail (s: Builder; comb: A.Names; goal: Str);
		VAR i: INTEGER;
	BEGIN
		IF comb.len = 1 THEN s.Add("(assert "); s.AddStr(comb.Get(0)); s.Char(")"); s.Char(0AX)
		ELSIF comb.len > 1 THEN
			s.Add("(assert (and");
			FOR i := 0 TO comb.len - 1 DO s.Char(" "); s.AddStr(comb.Get(i)) END;
			s.Add("))"); s.Char(0AX)
		END;
		s.Add("(assert (not "); s.AddStr(goal); s.Add("))"); s.Char(0AX);
		s.Add("(check-sat)"); s.Char(0AX)
	END Tail;

	PROCEDURE Combined (assumptions: A.Names): A.Names;
		VAR comb: A.Names; i: INTEGER; a: Str;
	BEGIN
		comb := A.NewNames();
		FOR i := 0 TO assumptions.len - 1 DO
			a := assumptions.Get(i); IF a^ # "true" THEN comb.Add(a) END
		END;
		RETURN comb
	END Combined;

	PROCEDURE AllText (comb: A.Names; goal: Str): Str;
		VAR all: Builder;
	BEGIN
		all := ObvStr.NewBuilder(); all.AddStr(And(comb)); all.Char(" "); all.AddStr(goal);
		RETURN all.Done()
	END AllText;

	PROCEDURE UsesReach* (IN t: ARRAY OF CHAR): BOOLEAN;
	(** uses_reach: "reach_ll" или "llen_ll" в тексте *)
		VAR i: INTEGER;
	BEGIN
		i := 0;
		WHILE (i < LEN(t) - 7) & (t[i] # 0X) DO
			IF ((t[i] = "r") & (t[i+1] = "e") & (t[i+2] = "a") & (t[i+3] = "c") & (t[i+4] = "h")
				OR (t[i] = "l") & (t[i+1] = "l") & (t[i+2] = "e") & (t[i+3] = "n")) THEN
				IF (t[i] = "r") & (t[i+5] = "_") & (t[i+6] = "l") & (t[i+7] = "l") THEN RETURN TRUE END;
				IF (t[i] = "l") & (t[i+4] = "_") & (t[i+5] = "l") & (t[i+6] = "l") THEN RETURN TRUE END
			END;
			INC(i)
		END;
		RETURN FALSE
	END UsesReach;

	PROCEDURE ReachPreamble* (b: Builder);
	(** REACH_PREAMBLE, по строке на элемент *)
	BEGIN
		b.Add("(declare-fun reach_ll ((Array Int Int) Int Int) Bool)");
		b.Char(0AX);
		b.Add("(declare-fun llen_ll ((Array Int Int) Int Int) Int)");
		b.Char(0AX);
		b.Add("(declare-fun closed_ll ((Array Int Int) Int) Bool)");
		b.Char(0AX);
		b.Add("(assert (forall ((m (Array Int Int)) (x Int)) (! (and (reach_ll m x x) (= (llen_ll m x x) 0)) :pattern ((reach_ll m x x)) :pattern ((llen_ll m x x)))))");
		b.Char(0AX);
		b.Add("(assert (forall ((m (Array Int Int)) (x Int) (y Int)) (! (=> (reach_ll m x y) (and (>= (llen_ll m x y) 0) (=> (not (= y 0)) (not (= x 0))))) :pattern ((reach_ll m x y)) :pattern ((");
		b.Add("llen_ll m x y)))))");
		b.Char(0AX);
		b.Add("(assert (forall ((m (Array Int Int)) (x Int) (y Int)) (! (and (= (reach_ll m x y) (or (= x y) (and (not (= x 0)) (reach_ll m (select m x) y)))) (=> (reach_ll m x y) (and (>= (llen_");
		b.Add("ll m x y) 0) (=> (not (= x y)) (= (llen_ll m x y) (+ 1 (llen_ll m (select m x) y))))))) :pattern ((reach_ll m x y) (select m x)) :pattern ((llen_ll m x y) (select m x)))))");
		b.Char(0AX);
		b.Add("(assert (forall ((m (Array Int Int)) (b Int) (z Int)) (! (=> (and (closed_ll m b) (< 0 z) (< z b)) (and (<= 0 (select m z)) (< (select m z) b))) :pattern ((closed_ll m b) (select m");
		b.Add(" z)))))");
		b.Char(0AX);
		b.Add("(assert (forall ((m (Array Int Int)) (b Int) (x Int) (y Int)) (! (=> (and (closed_ll m b) (reach_ll m x y) (<= 0 x) (< x b)) (and (<= 0 y) (< y b))) :pattern ((closed_ll m b) (reac");
		b.Add("h_ll m x y)))))");
		b.Char(0AX);
		b.Add("(assert (forall ((m (Array Int Int)) (b Int) (a Int) (v Int)) (! (=> (and (closed_ll m b) (or (>= a b) (<= a 0) (and (<= 0 v) (< v b)))) (closed_ll (store m a v) b)) :pattern ((clo");
		b.Add("sed_ll m b) (store m a v)))))");
		b.Char(0AX);
		b.Add("(assert (forall ((m (Array Int Int)) (a Int) (v Int) (x Int) (y Int)) (! (=> (and (reach_ll m x y) (not (and (reach_ll m x a) (< (llen_ll m x a) (llen_ll m x y))))) (and (reach_ll ");
		b.Add("(store m a v) x y) (= (llen_ll (store m a v) x y) (llen_ll m x y)))) :pattern ((reach_ll (store m a v) x y)) :pattern ((llen_ll (store m a v) x y)))))");
		b.Char(0AX);
		b.Add("(assert (forall ((m (Array Int Int)) (a Int) (v Int) (x Int) (y Int) (b Int)) (! (=> (and (reach_ll m x y) (closed_ll m b) (<= 0 x) (< x b) (>= a b)) (and (reach_ll (store m a v) x");
		b.Add(" y) (= (llen_ll (store m a v) x y) (llen_ll m x y)))) :pattern ((reach_ll (store m a v) x y) (closed_ll m b)) :pattern ((reach_ll m x y) (store m a v) (closed_ll m b)))))");
		b.Char(0AX);
		b.Add("(assert (forall ((m (Array Int Int)) (v Int) (x Int) (y Int)) (! (=> (and (reach_ll m v x) (reach_ll m x y)) (and (reach_ll m v y) (=> (< (llen_ll m v x) (llen_ll m v y)) (= (llen_");
		b.Add("ll m v y) (+ (llen_ll m v x) (llen_ll m x y)))))) :pattern ((reach_ll m v x) (reach_ll m x y)))))");
		b.Char(0AX);
	END ReachPreamble;

	PROCEDURE UsesCount* (IN t: ARRAY OF CHAR): BOOLEAN;
	(** "cnt_arr" в тексте *)
		VAR i: INTEGER;
	BEGIN
		i := 0;
		WHILE (i < LEN(t) - 7) & (t[i] # 0X) DO
			IF (t[i] = "c") & (t[i+1] = "n") & (t[i+2] = "t") & (t[i+3] = "_") & (t[i+4] = "a") & (t[i+5] = "r") & (t[i+6] = "r") THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END UsesCount;

	PROCEDURE CountPreamble (s: Builder; IN all: ARRAY OF CHAR);
	(* COUNT(a, v, lo, hi) спецификаций (TASK.md 10.11): число k из [lo, hi) с a[k] = v.
		cnt_arr неинтерпретирована; две аксиомы — истинные свойства этой функции (TCB.md):
		пустой отрезок даёт 0; запись в a[i] меняет счёт только при lo <= i < hi (лемма
		о точечной записи, индукцией по hi - lo). Шаблоны — только по самим применениям. *)
	BEGIN
		IF ~UsesCount(all) THEN RETURN END;
		IF cntRec THEN
			(* TASK.md 13.8, перепроверка кандидата: вместо аксиом — само определение из lean/CountAxioms.lean
				(cnt_step, A1): обе аксиомы — его теоремы, так что модель с ним удовлетворяет и аксиомам *)
			s.Add("(define-fun-rec cnt_arr ((a (Array Int Int)) (v Int) (lo Int) (hi Int)) Int "); s.Add(CntBody); s.Char(")"); s.Char(0AX);
			RETURN
		END;
		s.Add("(declare-fun cnt_arr ((Array Int Int) Int Int Int) Int)"); s.Char(0AX);
		s.Add("(assert (forall ((a (Array Int Int)) (v Int) (lo Int) (hi Int)) (! (=> (<= hi lo) (= (cnt_arr a v lo hi) 0)) :pattern ((cnt_arr a v lo hi)))))");
		s.Char(0AX);
		s.Add("(assert (forall ((a (Array Int Int)) (i Int) (w Int) (v Int) (lo Int) (hi Int)) (! (= (cnt_arr (store a i w) v lo hi) ");
		s.Add("(+ (cnt_arr a v lo hi) (ite (and (<= lo i) (< i hi)) (- (ite (= w v) 1 0) (ite (= (select a i) v) 1 0)) 0))) ");
		s.Add(":pattern ((cnt_arr (store a i w) v lo hi)))))");
		s.Char(0AX)
	END CountPreamble;

	PROCEDURE FunSig (s: Builder; f: FunDef);
	(* ((x Int) ...) Ret *)
		VAR j: INTEGER;
	BEGIN
		s.Char("(");
		FOR j := 0 TO f.fnames.len - 1 DO
			IF j > 0 THEN s.Char(" ") END;
			s.Char("("); s.AddStr(f.fnames.Get(j)); s.Char(" ");
			IF bvWidth > 0 THEN s.AddStr(BvSort(f.fsorts.Get(j)^)) ELSE s.AddStr(f.fsorts.Get(j)) END;
			s.Char(")")
		END;
		s.Add(") ");
		IF bvWidth > 0 THEN s.AddStr(BvSort(f.ret^)) ELSE s.AddStr(f.ret) END
	END FunSig;

	PROCEDURE FunBody (s: Builder; f: FunDef);
	BEGIN
		IF bvWidth > 0 THEN s.AddStr(BvTerm(f.body^)) ELSE s.AddStr(f.body) END
	END FunBody;

	PROCEDURE ForwardRef (funs: A.List; i: INTEGER): INTEGER;
	(* наибольший индекс j > i функции, которую упоминает тело funs[i]; i — нет *)
		VAR w: ObvMap.Map; j, r: INTEGER;
	BEGIN
		w := ObvMap.New(); Words(funs.Get(i)(FunDef).body^, w); r := i;
		FOR j := i + 1 TO funs.len - 1 DO IF w.Has(funs.Get(j)(FunDef).name^) THEN r := j END END;
		RETURN r
	END ForwardRef;

	PROCEDURE FunDefs (s: Builder; funs: A.List);
	(* зависимости первыми (UsedFunctions); тело, ссылающееся вперёд, — взаимная рекурсия (13.9): группа до
		последней упомянутой функции (с замыканием) — одна define-funs-rec *)
		VAR i, j, hi, r: INTEGER; f: FunDef;
	BEGIN
		i := 0;
		WHILE i < funs.len DO
			hi := ForwardRef(funs, i); j := i + 1;
			WHILE j <= hi DO r := ForwardRef(funs, j); IF r > hi THEN hi := r END; INC(j) END;
			IF hi = i THEN
				f := funs.Get(i)(FunDef);
				s.Add("(define-fun-rec "); s.AddStr(f.name); s.Char(" "); FunSig(s, f); s.Char(" "); FunBody(s, f);
				s.Char(")"); s.Char(0AX)
			ELSE
				s.Add("(define-funs-rec (");
				FOR j := i TO hi DO
					f := funs.Get(j)(FunDef); IF j > i THEN s.Char(" ") END;
					s.Char("("); s.AddStr(f.name); s.Char(" "); FunSig(s, f); s.Char(")")
				END;
				s.Add(") (");
				FOR j := i TO hi DO IF j > i THEN s.Char(" ") END; FunBody(s, funs.Get(j)(FunDef)) END;
				s.Add("))"); s.Char(0AX)
			END;
			i := hi + 1
		END
	END FunDefs;

	PROCEDURE ^ HasBinder (IN t: ARRAY OF CHAR): BOOLEAN;

	PROCEDURE LiftInt2bv (t: Str; names: ObvMap.Map; defs: A.Names; decls: Builder): Str;
	(* ((_ int2bv 32) x) -> ib__N с определением ORD(ib__N) = (ite (x в 32 битах) x (x по модулю 2^32 со знаком)):
		то же значение, что int2bv (ib__N единственно), но без аксиом int2bv — на них z3 4.8 зависает
		(раунды SHA-256 в CasHash, ADR 0012) *)
		VAR i, j, k, d, n, m: INTEGER; o: Builder; arg, name, ord: Str; x: LONGINT; nb: Builder; pat: ARRAY 20 OF CHAR;
	BEGIN
		pat := "((_ int2bv 32) ";
		n := ObvStr.Len(t^); m := ObvStr.Len(pat);
		o := ObvStr.NewBuilder(); i := 0; j := 0;
		WHILE i < n DO
			k := 0; WHILE (k < m) & (t[i + k] = pat[k]) DO INC(k) END;
			IF k = m THEN
				o.AddStr(ObvStr.Sub(t^, j, i - j));
				k := i + m;
				IF t[k] = "(" THEN
					d := 0;
					REPEAT
						IF t[k] = "(" THEN INC(d) ELSIF t[k] = ")" THEN DEC(d) END;
						INC(k)
					UNTIL (d = 0) OR (k >= n)
				ELSE
					WHILE (k < n) & (t[k] # " ") & (t[k] # "(") & (t[k] # ")") DO INC(k) END
				END;
				arg := LiftInt2bv(ObvStr.Sub(t^, i + m, k - i - m), names, defs, decls);
				IF names.GetInt(arg^, x) THEN
					nb := ObvStr.NewBuilder(); nb.Add("ib__"); nb.Int(x); name := nb.Done()
				ELSE
					x := names.Count();
					nb := ObvStr.NewBuilder(); nb.Add("ib__"); nb.Int(x); name := nb.Done();
					names.PutInt(arg^, x);
					decls.Add("(declare-const "); decls.AddStr(name); decls.Add(" (_ BitVec 32))"); decls.Char(0AX);
					nb := ObvStr.NewBuilder();
					nb.Add("(- (bv2int "); nb.AddStr(name); nb.Add(") (ite (bvslt "); nb.AddStr(name); nb.Add(" (_ bv0 32)) 4294967296 0))");
					ord := nb.Done();
					nb := ObvStr.NewBuilder();
					nb.Add("(= "); nb.AddStr(ord); nb.Add(" (ite (and (<= (- 2147483648) "); nb.AddStr(arg); nb.Add(") (<= "); nb.AddStr(arg);
					nb.Add(" 2147483647)) "); nb.AddStr(arg); nb.Add(" (- (mod (+ "); nb.AddStr(arg); nb.Add(" 2147483648) 4294967296) 2147483648)))");
					defs.Add(nb.Done())
				END;
				o.AddStr(name);
				(* k — за аргументом; закрывающая скобка int2bv *)
				IF (k < n) & (t[k] = ")") THEN INC(k) END;
				i := k; j := k
			ELSE INC(i)
			END
		END;
		IF j = 0 THEN RETURN t END;
		o.AddStr(ObvStr.Sub(t^, j, n - j));
		RETURN o.Done()
	END LiftInt2bv;

	PROCEDURE ArgEnd (t: Str; k, n: INTEGER): INTEGER;
	(* конец терма, начатого в t[k] (атом или список) *)
		VAR d: INTEGER;
	BEGIN
		IF t[k] = "(" THEN
			d := 0;
			REPEAT
				IF t[k] = "(" THEN INC(d) ELSIF t[k] = ")" THEN DEC(d) END;
				INC(k)
			UNTIL (d = 0) OR (k >= n)
		ELSE
			WHILE (k < n) & ~ObvStr.IsSpace(t[k]) & (t[k] # "(") & (t[k] # ")") DO INC(k) END
		END;
		RETURN k
	END ArgEnd;

	PROCEDURE IsBinderAt (t: Str; i: INTEGER): BOOLEAN;
	(* t[i] = "(" открывает (forall|exists|let|lambda ...) *)
		VAR j, k: INTEGER; w: ARRAY 8 OF CHAR;
	BEGIN
		j := i + 1; k := 0;
		WHILE (k < 7) & (t[j] >= "a") & (t[j] <= "z") DO w[k] := t[j]; INC(k); INC(j) END;
		w[k] := 0X;
		RETURN ((w = "forall") OR (w = "exists") OR (w = "let") OR (w = "lambda")) & ~IsWord(t[j])
	END IsBinderAt;

	PROCEDURE LinDivMod (t: Str; names: ObvMap.Map; defs: A.Names; decls: Builder): Str;
	(* ADR 0012 п. 55: (div x c), (mod x c) с литералом c > 0 -> dq__N, dr__N с определением
		x = c * dq__N + dr__N, 0 <= dr__N < c — то же значение (деление z3 при c > 0 — с остатком 0..c-1), без
		аксиом div/mod: на вложенных div/mod с 2^32 (обёртка INTEGER) лин. решатель z3 4.8 почти не тратит :rlimit и
		висит (ErrLog.Hex ядра, VLog, QuicCrypto).
		Тела связывателей (forall/exists/let/lambda) копируются без изменений (docs/qi_profile.md):
		вынос идёт только вне них, поэтому каждая свободная переменная x в выносимом (div x c) — константа запроса
		(связанной переменной вне её связывателя нет), и замена корректна и для запросов с кванторами.
		Обоснование: при литерале c > 0 SMT-LIB задаёт (div x c) = q, (mod x c) = r как единственные целые с
		x = c*q + r, 0 <= r < c (евклидово деление; при c > 0 совпадает с полом — семантика DIV/MOD Оберона).
		Единственность: из c*q + r = c*q' + r' и 0 <= r, r' < c следует |c*(q - q')| < c, т.е. q = q', r = r'.
		Значит, добавленное определение dq/dr однозначно задаёт их значениями div/mod, и запрос с заменой
		равновыполним исходному (модели взаимно переводятся). Один ключ "c|x" — одна пара dq/dr. *)
		VAR i, j, k, a0, a1, b0, b1, n: INTEGER; o, nb: Builder; arg, key, c: Str; x: LONGINT; isDiv, lit: BOOLEAN;
	BEGIN
		n := ObvStr.Len(t^);
		o := ObvStr.NewBuilder(); i := 0; j := 0;
		WHILE i < n DO
			IF (t[i] = "(") & IsBinderAt(t, i) THEN
				i := ArgEnd(t, i, n)	(* тело связывателя — как есть *)
			ELSIF (t[i] = "(") & (i + 4 < n) & (t[i + 4] = " ")
				& (((t[i + 1] = "d") & (t[i + 2] = "i") & (t[i + 3] = "v")) OR ((t[i + 1] = "m") & (t[i + 2] = "o") & (t[i + 3] = "d"))) THEN
				isDiv := t[i + 1] = "d";
				a0 := i + 5; WHILE (a0 < n) & ObvStr.IsSpace(t[a0]) DO INC(a0) END;
				a1 := ArgEnd(t, a0, n);
				b0 := a1; WHILE (b0 < n) & ObvStr.IsSpace(t[b0]) DO INC(b0) END;
				b1 := ArgEnd(t, b0, n);
				lit := (b1 > b0) & ((b1 - b0 > 1) OR (t[b0] # "0"));
				FOR k := b0 TO b1 - 1 DO IF (t[k] < "0") OR (t[k] > "9") THEN lit := FALSE END END;
				k := b1; WHILE (k < n) & ObvStr.IsSpace(t[k]) DO INC(k) END;
				IF lit & (a1 > a0) & (k < n) & (t[k] = ")") THEN
					o.AddStr(ObvStr.Sub(t^, j, i - j));
					arg := LinDivMod(ObvStr.Sub(t^, a0, a1 - a0), names, defs, decls);
					c := ObvStr.Sub(t^, b0, b1 - b0);
					nb := ObvStr.NewBuilder(); nb.AddStr(c); nb.Char("|"); nb.AddStr(arg); key := nb.Done();
					IF ~names.GetInt(key^, x) THEN
						x := names.Count(); names.PutInt(key^, x);
						decls.Add("(declare-const dq__"); decls.Int(x); decls.Add(" Int)"); decls.Char(0AX);
						decls.Add("(declare-const dr__"); decls.Int(x); decls.Add(" Int)"); decls.Char(0AX);
						nb := ObvStr.NewBuilder();
						nb.Add("(and (= "); nb.AddStr(arg); nb.Add(" (+ (* "); nb.AddStr(c); nb.Add(" dq__"); nb.Int(x); nb.Add(") dr__");
						nb.Int(x); nb.Add(")) (<= 0 dr__"); nb.Int(x); nb.Add(") (< dr__"); nb.Int(x); nb.Char(" "); nb.AddStr(c); nb.Add("))");
						defs.Add(nb.Done())
					END;
					IF isDiv THEN o.Add("dq__") ELSE o.Add("dr__") END; o.Int(x);
					i := k + 1; j := i
				ELSE INC(i)
				END
			ELSE INC(i)
			END
		END;
		IF j = 0 THEN RETURN t END;
		o.AddStr(ObvStr.Sub(t^, j, n - j));
		RETURN o.Done()
	END LinDivMod;

	PROCEDURE (b: SmtBuilder) Query* (assumptions: A.Names; goal: Str; timeoutMs: INTEGER): Str, NEW;
	(** build_query(assumptions, goal, timeout) *)
		VAR comb, defs: A.Names; i: INTEGER; s: Builder; all: Str; reach: BOOLEAN; names: ObvMap.Map;
	BEGIN
		comb := Combined(assumptions); all := AllText(comb, goal);
		reach := UsesReach(all^);
		IF reach & (b.reachFacts.len > 0) THEN
			FOR i := 0 TO b.reachFacts.len - 1 DO comb.Add(b.reachFacts.Get(i)) END;
			all := AllText(comb, goal)
		END;
		s := ObvStr.NewBuilder(); Header(s, b.UsedNames(all^), b, timeoutMs); CountPreamble(s, all^);
		IF reach THEN
			IF bvWidth > 0 THEN BvFail(ObvStr.New("reachability predicates are not supported with --bitvec")) END;
			ReachPreamble(s)
		END;
		FunDefs(s, b.UsedFunctions(all^));
		IF bvWidth > 0 THEN
			FOR i := 0 TO comb.len - 1 DO comb.Set(i, BvTerm(comb.Get(i)^)) END;
			goal := BvTerm(goal^)
		ELSIF liftInt2bv THEN
			IF ~liftOff & ~HasBinder(all^) THEN
				names := ObvMap.New(); defs := A.NewNames();
				FOR i := 0 TO comb.len - 1 DO comb.Set(i, LiftInt2bv(comb.Get(i), names, defs, s)) END;
				goal := LiftInt2bv(goal, names, defs, s);
				FOR i := 0 TO comb.len - 1 DO defs.Add(comb.Get(i)) END;
				comb := defs
			END;
			names := ObvMap.New(); defs := A.NewNames();
			FOR i := 0 TO comb.len - 1 DO comb.Set(i, LinDivMod(comb.Get(i), names, defs, s)) END;
			goal := LinDivMod(goal, names, defs, s);
			FOR i := 0 TO comb.len - 1 DO defs.Add(comb.Get(i)) END;
			comb := defs
		END;
		Tail(s, comb, goal);
		RETURN s.Done()
	END Query;

	PROCEDURE HasBinder (IN t: ARRAY OF CHAR): BOOLEAN;
	(* re.search(r"\((forall|exists|let|lambda)\b", t) *)
		VAR i, j, k: INTEGER; w: ARRAY 8 OF CHAR;
	BEGIN
		i := 0;
		WHILE t[i] # 0X DO
			IF t[i] = "(" THEN
				j := i + 1; k := 0;
				WHILE (k < 7) & (t[j] >= "a") & (t[j] <= "z") DO w[k] := t[j]; INC(k); INC(j) END;
				w[k] := 0X;
				IF ((w = "forall") OR (w = "exists") OR (w = "let") OR (w = "lambda")) & ~IsWord(t[j]) THEN RETURN TRUE END
			END;
			INC(i)
		END;
		RETURN FALSE
	END HasBinder;

	PROCEDURE SplitArgs (app: Str): A.Names;
	(* _split_top_level: тексты аргументов применения (f a1 a2 ...), без имени f *)
		VAR parts: A.Names; depth, i, n, cnt: INTEGER; ch: CHAR; cur: Builder;
	BEGIN
		parts := A.NewNames(); n := ObvStr.Len(app^); depth := 0; cur := ObvStr.NewBuilder(); cnt := 0;
		FOR i := 1 TO n - 2 DO
			ch := app[i];
			IF ch = "(" THEN INC(depth) ELSIF ch = ")" THEN DEC(depth) END;
			IF ObvStr.IsSpace(ch) & (depth = 0) THEN
				IF cur.len > 0 THEN
					IF cnt > 0 THEN parts.Add(cur.Done()) END;
					INC(cnt); cur := ObvStr.NewBuilder()
				END
			ELSE cur.Char(ch)
			END
		END;
		IF (cur.len > 0) & (cnt > 0) THEN parts.Add(cur.Done()) END;
		RETURN parts
	END SplitArgs;

	PROCEDURE (b: SmtBuilder) UnfoldOnceQuery* (assumptions: A.Names; goal: Str; timeoutMs: INTEGER): Str, NEW;
	(** build_unfold_once_query: помощники неинтерпретированы, по одной развёртке на применение;
		NIL — не применимо. *)
		VAR comb, apps, args: A.Names; all, app: Str; funs: A.List; f: FunDef; s: Builder; i, j, k, n, m, depth, endp: INTEGER;
			seen: ObvMap.Map;
	BEGIN
		comb := Combined(assumptions); all := AllText(comb, goal);
		funs := b.UsedFunctions(all^);
		IF (funs.len = 0) OR UsesReach(all^) OR HasBinder(all^) THEN RETURN NIL END;
		apps := A.NewNames(); seen := ObvMap.New(); n := ObvStr.Len(all^);
		FOR i := 0 TO funs.len - 1 DO
			f := funs.Get(i)(FunDef); m := ObvStr.Len(f.name^);
			FOR j := 0 TO n - m - 1 DO
				IF (all[j] = "(") & (ObvStr.Sub(all^, j + 1, m)^ = f.name^) & ~IsWord(all[j + 1 + m]) & (all[j + 1 + m] # "$") THEN
					depth := 0; endp := j; k := j;
					WHILE k < n DO
						IF all[k] = "(" THEN INC(depth)
						ELSIF all[k] = ")" THEN DEC(depth); IF depth = 0 THEN endp := k + 1; k := n END
						END;
						INC(k)
					END;
					app := ObvStr.Sub(all^, j, endp - j);
					IF ~seen.Has(app^) THEN seen.Put(app^, NIL); apps.Add(app) END
				END
			END
		END;
		s := ObvStr.NewBuilder(); Header(s, b.UsedNames(all^), b, timeoutMs); CountPreamble(s, all^);
		FOR i := 0 TO funs.len - 1 DO
			f := funs.Get(i)(FunDef);
			s.Add("(declare-fun "); s.AddStr(f.name); s.Add(" (");
			FOR j := 0 TO f.fsorts.len - 1 DO IF j > 0 THEN s.Char(" ") END; s.AddStr(f.fsorts.Get(j)) END;
			s.Add(") "); s.AddStr(f.ret); s.Char(")"); s.Char(0AX)
		END;
		FOR i := 0 TO apps.len - 1 DO
			app := apps.Get(i);
			IF ObvStr.Len(app^) < 2 THEN RETURN NIL END;
			k := 1; WHILE IsWord(app[k]) OR (app[k] = "$") DO INC(k) END;
			f := b.Fun(ObvStr.Sub(app^, 1, k - 1)^);
			IF f = NIL THEN RETURN NIL END;
			args := SplitArgs(app);
			IF args.len # f.fnames.len THEN RETURN NIL END;
			s.Add("(assert (= "); s.AddStr(app); s.Add(" (let (");
			FOR j := 0 TO args.len - 1 DO
				IF j > 0 THEN s.Char(" ") END;
				s.Char("("); s.AddStr(f.fnames.Get(j)); s.Char(" "); s.AddStr(args.Get(j)); s.Char(")")
			END;
			s.Add(") "); s.AddStr(f.body); s.Add(")))"); s.Char(0AX)
		END;
		Tail(s, comb, goal);
		RETURN s.Done()
	END UnfoldOnceQuery;

	(* --- ступени SolverBackend.check (smt.py, ADR 0008) ------------------- *)

	PROCEDURE Contains (IN t, sub: ARRAY OF CHAR): BOOLEAN;
		VAR i, j, n: INTEGER;
	BEGIN
		n := ObvStr.Len(sub); i := 0;
		WHILE t[i] # 0X DO
			j := 0; WHILE (j < n) & (t[i + j] = sub[j]) DO INC(j) END;
			IF j = n THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END Contains;

	PROCEDURE StartsWith (IN t, p: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (p[i] # 0X) & (t[i] = p[i]) DO INC(i) END;
		RETURN p[i] = 0X
	END StartsWith;

	PROCEDURE NewUniverse (): Universe;
		VAR u: Universe;
	BEGIN
		NEW(u); u.keys := A.NewNames(); u.nodes := A.NewList(); u.map := ObvMap.New();
		RETURN u
	END NewUniverse;

	PROCEDURE (u: Universe) Add (n: X.Node), NEW;
	(* dict.setdefault(_sexpr_to_str(n), n) *)
		VAR k: Str;
	BEGIN
		k := X.ToStr(n);
		IF ~u.map.Has(k^) THEN u.map.Put(k^, n); u.keys.Add(k); u.nodes.Add(n) END
	END Add;

	PROCEDURE (u: Universe) Copy (): Universe, NEW;
		VAR c: Universe; i: INTEGER;
	BEGIN
		c := NewUniverse();
		FOR i := 0 TO u.nodes.len - 1 DO c.Add(u.nodes.Get(i)(X.Node)) END;
		RETURN c
	END Copy;

	PROCEDURE Conjuncts (f: X.Node; out: A.List);
	(* _conjuncts *)
		VAR i: INTEGER;
	BEGIN
		IF f.HeadIs("and") THEN
			FOR i := 1 TO f.Len() - 1 DO Conjuncts(f.Kid(i), out) END
		ELSE out.Add(f)
		END
	END Conjuncts;

	PROCEDURE IsList (n: X.Node): BOOLEAN;
	BEGIN
		RETURN n.kids # NIL
	END IsList;

	PROCEDURE IsObjinv (p: X.Node): BOOLEAN;
	(* _is_objinv: (forall ((o Int)) (! (=> G P) ... :qid objinv)) *)
		VAR bang, imp: X.Node; i: INTEGER;
	BEGIN
		IF ~IsList(p) OR (p.Len() # 3) OR ~p.Kid(0).Is("forall") THEN RETURN FALSE END;
		bang := p.Kid(2);
		IF ~bang.HeadIs("!") THEN RETURN FALSE END;
		i := 0; WHILE (i < bang.Len()) & ~bang.Kid(i).Is(":qid") DO INC(i) END;
		IF (i + 1 >= bang.Len()) OR ~bang.Kid(i + 1).Is("objinv") THEN RETURN FALSE END;
		imp := bang.Kid(1);
		RETURN IsList(imp) & (imp.Len() = 3) & imp.Kid(0).Is("=>") & IsList(p.Kid(1)) & (p.Kid(1).Len() = 1)
	END IsObjinv;

	PROCEDURE MentionsSet (n: X.Node; names: ObvMap.Map): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF n.atom # NIL THEN RETURN names.Has(n.atom^) END;
		FOR i := 0 TO n.Len() - 1 DO IF MentionsSet(n.Kid(i), names) THEN RETURN TRUE END END;
		RETURN FALSE
	END MentionsSet;

	PROCEDURE CopySet (m: ObvMap.Map): ObvMap.Map;
		VAR c: ObvMap.Map; i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		c := ObvMap.New();
		FOR i := 0 TO m.Slots() - 1 DO IF m.At(i, k, v, x) THEN c.Put(k^, v) END END;
		RETURN c
	END CopySet;

	PROCEDURE Collect (n: X.Node; bound: ObvMap.Map; u: Universe);
	(* _objinv_parts.collect: индексы чтений/записей карт кучи и тегов, не связанные кванторами *)
		VAR i: INTEGER; b: X.Node; arr: Str;
	BEGIN
		IF n.atom # NIL THEN RETURN END;
		IF (n.Len() >= 2) & (n.Kid(0).Is("forall") OR n.Kid(0).Is("exists") OR n.Kid(0).Is("lambda")) & IsList(n.Kid(1)) THEN
			bound := CopySet(bound);
			FOR i := 0 TO n.Kid(1).Len() - 1 DO
				b := n.Kid(1).Kid(i);
				IF IsList(b) & (b.Len() > 0) THEN bound.Put(X.ToStr(b.Kid(0))^, NIL) END
			END
		END;
		IF ((n.Len() = 3) OR (n.Len() = 4)) & (n.Kid(0).Is("select") OR n.Kid(0).Is("store")) THEN
			arr := X.ToStr(n.Kid(1));
			IF (Contains(arr^, "_heap_") OR Contains(arr^, "_tag")) & ~MentionsSet(n.Kid(2), bound) THEN u.Add(n.Kid(2)) END
		END;
		FOR i := 0 TO n.Len() - 1 DO Collect(n.Kid(i), bound, u) END
	END Collect;

	PROCEDURE ObjinvParts (IN script: ARRAY OF CHAR; OUT nodes, quants, others: A.List; OUT u: Universe): BOOLEAN;
	(* _objinv_parts; FALSE — нет кванторов objinv *)
		VAR i, j: INTEGER; n, p: X.Node; cs: A.List;
	BEGIN
		nodes := NIL; quants := NIL; others := NIL; u := NIL;
		IF ~Contains(script, ":qid objinv") THEN RETURN FALSE END;
		nodes := X.Parse(script); quants := A.NewList(); others := A.NewList();
		FOR i := 0 TO nodes.len - 1 DO
			n := nodes.Get(i)(X.Node);
			IF n.HeadIs("assert") & (n.Len() = 2) THEN
				cs := A.NewList(); Conjuncts(n.Kid(1), cs);
				FOR j := 0 TO cs.len - 1 DO
					p := cs.Get(j)(X.Node);
					IF IsObjinv(p) THEN quants.Add(p) ELSE others.Add(p) END
				END
			END
		END;
		IF quants.len = 0 THEN RETURN FALSE END;
		u := NewUniverse();
		FOR i := 0 TO others.len - 1 DO Collect(others.Get(i)(X.Node), ObvMap.New(), u) END;
		RETURN TRUE
	END ObjinvParts;

	PROCEDURE Nested (n: X.Node; IN v: ARRAY OF CHAR; inner: Universe);
		VAR i: INTEGER; s: X.Node;
	BEGIN
		IF n.atom # NIL THEN RETURN END;
		IF (n.Len() = 3) & n.Kid(0).Is("select") THEN
			s := n.Kid(2);
			IF IsList(s) & (s.Len() = 3) & s.Kid(0).Is("select") & s.Kid(2).Is(v) THEN inner.Add(s.Kid(1)) END
		END;
		FOR i := 0 TO n.Len() - 1 DO Nested(n.Kid(i), v, inner) END
	END Nested;

	PROCEDURE VarOf (q: X.Node): Str;
	(* q[1][0][0] *)
	BEGIN
		RETURN X.ToStr(q.Kid(1).Kid(0).Kid(0))
	END VarOf;

	PROCEDURE JoinLines (l: A.Names): Str;
		VAR b: Builder; i: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder();
		FOR i := 0 TO l.len - 1 DO IF i > 0 THEN b.Char(0AX) END; b.AddStr(l.Get(i)) END;
		RETURN b.Done()
	END JoinLines;

	PROCEDURE Cat3 (IN a: ARRAY OF CHAR; b: Str; IN c: ARRAY OF CHAR): Str;
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.Add(a); s.AddStr(b); s.Add(c);
		RETURN s.Done()
	END Cat3;

	PROCEDURE NameI (IN prefix: ARRAY OF CHAR; i: INTEGER): Str;
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.Add(prefix); s.Int(i);
		RETURN s.Done()
	END NameI;

	PROCEDURE AndNode (l: A.List): X.Node;
		VAR n: X.Node; i: INTEGER;
	BEGIN
		n := X.List(); n.Add(X.AtomS("and"));
		FOR i := 0 TO l.len - 1 DO n.Add(l.Get(i)(X.Node)) END;
		RETURN n
	END AndNode;

	PROCEDURE InstantiatedObjinv* (script: Str; limit: INTEGER): Str;
	(** instantiated_objinv_script: кванторы objinv заменены наземными экземплярами
		(unsat — доказательство исходного запроса); NIL — нечего подставлять *)
		VAR nodes, rewritten, quants, others, cs, new: A.List; skolems, names, defs, out, lines: A.Names;
			n, q, body, b, t, p: X.Node; i, j, k, kk: INTEGER; u, terms, inner: Universe; text, v: Str; sb: Builder;
			placed: BOOLEAN;
	BEGIN
		nodes := X.Parse(script^); skolems := A.NewNames(); rewritten := A.NewList();
		FOR i := 0 TO nodes.len - 1 DO
			n := nodes.Get(i)(X.Node);
			IF n.HeadIs("assert") & (n.Len() = 2) & IsList(n.Kid(1)) & n.Kid(1).HeadIs("not") & (n.Kid(1).Len() >= 2)
				& IsList(n.Kid(1).Kid(1)) & n.Kid(1).Kid(1).HeadIs("forall") THEN
				q := n.Kid(1).Kid(1); body := q.Kid(2);
				IF IsList(body) & body.HeadIs("!") THEN body := body.Kid(1) END;
				FOR j := 0 TO q.Kid(1).Len() - 1 DO
					b := q.Kid(1).Kid(j);
					v := NameI("sk_", skolems.len);
					sb := ObvStr.NewBuilder(); sb.Add("(declare-const "); sb.AddStr(v); sb.Char(" "); sb.AddStr(X.ToStr(b.Kid(1))); sb.Char(")");
					skolems.Add(sb.Done());
					body := X.Subst(body, b.Kid(0).atom^, X.Atom(v))
				END;
				n := X.L2(X.AtomS("assert"), X.L2(X.AtomS("not"), body))
			END;
			rewritten.Add(n)
		END;
		lines := A.NewNames();
		FOR i := 0 TO rewritten.len - 1 DO lines.Add(X.ToStr(rewritten.Get(i)(X.Node))) END;
		text := JoinLines(lines);
		IF ~ObjinvParts(text^, nodes, quants, others, u) THEN RETURN NIL END;
		terms := u.Copy();
		FOR k := 0 TO quants.len - 1 DO
			q := quants.Get(k)(X.Node); v := VarOf(q);
			inner := NewUniverse(); Nested(q.Kid(2).Kid(1), v^, inner);
			FOR i := 0 TO inner.nodes.len - 1 DO
				FOR j := 0 TO u.nodes.len - 1 DO
					terms.Add(X.L3(X.AtomS("select"), inner.nodes.Get(i)(X.Node), u.nodes.Get(j)(X.Node)))
				END
			END
		END;
		IF (terms.nodes.len = 0) OR (terms.nodes.len > limit) THEN RETURN NIL END;
		defs := A.NewNames(); names := A.NewNames();
		FOR i := 0 TO terms.nodes.len - 1 DO
			names.Add(NameI("iu_", i));
			sb := ObvStr.NewBuilder(); sb.Add("(define-fun iu_"); sb.Int(i); sb.Add(" () Int "); sb.AddStr(terms.keys.Get(i)); sb.Char(")");
			defs.Add(sb.Done())
		END;
		FOR k := 0 TO quants.len - 1 DO
			q := quants.Get(k)(X.Node); v := VarOf(q);
			sb := ObvStr.NewBuilder(); sb.Add("(define-fun objinv_"); sb.Int(k); sb.Add(" (("); sb.AddStr(v); sb.Add(" Int)) Bool ");
			sb.AddStr(X.ToStr(q.Kid(2).Kid(1))); sb.Char(")");
			defs.Add(sb.Done())
		END;
		out := A.NewNames(); placed := FALSE;
		FOR i := 0 TO nodes.len - 1 DO
			n := nodes.Get(i)(X.Node);
			IF n.HeadIs("assert") & (n.Len() = 2) THEN
				IF ~placed THEN FOR j := 0 TO defs.len - 1 DO out.Add(defs.Get(j)) END; placed := TRUE END;
				new := A.NewList(); cs := A.NewList(); Conjuncts(n.Kid(1), cs);
				FOR j := 0 TO cs.len - 1 DO
					p := cs.Get(j)(X.Node);
					k := -1; kk := 0;
					WHILE (k < 0) & (kk < quants.len) DO
						IF (quants.Get(kk) = p) OR X.Equal(quants.Get(kk)(X.Node), p) THEN k := kk END;
						INC(kk)
					END;
					IF k >= 0 THEN
						FOR kk := 0 TO names.len - 1 DO new.Add(X.L2(X.Atom(NameI("objinv_", k)), X.Atom(names.Get(kk)))) END
					ELSE new.Add(p)
					END
				END;
				n := X.L2(X.AtomS("assert"), AndNode(new))
			ELSIF n.HeadIs("declare-const") & (skolems.len > 0) THEN
				FOR j := 0 TO skolems.len - 1 DO out.Add(skolems.Get(j)) END;
				skolems := A.NewNames()
			END;
			out.Add(X.ToStr(n))
		END;
		sb := ObvStr.NewBuilder(); sb.AddStr(JoinLines(out)); sb.Char(0AX);
		RETURN sb.Done()
	END InstantiatedObjinv;

	PROCEDURE FiniteUniverse* (script: Str): Str;
	(** finite_universe_script: усиление запроса с objinv (sat — настоящая модель); NIL — неприменимо *)
		VAR nodes, quants, others, cs, new, todo, ands: A.List; u: Universe; arrays, defs, leaves, exts, seen: ObvMap.Map;
			i, j, k, kk: INTEGER; n, o, q, x, p, fa, imp, ng: X.Node; names, head, extra, out, ls, es: A.Names; sb: Builder;
			t, v: Str; placed: BOOLEAN; key: ObvMap.Key; val: ANYPTR; xi: LONGINT;
	BEGIN
		IF ~ObjinvParts(script^, nodes, quants, others, u) THEN RETURN NIL END;
		IF (u.nodes.len = 0) OR (u.nodes.len > fuMaxNodes) THEN RETURN NIL END;
		arrays := ObvMap.New();
		FOR i := 0 TO nodes.len - 1 DO
			n := nodes.Get(i)(X.Node);
			IF IsList(n) & (n.Len() = 3) & n.Kid(0).Is("declare-const") & IsList(n.Kid(2)) & n.Kid(2).HeadIs("Array")
				& (n.Kid(2).Len() = 3) & n.Kid(2).Kid(2).Is("Int") & (n.Kid(1).atom # NIL) THEN
				arrays.Put(n.Kid(1).atom^, NIL)
			END
		END;
		defs := ObvMap.New();
		FOR i := 0 TO others.len - 1 DO
			o := others.Get(i)(X.Node);
			IF IsList(o) & (o.Len() = 3) & o.Kid(0).Is("=") & (o.Kid(1).atom # NIL) & arrays.Has(o.Kid(1).atom^) THEN
				defs.Put(o.Kid(1).atom^, o.Kid(2))
			END
		END;
		leaves := ObvMap.New(); exts := ObvMap.New();
		FOR k := 0 TO quants.len - 1 DO
			q := quants.Get(k)(X.Node);
			todo := A.NewList(); todo.Add(q.Kid(2).Kid(1).Kid(1)); seen := ObvMap.New();
			WHILE todo.len > 0 DO
				x := todo.Pop()(X.Node);
				IF IsList(x) THEN
					FOR j := 0 TO x.Len() - 1 DO todo.Add(x.Kid(j)) END
				ELSIF ~seen.Has(x.atom^) THEN
					seen.Put(x.atom^, NIL);
					IF StartsWith(x.atom^, "v_ext_") THEN exts.Put(x.atom^, NIL)
					ELSIF defs.Has(x.atom^) THEN todo.Add(defs.Get(x.atom^)(X.Node))
					ELSIF arrays.Has(x.atom^) THEN leaves.Put(x.atom^, NIL)
					END
				END
			END
		END;
		names := A.NewNames(); head := A.NewNames();
		FOR j := 0 TO u.nodes.len - 1 DO
			names.Add(NameI("fu_u_", j));
			sb := ObvStr.NewBuilder(); sb.Add("(define-fun fu_u_"); sb.Int(j); sb.Add(" () Int "); sb.AddStr(u.keys.Get(j)); sb.Char(")");
			head.Add(sb.Done())
		END;
		FOR k := 0 TO quants.len - 1 DO
			q := quants.Get(k)(X.Node); v := VarOf(q); imp := q.Kid(2).Kid(1);
			sb := ObvStr.NewBuilder(); sb.Add("(define-fun fu_g_"); sb.Int(k); sb.Add(" (("); sb.AddStr(v); sb.Add(" Int)) Bool ");
			sb.AddStr(X.ToStr(imp.Kid(1))); sb.Char(")"); head.Add(sb.Done());
			sb := ObvStr.NewBuilder(); sb.Add("(define-fun fu_p_"); sb.Int(k); sb.Add(" (("); sb.AddStr(v); sb.Add(" Int)) Bool ");
			sb.AddStr(X.ToStr(imp.Kid(2))); sb.Char(")"); head.Add(sb.Done())
		END;
		ls := A.NewNames(); FOR i := 0 TO leaves.Slots() - 1 DO IF leaves.At(i, key, val, xi) THEN ls.Add(ObvStr.New(key^)) END END;
		SortNames(ls);
		es := A.NewNames(); FOR i := 0 TO exts.Slots() - 1 DO IF exts.At(i, key, val, xi) THEN es.Add(ObvStr.New(key^)) END END;
		SortNames(es);
		extra := A.NewNames();
		FOR i := 0 TO ls.len - 1 DO
			t := ObvStr.New("((as const (Array Int Int)) 0)");
			FOR j := 0 TO names.len - 1 DO
				sb := ObvStr.NewBuilder(); sb.Add("(declare-const fu_"); sb.Int(i); sb.Char("_"); sb.Int(j); sb.Add(" Int)");
				extra.Add(sb.Done());
				sb := ObvStr.NewBuilder(); sb.Add("(store "); sb.AddStr(t); sb.Char(" "); sb.AddStr(names.Get(j));
				sb.Add(" fu_"); sb.Int(i); sb.Char("_"); sb.Int(j); sb.Char(")"); t := sb.Done()
			END;
			sb := ObvStr.NewBuilder(); sb.Add("(assert (= "); sb.AddStr(ls.Get(i)); sb.Char(" "); sb.AddStr(t); sb.Add("))");
			extra.Add(sb.Done())
		END;
		FOR i := 0 TO es.len - 1 DO extra.Add(Cat3("(assert (not (select ", es.Get(i), " 0)))")) END;
		out := A.NewNames(); placed := FALSE;
		FOR i := 0 TO nodes.len - 1 DO
			n := nodes.Get(i)(X.Node);
			IF n.HeadIs("check-sat") THEN FOR j := 0 TO extra.len - 1 DO out.Add(extra.Get(j)) END END;
			IF n.HeadIs("assert") & (n.Len() = 2) THEN
				IF ~placed THEN FOR j := 0 TO head.len - 1 DO out.Add(head.Get(j)) END; placed := TRUE END;
				new := A.NewList(); cs := A.NewList(); Conjuncts(n.Kid(1), cs);
				FOR j := 0 TO cs.len - 1 DO
					p := cs.Get(j)(X.Node);
					k := -1; kk := 0;
					WHILE (k < 0) & (kk < quants.len) DO IF quants.Get(kk) = p THEN k := kk END; INC(kk) END;
					IF k < 0 THEN new.Add(p)
					ELSE
						v := VarOf(p);
						ands := A.NewList();
						FOR kk := 0 TO names.len - 1 DO
							ng := X.L2(X.AtomS("not"), X.L3(X.AtomS("="), X.Atom(v), X.Atom(names.Get(kk))));
							ands.Add(ng)
						END;
						ands.Add(X.L2(X.Atom(NameI("fu_g_", k)), X.Atom(v)));
						fa := X.L3(X.AtomS("forall"), p.Kid(1), X.L3(X.AtomS("=>"), AndNode(ands), X.AtomS("false")));
						new.Add(fa);
						FOR kk := 0 TO names.len - 1 DO
							new.Add(X.L3(X.AtomS("=>"), X.L2(X.Atom(NameI("fu_g_", k)), X.Atom(names.Get(kk))),
								X.L2(X.Atom(NameI("fu_p_", k)), X.Atom(names.Get(kk)))))
						END
					END
				END;
				n := X.L2(X.AtomS("assert"), AndNode(new))
			END;
			out.Add(X.ToStr(n))
		END;
		sb := ObvStr.NewBuilder(); sb.AddStr(JoinLines(out)); sb.Char(0AX);
		RETURN sb.Done()
	END FiniteUniverse;

	(* ограниченный поиск контрпримера Reach (bounded_reach_formulas) *)

	PROCEDURE BoundedPreamble (s: Builder; k: INTEGER);
		VAR i: INTEGER;
	BEGIN
		s.Add("(define-fun reach_lo0 ((m (Array Int Int)) (x Int) (y Int)) Bool (= x y))"); s.Char(0AX);
		s.Add("(define-fun reach_hi0 ((m (Array Int Int)) (x Int) (y Int)) Bool (or (= x y) (not (= x 0))))"); s.Char(0AX);
		FOR i := 1 TO k DO
			s.Add("(define-fun reach_lo"); s.Int(i); s.Add(" ((m (Array Int Int)) (x Int) (y Int)) Bool (or (= x y) (and (not (= x 0)) (reach_lo");
			s.Int(i - 1); s.Add(" m (select m x) y))))"); s.Char(0AX);
			s.Add("(define-fun reach_hi"); s.Int(i); s.Add(" ((m (Array Int Int)) (x Int) (y Int)) Bool (or (= x y) (and (not (= x 0)) (reach_hi");
			s.Int(i - 1); s.Add(" m (select m x) y))))"); s.Char(0AX)
		END;
		s.Add("(define-fun closed_ll ((m (Array Int Int)) (b Int)) Bool (forall ((z Int)) (=> (and (< 0 z) (< z b)) (and (<= 0 (select m z)) (< (select m z) b)))))");
		s.Char(0AX)
	END BoundedPreamble;

	PROCEDURE ContainsReach (n: X.Node): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF n.atom # NIL THEN RETURN n.Is("reach_ll") OR n.Is("llen_ll") END;
		FOR i := 0 TO n.Len() - 1 DO IF ContainsReach(n.Kid(i)) THEN RETURN TRUE END END;
		RETURN FALSE
	END ContainsReach;

	PROCEDURE IsUnfoldingInstance (n: X.Node): BOOLEAN;
		VAR lhs, m, x, y, exp: X.Node;
	BEGIN
		IF ~(IsList(n) & (n.Len() = 3) & n.Kid(0).Is("=")) THEN RETURN FALSE END;
		lhs := n.Kid(1);
		IF ~(IsList(lhs) & (lhs.Len() = 4) & lhs.Kid(0).Is("reach_ll")) THEN RETURN FALSE END;
		m := lhs.Kid(1); x := lhs.Kid(2); y := lhs.Kid(3);
		exp := X.L3(X.AtomS("or"), X.L3(X.AtomS("="), x, y),
			X.L3(X.AtomS("and"), X.L2(X.AtomS("not"), X.L3(X.AtomS("="), x, X.AtomS("0"))),
				X.L3(X.AtomS("reach_ll"), m, X.L3(X.AtomS("select"), m, x))));
		exp.Kid(2).Kid(2).Add(y);
		RETURN X.Equal(n.Kid(2), exp)
	END IsUnfoldingInstance;

	PROCEDURE IsLlenUnfoldingInstance (n: X.Node): BOOLEAN;
		VAR ante, cons, r, m, x, y, exp, l1, l2: X.Node;
	BEGIN
		IF ~(IsList(n) & (n.Len() = 3) & n.Kid(0).Is("=>")) THEN RETURN FALSE END;
		ante := n.Kid(1); cons := n.Kid(2);
		IF ~(IsList(ante) & (ante.Len() = 3) & ante.Kid(0).Is("and")) THEN RETURN FALSE END;
		r := ante.Kid(1);
		IF ~(IsList(r) & (r.Len() = 4) & r.Kid(0).Is("reach_ll")) THEN RETURN FALSE END;
		m := r.Kid(1); x := r.Kid(2); y := r.Kid(3);
		IF ~X.Equal(ante.Kid(2), X.L2(X.AtomS("not"), X.L3(X.AtomS("="), x, y))) THEN RETURN FALSE END;
		l1 := X.L3(X.AtomS("llen_ll"), m, x); l1.Add(y);
		l2 := X.L3(X.AtomS("llen_ll"), m, X.L3(X.AtomS("select"), m, x)); l2.Add(y);
		exp := X.L3(X.AtomS("="), l1, X.L3(X.AtomS("+"), X.AtomS("1"), l2));
		RETURN X.Equal(cons, exp)
	END IsLlenUnfoldingInstance;

	PROCEDURE ExactReach (n: X.Node; k: INTEGER): X.Node;
	(* ADR 0012 п. 54: reach_ll m x y вне кванторов в полярности 0 (под «=» булевых, в условии ite): reach_lo<k>, а
		в допущения — (= reach_lo<k> reach_hi<k>) того же терма. lo — путь до y не длиннее k, hi — путь не длиннее k
		или после k шагов не NIL; при lo = hi оба совпадают с настоящей достижимостью, так что модель с этим
		условием — настоящий контрпример (условие лишь сужает модели) *)
		VAR lo, hi: X.Node; i: INTEGER; nb: Builder;
	BEGIN
		lo := X.List(); hi := X.List();
		nb := ObvStr.NewBuilder(); nb.Add("reach_lo"); nb.Int(k); lo.Add(X.Atom(nb.Done()));
		nb := ObvStr.NewBuilder(); nb.Add("reach_hi"); nb.Int(k); hi.Add(X.Atom(nb.Done()));
		FOR i := 1 TO 3 DO lo.Add(n.Kid(i)); hi.Add(n.Kid(i)) END;
		brSide.Add(X.ToStr(X.L3(X.AtomS("="), lo, hi)));
		RETURN lo
	END ExactReach;

	PROCEDURE BoundRewrite (n: X.Node; pol, k: INTEGER; VAR ok: BOOLEAN): X.Node;
	(* _bound_rewrite; ok := FALSE вместо _NoBound; полярность 0 вне кванторов — ExactReach *)
		VAR h: X.Node; r: X.Node; i: INTEGER; name: Builder;
	BEGIN
		IF ~ok THEN RETURN n END;
		IF (n.atom # NIL) OR (n.Len() = 0) THEN
			IF n.Is("reach_ll") OR n.Is("llen_ll") THEN ok := FALSE END;
			RETURN n
		END;
		IF IsUnfoldingInstance(n) OR IsLlenUnfoldingInstance(n) THEN RETURN X.AtomS("true") END;
		h := n.Kid(0);
		IF h.Is("reach_ll") THEN
			IF (n.Len() # 4) OR ContainsReach(n.Kid(1)) OR ContainsReach(n.Kid(2)) OR ContainsReach(n.Kid(3))
				OR (pol = 0) & (brBound > 0) THEN
				ok := FALSE; RETURN n
			END;
			IF pol = 0 THEN RETURN ExactReach(n, k) END;
			name := ObvStr.NewBuilder(); name.Add("reach_"); IF pol > 0 THEN name.Add("lo") ELSE name.Add("hi") END; name.Int(k);
			r := X.List(); r.Add(X.Atom(name.Done())); FOR i := 1 TO 3 DO r.Add(n.Kid(i)) END;
			RETURN r
		END;
		IF h.Is("llen_ll") OR h.Is("let") THEN
			IF ContainsReach(n) THEN ok := FALSE END;
			RETURN n
		END;
		IF ~ContainsReach(n) THEN RETURN n END;
		IF h.Is("and") OR h.Is("or") THEN
			r := X.List(); r.Add(h); FOR i := 1 TO n.Len() - 1 DO r.Add(BoundRewrite(n.Kid(i), pol, k, ok)) END;
			RETURN r
		ELSIF h.Is("not") & (n.Len() = 2) THEN
			RETURN X.L2(h, BoundRewrite(n.Kid(1), -pol, k, ok))
		ELSIF h.Is("=>") & (n.Len() = 3) THEN
			RETURN X.L3(h, BoundRewrite(n.Kid(1), -pol, k, ok), BoundRewrite(n.Kid(2), pol, k, ok))
		ELSIF h.Is("ite") & (n.Len() = 4) THEN
			r := X.L3(h, BoundRewrite(n.Kid(1), 0, k, ok), BoundRewrite(n.Kid(2), pol, k, ok));
			r.Add(BoundRewrite(n.Kid(3), pol, k, ok));
			RETURN r
		ELSIF (h.Is("forall") OR h.Is("exists")) & (n.Len() = 3) THEN
			INC(brBound); r := X.L3(h, n.Kid(1), BoundRewrite(n.Kid(2), pol, k, ok)); DEC(brBound);
			RETURN r
		ELSIF h.Is("=") & (n.Len() = 3) THEN	(* равенство булевых (v_cpdef_N = …): обе стороны — полярность 0 *)
			RETURN X.L3(h, BoundRewrite(n.Kid(1), 0, k, ok), BoundRewrite(n.Kid(2), 0, k, ok))
		ELSIF h.Is("!") THEN
			RETURN BoundRewrite(n.Kid(1), pol, k, ok)
		END;
		ok := FALSE; RETURN n
	END BoundRewrite;

	PROCEDURE BoundedReachFormulas (asm: A.Names; goal: Str; k: INTEGER; OUT na: A.Names; OUT ng: Str): BOOLEAN;
		VAR i: INTEGER; l: A.List; ok: BOOLEAN; r: X.Node;
	BEGIN
		na := A.NewNames(); ng := NIL; ok := TRUE; brBound := 0; brSide := A.NewNames();
		FOR i := 0 TO asm.len - 1 DO
			l := X.Parse(asm.Get(i)^);
			IF l.len # 1 THEN RETURN FALSE END;
			r := BoundRewrite(l.Get(0)(X.Node), 1, k, ok);
			IF ~ok THEN RETURN FALSE END;
			na.Add(X.ToStr(r))
		END;
		l := X.Parse(goal^);
		IF l.len # 1 THEN RETURN FALSE END;
		r := BoundRewrite(l.Get(0)(X.Node), -1, k, ok);
		IF ~ok THEN RETURN FALSE END;
		ng := X.ToStr(r);
		FOR i := 0 TO brSide.len - 1 DO na.Add(brSide.Get(i)) END;
		RETURN TRUE
	END BoundedReachFormulas;

	PROCEDURE (b: SmtBuilder) BoundedReachQuery* (assumptions: A.Names; goal: Str; k, timeoutMs: INTEGER): Str, NEW;
	(** build_bounded_reach_query: sat — настоящий контрпример; NIL — неприменимо *)
		VAR comb, na: A.Names; i: INTEGER; ng, all: Str; s: Builder;
	BEGIN
		comb := Combined(assumptions);
		IF ~UsesReach(AllText(comb, goal)^) THEN RETURN NIL END;
		FOR i := 0 TO b.reachFacts.len - 1 DO comb.Add(b.reachFacts.Get(i)) END;
		IF ~BoundedReachFormulas(comb, goal, k, na, ng) THEN RETURN NIL END;
		all := AllText(na, ng);
		s := ObvStr.NewBuilder(); Header(s, b.UsedNames(all^), b, timeoutMs); CountPreamble(s, all^);
		BoundedPreamble(s, k);
		FunDefs(s, b.UsedFunctions(all^));
		Tail(s, na, ng);
		RETURN s.Done()
	END BoundedReachQuery;

	PROCEDURE NilCands (n: X.Node; c: ObvMap.Map);
	(* карты в позиции m у reach_lo/reach_hi/closed_ll и основания select-цепочек в позиции x *)
		VAR i: INTEGER; b: X.Node;
	BEGIN
		IF n.atom # NIL THEN RETURN END;
		IF (n.Len() >= 3) & (n.Kid(0).atom # NIL)
			& (StartsWith(n.Kid(0).atom^, "reach_lo") OR StartsWith(n.Kid(0).atom^, "reach_hi") OR n.Kid(0).Is("closed_ll")) THEN
			IF n.Kid(1).atom # NIL THEN c.Put(n.Kid(1).atom^, NIL) END;
			IF ~n.Kid(0).Is("closed_ll") THEN
				b := n.Kid(2); WHILE IsList(b) & (b.Len() = 3) & b.Kid(0).Is("select") DO b := b.Kid(1) END;
				IF b.atom # NIL THEN c.Put(b.atom^, NIL) END
			END
		END;
		FOR i := 0 TO n.Len() - 1 DO NilCands(n.Kid(i), c) END
	END NilCands;

	PROCEDURE NilHeap (script: Str): Str;
	(* ADR 0012 п. 54: ограниченный запрос Reach с «пустой кучей на входе» — объявленные карты кучи из NilCands
		(next, refs, tab, …) равны постоянному NIL. Лишь сужение моделей: sat — настоящий контрпример; списки входа
		пусты, так что кванторные инварианты ацикличности (слой CasStore.ann) z3 упрощает до true. NIL — нечего *)
		VAR nodes: A.List; c: ObvMap.Map; i, c0: INTEGER; n, s0: X.Node; out: A.Names; add: A.Names; srt, nm: Str; sb: Builder;
	BEGIN
		nodes := X.Parse(script^); c := ObvMap.New();
		FOR i := 0 TO nodes.len - 1 DO
			n := nodes.Get(i)(X.Node); IF n.HeadIs("assert") THEN NilCands(n, c) END
		END;
		add := A.NewNames();
		FOR i := 0 TO nodes.len - 1 DO
			n := nodes.Get(i)(X.Node);
			IF n.HeadIs("declare-const") & (n.Len() = 3) & (n.Kid(1).atom # NIL) & c.Has(n.Kid(1).atom^)
				& Contains(n.Kid(1).atom^, "_heap_") THEN
				nm := n.Kid(1).atom; s0 := n.Kid(2); srt := X.ToStr(s0); sb := ObvStr.NewBuilder();
				IF srt^ = "(Array Int Int)" THEN
					sb.Add("(assert (= "); sb.AddStr(nm); sb.Add(" ((as const (Array Int Int)) 0)))"); add.Add(sb.Done())
				ELSIF srt^ = "(Array Int (Array Int Int))" THEN
					sb.Add("(assert (= "); sb.AddStr(nm); sb.Add(" ((as const (Array Int (Array Int Int))) ((as const (Array Int Int)) 0))))");
					add.Add(sb.Done())
				END
			END
		END;
		IF add.len = 0 THEN RETURN NIL END;
		out := A.NewNames();
		FOR i := 0 TO nodes.len - 1 DO
			n := nodes.Get(i)(X.Node);
			IF n.HeadIs("check-sat") THEN FOR c0 := 0 TO add.len - 1 DO out.Add(add.Get(c0)) END END;
			out.Add(X.ToStr(n))
		END;
		sb := ObvStr.NewBuilder(); sb.AddStr(JoinLines(out)); sb.Char(0AX);
		RETURN sb.Done()
	END NilHeap;

	PROCEDURE FindDefineFuns (n: X.Node; out: A.List);
		VAR i: INTEGER;
	BEGIN
		IF ~IsList(n) THEN RETURN END;
		IF (n.Len() > 0) & n.Kid(0).Is("define-fun") THEN out.Add(n); RETURN END;
		FOR i := 0 TO n.Len() - 1 DO IF IsList(n.Kid(i)) THEN FindDefineFuns(n.Kid(i), out) END END
	END FindDefineFuns;

	PROCEDURE Inline (v: X.Node; aux: ObvMap.Map; VAR ok: BOOLEAN): X.Node;
		VAR r, fn: X.Node; i: INTEGER;
	BEGIN
		IF ~ok THEN RETURN v END;
		IF IsList(v) THEN
			IF (v.Len() = 3) & v.Kid(0).Is("_") & v.Kid(1).Is("as-array") & (v.Kid(2).atom # NIL) & aux.Has(v.Kid(2).atom^) THEN
				fn := aux.Get(v.Kid(2).atom^)(X.Node);
				RETURN X.L3(X.AtomS("lambda"), fn.Kid(2), Inline(fn.Kid(4), aux, ok))
			END;
			r := X.List(); FOR i := 0 TO v.Len() - 1 DO r.Add(Inline(v.Kid(i), aux, ok)) END;
			RETURN r
		END;
		IF aux.Has(v.atom^) THEN ok := FALSE END;
		RETURN v
	END Inline;

	PROCEDURE (b: SmtBuilder) PinnedQuery* (assumptions: A.Names; goal: Str; model: Str; timeoutMs: INTEGER): Str, NEW;
	(** build_pinned_query: скалярные константы закреплены по модели более слабого запроса *)
		VAR top, node, args: X.Node; l, found, consts, cvals: A.List; aux: ObvMap.Map; pins, all: A.Names; i: INTEGER;
			name: Str; x: ANYPTR; ok: BOOLEAN; sb: Builder; script: Str;
	BEGIN
		l := X.Parse(model^); top := X.List(); FOR i := 0 TO l.len - 1 DO top.Add(l.Get(i)(X.Node)) END;
		found := A.NewList(); FindDefineFuns(top, found);
		aux := ObvMap.New(); consts := A.NewList(); cvals := A.NewList();
		FOR i := 0 TO found.len - 1 DO
			node := found.Get(i)(X.Node);
			IF node.Len() >= 5 THEN
				name := X.ToStr(node.Kid(1)); args := node.Kid(2); x := b.decls.Get(name^);
				IF IsList(args) & (args.Len() = 0) & (x # NIL) & ~StartsWith(x(Box).s^, "(Array") THEN
					consts.Add(node.Kid(1)); cvals.Add(node.Kid(4))
				ELSIF ~(IsList(args) & (args.Len() = 0)) & (x = NIL) THEN
					aux.Put(name^, node)
				END
			END
		END;
		pins := A.NewNames(); ok := TRUE;
		FOR i := 0 TO consts.len - 1 DO
			sb := ObvStr.NewBuilder(); sb.Add("(= "); sb.AddStr(X.ToStr(consts.Get(i)(X.Node))); sb.Char(" ");
			sb.AddStr(X.ToStr(Inline(cvals.Get(i)(X.Node), aux, ok))); sb.Char(")");
			pins.Add(sb.Done())
		END;
		IF ~ok THEN pins := A.NewNames() END;
		all := A.NewNames(); FOR i := 0 TO assumptions.len - 1 DO all.Add(assumptions.Get(i)) END;
		FOR i := 0 TO pins.len - 1 DO all.Add(pins.Get(i)) END;
		script := NIL;
		IF UsesReach(AllText(assumptions, goal)^) THEN script := b.BoundedReachQuery(all, goal, 6, timeoutMs) END;
		IF script = NIL THEN script := b.Query(all, goal, timeoutMs) END;
		RETURN script
	END PinnedQuery;

	(* --- TASK.md 13.8: контрпримеры при рекурсивных спецфункциях ------------------------------ *)

	PROCEDURE LevelName (f: Str; lvl, k: INTEGER; s: Builder);
	(* имя функции f на уровне развёртки lvl: f__uLVL, на верхнем уровне k — само f *)
	BEGIN
		s.AddStr(f); IF lvl < k THEN s.Add("__u"); s.Int(lvl) END
	END LevelName;

	PROCEDURE LevelBody (body, self: Str; names: ObvMap.Map; lvl, k: INTEGER): Str;
	(* тело на уровне lvl: вызов самой себя и функций развёртки не раньше её (names: имя -> индекс; взаимная
		рекурсия, 13.9) -> уровень lvl - 1, прежних -> уровень lvl *)
		VAR i, j, n: INTEGER; o: Builder; w: Str; wi, si: LONGINT;
	BEGIN
		n := ObvStr.Len(body^); o := ObvStr.NewBuilder(); i := 0;
		WHILE i < n DO
			IF IsWord(body[i]) OR (body[i] = "$") THEN
				j := i; WHILE (j < n) & (IsWord(body[j]) OR (body[j] = "$")) DO INC(j) END;
				w := ObvStr.Sub(body^, i, j - i);
				IF (w^ = self^) OR names.GetInt(w^, wi) & names.GetInt(self^, si) & (wi >= si) THEN LevelName(w, lvl - 1, k, o)
				ELSIF names.Has(w^) THEN LevelName(w, lvl, k, o)
				ELSE o.AddStr(w)
				END;
				i := j
			ELSE o.Char(body[i]); INC(i)
			END
		END;
		RETURN o.Done()
	END LevelBody;

	PROCEDURE SelfRef (f: FunDef): BOOLEAN;
		VAR w: ObvMap.Map;
	BEGIN
		w := ObvMap.New(); Words(f.body^, w); RETURN w.Has(f.name^)
	END SelfRef;

	PROCEDURE (b: SmtBuilder) UnfoldedQuery* (assumptions: A.Names; goal: Str; k, bound, timeoutMs: INTEGER): Str, NEW;
	(** TASK.md 13.8: запрос, где функции спецификаций (define-fun-rec) заменены развёрткой глубины k:
		уровень 0 — неинтерпретированные f__u0, уровень i — define-fun f__ui с телом, где вызов самой себя идёт на
		уровень i - 1, а прочих функций — на уровень i; уровень k носит исходное имя. Это ослабление (f совпадает с
		настоящей лишь при глубине рекурсии <= k), поэтому sat здесь — только кандидат: модель перепроверяется
		точным запросом с закреплёнными константами (PinnedFullQuery). bound > 0 — ещё и целые константы запроса
		в [-bound, bound] (лишь сужение: кандидат с малыми индексами и длинами, на котором точная перепроверка
		вычисляет рекурсию быстро). NIL — нет рекурсивных функций, reach или --bitvec. *)
		VAR comb, used: A.Names; all, srt: Str; funs, cl: A.List; f: FunDef; s, nb: Builder; i, j, lvl: INTEGER; names: ObvMap.Map; rec: BOOLEAN;
	BEGIN
		IF (bvWidth > 0) OR (k <= 0) THEN RETURN NIL END;
		comb := Combined(assumptions); all := AllText(comb, goal);
		IF UsesReach(all^) THEN RETURN NIL END;
		funs := b.UsedFunctions(all^); rec := FALSE; names := ObvMap.New();
		IF UsesCount(all^) THEN
			(* COUNT (cnt_arr): развёртывается как рекурсивная функция по своему определению, без аксиом *)
			NEW(f); f.name := ObvStr.New("cnt_arr"); f.fnames := A.NewNames(); f.fsorts := A.NewNames();
			f.fnames.Add(ObvStr.New("a")); f.fsorts.Add(ObvStr.New("(Array Int Int)"));
			f.fnames.Add(ObvStr.New("v")); f.fsorts.Add(ObvStr.New("Int"));
			f.fnames.Add(ObvStr.New("lo")); f.fsorts.Add(ObvStr.New("Int"));
			f.fnames.Add(ObvStr.New("hi")); f.fsorts.Add(ObvStr.New("Int"));
			f.ret := ObvStr.New("Int"); f.body := ObvStr.New(CntBody);
			cl := A.NewList(); cl.Add(f); FOR i := 0 TO funs.len - 1 DO cl.Add(funs.Get(i)) END; funs := cl
		END;
		FOR i := 0 TO funs.len - 1 DO
			f := funs.Get(i)(FunDef); names.PutInt(f.name^, i); IF SelfRef(f) OR (ForwardRef(funs, i) > i) THEN rec := TRUE END
		END;
		IF ~rec THEN RETURN NIL END;
		used := b.UsedNames(all^);
		IF bound > 0 THEN
			FOR i := 0 TO used.len - 1 DO
				srt := b.DeclSort(used.Get(i)^);
				IF (srt # NIL) & (srt^ = "Int") THEN
					nb := ObvStr.NewBuilder(); nb.Add("(<= (- "); nb.Int(bound); nb.Add(") "); nb.AddStr(used.Get(i)); nb.Char(" "); nb.Int(bound);
					nb.Char(")"); comb.Add(nb.Done())
				END
			END
		END;
		s := ObvStr.NewBuilder(); Header(s, used, b, timeoutMs);
		FOR lvl := 0 TO k DO
			FOR i := 0 TO funs.len - 1 DO
				f := funs.Get(i)(FunDef);
				IF lvl = 0 THEN s.Add("(declare-fun ") ELSE s.Add("(define-fun ") END;
				LevelName(f.name, lvl, k, s); s.Add(" (");
				FOR j := 0 TO f.fnames.len - 1 DO
					IF j > 0 THEN s.Char(" ") END;
					IF lvl = 0 THEN s.AddStr(f.fsorts.Get(j))
					ELSE s.Char("("); s.AddStr(f.fnames.Get(j)); s.Char(" "); s.AddStr(f.fsorts.Get(j)); s.Char(")")
					END
				END;
				s.Add(") "); s.AddStr(f.ret);
				IF lvl > 0 THEN s.Char(" "); s.AddStr(LevelBody(f.body, f.name, names, lvl, k)) END;
				s.Char(")"); s.Char(0AX)
			END
		END;
		Tail(s, comb, goal);
		RETURN s.Done()
	END UnfoldedQuery;

	PROCEDURE IsLemmaFact (a: Str): BOOLEAN;
	(* предположение — лемма (forall по параметрам lm_<Лемма>_...): факт о функциях спецификаций, не о программе *)
	BEGIN
		RETURN StartsWith(a^, "(forall ((lm_")
	END IsLemmaFact;

	PROCEDURE NoLemmas (assumptions: A.Names): A.Names;
		VAR r: A.Names; i: INTEGER;
	BEGIN
		r := A.NewNames();
		FOR i := 0 TO assumptions.len - 1 DO IF ~IsLemmaFact(assumptions.Get(i)) THEN r.Add(assumptions.Get(i)) END END;
		RETURN r
	END NoLemmas;

	PROCEDURE GetValueCmd (names: A.Names): Str;
		VAR sb: Builder; i: INTEGER;
	BEGIN
		sb := ObvStr.NewBuilder(); sb.Add("(get-value (");
		FOR i := 0 TO names.len - 1 DO IF i > 0 THEN sb.Char(" ") END; sb.AddStr(names.Get(i)) END;
		sb.Add("))"); sb.Char(0AX);
		RETURN sb.Done()
	END GetValueCmd;

	PROCEDURE (b: SmtBuilder) PinnedFullQuery* (assumptions: A.Names; goal: Str; values: Str; timeoutMs: INTEGER): Str, NEW;
	(** TASK.md 13.8: точный запрос (Query, настоящие define-fun-rec) плюс равенства объявленных констант (и
		массивов) их значениям из ответа get-value values. Это лишь добавленные утверждения к запросу по тем же
		предположениям, поэтому sat — модель этого запроса: настоящие рекурсивные определения z3 вычисляет на
		закреплённых значениях. COUNT здесь — define-fun-rec по определению (cntRec), а не аксиомы. NIL — в ответе нет пар (имя значение) объявленных констант. *)
		VAR l: A.List; top, p: X.Node; all: A.Names; i, k: INTEGER; sb: Builder; x: ANYPTR; r: Str;
	BEGIN
		l := X.Parse(values^); top := NIL;
		FOR i := 0 TO l.len - 1 DO
			p := l.Get(i)(X.Node); IF IsList(p) & (p.Len() > 0) & IsList(p.Kid(0)) THEN top := p END
		END;
		IF top = NIL THEN RETURN NIL END;
		all := A.NewNames(); FOR i := 0 TO assumptions.len - 1 DO all.Add(assumptions.Get(i)) END;
		k := 0;
		FOR i := 0 TO top.Len() - 1 DO
			p := top.Kid(i);
			IF IsList(p) & (p.Len() = 2) & (p.Kid(0).atom # NIL) THEN
				x := b.decls.Get(p.Kid(0).atom^);
				IF x # NIL THEN
					sb := ObvStr.NewBuilder(); sb.Add("(= "); sb.AddStr(p.Kid(0).atom); sb.Char(" ");
					sb.AddStr(X.ToStr(p.Kid(1))); sb.Char(")"); all.Add(sb.Done()); INC(k)
				END
			END
		END;
		IF k = 0 THEN RETURN NIL END;
		cntRec := TRUE; r := b.Query(all, goal, timeoutMs); cntRec := FALSE;
		RETURN r
	END PinnedFullQuery;

	(* --- решатель ------------------------------------------------------- *)

	PROCEDURE NoteWallCap* (kind: INTEGER);
	(** сработала страховка по часам вне решателя (ObvVc, ObvCli): capDeadline / capHoudini *)
	BEGIN
		INC(wallCaps); INC(capKinds[kind])
	END NoteWallCap;

	PROCEDURE NewSolver* (IN z3: ARRAY OF CHAR; timeoutMs: INTEGER): Solver;
		VAR s: Solver;
	BEGIN
		NEW(s); s.path := z3$; s.p := NIL; s.timeoutMs := timeoutMs;
		RETURN s
	END NewSolver;

	PROCEDURE (s: Solver) Close*, NEW;
	BEGIN
		IF s.p # NIL THEN s.p.Kill; s.p.Close(1000); s.p := NIL END
	END Close;

	PROCEDURE (s: Solver) Exchange (cmds: Str; out: ObvBuf.Buffer): BOOLEAN, NEW;
	(* Z3Session._exchange: срок max(10 с, таймаут + 10 с); out — вывод до маркера *)
		VAR b: Builder; r, deadline: INTEGER;
	BEGIN
		s.timedOut := FALSE;
		IF s.p = NIL THEN
			s.allocs := 0;
			s.p := ObvProc.New(s.path); s.p.AddArg("-in");
			IF ~s.p.Start() THEN s.p := NIL; RETURN FALSE END
		END;
		b := ObvStr.NewBuilder(); b.AddStr(cmds); b.Char(0AX); b.Add('(echo "' + sentinel + '")'); b.Char(0AX);
		IF ~s.p.SendString(b.Done()^) THEN s.Close; RETURN FALSE END;
		deadline := s.timeoutMs + 10000; IF deadline < 10000 THEN deadline := 10000 END;
		IF rlimitPerMs > 0 THEN deadline := SHORT(Fallback(s.timeoutMs)) + 10000 END;
		r := s.p.ReadUntil(sentinel + 0AX, deadline, out); s.timedOut := r = ObvProc.timeout;
		IF r # ObvProc.ok THEN s.Close; RETURN FALSE END;
		out.Truncate(out.len - ObvStr.Len(sentinel) - 1);
		RETURN TRUE
	END Exchange;

	PROCEDURE FirstLine (t: Str; OUT first: ARRAY OF CHAR);
	(* stdout.strip().splitlines()[0].strip() *)
		VAR i, n: INTEGER;
	BEGIN
		i := 0; WHILE ObvStr.IsSpace(t[i]) DO INC(i) END;
		n := 0;
		WHILE (t[i] # 0X) & (t[i] # 0AX) & (t[i] # 0DX) & (n < LEN(first) - 1) DO first[n] := t[i]; INC(n); INC(i) END;
		WHILE (n > 0) & ObvStr.IsSpace(first[n - 1]) DO DEC(n) END;
		first[n] := 0X
	END FirstLine;

	PROCEDURE StatusOf (t: Str): INTEGER;
		VAR first: ARRAY 64 OF CHAR;
	BEGIN
		FirstLine(t, first);
		IF first = "unsat" THEN RETURN proved
		ELSIF first = "sat" THEN RETURN failed
		ELSE RETURN unknown
		END
	END StatusOf;

	PROCEDURE CleanSat (t: Str): BOOLEAN;
	(* первая строка "sat" и нет "(error" *)
	BEGIN
		RETURN (StatusOf(t) = failed) & ~Contains(t^, "(error")
	END CleanSat;

	PROCEDURE (s: Solver) AddRlimit, NEW;
	(* zwork += (:rlimit N) последнего check-sat; сбой обмена — срок запроса целиком *)
		VAR out: ObvBuf.Buffer; t: Str; i: INTEGER; x: LONGINT;
	BEGIN
		out := ObvBuf.New();
		IF ~s.Exchange(ObvStr.New("(get-info :rlimit)"), out) THEN INC(zwork, LONG(s.timeoutMs) * MAX(rlimitPerMs, 1)); RETURN END;
		t := ObvStr.Decode(out, FALSE); i := 0; x := 0;
		WHILE (t[i] # 0X) & ((t[i] < "0") OR (t[i] > "9")) DO INC(i) END;
		WHILE (t[i] >= "0") & (t[i] <= "9") DO x := x * 10 + ORD(t[i]) - ORD("0"); INC(i) END;
		INC(zwork, x)
	END AddRlimit;

	PROCEDURE DumpHang (script: Str);
		VAR b, q: Builder; path: Str; bytes: ObvBuf.Buffer; ok: BOOLEAN;
	BEGIN
		IF hangDir = "" THEN RETURN END;
		INC(hangN); b := ObvStr.NewBuilder(); b.Add(hangDir); b.Add("/hang"); b.Int(hangN); b.Add(".smt2"); path := b.Done();
		q := ObvStr.NewBuilder(); q.AddStr(script); bytes := ObvBuf.New(); q.Encode(bytes);
		ok := ObvJsonIo.WriteFile(path^, bytes.data^, bytes.len)
	END DumpHang;

	PROCEDURE DumpQuery (script, text: Str; w0: LONGINT);
		VAR b, q: Builder; path: Str; bytes: ObvBuf.Buffer; ok: BOOLEAN; first: ARRAY 64 OF CHAR;
	BEGIN
		IF queryDir = "" THEN RETURN END;
		INC(queryN); b := ObvStr.NewBuilder(); b.Add(queryDir); b.Add("/q"); b.Int(queryN); b.Add(".smt2"); path := b.Done();
		FirstLine(text, first);
		q := ObvStr.NewBuilder(); q.AddStr(script); q.Char(0AX); q.Add("; status "); q.Add(first); q.Add(" work ");
		q.Int(zwork - w0); q.Char(0AX); bytes := ObvBuf.New(); q.Encode(bytes);
		ok := ObvJsonIo.WriteFile(path^, bytes.data^, bytes.len)
	END DumpQuery;

	PROCEDURE (s: Solver) ReadAllocs, NEW;
	(* s.allocs := :num-allocs из (get-info :all-statistics); сбой — процесс закрыт (следующий запрос — с нуля) *)
		VAR out: ObvBuf.Buffer; t: Str; i: INTEGER; x: LONGINT;
	BEGIN
		out := ObvBuf.New();
		IF ~s.Exchange(ObvStr.New("(get-info :all-statistics)"), out) THEN s.Close; RETURN END;
		i := out.Find(":num-allocs", 0);
		IF i < 0 THEN s.Close; RETURN END;
		t := ObvStr.Decode(out, FALSE); INC(i, 11); x := 0;
		WHILE (t[i] # 0X) & ((t[i] < "0") OR (t[i] > "9")) DO INC(i) END;
		WHILE (t[i] >= "0") & (t[i] <= "9") DO x := x * 10 + ORD(t[i]) - ORD("0"); INC(i) END;
		s.allocs := x
	END ReadAllocs;

	(* --- :qid на кванторах (TASK.md 13.7) ------------------------------------ *)

	PROCEDURE SetQidContext* (IN proc: ARRAY OF CHAR; line: INTEGER);
	(** контекст имён :qid: qidModule.proc.L<line>; proc = "" — сброс (имена aux/...) *)
		VAR b: Builder; t: Str; i: INTEGER;
	BEGIN
		qidProc := proc$;
		IF proc = "" THEN qidCtx := ""; RETURN END;
		b := ObvStr.NewBuilder();
		IF qidModule # "" THEN b.Add(qidModule); b.Char(".") END;
		b.Add(proc); IF line > 0 THEN b.Add(".L"); b.Int(line) END;
		t := b.Done(); i := 0;
		WHILE (t[i] # 0X) & (i < LEN(qidCtx) - 1) DO
			IF IsWord(t[i]) OR (t[i] = ".") THEN qidCtx[i] := t[i] ELSE qidCtx[i] := "_" END;
			INC(i)
		END;
		qidCtx[i] := 0X
	END SetQidContext;

	PROCEDURE QKey (IN proc, var: ARRAY OF CHAR): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(proc); b.Char("/"); b.Add(var); RETURN b.Done()
	END QKey;

	PROCEDURE NoteQuantLine* (IN proc, var: ARRAY OF CHAR; line: INTEGER);
	(** переменная q_N квантора спецификации (ObvVc.EvalQuant) в обязательствах процедуры proc взята из выражения строки line: имя :qid — spec.L<line>;
		line <= 0 — q_N не из квантора спецификации (ObvVc.FreshQ): отметка снимается *)
		VAR b: BOOLEAN; k: Str;
	BEGIN
		IF qLines = NIL THEN qLines := ObvMap.New() END;
		k := QKey(proc, var);
		IF line > 0 THEN qLines.PutInt(k^, line) ELSIF qLines.Has(k^) THEN b := qLines.Delete(k^) END
	END NoteQuantLine;

	PROCEDURE ResetQuantLines*;
	(** начало модуля: строк кванторов прежних модулей нет *)
	BEGIN
		qLines := NIL
	END ResetQuantLines;

	PROCEDURE QSkipWs (IN t: ARRAY OF CHAR; i: INTEGER): INTEGER;
	BEGIN
		WHILE (t[i] # 0X) & ObvStr.IsSpace(t[i]) DO INC(i) END;
		RETURN i
	END QSkipWs;

	PROCEDURE QExprEnd (IN t: ARRAY OF CHAR; i: INTEGER): INTEGER;
	(* t[i] — начало выражения SMT-LIB; результат — позиция сразу за ним *)
		VAR d: INTEGER; q: CHAR;
	BEGIN
		IF t[i] = "(" THEN
			d := 0;
			REPEAT
				IF t[i] = "(" THEN INC(d) ELSIF t[i] = ")" THEN DEC(d)
				ELSIF (t[i] = "|") OR (t[i] = '"') THEN q := t[i]; INC(i); WHILE (t[i] # 0X) & (t[i] # q) DO INC(i) END
				END;
				IF t[i] # 0X THEN INC(i) END
			UNTIL (d = 0) OR (t[i] = 0X)
		ELSE
			WHILE (t[i] # 0X) & ~ObvStr.IsSpace(t[i]) & (t[i] # "(") & (t[i] # ")") DO INC(i) END
		END;
		RETURN i
	END QExprEnd;

	PROCEDURE QAt (IN t: ARRAY OF CHAR; i: INTEGER; IN w: ARRAY OF CHAR): BOOLEAN;
		VAR k: INTEGER;
	BEGIN
		k := 0; WHILE (w[k] # 0X) & (t[i + k] = w[k]) DO INC(k) END;
		RETURN w[k] = 0X
	END QAt;

	PROCEDURE IsQuant (IN t: ARRAY OF CHAR; i: INTEGER): BOOLEAN;
	BEGIN
		RETURN (t[i] = "(") & (QAt(t, i + 1, "forall") OR QAt(t, i + 1, "exists")) & ObvStr.IsSpace(t[i + 7])
	END IsQuant;

	PROCEDURE Copy (IN t: ARRAY OF CHAR; from, to: INTEGER; out: Builder);
	BEGIN
		WHILE from < to DO out.Char(t[from]); INC(from) END
	END Copy;

	PROCEDURE Word (IN t: ARRAY OF CHAR; i: INTEGER; OUT w: ARRAY OF CHAR);
	(* символ SMT-LIB с позиции i (не длиннее w) *)
		VAR k: INTEGER;
	BEGIN
		k := 0;
		WHILE (t[i] # 0X) & ~ObvStr.IsSpace(t[i]) & (t[i] # "(") & (t[i] # ")") & (k < LEN(w) - 1) DO
			w[k] := t[i]; INC(k); INC(i)
		END;
		w[k] := 0X
	END Word;

	PROCEDURE QidName (IN var, head: ARRAY OF CHAR; objinv: BOOLEAN; n: INTEGER; out: Builder);
	(* ax.<f>/<k> — аксиомы преамбул (cnt_arr, reach_ll, llen_ll, closed_ll), иначе <ctx>/<вид>/<n>:
		objinv — инвариант объекта, spec — квантор спецификации (q_N), lemma.<L>, perm — перестановка,
		frame — аксиома рамки (rb), иначе имя связанной переменной; .<f> — голова первого шаблона *)
		VAR h, k: INTEGER; ln: LONGINT;
	BEGIN
		h := -1;
		IF (var = "m") OR (var = "a") THEN
			IF head = "cnt_arr" THEN h := 0 ELSIF head = "reach_ll" THEN h := 1
			ELSIF head = "llen_ll" THEN h := 2 ELSIF head = "closed_ll" THEN h := 3
			END
		END;
		IF h >= 0 THEN INC(axN[h]); out.Add("ax."); out.Add(head); out.Char("/"); out.Int(axN[h]); RETURN END;
		IF qidCtx # "" THEN out.Add(qidCtx) ELSE out.Add("aux") END;
		out.Char("/");
		IF objinv THEN out.Add("objinv")
		ELSIF QAt(var, 0, "q_") THEN
			out.Add("spec");
			IF (qLines # NIL) & qLines.GetInt(QKey(qidProc, var)^, ln) THEN out.Add(".L"); out.Int(ln) END
		ELSIF QAt(var, 0, "lm_") THEN
			out.Add("lemma."); k := 3; WHILE (var[k] # 0X) & (var[k] # "_") DO out.Char(var[k]); INC(k) END
		ELSIF QAt(var, 0, "perm_") THEN out.Add("perm")
		ELSIF var = "rb" THEN out.Add("frame")
		ELSE
			k := 0; WHILE (var[k] # 0X) & (var[k] # "_") & ((var[k] < "0") OR (var[k] > "9")) DO out.Char(var[k]); INC(k) END;
			IF k = 0 THEN out.Add("q") END
		END;
		IF (head # "") & ~objinv THEN out.Char("."); out.Add(head) END;
		out.Char("/"); out.Int(n)
	END QidName;

	PROCEDURE^ QRewrite (IN t: ARRAY OF CHAR; from, to: INTEGER; out: Builder);

	PROCEDURE Quant (IN t: ARRAY OF CHAR; i: INTEGER; out: Builder): INTEGER;
	(* квантор с t[i] = "(": печать с :qid; результат — позиция за ним *)
		VAR bs, be, b0, b1, cl, e0, e1, a, qa, qv, n: INTEGER; var, head, old: ARRAY 64 OF CHAR;
	BEGIN
		bs := QSkipWs(t, i + 7); be := QExprEnd(t, bs);
		var := ""; IF t[bs] = "(" THEN a := QSkipWs(t, bs + 1); IF t[a] = "(" THEN Word(t, a + 1, var) END END;
		b0 := QSkipWs(t, be); b1 := QExprEnd(t, b0); cl := QSkipWs(t, b1);
		IF (t[cl] # ")") OR (b1 = b0) THEN Copy(t, i, i + 1, out); RETURN i + 1 END;	(* не квантор: как есть *)
		INC(qN); n := qN;
		Copy(t, i, b0, out);
		IF (t[b0] = "(") & (t[b0 + 1] = "!") & ObvStr.IsSpace(t[b0 + 2]) THEN
			e0 := QSkipWs(t, b0 + 2); e1 := QExprEnd(t, e0);
			Copy(t, b0, e0, out); QRewrite(t, e0, e1, out);
			(* атрибуты e1 .. b1-1: голова первого :pattern и :qid *)
			head := ""; qa := -1; a := e1;
			WHILE a < b1 - 1 DO
				IF QAt(t, a, ":pattern") & (head = "") THEN
					e0 := QSkipWs(t, a + 8);
					IF t[e0] = "(" THEN e0 := QSkipWs(t, e0 + 1); IF t[e0] = "(" THEN Word(t, e0 + 1, head) END END
				ELSIF QAt(t, a, ":qid") & ObvStr.IsSpace(t[a + 4]) THEN qa := a
				END;
				IF (t[a] = "(") OR (t[a] = "|") OR (t[a] = '"') THEN a := QExprEnd(t, a) ELSE INC(a) END
			END;
			IF qa < 0 THEN
				Copy(t, e1, b1 - 1, out); out.Add(" :qid "); QidName(var, head, FALSE, n, out); out.Char(")")
			ELSE
				qv := QSkipWs(t, qa + 4); Word(t, qv, old);
				IF old = "objinv" THEN
					Copy(t, e1, qv, out); QidName(var, head, TRUE, n, out); Copy(t, QExprEnd(t, qv), b1, out)
				ELSE Copy(t, e1, b1, out)
				END
			END
		ELSE
			out.Add("(! "); QRewrite(t, b0, b1, out); out.Add(" :qid "); QidName(var, "", FALSE, n, out); out.Char(")")
		END;
		Copy(t, b1, cl + 1, out);
		RETURN cl + 1
	END Quant;

	PROCEDURE QRewrite (IN t: ARRAY OF CHAR; from, to: INTEGER; out: Builder);
		VAR i, j: INTEGER; q: CHAR;
	BEGIN
		i := from;
		WHILE i < to DO
			IF IsQuant(t, i) THEN i := Quant(t, i, out)
			ELSIF (t[i] = "|") OR (t[i] = '"') THEN
				q := t[i]; j := i + 1; WHILE (j < to) & (t[j] # q) DO INC(j) END;
				IF j < to THEN INC(j) END;
				Copy(t, i, j, out); i := j
			ELSIF t[i] = ";" THEN	(* комментарий до конца строки *)
				j := i; WHILE (j < to) & (t[j] # 0AX) DO INC(j) END;
				Copy(t, i, j, out); i := j
			ELSE out.Char(t[i]); INC(i)
			END
		END
	END QRewrite;

	PROCEDURE Qids* (script: Str): Str;
	(** TASK.md 13.7: каждому квантору — :qid (стабильное имя: вид, Mod.Proc.L<строка>, номер в запросе);
		шаблоны и прочие атрибуты сохраняются; заданный :qid остаётся (objinv — с контекстом). Смысл запроса
		не меняется: :qid — только имя для статистики z3 (smt.qi.profile) и журнала trace (Axiom Profiler) *)
		VAR out: Builder; k: INTEGER;
	BEGIN
		IF script = NIL THEN RETURN script END;
		qN := 0; FOR k := 0 TO LEN(axN) - 1 DO axN[k] := 0 END;
		out := ObvStr.NewBuilder(); QRewrite(script^, 0, ObvStr.Len(script^), out);
		RETURN out.Done()
	END Qids;

	PROCEDURE Contains0 (IN t, sub: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF sub = "" THEN RETURN TRUE END;
		i := 0; WHILE t[i] # 0X DO IF QAt(t, i, sub) THEN RETURN TRUE END; INC(i) END;
		RETURN FALSE
	END Contains0;

	PROCEDURE WriteText (IN path: ARRAY OF CHAR; t: Str);
		VAR q: Builder; bytes: ObvBuf.Buffer; ok: BOOLEAN;
	BEGIN
		q := ObvStr.NewBuilder(); q.AddStr(t); bytes := ObvBuf.New(); q.Encode(bytes);
		ok := ObvJsonIo.WriteFile(path, bytes.data^, bytes.len)
	END WriteText;

	PROCEDURE (s: Solver) QiTrace (script: Str), NEW;
	(* --qi-trace: отдельный процесс z3 trace=true smt.qi.profile=true -st на копии запроса; сеанс и вердикт не трогает *)
		VAR b: Builder; base, smt2: Str; p: ObvProc.Process; out: ObvBuf.Buffer; r, ms: INTEGER; arg: Builder;
	BEGIN
		IF (qiTraceDir = "") OR ~Contains0(qidCtx, qiMatch) THEN RETURN END;
		INC(qiTraceN); b := ObvStr.NewBuilder(); b.Add(qiTraceDir); b.Char("/");
		IF qidCtx # "" THEN b.Add(qidCtx) ELSE b.Add("aux") END; b.Char("_"); b.Int(qiTraceN); base := b.Done();
		smt2 := BCat(base, ObvStr.New(".smt2"));
		b := ObvStr.NewBuilder(); b.AddStr(script); b.Add("(get-info :reason-unknown)"); b.Char(0AX); WriteText(smt2^, b.Done());
		p := ObvProc.New(s.path); p.AddArg("trace=true");
		arg := ObvStr.NewBuilder(); arg.Add("trace_file_name="); arg.AddStr(base); arg.Add(".log"); p.AddArg(arg.Done()^);
		p.AddArg("smt.qi.profile=true"); p.AddArg("-st"); p.AddArg(smt2^);
		p.SetStderrFile(BCat(base, ObvStr.New(".qi"))^);
		IF ~p.Start() THEN RETURN END;
		ms := SHORT(Fallback(MAX(s.timeoutMs, 1000))) + 10000;
		out := ObvBuf.New(); r := p.Communicate("", 0, ms, out);
		IF r # ObvProc.ok THEN p.Kill END;
		WriteText(BCat(base, ObvStr.New(".out"))^, ObvStr.Decode(out, FALSE))
	END QiTrace;

	PROCEDURE (s: Solver) RunText* (script: Str; OUT text: Str): INTEGER, NEW;
	(* SolverBackend._run в сеансе: (reset), скрипт; сбой или срок — "unknown" *)
		VAR q: Builder; out: ObvBuf.Buffer; t0, w0, budget: LONGINT; st: INTEGER; all: Str; ok: BOOLEAN;
	BEGIN
		IF dryRun THEN text := ObvStr.New("unknown"); RETURN unknown END;
		INC(queries); w0 := zwork;
		IF trackWork & (ObvStr.Len(script^) > maxQueryChars) THEN
			(* ADR 0012 п. 54: разбор такого запроса z3 :rlimit не ограничивает (WinFiles64: 7 МБ — 30 с и больше) —
				при детерминированных бюджетах он не посылается: unknown *)
			INC(bigQueries); text := ObvStr.New("unknown"); RETURN unknown
		END;
		script := Qids(script); s.QiTrace(script);
		q := ObvStr.NewBuilder(); q.Add("(reset)"); q.Char(0AX);
		IF liftInt2bv & (rlimitPerMs > 0) & (s.timeoutMs > 0) THEN	(* только --dialect cp *)
			budget := MIN(LONG(s.timeoutMs) * rlimitPerMs * allocPerRlimit, allocCap - 100000000);
			IF (s.p # NIL) & (s.allocs + budget > allocCap) THEN s.Close END;	(* счётчик выделений — с нуля в новом процессе *)
			IF s.p = NIL THEN s.allocs := 0 END;
			q.Add("(set-option :memory_max_alloc_count "); q.Int(s.allocs + budget); q.Char(")"); q.Char(0AX)
		END;
		q.AddStr(script);
		out := ObvBuf.New(); t0 := Services.Ticks(); all := q.Done();
		ok := s.Exchange(all, out);
		IF ~ok & liftInt2bv & (rlimitPerMs > 0) & (out.Find("Maximal allocation counts", 0) >= 0) THEN
			INC(allocStops); s.timedOut := FALSE	(* предел выделений: unknown, полный срок в мере работы *)
		ELSIF ~ok & ~s.timedOut THEN
			(* сбой z3 (процесс кончился раньше ответа) — один повтор в новом процессе: падение z3 не должно
				менять итог (ADR 0012 п. 55: расхождение VSim на один запрос) *)
			INC(crashes); out := ObvBuf.New(); ok := s.Exchange(all, out)
		END;
		IF ~ok THEN
			text := ObvStr.New("unknown");
			IF s.timedOut THEN INC(wallCaps); INC(capKinds[capZ3]); DumpHang(script) END;	(* сбой z3 (конец вывода) — не часы *)
			IF trackWork & s.timedOut & (rlimitPerMs > 0) THEN INC(zwork, Fallback(s.timeoutMs) * rlimitPerMs)
			ELSIF trackWork THEN INC(zwork, LONG(s.timeoutMs) * MAX(rlimitPerMs, 1))
			END;
			RETURN unknown
		END;
		text := ObvStr.Decode(out, FALSE); st := StatusOf(text);
		IF liftInt2bv & (rlimitPerMs > 0) & (s.timeoutMs > 0) THEN s.ReadAllocs END;
		IF trackWork THEN
			(* unknown — всегда полный бюджет запроса: при срабатывании :timeout потраченный rlimit зависит от часов *)
			IF (st = unknown) & (rlimitPerMs > 0) & (s.timeoutMs > 0) THEN INC(zwork, LONG(s.timeoutMs) * rlimitPerMs)
			ELSE s.AddRlimit
			END
		END;
		(* rlimit: unknown не раньше 90% страховочного :timeout — сработали часы, а не счётчик ресурсов *)
		IF (st = unknown) & (rlimitPerMs > 0) & (s.timeoutMs > 0)
			& (Services.Ticks() - t0 >= Fallback(s.timeoutMs) * 9 DIV 10) THEN
			INC(wallCaps); INC(capKinds[capZ3]); DumpHang(script);
			(* зависание z3 вне :rlimit: работа — весь страховочный срок, чтобы бюджеты процедуры и модуля
				остановили следующие такие запросы (VLog, VMembers: десятки зависаний по 120 с) *)
			IF trackWork THEN INC(zwork, (Fallback(s.timeoutMs) - s.timeoutMs) * rlimitPerMs) END
		END;
		DumpQuery(script, text, w0);
		RETURN st
	END RunText;

	PROCEDURE (s: Solver) QuickValid* (b: SmtBuilder; assumptions: A.Names; goal: Str; timeoutMs: INTEGER): BOOLEAN, NEW;
	(** quick_valid: unsat отрицания цели за timeoutMs, без модели и запасных путей *)
		VAR text: Str; saved, st: INTEGER;
	BEGIN
		saved := s.timeoutMs; s.timeoutMs := timeoutMs;
		liftOff := TRUE; st := s.RunText(b.Query(assumptions, goal, timeoutMs), text); liftOff := FALSE;
		s.timeoutMs := saved;
		RETURN st = proved
	END QuickValid;

	PROCEDURE (s: Solver) Run (script: Str): INTEGER, NEW;
		VAR text: Str;
	BEGIN
		RETURN s.RunText(script, text)
	END Run;

	PROCEDURE (s: Solver) More (cmds: Str; OUT text: Str): BOOLEAN, NEW;
	(* Z3Session.more: без (reset) *)
		VAR out: ObvBuf.Buffer;
	BEGIN
		text := NIL;
		IF s.p = NIL THEN RETURN FALSE END;
		out := ObvBuf.New();
		IF ~s.Exchange(cmds, out) THEN RETURN FALSE END;
		text := ObvStr.Decode(out, FALSE);
		RETURN TRUE
	END More;

	PROCEDURE (s: Solver) Limit (ms: INTEGER), NEW;
	(* _limited: min(текущий, ms), без таймаута — ms *)
	BEGIN
		IF (s.timeoutMs = 0) OR (s.timeoutMs > ms) THEN s.timeoutMs := ms END
	END Limit;

	PROCEDURE Cat (a, b: Str): Str;
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.AddStr(a); s.AddStr(b);
		RETURN s.Done()
	END Cat;

	PROCEDURE MinT (t, cap: INTEGER): INTEGER;
	(* min(t, cap) if t else cap *)
	BEGIN
		IF (t > 0) & (t < cap) THEN RETURN t END;
		RETURN cap
	END MinT;

	PROCEDURE ReasonUnknown (t: Str): Str;
	(* re.search(r":reason-unknown\s+\"?([^\s)\"]+)\"?", t), иначе первая строка или "unknown" *)
		VAR i, j, k: INTEGER; pat: ARRAY 20 OF CHAR;
	BEGIN
		pat := ":reason-unknown"; i := 0;
		WHILE t[i] # 0X DO
			k := 0; WHILE (pat[k] # 0X) & (t[i + k] = pat[k]) DO INC(k) END;
			IF pat[k] = 0X THEN
				j := i + k;
				IF ObvStr.IsSpace(t[j]) THEN
					WHILE ObvStr.IsSpace(t[j]) DO INC(j) END;
					IF t[j] = '"' THEN INC(j) END;
					k := j; WHILE (t[k] # 0X) & ~ObvStr.IsSpace(t[k]) & (t[k] # ")") & (t[k] # '"') DO INC(k) END;
					IF k > j THEN RETURN ObvStr.Sub(t^, j, k - j) END
				END
			END;
			INC(i)
		END;
		i := 0; WHILE ObvStr.IsSpace(t[i]) DO INC(i) END;
		j := i; WHILE (t[j] # 0X) & (t[j] # 0AX) & (t[j] # 0DX) DO INC(j) END;
		IF j > i THEN RETURN ObvStr.Sub(t^, i, j - i) END;
		RETURN ObvStr.New("unknown")
	END ReasonUnknown;

	PROCEDURE (s: Solver) UnfoldCex (b: SmtBuilder; assumptions: A.Names; goal: Str): BOOLEAN, NEW;
	(* TASK.md 13.8: после unknown — кандидат из запроса с развёрткой глубины unfoldDepth (UnfoldedQuery), затем
		перепроверка точным запросом с закреплёнными по кандидату константами (PinnedFullQuery). TRUE (FAIL) —
		только если перепроверка sat. Оба запроса — без предположений-лемм (IsLemmaFact): лемма — утверждение о
		функциях спецификаций, а не о программе, и без неё оставшиеся предположения — те же факты программы
		(пути, инварианты, предусловия). Модель перепроверки удовлетворяет им и отрицанию цели при настоящих
		define-fun-rec, то есть это настоящее состояние, нарушающее обязательство; верная лемма в нём выполнена
		сама. Иначе ничего не меняется (вердикт остаётся unknown, s.reason — прежний). *)
		VAR script, text, pinned, get: Str; st, try, bound: INTEGER; nb: Builder; asm: A.Names; found: BOOLEAN;
	BEGIN
		asm := NoLemmas(assumptions);
		get := GetValueCmd(b.UsedNames(AllText(Combined(asm), goal)^));
		try := 0; found := FALSE;
		WHILE ~found & (try < 2) DO	(* кандидат с малыми целыми (2^17), затем без ограничения *)
			IF try = 0 THEN bound := 131072 ELSE bound := 0 END;
			script := b.UnfoldedQuery(asm, goal, unfoldDepth, bound, MinT(s.timeoutMs, 2000));
			IF script = NIL THEN RETURN FALSE END;
			st := s.RunText(Cat(script, get), text);
			IF CleanSat(text) THEN
				pinned := b.PinnedFullQuery(asm, goal, text, MinT(s.timeoutMs, 5000));
				IF pinned # NIL THEN st := s.RunText(Cat(pinned, get), text); found := CleanSat(text) END
			END;
			INC(try)
		END;
		IF ~found THEN RETURN FALSE END;
		s.output := text;
		nb := ObvStr.NewBuilder(); nb.Add("bounded unfolding of recursive specification functions (depth "); nb.Int(unfoldDepth);
		nb.Add("), confirmed by the exact query"); s.reason := nb.Done();
		RETURN TRUE
	END UnfoldCex;

	PROCEDURE (s: Solver) CheckPlain (b: SmtBuilder; assumptions: A.Names; goal: Str): INTEGER, NEW;
	(* SolverBackend._check_plain: развёртка помощников, полный запрос, модель при sat,
		поиск контрпримера Reach глубины 6 при unknown *)
		VAR unfold, base, text, more, script: Str; st: INTEGER; live: BOOLEAN;
	BEGIN
		s.output := NIL;
		IF bvWidth = 0 THEN
			unfold := b.UnfoldOnceQuery(assumptions, goal, MinT(s.timeoutMs, 2000));
			IF (unfold # NIL) & (s.RunText(unfold, text) = proved) THEN s.output := text; RETURN proved END
		END;
		bvError := NIL;
		IF liftInt2bv & (bvWidth = 0) THEN
			(* --dialect cp: сначала запрос как есть с коротким сроком (int2bv в простых запросах z3 упрощает
				быстро), при unknown — с вынесенным int2bv (LiftInt2bv), затем снова как есть с полным сроком *)
			liftOff := TRUE; base := b.Query(assumptions, goal, MinT(s.timeoutMs, 2000)); liftOff := FALSE;
			st := s.RunText(base, text);
			IF st = unknown THEN base := b.Query(assumptions, goal, s.timeoutMs); st := s.RunText(base, text) END;
			IF (st = unknown) & (s.timeoutMs > 2000) THEN
				liftOff := TRUE; base := b.Query(assumptions, goal, s.timeoutMs); liftOff := FALSE;
				st := s.RunText(base, text)
			END
		ELSE
			base := b.Query(assumptions, goal, s.timeoutMs);
			IF bvError # NIL THEN
				(* Python: ValueError/TypeError перевода --bitvec обрывает проверку; здесь — UNKNOWN с причиной *)
				s.reason := BCat(ObvStr.New("bitvec translation failed: "), bvError); bvError := NIL; s.output := ObvStr.New("");
				RETURN unknown
			END;
			st := s.RunText(base, text)
		END;
		live := s.p # NIL;
		IF st = proved THEN s.output := text; RETURN proved END;
		IF (st = failed) & live & s.More(ObvStr.New("(get-model)"), more) THEN s.output := Cat(text, more); RETURN failed END;
		IF (st = unknown) & (bvWidth = 0) & UsesReach(base^) THEN
			script := b.BoundedReachQuery(assumptions, goal, 6, MinT(s.timeoutMs, 2000));
			IF script # NIL THEN
				st := s.RunText(Cat(script, ObvStr.New("(get-model)" + 0AX)), text);
				IF CleanSat(text) THEN s.output := text; s.reason := ObvStr.New("bounded reachability (depth 6)"); RETURN failed END;
				script := NilHeap(script);
				IF script # NIL THEN
					st := s.RunText(Cat(script, ObvStr.New("(get-model)" + 0AX)), text);
					IF CleanSat(text) THEN s.output := text; s.reason := ObvStr.New("bounded reachability, NIL heap on entry"); RETURN failed END
				END
			END;
			s.output := text; RETURN unknown
		END;
		IF st = failed THEN
			st := s.RunText(Cat(base, ObvStr.New("(get-model)" + 0AX)), text); s.output := text; RETURN failed
		END;
		IF (st = unknown) & live & s.More(ObvStr.New("(get-info :reason-unknown)"), more) THEN
			(* _unknown_result: причина из :reason-unknown *)
			s.reason := ReasonUnknown(Cat(text, more))
		END;
		IF (st = unknown) & (unfoldDepth > 0) & s.UnfoldCex(b, assumptions, goal) THEN RETURN failed END;
		s.output := text;
		RETURN unknown
	END CheckPlain;

	PROCEDURE HasObjinv (a: Str): BOOLEAN;
	BEGIN
		RETURN Contains(a^, ":qid objinv")
	END HasObjinv;

	PROCEDURE (s: Solver) Check* (b: SmtBuilder; assumptions: A.Names; goal: Str): INTEGER, NEW;
	(** SolverBackend.check: при предположениях с :qid objinv — лёгкий запрос без них, наземные
		экземпляры (unsat — proved), закреплённая модель и конечная вселенная (sat — failed),
		затем полный запрос с коротким сроком; иначе _check_plain. *)
		VAR light: A.Names; i, first, saved, st, t: INTEGER; heavy: BOOLEAN; firstOut, inst, text, pinned, strong, full: Str;
	BEGIN
		s.reason := NIL;
		heavy := FALSE; light := A.NewNames();
		FOR i := 0 TO assumptions.len - 1 DO
			IF HasObjinv(assumptions.Get(i)) THEN heavy := TRUE ELSE light.Add(assumptions.Get(i)) END
		END;
		IF heavy & (bvWidth = 0) THEN
			saved := s.timeoutMs; s.Limit(10000);
			first := s.CheckPlain(b, light, goal); firstOut := s.output;
			s.timeoutMs := saved;
			IF first = proved THEN RETURN proved END;
			t := s.timeoutMs; IF t = 0 THEN t := 5000 END; IF t > 5000 THEN t := 5000 END;
			inst := InstantiatedObjinv(b.Query(assumptions, goal, t), 400);
			IF inst # NIL THEN
				st := s.RunText(inst, text);
				IF st = proved THEN s.output := text; RETURN proved END
			END;
			IF (first = failed) & (firstOut # NIL) & (firstOut^ # "") THEN
				pinned := b.PinnedQuery(assumptions, goal, firstOut, MinT(s.timeoutMs, 3000));
				st := s.RunText(pinned, text);
				IF CleanSat(text) THEN s.output := firstOut; RETURN failed END;
				(* TASK.md открытая задача 21: конечная вселенная — усиление закреплённого запроса; он unsat — она тоже *)
				IF st = proved THEN strong := NIL ELSE strong := FiniteUniverse(pinned) END;
				IF strong # NIL THEN
					st := s.RunText(strong, text);
					IF CleanSat(text) THEN s.output := firstOut; RETURN failed END
				END
			END;
			IF first = failed THEN
				full := b.Query(assumptions, goal, MinT(s.timeoutMs, 3000));
				strong := FiniteUniverse(full);
				IF strong # NIL THEN
					st := s.RunText(Cat(strong, ObvStr.New("(get-model)" + 0AX)), text);
					IF CleanSat(text) THEN s.output := text; s.reason := ObvStr.New("finite-universe model"); RETURN failed END
				END
			END;
			IF inst # NIL THEN
				saved := s.timeoutMs; s.Limit(3000);
				st := s.CheckPlain(b, assumptions, goal);
				s.timeoutMs := saved;
				RETURN st
			END
		END;
		RETURN s.CheckPlain(b, assumptions, goal)
	END Check;

END ObvSmt.
