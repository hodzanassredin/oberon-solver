MODULE ObvSmt;
(** Построитель SMT-LIB (smt.py, M4): термы — строки, объявления констант
	с санитизацией имён (SMTBuilder.declare), выбор используемых имён по
	словам текста (used_names) и сборка запроса build_query (без
	reach-преамбулы, define-fun-rec и --bitvec — их нет в подмножестве M4).
	Решатель — постоянный сеанс z3 -in через ObvProc, как Z3Session:
	(reset), скрипт, (echo маркер); по сроку процесс убивается, ответ unknown. *)

	IMPORT ObvStr, ObvMap, ObvBuf, ObvProc, A := ObvAst;

	CONST
		proved* = 0; failed* = 1; unknown* = 2;
		sentinel = "@@oberon-verifier-end@@";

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
			counter: INTEGER
		END;

		Solver* = POINTER TO RECORD
			path: ARRAY 1024 OF CHAR;
			p: ObvProc.Process;
			timeoutMs*: INTEGER
		END;

	(* --- термы ---------------------------------------------------------- *)

	PROCEDURE Int* (x: LONGINT): Str;
	(** smt_int *)
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		IF x >= 0 THEN b.Int(x) ELSE b.Add("(- "); b.Int(-x); b.Char(")") END;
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
		RETURN name
	END Declare;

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

	PROCEDURE Header (s: Builder; used: A.Names; b: SmtBuilder; timeoutMs: INTEGER);
		VAR i: INTEGER; v: ANYPTR;
	BEGIN
		s.Add("(set-logic ALL)"); s.Char(0AX); s.Add("(set-option :produce-models true)"); s.Char(0AX);
		IF timeoutMs > 0 THEN s.Add("(set-option :timeout "); s.Int(timeoutMs); s.Char(")"); s.Char(0AX) END;
		FOR i := 0 TO used.len - 1 DO
			v := b.decls.Get(used.Get(i)^);
			s.Add("(declare-const "); s.AddStr(used.Get(i)); s.Char(" "); s.AddStr(v(Box).s); s.Char(")"); s.Char(0AX)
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

	PROCEDURE (b: SmtBuilder) Query* (assumptions: A.Names; goal: Str; timeoutMs: INTEGER): Str, NEW;
	(** build_query(assumptions, goal, timeout) *)
		VAR comb: A.Names; i, j: INTEGER; s: Builder; all: Str; funs: A.List; f: FunDef; reach: BOOLEAN;
	BEGIN
		comb := Combined(assumptions); all := AllText(comb, goal);
		reach := UsesReach(all^);
		IF reach & (b.reachFacts.len > 0) THEN
			FOR i := 0 TO b.reachFacts.len - 1 DO comb.Add(b.reachFacts.Get(i)) END;
			all := AllText(comb, goal)
		END;
		s := ObvStr.NewBuilder(); Header(s, b.UsedNames(all^), b, timeoutMs);
		IF reach THEN ReachPreamble(s) END;
		funs := b.UsedFunctions(all^);
		FOR i := 0 TO funs.len - 1 DO
			f := funs.Get(i)(FunDef);
			s.Add("(define-fun-rec "); s.AddStr(f.name); s.Add(" (");
			FOR j := 0 TO f.fnames.len - 1 DO
				IF j > 0 THEN s.Char(" ") END;
				s.Char("("); s.AddStr(f.fnames.Get(j)); s.Char(" "); s.AddStr(f.fsorts.Get(j)); s.Char(")")
			END;
			s.Add(") "); s.AddStr(f.ret); s.Char(" "); s.AddStr(f.body); s.Char(")"); s.Char(0AX)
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
		s := ObvStr.NewBuilder(); Header(s, b.UsedNames(all^), b, timeoutMs);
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

	(* --- решатель ------------------------------------------------------- *)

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
		VAR b: Builder; r: INTEGER;
	BEGIN
		IF s.p = NIL THEN
			s.p := ObvProc.New(s.path); s.p.AddArg("-in");
			IF ~s.p.Start() THEN s.p := NIL; RETURN FALSE END
		END;
		b := ObvStr.NewBuilder(); b.AddStr(cmds); b.Char(0AX); b.Add('(echo "' + sentinel + '")'); b.Char(0AX);
		IF ~s.p.SendString(b.Done()^) THEN s.Close; RETURN FALSE END;
		r := s.p.ReadUntil(sentinel + 0AX, s.timeoutMs + 5000, out);
		IF r # ObvProc.ok THEN s.Close; RETURN FALSE END;
		RETURN TRUE
	END Exchange;

	PROCEDURE (s: Solver) Run (script: Str): INTEGER, NEW;
	(* первая строка ответа: unsat — proved, sat — failed, иначе unknown *)
		VAR q: Builder; out: ObvBuf.Buffer; first: ARRAY 64 OF CHAR; i: INTEGER;
	BEGIN
		q := ObvStr.NewBuilder(); q.Add("(reset)"); q.Char(0AX); q.AddStr(script);
		out := ObvBuf.New();
		IF ~s.Exchange(q.Done(), out) THEN RETURN unknown END;
		i := 0;
		WHILE (i < out.len) & (i < LEN(first) - 1) & (out.data[i] # 0AX) & (out.data[i] # 0DX) DO
			first[i] := out.data[i]; INC(i)
		END;
		first[i] := 0X;
		IF first = "unsat" THEN RETURN proved
		ELSIF first = "sat" THEN RETURN failed
		ELSE RETURN unknown
		END
	END Run;

	PROCEDURE (s: Solver) Check* (b: SmtBuilder; assumptions: A.Names; goal: Str): INTEGER, NEW;
	(** SolverBackend.check -> _check_plain без моделей и причин: запрос с одной развёрткой
		помощников (unsat — proved), затем полный запрос (unsat — proved, sat — failed,
		иначе unknown). Ступени объектных инвариантов и Reach — с кучей (этап 3). *)
		VAR unfold: Str; t: INTEGER;
	BEGIN
		t := 2000; IF (s.timeoutMs > 0) & (s.timeoutMs < t) THEN t := s.timeoutMs END;
		unfold := b.UnfoldOnceQuery(assumptions, goal, t);
		IF (unfold # NIL) & (s.Run(unfold) = proved) THEN RETURN proved END;
		RETURN s.Run(b.Query(assumptions, goal, s.timeoutMs))
	END Check;

END ObvSmt.
