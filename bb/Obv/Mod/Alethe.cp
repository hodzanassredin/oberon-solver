MODULE ObvAlethe;
(** Проверка доказательств cvc5 в формате Alethe на CP вместо carcara (TASK.md 14.2) — доверенная
	база (TCB.md, «проверка Alethe на CP»).

	Вход — запрос SMT-LIB (как его получил cvc5) и текст доказательства (assume/step/anchor).
	Термы интернируются (одинаковый текст — один объект), поэтому сравнение термов — сравнение
	указателей. Проверяется:
	- каждое assume верхнего уровня — утверждение запроса (assert) или уравнение define-fun-rec
	  в виде (forall (параметры) (= (f параметры) тело)), как его печатает cvc5;
	- последний шаг верхнего уровня — пустая дизъюнкция (cl);
	- каждый шаг: заключение следует из посылок по своему правилу. Проверщики:
	  * пропозициональный (DPLL над атомами после кодирования Цейтина связок not/and/or/=>/xor,
	    = и ite над Bool): посылки ⊨ заключение. Правила резолюции, булевы тавтологии и
	    упрощения (and/or/not/implies/equiv_*, ite_*, contraction, reordering, *_simplify),
	    hole ACI_NORM, булевы правила RARE;
	  * линейная арифметика: отрицание заключения вместе с посылками опровергается сертификатом
	    Фаркаша, найденным ObvFarkasFind и проверенным ObvFarkas.Check (TCB 14.1): la_generic,
	    la_disequality, la_tautology, la_mult_pos/neg, comp_simplify, poly_simp(_rel),
	    арифметические правила RARE;
	  * вычисление замкнутых термов (evaluate) точной рациональной арифметикой;
	  * равенства: refl, symm, not_symm, trans, cong, eq_reflexive, eq_symmetric,
	    eq_transitive, eq_congruent(_pred);
	  * кванторы: forall_inst (подстановка без захвата, сорта аргументов), qnt_join,
	    bind (только тождественные подстановки, тело подвывода не ссылается наружу);
	  * subproof: снятые допущения — ровно допущения подвывода, заключение —
	    их отрицания и последняя дизъюнкция подвывода;
	  * шаблоны RARE: array-read-over-write, ite-true-cond, ite-false-cond, eq-refl.
	Шаг неизвестного правила, hole/trust (кроме ACI_NORM, проверяемого как тавтология), или шаг,
	который проверщик не смог закрыть в своих пределах, — «дыра»: доказательство holey, не checked.
	Шаг, опровергнутый полным проверщиком (структурные правила, пропозициональные правила),
	— rejected. *)

	IMPORT ObvStr, ObvMap, A := ObvAst, X := ObvSexp, B := ObvBig, F := ObvFarkas, FF := ObvFarkasFind;

	CONST
		ok* = 0; hole* = 1; bad* = 2;	(** исход шага *)
		checked* = 0; holey* = 1; rejected* = 2; unparsed* = 3;	(** исход доказательства *)
		propLimit = 3000000;

	TYPE
		Str = ObvStr.Str;
		Term* = POINTER TO RECORD
			id-: INTEGER;
			atom-: Str;	(** # NIL — атом *)
			n-: INTEGER;	(** число детей у списка *)
			k: Terms;
			x: X.Node;	(* кэш для ObvFarkas *)
			pv, pvGen: INTEGER;	(* переменная DPLL *)
			srt: Term; srtDone: BOOLEAN
		END;
		Terms = POINTER TO ARRAY OF Term;
		Ints = POINTER TO ARRAY OF INTEGER;
		IntArrs = POINTER TO ARRAY OF Ints;
		Box = POINTER TO RECORD a: Ints END;
		Mono = POINTER TO RECORD f: Ints; n: INTEGER; c: F.Rat; key: Str END;
		Monos = POINTER TO ARRAY OF Mono;
		Poly = POINTER TO RECORD n: INTEGER; m: Monos END;

		Clause = POINTER TO RECORD n: INTEGER; l: Terms END;

		Scope = POINTER TO RECORD
			anchor: Str;	(* имя шага, закрывающего подвывод *)
			bind: BOOLEAN;	(* у якоря есть :args — подвывод под связанными переменными *)
			identity: BOOLEAN;	(* все подстановки (:= (x S) x) *)
			vars: A.List;	(* of Term — (x S) *)
			snames: A.Names; svals: Terms;	(* подстановка контекста (:= (x S) t), t # x — сколемизация *)
			steps: ObvMap.Map;	(* имя -> Clause *)
			assumes: A.Names;	(* — имена локальных допущений по порядку *)
			asmTerms: A.List;	(* of Term *)
			last: Clause;
			up: Scope
		END;

		Ctx = POINTER TO RECORD
			tab: ObvMap.Map; nid: INTEGER;
			sorts, ambig, funs, accepted: ObvMap.Map;
			decls, extra: ObvStr.Builder; declsStr, base: Str; declared: ObvMap.Map;
			tTrue, tFalse, tBool, tInt, tReal, tEq, tNot, tOr, tForall, tSelect, tStore, tIte: Term;
			(* DPLL *)
			gen, nv: INTEGER; cls: A.List; full: BOOLEAN;
			val, trail: Ints; tlen, work: INTEGER; abort: BOOLEAN; cl: IntArrs; ncl: INTEGER;
			top: Scope;
			why-: Str
		END;

		Stat = POINTER TO RECORD tot, ok, hole, bad: INTEGER END;

	VAR
		stats: ObvMap.Map;	(* правило -> Stat, накапливается между доказательствами *)
		gen0: INTEGER;
		detail-: Str;	(** пояснение последней проверки *)
		steps-: INTEGER;	(** число шагов последнего доказательства *)

	(* ---- термы ---- *)

	PROCEDURE (t: Term) Kid* (i: INTEGER): Term, NEW;
	BEGIN
		RETURN t.k[i]
	END Kid;

	PROCEDURE (t: Term) Is (IN s: ARRAY OF CHAR): BOOLEAN, NEW;
	BEGIN
		RETURN (t.atom # NIL) & (t.atom^ = s)
	END Is;

	PROCEDURE (t: Term) Head (IN s: ARRAY OF CHAR): BOOLEAN, NEW;
	BEGIN
		RETURN (t.atom = NIL) & (t.n > 0) & t.k[0].Is(s)
	END Head;

	PROCEDURE (c: Ctx) Atom (IN s: ARRAY OF CHAR): Term, NEW;
		VAR key: Str; t: Term; p: ANYPTR;
	BEGIN
		key := ObvStr.New("'" + s);
		p := c.tab.Get(key^);
		IF p # NIL THEN RETURN p(Term) END;
		NEW(t); t.id := c.nid; INC(c.nid); t.atom := ObvStr.New(s); t.n := 0; t.k := NIL;
		c.tab.Put(key^, t);
		RETURN t
	END Atom;

	PROCEDURE (c: Ctx) RegVar (IN name: ARRAY OF CHAR; srt: Term), NEW;
		VAR p: ANYPTR;
	BEGIN
		p := c.sorts.Get(name);
		IF p = NIL THEN c.sorts.Put(name, srt)
		ELSIF p(Term) # srt THEN c.ambig.PutInt(name, 1)
		END
	END RegVar;

	PROCEDURE (c: Ctx) Binders (b: Term), NEW;
	(* связанные переменные ((x S) ...) — в таблицу сортов *)
		VAR i: INTEGER; v: Term;
	BEGIN
		IF b.atom # NIL THEN RETURN END;
		FOR i := 0 TO b.n - 1 DO
			v := b.k[i];
			IF (v.atom = NIL) & (v.n = 2) & (v.k[0].atom # NIL) THEN c.RegVar(v.k[0].atom^, v.k[1]) END
		END
	END Binders;

	PROCEDURE (c: Ctx) Mk (VAR k: ARRAY OF Term; n: INTEGER): Term, NEW;
		VAR b: ObvStr.Builder; key: Str; p: ANYPTR; t: Term; i: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); b.Char("(");
		FOR i := 0 TO n - 1 DO b.Int(k[i].id); b.Char(" ") END;
		key := b.Done();
		p := c.tab.Get(key^);
		IF p # NIL THEN RETURN p(Term) END;
		NEW(t); t.id := c.nid; INC(c.nid); t.atom := NIL; t.n := n; NEW(t.k, n + 1);
		FOR i := 0 TO n - 1 DO t.k[i] := k[i] END;
		c.tab.Put(key^, t);
		IF (n >= 3) & (t.k[0].Is("forall") OR t.k[0].Is("exists") OR t.k[0].Is("choice") OR t.k[0].Is("lambda")) THEN
			c.Binders(t.k[1])
		END;
		RETURN t
	END Mk;

	PROCEDURE (c: Ctx) L2 (a, b: Term): Term, NEW;
		VAR k: ARRAY 2 OF Term;
	BEGIN
		k[0] := a; k[1] := b; RETURN c.Mk(k, 2)
	END L2;

	PROCEDURE (c: Ctx) L3 (a, b, d: Term): Term, NEW;
		VAR k: ARRAY 3 OF Term;
	BEGIN
		k[0] := a; k[1] := b; k[2] := d; RETURN c.Mk(k, 3)
	END L3;

	PROCEDURE (c: Ctx) L4 (a, b, d, e: Term): Term, NEW;
		VAR k: ARRAY 4 OF Term;
	BEGIN
		k[0] := a; k[1] := b; k[2] := d; k[3] := e; RETURN c.Mk(k, 4)
	END L4;

	PROCEDURE (c: Ctx) Parse (IN s: ARRAY OF CHAR): A.List, NEW;
	(* S-выражения SMT-LIB/Alethe: ; комментарии, |символ|, "строка" — атомы *)
		VAR stack: A.List; cur: A.List; i, j, m: INTEGER; q: CHAR; k: Terms; t: Term; tmp: Str;
	BEGIN
		stack := A.NewList(); stack.Add(A.NewList()); i := 0;
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			IF s[i] = "(" THEN stack.Add(A.NewList()); INC(i)
			ELSIF s[i] = ")" THEN
				IF stack.len > 1 THEN
					cur := stack.Pop()(A.List);
					NEW(k, cur.len + 1); FOR m := 0 TO cur.len - 1 DO k[m] := cur.Get(m)(Term) END;
					t := c.Mk(k^, cur.len);
					stack.Get(stack.len - 1)(A.List).Add(t)
				END;
				INC(i)
			ELSIF s[i] = ";" THEN WHILE (s[i] # 0X) & (s[i] # 0AX) DO INC(i) END
			ELSIF ObvStr.IsSpace(s[i]) THEN INC(i)
			ELSE
				j := i;
				IF (s[j] = "|") OR (s[j] = '"') THEN q := s[j]; INC(j); WHILE (s[j] # 0X) & (s[j] # q) DO INC(j) END; IF s[j] # 0X THEN INC(j) END
				ELSE WHILE (s[j] # 0X) & (s[j] # "(") & (s[j] # ")") & (s[j] # ";") & ~ObvStr.IsSpace(s[j]) DO INC(j) END
				END;
				tmp := ObvStr.Sub(s, i, j - i);
				stack.Get(stack.len - 1)(A.List).Add(c.Atom(tmp^));
				i := j
			END
		END;
		RETURN stack.Get(0)(A.List)
	END Parse;

	PROCEDURE NewCtx (): Ctx;
		VAR c: Ctx;
	BEGIN
		NEW(c); c.tab := ObvMap.New(); c.nid := 1;
		c.sorts := ObvMap.New(); c.ambig := ObvMap.New(); c.funs := ObvMap.New(); c.accepted := ObvMap.New();
		c.decls := ObvStr.NewBuilder(); c.extra := ObvStr.NewBuilder(); c.base := NIL; c.declared := ObvMap.New(); c.declsStr := NIL;
		c.tTrue := c.Atom("true"); c.tFalse := c.Atom("false"); c.tBool := c.Atom("Bool");
		c.tInt := c.Atom("Int"); c.tReal := c.Atom("Real"); c.tEq := c.Atom("="); c.tNot := c.Atom("not");
		c.tOr := c.Atom("or"); c.tForall := c.Atom("forall"); c.tSelect := c.Atom("select"); c.tStore := c.Atom("store");
		c.tIte := c.Atom("ite");
		c.gen := gen0; c.cls := A.NewList(); c.why := NIL;
		RETURN c
	END NewCtx;

	PROCEDURE Key (t: Term): Str;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Int(t.id); RETURN b.Done()
	END Key;

	(* ---- сорта ---- *)

	PROCEDURE IsNumeral (IN s: ARRAY OF CHAR; OUT real: BOOLEAN): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; real := FALSE;
		IF (s[0] = "-") & (s[1] >= "0") & (s[1] <= "9") THEN i := 1 END;
		IF (s[i] < "0") OR (s[i] > "9") THEN RETURN FALSE END;
		WHILE s[i] # 0X DO
			IF (s[i] = ".") OR (s[i] = "/") THEN real := TRUE
			ELSIF (s[i] < "0") OR (s[i] > "9") THEN RETURN FALSE
			END;
			INC(i)
		END;
		RETURN TRUE
	END IsNumeral;

	PROCEDURE (c: Ctx) SortOf (t: Term): Term, NEW;
		VAR s, r: Term; real: BOOLEAN; h: Str; i: INTEGER; p: ANYPTR;
	BEGIN
		IF t.srtDone THEN RETURN t.srt END;
		s := NIL;
		IF t.atom # NIL THEN
			IF (t = c.tTrue) OR (t = c.tFalse) THEN s := c.tBool
			ELSIF IsNumeral(t.atom^, real) THEN IF real THEN s := c.tReal ELSE s := c.tInt END
			ELSIF ~c.ambig.Has(t.atom^) THEN p := c.sorts.Get(t.atom^); IF p # NIL THEN s := p(Term) END
			END
		ELSIF (t.n > 0) & (t.k[0].atom # NIL) THEN
			h := t.k[0].atom;
			IF (h^ = "not") OR (h^ = "and") OR (h^ = "or") OR (h^ = "=>") OR (h^ = "xor") OR (h^ = "=") OR (h^ = "distinct")
				OR (h^ = "<") OR (h^ = "<=") OR (h^ = ">") OR (h^ = ">=") OR (h^ = "forall") OR (h^ = "exists") OR (h^ = "is_int") THEN
				s := c.tBool
			ELSIF (h^ = "ite") & (t.n = 4) THEN s := c.SortOf(t.k[2]); IF s = NIL THEN s := c.SortOf(t.k[3]) END
			ELSIF ((h^ = "+") OR (h^ = "-") OR (h^ = "*")) & (t.n >= 2) THEN
				s := c.tInt;
				FOR i := 1 TO t.n - 1 DO
					r := c.SortOf(t.k[i]);
					IF r = NIL THEN s := NIL; i := t.n ELSIF r = c.tReal THEN s := c.tReal ELSIF r # c.tInt THEN s := NIL; i := t.n END
				END
			ELSIF (h^ = "/") OR (h^ = "to_real") THEN s := c.tReal
			ELSIF (h^ = "div") OR (h^ = "mod") OR (h^ = "abs") OR (h^ = "to_int") THEN s := c.tInt
			ELSIF (h^ = "select") & (t.n = 3) THEN
				r := c.SortOf(t.k[1]);
				IF (r # NIL) & r.Head("Array") & (r.n = 3) THEN s := r.k[2] END
			ELSIF (h^ = "store") & (t.n = 4) THEN s := c.SortOf(t.k[1])
			ELSIF (h^ = "choice") & (t.n = 3) & (t.k[1].atom = NIL) & (t.k[1].n = 1) & (t.k[1].k[0].n = 2) THEN s := t.k[1].k[0].k[1]
			ELSE p := c.funs.Get(h^); IF p # NIL THEN s := p(Term) END
			END
		END;
		t.srt := s; t.srtDone := TRUE;
		RETURN s
	END SortOf;

	PROCEDURE (c: Ctx) IsBool (t: Term): BOOLEAN, NEW;
	BEGIN
		RETURN c.SortOf(t) = c.tBool
	END IsBool;

	(* ---- запрос ---- *)

	PROCEDURE (c: Ctx) Declare (name: Term; args: Term; srt: Term), NEW;
	(* символ для таблицы сортов и для объявлений ObvFarkas *)
		VAR b: ObvStr.Builder; i: INTEGER;
	BEGIN
		IF name.atom = NIL THEN RETURN END;
		IF (args = NIL) OR (args.atom = NIL) & (args.n = 0) THEN c.RegVar(name.atom^, srt) ELSE c.funs.Put(name.atom^, srt) END;
		IF (srt = c.tInt) OR (srt = c.tReal) THEN
			b := c.decls; b.Add("(declare-fun "); b.AddStr(name.atom); b.Add(" (");
			IF args # NIL THEN FOR i := 0 TO args.n - 1 DO b.Add(" X") END END;
			b.Add(") "); b.AddStr(srt.atom); b.Add(")"); b.Char(0AX);
			c.declared.PutInt(name.atom^, 1)
		END
	END Declare;

	PROCEDURE (c: Ctx) Strip (t: Term): Term, NEW;
	(* без аннотаций (! φ :pattern … :qid …): cvc5 печатает допущения без них, смысл не меняется *)
		VAR k: Terms; i: INTEGER; ch: BOOLEAN;
	BEGIN
		IF t.atom # NIL THEN RETURN t END;
		IF t.Head("!") & (t.n >= 2) THEN RETURN c.Strip(t.k[1]) END;
		NEW(k, t.n + 1); ch := FALSE;
		FOR i := 0 TO t.n - 1 DO k[i] := c.Strip(t.k[i]); IF k[i] # t.k[i] THEN ch := TRUE END END;
		IF ~ch THEN RETURN t END;
		RETURN c.Mk(k^, t.n)
	END Strip;

	PROCEDURE (c: Ctx) LoadProblem (IN text: ARRAY OF CHAR), NEW;
		VAR top: A.List; i, j: INTEGER; t, ps, body, app: Term; k: Terms;
	BEGIN
		top := c.Parse(text);
		FOR i := 0 TO top.len - 1 DO
			t := top.Get(i)(Term);
			IF t.Head("assert") & (t.n = 2) THEN c.accepted.PutInt(Key(c.Strip(t.k[1]))^, 1)
			ELSIF t.Head("declare-const") & (t.n = 3) THEN c.Declare(t.k[1], NIL, t.k[2])
			ELSIF t.Head("declare-fun") & (t.n = 4) THEN c.Declare(t.k[1], t.k[2], t.k[3])
			ELSIF t.Head("define-fun-rec") & (t.n = 5) THEN
				ps := t.k[2]; body := c.Strip(t.k[4]);
				c.Declare(t.k[1], ps, t.k[3]);
				IF (ps.atom = NIL) & (ps.n > 0) THEN
					c.Binders(ps);
					NEW(k, ps.n + 2); k[0] := t.k[1];
					FOR j := 0 TO ps.n - 1 DO IF ps.k[j].n = 2 THEN k[j + 1] := ps.k[j].k[0] ELSE k[j + 1] := ps.k[j] END END;
					app := c.Mk(k^, ps.n + 1);
					c.accepted.PutInt(Key(c.L3(c.tForall, ps, c.L3(c.tEq, app, body)))^, 1)
				END
			END
		END
	END LoadProblem;

	PROCEDURE (c: Ctx) Decls (): Str, NEW;
	(* объявления для ObvFarkas: символы запроса и связанные переменные с однозначным сортом Int/Real *)
		VAR i: INTEGER; key: ObvMap.Key; v: ANYPTR; x: LONGINT; b: ObvStr.Builder;
	BEGIN
		IF (c.declsStr = NIL) & (c.base # NIL) THEN c.declsStr := ObvStr.New(c.base^ + c.extra.Done()^) END;
		IF c.declsStr = NIL THEN
			b := c.decls;
			FOR i := 0 TO c.sorts.Slots() - 1 DO
				IF c.sorts.At(i, key, v, x) & ~c.declared.Has(key^) & ~c.ambig.Has(key^)
					& ((v(Term) = c.tInt) OR (v(Term) = c.tReal)) THEN
					b.Add("(declare-const "); b.Add(key^); b.Char(" "); b.AddStr(v(Term).atom); b.Char(")"); b.Char(0AX)
				END
			END;
			c.base := b.Done(); c.declsStr := ObvStr.New(c.base^ + c.extra.Done()^)
		END;
		RETURN c.declsStr
	END Decls;

	(* ---- пропозициональная проверка ---- *)

	PROCEDURE (c: Ctx) AddCl (VAR l: ARRAY OF INTEGER; n: INTEGER), NEW;
		VAR a: Ints; i: INTEGER; bx: Box;
	BEGIN
		NEW(a, n); FOR i := 0 TO n - 1 DO a[i] := l[i] END; NEW(bx); bx.a := a; c.cls.Add(bx)
	END AddCl;

	PROCEDURE (c: Ctx) Cl1 (a: INTEGER), NEW;
		VAR l: ARRAY 1 OF INTEGER;
	BEGIN
		l[0] := a; c.AddCl(l, 1)
	END Cl1;

	PROCEDURE (c: Ctx) Cl2 (a, b: INTEGER), NEW;
		VAR l: ARRAY 2 OF INTEGER;
	BEGIN
		l[0] := a; l[1] := b; c.AddCl(l, 2)
	END Cl2;

	PROCEDURE (c: Ctx) Cl3 (a, b, d: INTEGER), NEW;
		VAR l: ARRAY 3 OF INTEGER;
	BEGIN
		l[0] := a; l[1] := b; l[2] := d; c.AddCl(l, 3)
	END Cl3;

	PROCEDURE (c: Ctx) Lit (t: Term): INTEGER, NEW;
	(* литерал DPLL для формулы t; в режиме full — кодирование Цейтина связок *)
		VAR v, i, a, b, d: INTEGER; l: Ints; h: Str;
	BEGIN
		IF t.Head("not") & (t.n = 2) THEN RETURN -c.Lit(t.k[1]) END;
		IF t.pvGen = c.gen THEN RETURN t.pv END;
		INC(c.nv); v := c.nv; t.pv := v; t.pvGen := c.gen;
		IF t = c.tTrue THEN c.Cl1(v)
		ELSIF t = c.tFalse THEN c.Cl1(-v)
		ELSIF (t.atom = NIL) & (t.n > 0) & (t.k[0].atom # NIL) THEN
			h := t.k[0].atom;
			IF (h^ = "=") & (t.n = 3) & (t.k[1] = t.k[2]) THEN c.Cl1(v)
			ELSIF c.full THEN
				IF (h^ = "and") OR (h^ = "or") THEN
					NEW(l, t.n);
					FOR i := 1 TO t.n - 1 DO
						a := c.Lit(t.k[i]);
						IF h^ = "and" THEN c.Cl2(-v, a); l[i - 1] := -a ELSE c.Cl2(v, -a); l[i - 1] := a END
					END;
					IF h^ = "and" THEN l[t.n - 1] := v ELSE l[t.n - 1] := -v END;
					c.AddCl(l, t.n)
				ELSIF (h^ = "=>") & (t.n = 3) THEN
					a := c.Lit(t.k[1]); b := c.Lit(t.k[2]);
					c.Cl3(-v, -a, b); c.Cl2(v, a); c.Cl2(v, -b)
				ELSIF ((h^ = "=") & c.IsBool(t.k[1]) OR (h^ = "xor")) & (t.n = 3) THEN
					a := c.Lit(t.k[1]); b := c.Lit(t.k[2]);
					IF h^ = "xor" THEN b := -b END;
					c.Cl3(-v, -a, b); c.Cl3(-v, a, -b); c.Cl3(v, a, b); c.Cl3(v, -a, -b)
				ELSIF (h^ = "ite") & (t.n = 4) THEN	(* литерал — всегда Bool *)
					d := c.Lit(t.k[1]); a := c.Lit(t.k[2]); b := c.Lit(t.k[3]);
					c.Cl3(-v, -d, a); c.Cl3(-v, d, b); c.Cl3(v, -d, -a); c.Cl3(v, d, -b)
				END
			END
		END;
		RETURN v
	END Lit;

	PROCEDURE (c: Ctx) Assign (l: INTEGER), NEW;
	BEGIN
		IF l > 0 THEN c.val[l] := 1 ELSE c.val[-l] := -1 END;
		c.trail[c.tlen] := ABS(l); INC(c.tlen)
	END Assign;

	PROCEDURE (c: Ctx) Undo (m: INTEGER), NEW;
	BEGIN
		WHILE c.tlen > m DO DEC(c.tlen); c.val[c.trail[c.tlen]] := 0 END
	END Undo;

	PROCEDURE (c: Ctx) Propagate (): BOOLEAN, NEW;
	(* FALSE — конфликт *)
		VAR changed, sat: BOOLEAN; i, j, x, cnt, last: INTEGER; a: Ints;
	BEGIN
		REPEAT
			changed := FALSE;
			FOR i := 0 TO c.ncl - 1 DO
				a := c.cl[i]; sat := FALSE; cnt := 0; last := 0; j := 0;
				WHILE (j < LEN(a^)) & ~sat DO
					x := c.val[ABS(a[j])]; IF a[j] < 0 THEN x := -x END;
					IF x = 1 THEN sat := TRUE ELSIF x = 0 THEN INC(cnt); last := a[j] END;
					INC(j)
				END;
				INC(c.work, j);
				IF ~sat THEN
					IF cnt = 0 THEN RETURN FALSE
					ELSIF cnt = 1 THEN c.Assign(last); changed := TRUE
					END
				END
			END;
			IF c.work > propLimit THEN c.abort := TRUE; RETURN TRUE END
		UNTIL ~changed;
		RETURN TRUE
	END Propagate;

	PROCEDURE (c: Ctx) Solve (): BOOLEAN, NEW;
	(* TRUE — выполнимо (или прервано по пределу) *)
		VAR m, m2, i, j, x, l: INTEGER; a: Ints; sat: BOOLEAN;
	BEGIN
		m := c.tlen;
		IF ~c.Propagate() THEN c.Undo(m); RETURN FALSE END;
		IF c.abort THEN RETURN TRUE END;
		l := 0; i := 0;
		WHILE (l = 0) & (i < c.ncl) DO
			a := c.cl[i]; sat := FALSE; j := 0;
			WHILE (j < LEN(a^)) & ~sat DO
				x := c.val[ABS(a[j])]; IF a[j] < 0 THEN x := -x END;
				IF x = 1 THEN sat := TRUE END; INC(j)
			END;
			IF ~sat THEN j := 0; WHILE (l = 0) & (j < LEN(a^)) DO IF c.val[ABS(a[j])] = 0 THEN l := a[j] END; INC(j) END END;
			INC(i)
		END;
		IF l = 0 THEN RETURN TRUE END;
		m2 := c.tlen;
		c.Assign(l); IF c.Solve() THEN RETURN TRUE END; c.Undo(m2);
		c.Assign(-l); IF c.Solve() THEN RETURN TRUE END;
		c.Undo(m);
		RETURN FALSE
	END Solve;

	PROCEDURE (c: Ctx) Prop (prem: A.List; concl: Clause; full: BOOLEAN): INTEGER, NEW;
	(** посылки (дизъюнкции) ⊨ заключение пропозиционально: ok, bad (контрпример), hole (предел) *)
		VAR i, j: INTEGER; p: Clause; l: Ints;
	BEGIN
		INC(gen0); c.gen := gen0; c.nv := 0; c.cls := A.NewList(); c.full := full;
		FOR i := 0 TO prem.len - 1 DO
			p := prem.Get(i)(Clause); NEW(l, p.n + 1);
			FOR j := 0 TO p.n - 1 DO l[j] := c.Lit(p.l[j]) END;
			c.AddCl(l, p.n)
		END;
		FOR j := 0 TO concl.n - 1 DO c.Cl1(-c.Lit(concl.l[j])) END;
		c.ncl := c.cls.len; NEW(c.cl, c.ncl + 1);
		FOR i := 0 TO c.ncl - 1 DO c.cl[i] := c.cls.Get(i)(Box).a END;
		NEW(c.val, c.nv + 1); NEW(c.trail, c.nv + 1); FOR i := 0 TO c.nv DO c.val[i] := 0 END;
		c.tlen := 0; c.work := 0; c.abort := FALSE;
		IF ~c.Solve() THEN RETURN ok END;
		IF c.abort THEN RETURN hole END;
		RETURN bad
	END Prop;

	PROCEDURE (c: Ctx) PropAny (prem: A.List; concl: Clause): INTEGER, NEW;
	(* сначала атомы как есть (резолюция), затем с разбором связок *)
		VAR r: INTEGER;
	BEGIN
		r := c.Prop(prem, concl, FALSE);
		IF r = ok THEN RETURN ok END;
		RETURN c.Prop(prem, concl, TRUE)
	END PropAny;

	(* ---- линейная арифметика (ObvFarkas) ---- *)

	PROCEDURE Numeral (IN s: ARRAY OF CHAR; OUT r: F.Rat): BOOLEAN;
	(* [-]цифры[.цифры] или [-]цифры/цифры (знаменатель # 0), любой длины (ObvBig) *)
		VAR i, j, n: INTEGER; neg: BOOLEAN; t, u: Str; q: F.Rat;
	BEGIN
		F.Int(0, r); i := 0; neg := FALSE; IF s[0] = "-" THEN neg := TRUE; i := 1 END;
		n := ObvStr.Len(s); j := i; WHILE (j < n) & (s[j] # "/") DO INC(j) END;
		t := ObvStr.Sub(s, i, j - i);
		F.ovf := FALSE;
		IF ~F.Decimal(t^, r) THEN RETURN FALSE END;
		IF j < n THEN
			u := ObvStr.Sub(s, j + 1, n - j - 1);
			FOR i := 0 TO ObvStr.Len(t^) - 1 DO IF t[i] = "." THEN RETURN FALSE END END;
			FOR i := 0 TO ObvStr.Len(u^) - 1 DO IF (u[i] < "0") OR (u[i] > "9") THEN RETURN FALSE END END;
			IF ~F.Decimal(u^, q) OR (F.Sign(q) = 0) THEN RETURN FALSE END;
			F.Inv(q, q); F.Mul(r, q, r)
		END;
		IF neg THEN F.Neg(r, r) END;
		RETURN ~F.ovf
	END Numeral;

	PROCEDURE Arithmetic (IN h: ARRAY OF CHAR): BOOLEAN;
	(* операция, которую ObvFarkas разбирает сам *)
	BEGIN
		RETURN (h = "+") OR (h = "-") OR (h = "*") OR (h = "/") OR (h = "to_real") OR (h = "div") OR (h = "mod") OR (h = "to_int")
	END Arithmetic;


	PROCEDURE ConstOf (t: Term; OUT r: F.Rat): BOOLEAN;
	(* число: numeral, (- c), (/ c d), (to_real c) *)
		VAR q: F.Rat;
	BEGIN
		IF t.atom # NIL THEN RETURN Numeral(t.atom^, r) END;
		IF t.Head("-") & (t.n = 2) & ConstOf(t.k[1], r) THEN F.Neg(r, r); RETURN TRUE END;
		IF t.Head("to_real") & (t.n = 2) THEN RETURN ConstOf(t.k[1], r) END;
		IF t.Head("/") & (t.n = 3) & ConstOf(t.k[1], r) & ConstOf(t.k[2], q) & (F.Sign(q) # 0) THEN F.Inv(q, q); F.Mul(r, q, r); RETURN TRUE END;
		F.Int(0, r); RETURN FALSE
	END ConstOf;

	PROCEDURE Factors (t: Term; fs: A.List; VAR k: F.Rat; VAR okk: BOOLEAN);
	(* сомножители произведения, вложенные произведения раскрываются; числа — в k *)
		VAR i: INTEGER; r: F.Rat;
	BEGIN
		IF t.Head("*") THEN FOR i := 1 TO t.n - 1 DO Factors(t.k[i], fs, k, okk) END
		ELSIF ConstOf(t, r) THEN F.Mul(k, r, k)
		ELSE fs.Add(t)
		END
	END Factors;

	PROCEDURE (c: Ctx) Product (t: Term; OUT n: X.Node): BOOLEAN, NEW;
	(* произведение с двумя и более нечисловыми сомножителями: k·m, m — непрозрачная константа по отсортированному
		набору сомножителей (коммутативность и ассоциативность умножения), сорт Int, если все сомножители Int *)
		VAR fs: A.List; k, one: F.Rat; okk, allInt: BOOLEAN; ids: Ints; i, j, x: INTEGER; b: ObvStr.Builder; s: Str; srt: Term;
	BEGIN
		n := NIL; fs := A.NewList(); F.Int(1, k); okk := TRUE; F.ovf := FALSE;
		Factors(t, fs, k, okk);
		IF F.ovf OR (fs.len < 2) THEN F.ovf := FALSE; RETURN FALSE END;
		NEW(ids, fs.len); allInt := TRUE;
		FOR i := 0 TO fs.len - 1 DO
			ids[i] := fs.Get(i)(Term).id; srt := c.SortOf(fs.Get(i)(Term));
			IF srt # c.tInt THEN allInt := FALSE END;
			IF (srt # c.tInt) & (srt # c.tReal) THEN RETURN FALSE END
		END;
		FOR i := 1 TO fs.len - 1 DO x := ids[i]; j := i; WHILE (j > 0) & (ids[j - 1] > x) DO ids[j] := ids[j - 1]; DEC(j) END; ids[j] := x END;
		b := ObvStr.NewBuilder(); b.Add("|_obv_m"); FOR i := 0 TO fs.len - 1 DO b.Char("_"); b.Int(ids[i]) END; b.Char("|");
		s := b.Done();
		c.extra.Add("(declare-const "); c.extra.AddStr(s); IF allInt THEN c.extra.Add(" Int)") ELSE c.extra.Add(" Real)") END;
		c.extra.Char(0AX); c.declsStr := NIL;
		n := X.Atom(s);
		F.Int(1, one);
		IF ~F.Same(k, one) THEN
			b := ObvStr.NewBuilder(); B.Print(b, B.Abs(F.Num(k)));
			n := X.L3(X.AtomS("*"), X.Atom(b.Done()), n);
			IF ~F.IsInt(k) THEN b := ObvStr.NewBuilder(); B.Print(b, F.Den(k)); n := X.L3(X.AtomS("/"), n, X.Atom(b.Done())) END;
			IF F.Sign(k) < 0 THEN n := X.L2(X.AtomS("-"), n) END
		END;
		RETURN TRUE
	END Product;

	PROCEDURE (c: Ctx) ToX (t: Term): X.Node, NEW;
	(* терм для ObvFarkas: числа Alethe -1, 1/2 — (- 1), (/ 1 2); = и ite над Bool — через =>/and *)
		VAR n, a, b: X.Node; real: BOOLEAN; i, j: INTEGER; s: Str;
	BEGIN
		IF t.x # NIL THEN RETURN t.x END;
		IF t.atom # NIL THEN
			IF IsNumeral(t.atom^, real) & ((t.atom[0] = "-") OR real) THEN
				s := t.atom; i := 0; IF s[0] = "-" THEN i := 1 END;
				j := i; WHILE (s[j] # 0X) & (s[j] # "/") DO INC(j) END;
				n := X.Atom(ObvStr.Sub(s^, i, j - i));
				IF s[j] = "/" THEN n := X.L3(X.AtomS("/"), n, X.Atom(ObvStr.Sub(s^, j + 1, ObvStr.Len(s^) - j - 1))) END;
				IF i = 1 THEN n := X.L2(X.AtomS("-"), n) END
			ELSE n := X.Atom(t.atom)
			END
		ELSIF t.Head("=") & (t.n = 3) & c.IsBool(t.k[1]) THEN
			a := c.ToX(t.k[1]); b := c.ToX(t.k[2]);
			n := X.L3(X.AtomS("and"), X.L3(X.AtomS("=>"), a, b), X.L3(X.AtomS("=>"), b, a))
		ELSIF t.Head("ite") & (t.n = 4) & c.IsBool(t) THEN
			a := c.ToX(t.k[1]);
			n := X.L3(X.AtomS("and"), X.L3(X.AtomS("=>"), a, c.ToX(t.k[2])), X.L3(X.AtomS("=>"), X.L2(X.AtomS("not"), a), c.ToX(t.k[3])))
		ELSIF t.Head("*") & c.Product(t, n) THEN	(* нелинейное произведение — n *)
		ELSIF (t.n > 0) & (t.k[0].atom # NIL) & (c.SortOf(t) = c.tInt) & ~Arithmetic(t.k[0].atom^) THEN
			(* непрозрачный целый терм (select, вызов, ite, ...) — константа Int для ObvFarkas: одинаковый терм —
				одна константа (интернирование), целочисленное усиление применимо *)
			s := Key(t); s := ObvStr.New("|_obv_t" + s^ + "|");
			c.extra.Add("(declare-const "); c.extra.AddStr(s); c.extra.Add(" Int)"); c.extra.Char(0AX); c.declsStr := NIL;
			n := X.Atom(s)
		ELSE
			n := X.List(); FOR i := 0 TO t.n - 1 DO n.Add(c.ToX(t.k[i])) END
		END;
		t.x := n;
		RETURN n
	END ToX;

	(* ---- нормализация многочленов (poly_simp) ---- *)

	PROCEDURE NewPoly (): Poly;
		VAR p: Poly;
	BEGIN
		NEW(p); p.n := 0; NEW(p.m, 8); RETURN p
	END NewPoly;

	PROCEDURE MonoKey (f: Ints; n: INTEGER): Str;
		VAR b: ObvStr.Builder; i: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); FOR i := 0 TO n - 1 DO b.Int(f[i]); b.Char(",") END; RETURN b.Done()
	END MonoKey;

	PROCEDURE AddMono (p: Poly; f: Ints; n: INTEGER; IN k: F.Rat);
	(* p += k·Π f (f по возрастанию) *)
		VAR key: Str; i: INTEGER; nm: Monos; m: Mono;
	BEGIN
		IF F.Sign(k) = 0 THEN RETURN END;
		key := MonoKey(f, n);
		FOR i := 0 TO p.n - 1 DO IF p.m[i].key^ = key^ THEN F.Add(p.m[i].c, k, p.m[i].c); RETURN END END;
		IF p.n = LEN(p.m^) THEN NEW(nm, 2 * p.n); FOR i := 0 TO p.n - 1 DO nm[i] := p.m[i] END; p.m := nm END;
		NEW(m); m.f := f; m.n := n; m.c := k; m.key := key; p.m[p.n] := m; INC(p.n)
	END AddMono;

	PROCEDURE PolyMul (a, b: Poly): Poly;
		VAR r: Poly; i, j, x, y, z: INTEGER; f: Ints; k: F.Rat; ma, mb: Mono;
	BEGIN
		r := NewPoly();
		FOR i := 0 TO a.n - 1 DO
			FOR j := 0 TO b.n - 1 DO
				ma := a.m[i]; mb := b.m[j]; NEW(f, ma.n + mb.n + 1); x := 0; y := 0; z := 0;
				WHILE (x < ma.n) OR (y < mb.n) DO
					IF (y >= mb.n) OR (x < ma.n) & (ma.f[x] <= mb.f[y]) THEN f[z] := ma.f[x]; INC(x) ELSE f[z] := mb.f[y]; INC(y) END;
					INC(z)
				END;
				F.Mul(ma.c, mb.c, k); AddMono(r, f, z, k)
			END
		END;
		RETURN r
	END PolyMul;

	PROCEDURE PolyAdd (a, b: Poly; IN s: F.Rat);
	(* a += s·b *)
		VAR i: INTEGER; k: F.Rat;
	BEGIN
		FOR i := 0 TO b.n - 1 DO F.Mul(s, b.m[i].c, k); AddMono(a, b.m[i].f, b.m[i].n, k) END
	END PolyAdd;

	PROCEDURE PolyOf (t: Term): Poly;
	(* многочлен над непрозрачными термами-переменными; NIL — слишком велик *)
		VAR p, q: Poly; r, one, mone: F.Rat; f: Ints; i: INTEGER;
	BEGIN
		F.Int(1, one); F.Int(-1, mone); p := NewPoly();
		IF ConstOf(t, r) THEN NEW(f, 1); AddMono(p, f, 0, r); RETURN p END;
		IF (t.Head("+") OR t.Head("-")) & (t.n >= 2) THEN
			FOR i := 1 TO t.n - 1 DO
				q := PolyOf(t.k[i]); IF q = NIL THEN RETURN NIL END;
				IF t.Head("-") & ((i > 1) OR (t.n = 2)) THEN PolyAdd(p, q, mone) ELSE PolyAdd(p, q, one) END
			END
		ELSIF t.Head("*") & (t.n >= 2) THEN
			p := PolyOf(t.k[1]); IF p = NIL THEN RETURN NIL END;
			FOR i := 2 TO t.n - 1 DO
				q := PolyOf(t.k[i]); IF q = NIL THEN RETURN NIL END;
				p := PolyMul(p, q); IF p.n > 400 THEN RETURN NIL END
			END
		ELSIF t.Head("/") & (t.n = 3) & ConstOf(t.k[2], r) & (F.Sign(r) # 0) THEN
			q := PolyOf(t.k[1]); IF q = NIL THEN RETURN NIL END;
			F.Inv(r, r); PolyAdd(p, q, r)
		ELSIF t.Head("to_real") & (t.n = 2) THEN RETURN PolyOf(t.k[1])
		ELSE NEW(f, 1); f[0] := t.id; AddMono(p, f, 1, one)
		END;
		RETURN p
	END PolyOf;

	PROCEDURE PolyEq (concl: Clause): INTEGER;
	(** (= a b): a - b — нулевой многочлен *)
		VAR t, a, b: Term; p, q: Poly; i: INTEGER; mone: F.Rat;
	BEGIN
		IF (concl.n # 1) OR ~concl.l[0].Head("=") OR (concl.l[0].n # 3) THEN RETURN hole END;
		t := concl.l[0]; a := t.k[1]; b := t.k[2];
		F.ovf := FALSE; F.Int(-1, mone);
		p := PolyOf(a); q := PolyOf(b);
		IF (p = NIL) OR (q = NIL) OR F.ovf THEN F.ovf := FALSE; RETURN hole END;
		PolyAdd(p, q, mone);
		IF F.ovf THEN F.ovf := FALSE; RETURN hole END;
		FOR i := 0 TO p.n - 1 DO IF F.Sign(p.m[i].c) # 0 THEN RETURN hole END END;
		RETURN ok
	END PolyEq;

	PROCEDURE (c: Ctx) DivMod (t: Term; ax: A.List; seen: ObvMap.Map), NEW;
	(* аксиомы div/mod с ненулевым числовым делителем d для подтермов t (верны при любом x):
		d·(div x d) <= x < d·(div x d) + |d|,  (mod x d) = x - d·(div x d); и определение abs *)
		VAR i: INTEGER; r: F.Rat; q, dq, ad: Term; b: ObvStr.Builder;
	BEGIN
		IF t.atom # NIL THEN RETURN END;
		FOR i := 0 TO t.n - 1 DO c.DivMod(t.k[i], ax, seen) END;
		IF t.Head("abs") & (t.n = 2) & ~seen.Has(Key(t)^) THEN	(* |u| >= u, |u| >= -u, |u| = u или |u| = -u *)
			seen.PutInt(Key(t)^, 1); q := c.L2(c.Atom("-"), t.k[1]);
			ax.Add(c.L3(c.Atom(">="), t, t.k[1])); ax.Add(c.L3(c.Atom(">="), t, q));
			ax.Add(c.L3(c.tOr, c.L3(c.tEq, t, t.k[1]), c.L3(c.tEq, t, q)))
		END;
		IF (t.Head("div") OR t.Head("mod")) & (t.n = 3) & ConstOf(t.k[2], r) & F.IsInt(r) & (F.Sign(r) # 0) & ~seen.Has(Key(t)^) THEN
			seen.PutInt(Key(t)^, 1);
			q := c.L3(c.Atom("div"), t.k[1], t.k[2]); dq := c.L3(c.Atom("*"), t.k[2], q);
			b := ObvStr.NewBuilder(); B.Print(b, B.Abs(F.Num(r))); ad := c.Atom(b.Done()^);
			ax.Add(c.L3(c.Atom("<="), dq, t.k[1]));
			ax.Add(c.L3(c.Atom("<"), t.k[1], c.L3(c.Atom("+"), dq, ad)));
			IF t.Head("mod") THEN ax.Add(c.L3(c.tEq, t, c.L3(c.Atom("-"), t.k[1], dq))) END
		END
	END DivMod;

	PROCEDURE (c: Ctx) Facts (prem: A.List; concl: Clause): F.Context, NEW;
		VAR f: F.Context; i, j: INTEGER; p: Clause; o: X.Node; ax: A.List; seen: ObvMap.Map;
	BEGIN
		ax := A.NewList(); seen := ObvMap.New();
		FOR i := 0 TO prem.len - 1 DO p := prem.Get(i)(Clause); FOR j := 0 TO p.n - 1 DO c.DivMod(p.l[j], ax, seen) END END;
		FOR j := 0 TO concl.n - 1 DO c.DivMod(concl.l[j], ax, seen) END;
		FOR i := 0 TO ax.len - 1 DO o := c.ToX(ax.Get(i)(Term)) END;
		FOR i := 0 TO prem.len - 1 DO p := prem.Get(i)(Clause); FOR j := 0 TO p.n - 1 DO o := c.ToX(p.l[j]) END END;
		FOR j := 0 TO concl.n - 1 DO o := c.ToX(concl.l[j]) END;	(* объявления непрозрачных термов — до Load *)
		f := F.Load(c.Decls());
		FOR i := 0 TO prem.len - 1 DO
			p := prem.Get(i)(Clause);
			IF p.n = 1 THEN f.Fact(c.ToX(p.l[0]), TRUE)
			ELSIF p.n > 1 THEN o := X.List(); o.Add(X.AtomS("or")); FOR j := 0 TO p.n - 1 DO o.Add(c.ToX(p.l[j])) END; f.Fact(o, TRUE)
			END
		END;
		FOR j := 0 TO concl.n - 1 DO f.Fact(c.ToX(concl.l[j]), FALSE) END;
		FOR i := 0 TO ax.len - 1 DO f.Fact(c.ToX(ax.Get(i)(Term)), TRUE) END;
		RETURN f
	END Facts;

	PROCEDURE (c: Ctx) Arith (prem: A.List; concl: Clause): INTEGER, NEW;
	(** посылки ∧ ¬заключение опровергается сертификатом Фаркаша: ok, иначе hole *)
		VAR cert: F.Cert; f: F.Context;
	BEGIN
		f := c.Facts(prem, concl); F.ovf := FALSE;
		cert := FF.Find(f); F.ovf := FALSE;
		IF (cert # NIL) & F.Check(c.Facts(prem, concl), cert) THEN RETURN ok END;
		RETURN hole
	END Arith;

	(* ---- вычисление замкнутых термов ---- *)

	PROCEDURE Less (IN a, b: F.Rat): BOOLEAN;
	BEGIN
		RETURN F.Cmp(a, b) < 0
	END Less;

	PROCEDURE (c: Ctx) Eval (t: Term; OUT isBool, b: BOOLEAN; OUT r: F.Rat): BOOLEAN, NEW;
	(* значение замкнутого терма (Int/Real/Bool); FALSE — не вычисляется *)
		VAR h: Str; i: INTEGER; ib, bb: BOOLEAN; q, s: F.Rat; vb: BOOLEAN; qq, m: B.Int;
	BEGIN
		isBool := FALSE; b := FALSE; F.Int(0, r);
		IF t = c.tTrue THEN isBool := TRUE; b := TRUE; RETURN TRUE END;
		IF t = c.tFalse THEN isBool := TRUE; b := FALSE; RETURN TRUE END;
		IF t.atom # NIL THEN RETURN Numeral(t.atom^, r) END;
		IF (t.n < 2) OR (t.k[0].atom = NIL) THEN RETURN FALSE END;
		h := t.k[0].atom;
		IF (h^ = "not") & (t.n = 2) THEN
			IF ~c.Eval(t.k[1], ib, bb, q) OR ~ib THEN RETURN FALSE END;
			isBool := TRUE; b := ~bb; RETURN TRUE
		ELSIF (h^ = "and") OR (h^ = "or") OR (h^ = "xor") OR (h^ = "=>") THEN
			isBool := TRUE; b := h^ = "and";
			FOR i := 1 TO t.n - 1 DO
				IF ~c.Eval(t.k[i], ib, bb, q) OR ~ib THEN RETURN FALSE END;
				IF h^ = "and" THEN b := b & bb
				ELSIF h^ = "or" THEN b := b OR bb
				ELSIF h^ = "xor" THEN b := b # bb
				ELSIF i = 1 THEN b := bb
				ELSE b := ~b OR bb
				END
			END;
			RETURN TRUE
		ELSIF (h^ = "ite") & (t.n = 4) THEN
			IF ~c.Eval(t.k[1], ib, bb, q) OR ~ib THEN RETURN FALSE END;
			IF bb THEN RETURN c.Eval(t.k[2], isBool, b, r) ELSE RETURN c.Eval(t.k[3], isBool, b, r) END
		ELSIF ((h^ = "=") OR (h^ = "distinct")) & (t.n = 3) OR (h^ = "<") OR (h^ = "<=") OR (h^ = ">") OR (h^ = ">=") THEN
			IF t.n # 3 THEN RETURN FALSE END;
			IF ~c.Eval(t.k[1], ib, bb, q) OR ~c.Eval(t.k[2], vb, b, s) OR (ib # vb) THEN RETURN FALSE END;
			isBool := TRUE;
			IF ib THEN
				IF h^ = "=" THEN b := bb = b ELSIF h^ = "distinct" THEN b := bb # b ELSE RETURN FALSE END
			ELSIF h^ = "=" THEN b := F.Same(q, s)
			ELSIF h^ = "distinct" THEN b := ~F.Same(q, s)
			ELSIF h^ = "<" THEN b := Less(q, s)
			ELSIF h^ = "<=" THEN b := ~Less(s, q)
			ELSIF h^ = ">" THEN b := Less(s, q)
			ELSE b := ~Less(q, s)
			END;
			RETURN TRUE
		ELSIF (h^ = "+") OR (h^ = "-") OR (h^ = "*") OR (h^ = "/") OR (h^ = "div") OR (h^ = "mod") OR (h^ = "abs")
			OR (h^ = "to_real") OR (h^ = "to_int") THEN
			IF ~c.Eval(t.k[1], ib, bb, r) OR ib THEN RETURN FALSE END;
			F.ovf := FALSE;
			IF t.n = 2 THEN
				IF h^ = "-" THEN F.Neg(r, r)
				ELSIF h^ = "abs" THEN IF F.Sign(r) < 0 THEN F.Neg(r, r) END
				ELSIF h^ = "to_int" THEN F.IntB(B.DivF(F.Num(r), F.Den(r)), r)
				ELSIF (h^ # "to_real") & (h^ # "+") & (h^ # "*") THEN RETURN FALSE
				END;
				RETURN TRUE
			END;
			FOR i := 2 TO t.n - 1 DO
				IF ~c.Eval(t.k[i], ib, bb, q) OR ib THEN RETURN FALSE END;
				IF h^ = "+" THEN F.Add(r, q, r)
				ELSIF h^ = "-" THEN F.Neg(q, q); F.Add(r, q, r)
				ELSIF h^ = "*" THEN F.Mul(r, q, r)
				ELSIF h^ = "/" THEN IF F.Sign(q) = 0 THEN RETURN FALSE END; F.Inv(q, q); F.Mul(r, q, r)
				ELSIF ((h^ = "div") OR (h^ = "mod")) & (t.n = 3) THEN
					IF ~F.IsInt(r) OR ~F.IsInt(q) OR (F.Sign(q) = 0) THEN RETURN FALSE END;
					(* SMT-LIB: n = d·q + m, 0 <= m < |d| *)
					B.DivModE(F.Num(r), F.Num(q), qq, m);
					IF h^ = "div" THEN F.IntB(qq, r) ELSE F.IntB(m, r) END
				ELSE RETURN FALSE
				END
			END;
			RETURN ~F.ovf
		END;
		RETURN FALSE
	END Eval;

	PROCEDURE (c: Ctx) Evaluate (concl: Clause): INTEGER, NEW;
	(* (= a b), a и b — замкнутые с равными значениями *)
		VAR ib1, ib2, b1, b2: BOOLEAN; r1, r2: F.Rat; e: Term;
	BEGIN
		IF concl.n # 1 THEN RETURN hole END;
		e := concl.l[0];
		IF ~e.Head("=") OR (e.n # 3) THEN RETURN hole END;
		IF ~c.Eval(e.k[1], ib1, b1, r1) OR ~c.Eval(e.k[2], ib2, b2, r2) OR (ib1 # ib2) THEN RETURN hole END;
		IF ib1 & (b1 = b2) OR ~ib1 & F.Same(r1, r2) THEN RETURN ok END;
		RETURN bad
	END Evaluate;

	(* ---- равенства ---- *)

	PROCEDURE IsEq (t: Term; OUT a, b: Term): BOOLEAN;
	BEGIN
		IF t.Head("=") & (t.n = 3) THEN a := t.k[1]; b := t.k[2]; RETURN TRUE END;
		a := NIL; b := NIL; RETURN FALSE
	END IsEq;

	PROCEDURE Unit (cl: Clause; OUT t: Term): BOOLEAN;
	BEGIN
		IF cl.n = 1 THEN t := cl.l[0]; RETURN TRUE END;
		t := NIL; RETURN FALSE
	END Unit;

	PROCEDURE PremEq (prem: A.List; i: INTEGER; OUT a, b: Term): BOOLEAN;
		VAR t: Term;
	BEGIN
		a := NIL; b := NIL;
		RETURN (i < prem.len) & Unit(prem.Get(i)(Clause), t) & IsEq(t, a, b)
	END PremEq;

	PROCEDURE Trans (prem: A.List; concl: Clause): INTEGER;
		VAR a, z, p, q, cur, t: Term; i: INTEGER;
	BEGIN
		IF ~Unit(concl, t) OR ~IsEq(t, a, z) OR (prem.len = 0) THEN RETURN bad END;
		cur := a;
		FOR i := 0 TO prem.len - 1 DO
			IF ~PremEq(prem, i, p, q) THEN RETURN bad END;
			IF p = cur THEN cur := q ELSIF q = cur THEN cur := p ELSE RETURN bad END
		END;
		IF cur = z THEN RETURN ok END;
		RETURN bad
	END Trans;

	PROCEDURE Cong (prem: A.List; concl: Clause): INTEGER;
	(* (= (f a1..an) (f b1..bn)): посылки — равенства ai = bi по порядку для несовпадающих позиций *)
		VAR l, r, t, p, q: Term; i, j: INTEGER;
	BEGIN
		IF ~Unit(concl, t) OR ~IsEq(t, l, r) OR (l.atom # NIL) OR (r.atom # NIL) OR (l.n # r.n) OR (l.n < 1) THEN RETURN bad END;
		IF l.k[0] # r.k[0] THEN RETURN bad END;
		IF l.k[0].Is("forall") OR l.k[0].Is("exists") OR l.k[0].Is("choice") OR l.k[0].Is("lambda") OR l.k[0].Is("let") THEN RETURN hole END;
		j := 0;
		FOR i := 1 TO l.n - 1 DO
			IF (j < prem.len) & PremEq(prem, j, p, q) & ((p = l.k[i]) & (q = r.k[i]) OR (q = l.k[i]) & (p = r.k[i])) THEN INC(j)
			ELSIF l.k[i] # r.k[i] THEN RETURN bad
			END
		END;
		IF j = prem.len THEN RETURN ok END;
		RETURN bad
	END Cong;

	PROCEDURE Symm (prem: A.List; concl: Clause; neg: BOOLEAN): INTEGER;
		VAR t, s, a, b, p, q: Term;
	BEGIN
		IF (prem.len # 1) OR ~Unit(concl, t) OR ~Unit(prem.Get(0)(Clause), s) THEN RETURN bad END;
		IF neg THEN
			IF ~t.Head("not") OR ~s.Head("not") OR (t.n # 2) OR (s.n # 2) THEN RETURN bad END;
			t := t.k[1]; s := s.k[1]
		END;
		IF IsEq(t, a, b) & IsEq(s, p, q) & (a = q) & (b = p) THEN RETURN ok END;
		RETURN bad
	END Symm;

	PROCEDURE (c: Ctx) EqCongruent (concl: Clause; pred: BOOLEAN): INTEGER, NEW;
	(* (not (= a1 b1)) ... (= (f a..) (f b..))  или для предиката: ... (not (P a..)) (P b..) *)
		VAR l, r, t, a, b: Term; i, j, m: INTEGER;
	BEGIN
		IF concl.n < 2 THEN RETURN bad END;
		m := concl.n - 1; t := concl.l[m];
		IF IsEq(t, l, r) THEN	(* равенство применений *)
		ELSIF pred & concl.l[m - 1].Head("not") & (concl.l[m - 1].n = 2) THEN l := concl.l[m - 1].k[1]; r := t; DEC(m)
		ELSE RETURN bad
		END;
		IF (l.atom # NIL) OR (r.atom # NIL) OR (l.n # r.n) OR (l.k[0] # r.k[0]) THEN RETURN bad END;
		j := 0;
		FOR i := 1 TO l.n - 1 DO
			IF l.k[i] # r.k[i] THEN
				IF (j >= m) OR ~concl.l[j].Head("not") OR ~IsEq(concl.l[j].k[1], a, b) THEN RETURN bad END;
				IF ~((a = l.k[i]) & (b = r.k[i]) OR (b = l.k[i]) & (a = r.k[i])) THEN RETURN bad END;
				INC(j)
			ELSIF (j < m) & concl.l[j].Head("not") & IsEq(concl.l[j].k[1], a, b) & (a = l.k[i]) & (b = r.k[i]) THEN INC(j)
			END
		END;
		IF j = m THEN RETURN ok END;
		RETURN bad
	END EqCongruent;

	PROCEDURE EqTransitive (concl: Clause): INTEGER;
	(* (not (= x1 x2)) ... (not (= x_{n-1} x_n)) (= x1 xn) *)
		VAR a, z, p, q, cur: Term; i: INTEGER;
	BEGIN
		IF (concl.n < 2) OR ~IsEq(concl.l[concl.n - 1], a, z) THEN RETURN bad END;
		cur := a;
		FOR i := 0 TO concl.n - 2 DO
			IF ~concl.l[i].Head("not") OR ~IsEq(concl.l[i].k[1], p, q) THEN RETURN bad END;
			IF p = cur THEN cur := q ELSIF q = cur THEN cur := p ELSE RETURN bad END
		END;
		IF cur = z THEN RETURN ok END;
		RETURN bad
	END EqTransitive;

	(* ---- кванторы ---- *)

	PROCEDURE Occurs (t: Term; IN name: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF t.atom # NIL THEN RETURN t.atom^ = name END;
		FOR i := 0 TO t.n - 1 DO IF Occurs(t.k[i], name) THEN RETURN TRUE END END;
		RETURN FALSE
	END Occurs;

	PROCEDURE (c: Ctx) Subst (t: Term; names: A.Names; vals: Terms; VAR capture: BOOLEAN): Term, NEW;
	(* подстановка свободных вхождений; capture — значение попало бы под связывание *)
		VAR i, j, idx: INTEGER; k: Terms; inner: A.Names; innerV: Terms; b, v: Term; shadow: BOOLEAN;
	BEGIN
		IF t.atom # NIL THEN
			idx := names.Index(t.atom^);
			IF idx >= 0 THEN RETURN vals[idx] END;
			RETURN t
		END;
		IF (t.n = 3) & (t.k[0].Is("forall") OR t.k[0].Is("exists") OR t.k[0].Is("choice") OR t.k[0].Is("lambda") OR t.k[0].Is("let")) THEN
			b := t.k[1]; inner := A.NewNames(); NEW(innerV, names.len + 1);
			FOR i := 0 TO names.len - 1 DO
				shadow := FALSE;
				FOR j := 0 TO b.n - 1 DO
					v := b.k[j];
					IF (v.atom = NIL) & (v.n = 2) & v.k[0].Is(names.Get(i)^) THEN shadow := TRUE END
				END;
				IF ~shadow & Occurs(t.k[2], names.Get(i)^) THEN
					FOR j := 0 TO b.n - 1 DO
						v := b.k[j];
						IF (v.atom = NIL) & (v.n = 2) & (v.k[0].atom # NIL) & Occurs(vals[i], v.k[0].atom^) THEN capture := TRUE END
					END;
					innerV[inner.len] := vals[i]; inner.Add(names.Get(i))
				END
			END;
			IF t.k[0].Is("let") THEN	(* значения let — во внешней области *)
				NEW(k, b.n + 1);
				FOR j := 0 TO b.n - 1 DO
					v := b.k[j];
					IF (v.atom = NIL) & (v.n = 2) THEN k[j] := c.L2(v.k[0], c.Subst(v.k[1], names, vals, capture)) ELSE k[j] := v END
				END;
				b := c.Mk(k^, b.n)
			END;
			IF inner.len = 0 THEN RETURN c.L3(t.k[0], b, t.k[2]) END;
			RETURN c.L3(t.k[0], b, c.Subst(t.k[2], inner, innerV, capture))
		END;
		NEW(k, t.n + 1);
		FOR i := 0 TO t.n - 1 DO k[i] := c.Subst(t.k[i], names, vals, capture) END;
		RETURN c.Mk(k^, t.n)
	END Subst;

	PROCEDURE (c: Ctx) ForallInst (concl: Clause; args: Term): INTEGER, NEW;
	(* (or (not (forall ((x1 S1)..) φ)) φ[x:=t]) :args (t1 .. tn) или ((:= x t) ..) *)
		VAR t, q, b, a: Term; names: A.Names; vals: Terms; i: INTEGER; capture: BOOLEAN; s: Term;
	BEGIN
		IF ~Unit(concl, t) OR ~t.Head("or") OR (t.n # 3) OR ~t.k[1].Head("not") THEN RETURN bad END;
		q := t.k[1].k[1];
		IF ~q.Head("forall") OR (q.n # 3) THEN RETURN bad END;
		b := q.k[1];
		IF (args = NIL) OR (args.atom # NIL) OR (args.n # b.n) THEN RETURN hole END;
		names := A.NewNames(); NEW(vals, b.n + 1);
		FOR i := 0 TO b.n - 1 DO
			IF (b.k[i].atom # NIL) OR (b.k[i].n # 2) OR (b.k[i].k[0].atom = NIL) THEN RETURN bad END;
			a := args.k[i];
			IF a.Head(":=") & (a.n = 3) THEN a := a.k[2] END;
			s := c.SortOf(a);
			IF s = NIL THEN RETURN hole END;
			IF s # b.k[i].k[1] THEN RETURN bad END;
			names.Add(b.k[i].k[0].atom); vals[i] := a
		END;
		capture := FALSE;
		a := c.Subst(q.k[2], names, vals, capture);
		IF capture THEN RETURN hole END;
		IF a = t.k[2] THEN RETURN ok END;
		RETURN bad
	END ForallInst;

	PROCEDURE QntJoin (concl: Clause): INTEGER;
		VAR t, l, r, inner: Term; i, j: INTEGER;
	BEGIN
		IF ~Unit(concl, t) OR ~IsEq(t, l, r) THEN RETURN bad END;
		IF ~(l.Head("forall") OR l.Head("exists")) OR (l.n # 3) OR (r.n # 3) OR (r.k[0] # l.k[0]) THEN RETURN bad END;
		inner := l.k[2];
		IF (inner.n # 3) OR (inner.k[0] # l.k[0]) OR (inner.k[2] # r.k[2]) THEN RETURN hole END;
		IF r.k[1].n # l.k[1].n + inner.k[1].n THEN RETURN hole END;
		FOR i := 0 TO l.k[1].n - 1 DO IF r.k[1].k[i] # l.k[1].k[i] THEN RETURN hole END END;
		FOR i := 0 TO inner.k[1].n - 1 DO
			IF r.k[1].k[l.k[1].n + i] # inner.k[1].k[i] THEN RETURN hole END;
			FOR j := 0 TO l.k[1].n - 1 DO	(* внутренняя переменная затеняет внешнюю — не объединение *)
				IF (inner.k[1].k[i].n = 2) & (l.k[1].k[j].n = 2) & (inner.k[1].k[i].k[0] = l.k[1].k[j].k[0]) THEN RETURN hole END
			END
		END;
		RETURN ok
	END QntJoin;

	PROCEDURE Flip (IN op: ARRAY OF CHAR; OUT r: ARRAY OF CHAR);
	BEGIN
		IF op = "<" THEN r := ">" ELSIF op = ">" THEN r := "<" ELSIF op = "<=" THEN r := ">=" ELSIF op = ">=" THEN r := "<=" ELSE r := op$ END
	END Flip;

	PROCEDURE (c: Ctx) LaMult (concl: Clause; pos: BOOLEAN): INTEGER, NEW;
	(* «m > 0 и l R r» влечёт «m·l R m·r»; для la_mult_neg — m < 0 и R обращено. Верно при любом m,
		в том числе нелинейном (умножение на положительное сохраняет, на отрицательное обращает порядок) *)
		VAR t, h, g, cmp, rel: Term; want: ARRAY 4 OF CHAR; k: F.Rat;
	BEGIN
		IF ~Unit(concl, t) OR ~t.Head("=>") OR (t.n # 3) THEN RETURN hole END;
		h := t.k[1]; g := t.k[2];
		IF ~h.Head("and") OR (h.n # 3) THEN RETURN hole END;
		cmp := h.k[1]; rel := h.k[2];
		IF (cmp.n # 3) OR ~ConstOf(cmp.k[2], k) OR (F.Sign(k) # 0) THEN RETURN hole END;
		IF pos & ~cmp.Head(">") OR ~pos & ~cmp.Head("<") THEN RETURN hole END;
		IF (rel.n # 3) OR (rel.k[0].atom = NIL) OR (g.n # 3) THEN RETURN hole END;
		IF ~(rel.Head("<") OR rel.Head("<=") OR rel.Head(">") OR rel.Head(">=") OR rel.Head("=")) THEN RETURN hole END;
		IF pos THEN want := rel.k[0].atom$ ELSE Flip(rel.k[0].atom^, want) END;
		IF ~g.Head(want) THEN RETURN hole END;
		IF (g.k[1] = c.L3(c.Atom("*"), cmp.k[1], rel.k[1])) & (g.k[2] = c.L3(c.Atom("*"), cmp.k[1], rel.k[2])) THEN RETURN ok END;
		RETURN hole
	END LaMult;

	PROCEDURE QntRmUnused (concl: Clause): INTEGER;
	(* (= (Q B φ) (Q B' φ)) или (= (Q B φ) φ): убраны переменные B, не входящие в φ (сорта непусты) *)
		VAR t, l, r, b, b2: Term; i, j: INTEGER;
	BEGIN
		IF ~Unit(concl, t) OR ~IsEq(t, l, r) OR ~(l.Head("forall") OR l.Head("exists")) OR (l.n # 3) THEN RETURN bad END;
		b := l.k[1];
		IF r = l.k[2] THEN b2 := NIL
		ELSIF (r.n = 3) & (r.k[0] = l.k[0]) & (r.k[2] = l.k[2]) THEN b2 := r.k[1]
		ELSE RETURN hole
		END;
		j := 0;
		FOR i := 0 TO b.n - 1 DO
			IF (b2 # NIL) & (j < b2.n) & (b2.k[j] = b.k[i]) THEN INC(j)
			ELSIF (b.k[i].n # 2) OR (b.k[i].k[0].atom = NIL) OR Occurs(l.k[2], b.k[i].k[0].atom^) THEN RETURN hole
			END
		END;
		IF (b2 # NIL) & (j # b2.n) THEN RETURN hole END;
		RETURN ok
	END QntRmUnused;

	(* ---- шаблоны RARE ---- *)

	PROCEDURE (c: Ctx) Distinct (prem: A.List; i, j: Term): BOOLEAN, NEW;
	(* единственная посылка утверждает i # j *)
		VAR e, e1, e2: Term;
	BEGIN
		IF (prem.len # 1) OR ~Unit(prem.Get(0)(Clause), e) THEN RETURN FALSE END;
		e1 := c.L3(c.tEq, i, j); e2 := c.L3(c.tEq, j, i);
		RETURN (e = c.L3(c.tEq, e1, c.tFalse)) OR (e = c.L3(c.tEq, e2, c.tFalse)) OR (e = c.L2(c.tNot, e1)) OR (e = c.L2(c.tNot, e2))
	END Distinct;

	PROCEDURE ModCong (a, b, m: Term): BOOLEAN;
	(* a ≡ b (mod m) по строению: совпадают, или одна сторона — (mod u m) с u ≡ другой, или одинаковые +, -, *
		с попарно сравнимыми аргументами (над Int сравнимость сохраняется сложением и умножением) *)
		VAR i: INTEGER;
	BEGIN
		IF a = b THEN RETURN TRUE END;
		IF a.Head("mod") & (a.n = 3) & (a.k[2] = m) & ModCong(a.k[1], b, m) THEN RETURN TRUE END;
		IF b.Head("mod") & (b.n = 3) & (b.k[2] = m) & ModCong(a, b.k[1], m) THEN RETURN TRUE END;
		IF (a.atom = NIL) & (b.atom = NIL) & (a.n = b.n) & (a.n >= 2) & (a.k[0] = b.k[0]) & (a.Head("+") OR a.Head("-") OR a.Head("*")) THEN
			FOR i := 1 TO a.n - 1 DO IF ~ModCong(a.k[i], b.k[i], m) THEN RETURN FALSE END END;
			RETURN TRUE
		END;
		RETURN FALSE
	END ModCong;

	PROCEDURE (c: Ctx) ModOverMod (t: Term): BOOLEAN, NEW;
	(* (= (mod A m) (mod B m)), m — ненулевое целое число, A ≡ B (mod m) по строению (arith-mod-over-mod) *)
		VAR a, b: Term; r: F.Rat;
	BEGIN
		IF ~IsEq(t, a, b) OR ~a.Head("mod") OR ~b.Head("mod") OR (a.n # 3) OR (b.n # 3) OR (a.k[2] # b.k[2]) THEN RETURN FALSE END;
		IF ~ConstOf(a.k[2], r) OR ~F.IsInt(r) OR (F.Sign(r) = 0) THEN RETURN FALSE END;
		IF (c.SortOf(a.k[1]) # c.tInt) OR (c.SortOf(b.k[1]) # c.tInt) THEN RETURN FALSE END;
		RETURN ModCong(a.k[1], b.k[1], a.k[2])
	END ModOverMod;

	PROCEDURE Factor (m: Term; fs: A.List);
	(* сомножители произведения (вложенные * раскрываются) *)
		VAR i: INTEGER;
	BEGIN
		IF m.Head("*") & (m.n >= 3) THEN FOR i := 1 TO m.n - 1 DO Factor(m.k[i], fs) END
		ELSE fs.Add(m)
		END
	END Factor;

	PROCEDURE (c: Ctx) MultSign (t: Term): BOOLEAN, NEW;
	(* ARITH_MULT_SIGN: (=> H (R m 0)), H — литерал или (and литералы) вида (> v 0), (< v 0), (not (= v 0));
		каждый сомножитель m покрыт литералом (у (not (= v 0)) — чётная степень); каждое вхождение сомножителя
		с v < 0 меняет знак; > 0 — R есть >, < 0 — R есть < *)
		VAR h, g, v, l, z, w: Term; lits, fs: A.List; i, j, e, sgn, kind: INTEGER; r: F.Rat;
	BEGIN
		IF ~t.Head("=>") OR (t.n # 3) THEN RETURN FALSE END;
		h := t.k[1]; g := t.k[2]; lits := A.NewList();
		IF h.Head("and") THEN FOR i := 1 TO h.n - 1 DO lits.Add(h.k[i]) END ELSE lits.Add(h) END;
		IF (g.n # 3) OR ~(g.Head(">") OR g.Head("<")) OR ~ConstOf(g.k[2], r) OR (F.Sign(r) # 0) THEN RETURN FALSE END;
		fs := A.NewList(); Factor(g.k[1], fs); IF fs.len < 2 THEN RETURN FALSE END;
		sgn := 1;
		FOR i := 0 TO fs.len - 1 DO
			v := fs.Get(i)(Term); e := 0;
			FOR j := 0 TO fs.len - 1 DO IF fs.Get(j) = v THEN INC(e) END END;
			kind := 0;	(* 1: v > 0, 2: v < 0, 3: v # 0 *)
			FOR j := 0 TO lits.len - 1 DO
				l := lits.Get(j)(Term);
				IF (l.n = 3) & (l.k[1] = v) & (l.Head(">") OR l.Head("<")) & ConstOf(l.k[2], r) & (F.Sign(r) = 0) THEN
					IF l.Head(">") THEN kind := 1 ELSE kind := 2 END
				ELSIF (kind = 0) & l.Head("not") & (l.n = 2) & IsEq(l.k[1], z, w) & (z = v) & ConstOf(w, r) & (F.Sign(r) = 0) THEN
					kind := 3
				END
			END;
			IF kind = 0 THEN RETURN FALSE
			ELSIF kind = 3 THEN IF ODD(e) THEN RETURN FALSE END
			ELSIF kind = 2 THEN sgn := -sgn
			END
		END;
		IF sgn > 0 THEN RETURN g.Head(">") ELSE RETURN g.Head("<") END
	END MultSign;

	PROCEDURE (c: Ctx) RareTemplate (IN name: ARRAY OF CHAR; args: Term; prem: A.List): Term, NEW;
	(* заключение правила RARE cvc5 для аргументов args (args.k[0] — имя) или NIL; каждое — тождество
		(для правил с пометкой Int — только при целых аргументах) *)
		VAR a: Terms; n: INTEGER; one, ge, le, lt, gt, eq: Term;
	BEGIN
		n := args.n - 1; a := args.k;	(* a[1..n] *)
		one := c.Atom("1"); ge := c.Atom(">="); le := c.Atom("<="); lt := c.Atom("<"); gt := c.Atom(">"); eq := c.tEq;
		IF (name = "arith-elim-lt") & (n = 2) THEN RETURN c.L3(eq, c.L3(lt, a[1], a[2]), c.L2(c.tNot, c.L3(ge, a[1], a[2])))
		ELSIF (name = "arith-elim-gt") & (n = 2) THEN RETURN c.L3(eq, c.L3(gt, a[1], a[2]), c.L2(c.tNot, c.L3(ge, a[2], a[1])))
		ELSIF (name = "arith-elim-leq") & (n = 2) THEN RETURN c.L3(eq, c.L3(le, a[1], a[2]), c.L3(ge, a[2], a[1]))
		ELSIF (name = "arith-leq-norm") & (n = 2) & (c.SortOf(a[1]) = c.tInt) & (c.SortOf(a[2]) = c.tInt) THEN
			RETURN c.L3(eq, c.L3(le, a[1], a[2]), c.L2(c.tNot, c.L3(ge, a[1], c.L3(c.Atom("+"), a[2], one))))
		ELSIF (name = "arith-geq-tighten") & (n = 2) & (c.SortOf(a[1]) = c.tInt) & (c.SortOf(a[2]) = c.tInt) THEN
			RETURN c.L3(eq, c.L2(c.tNot, c.L3(ge, a[1], a[2])), c.L3(ge, a[2], c.L3(c.Atom("+"), a[1], one)))
		ELSIF (name = "arith-abs-eq") & (n = 2) THEN
			RETURN c.L3(eq, c.L3(eq, c.L2(c.Atom("abs"), a[1]), c.L2(c.Atom("abs"), a[2])), c.L3(c.tOr, c.L3(eq, a[1], a[2]), c.L3(eq, a[1], c.L2(c.Atom("-"), a[2]))))
		ELSIF (name = "arith-abs-int-gt") & (n = 2) THEN
			RETURN c.L3(eq, c.L3(gt, c.L2(c.Atom("abs"), a[1]), c.L2(c.Atom("abs"), a[2])),
				c.L4(c.tIte, c.L3(ge, a[1], c.Atom("0")),
					c.L4(c.tIte, c.L3(ge, a[2], c.Atom("0")), c.L3(gt, a[1], a[2]), c.L3(gt, a[1], c.L2(c.Atom("-"), a[2]))),
					c.L4(c.tIte, c.L3(ge, a[2], c.Atom("0")), c.L3(gt, c.L2(c.Atom("-"), a[1]), a[2]), c.L3(gt, c.L2(c.Atom("-"), a[1]), c.L2(c.Atom("-"), a[2])))))
		ELSIF (name = "bool-double-not-elim") & (n = 1) THEN RETURN c.L3(eq, c.L2(c.tNot, c.L2(c.tNot, a[1])), a[1])
		ELSIF (name = "ite-not-cond") & (n = 3) THEN RETURN c.L3(eq, c.L4(c.tIte, c.L2(c.tNot, a[1]), a[2], a[3]), c.L4(c.tIte, a[1], a[3], a[2]))
		ELSIF (name = "ite-eq-branch") & (n = 2) THEN RETURN c.L3(eq, c.L4(c.tIte, a[1], a[2], a[2]), a[2])
		ELSIF ((name = "arith-geq-ite-lift") OR (name = "arith-leq-ite-lift") OR (name = "eq-ite-lift")) & (n = 4) THEN
			IF name = "arith-geq-ite-lift" THEN lt := ge ELSIF name = "arith-leq-ite-lift" THEN lt := le ELSE lt := eq END;
			RETURN c.L3(eq, c.L3(lt, c.L4(c.tIte, a[1], a[2], a[3]), a[4]), c.L4(c.tIte, a[1], c.L3(lt, a[2], a[4]), c.L3(lt, a[3], a[4])))
		ELSIF (name = "array-store-overwrite") & (n = 4) THEN
			RETURN c.L3(eq, c.L4(c.tStore, c.L4(c.tStore, a[1], a[2], a[3]), a[2], a[4]), c.L4(c.tStore, a[1], a[2], a[4]))
		ELSIF (name = "array-store-self") & (n = 2) THEN RETURN c.L3(eq, c.L4(c.tStore, a[1], a[2], c.L3(c.tSelect, a[1], a[2])), a[1])
		ELSIF (name = "array-store-swap") & (n = 5) & c.Distinct(prem, a[2], a[3]) THEN
			RETURN c.L3(eq, c.L4(c.tStore, c.L4(c.tStore, a[1], a[2], a[4]), a[3], a[5]), c.L4(c.tStore, c.L4(c.tStore, a[1], a[3], a[5]), a[2], a[4]))
		ELSIF (name = "array-read-over-write-split") & (n = 4) THEN
			RETURN c.L3(eq, c.L3(c.tSelect, c.L4(c.tStore, a[1], a[4], a[3]), a[2]), c.L4(c.tIte, c.L3(eq, a[2], a[4]), a[3], c.L3(c.tSelect, a[1], a[2])))
		END;
		RETURN NIL
	END RareTemplate;

	PROCEDURE OrList (t: Term; l: A.List);
	(* дизъюнкты t (вложенные or раскрываются) *)
		VAR i: INTEGER;
	BEGIN
		IF t.Head("or") THEN FOR i := 1 TO t.n - 1 DO OrList(t.k[i], l) END ELSE l.Add(t) END
	END OrList;

	PROCEDURE InList (t: ANYPTR; l: A.List): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO IF l.Get(i) = t THEN RETURN TRUE END END;
		RETURN FALSE
	END InList;

	PROCEDURE MiniScope (l, r: Term): BOOLEAN;
	(* l = (forall B (or ...)), r = (or ... (forall B (or ...))): дизъюнкты r вне квантора не содержат имён
		переменных B, вместе с дизъюнктами под квантором r — те же, что под квантором l (forall x (A ∨ C) ≡ A ∨ forall x C) *)
		VAR L, R, O, I: A.List; i, j: INTEGER; q, u: Term; b: Term;
	BEGIN
		IF ~l.Head("forall") OR (l.n # 3) OR (l.k[1].atom # NIL) OR ~r.Head("or") THEN RETURN FALSE END;
		b := l.k[1];
		L := A.NewList(); OrList(l.k[2], L); R := A.NewList(); OrList(r, R); O := A.NewList(); q := NIL;
		FOR i := 0 TO R.len - 1 DO
			u := R.Get(i)(Term);
			IF (q = NIL) & u.Head("forall") & (u.n = 3) & (u.k[1] = b) THEN q := u ELSE O.Add(u) END
		END;
		IF q = NIL THEN RETURN FALSE END;
		I := A.NewList(); OrList(q.k[2], I);
		FOR i := 0 TO O.len - 1 DO
			u := O.Get(i)(Term);
			FOR j := 0 TO b.n - 1 DO
				IF (b.k[j].atom # NIL) OR (b.k[j].n # 2) OR (b.k[j].k[0].atom = NIL) OR Occurs(u, b.k[j].k[0].atom^) THEN RETURN FALSE END
			END;
			IF ~InList(u, L) THEN RETURN FALSE END
		END;
		FOR i := 0 TO I.len - 1 DO IF ~InList(I.Get(i), L) THEN RETURN FALSE END END;
		FOR i := 0 TO L.len - 1 DO IF ~InList(L.Get(i), O) & ~InList(L.Get(i), I) THEN RETURN FALSE END END;
		RETURN TRUE
	END MiniScope;

	PROCEDURE (c: Ctx) HoleCheck (prem: A.List; concl: Clause): INTEGER, NEW;
	(* частые дыры cvc5, проверяемые по форме: аксиома ite (ite C (= T a) (= T b)), T = (ite C a b);
		чтение после записи: (= (select (store a i e) i) e); (= (select (store a i e) j) (select a j)) при i # j;
		из (not (= (select (store a i e) j) (select a j))) — (= i j) *)
		VAR t, cnd, x, y, st, p: Term;
	BEGIN
		IF ~Unit(concl, t) THEN RETURN hole END;
		IF c.MultSign(t) THEN RETURN ok END;
		IF IsEq(t, x, y) & (MiniScope(x, y) OR MiniScope(y, x)) THEN RETURN ok END;
		IF t.Head("ite") & (t.n = 4) & IsEq(t.k[2], x, y) & IsEq(t.k[3], st, p) & (x = st) & x.Head("ite") & (x.n = 4)
			& (x.k[1] = t.k[1]) & (x.k[2] = y) & (x.k[3] = p) THEN RETURN ok END;
		IF IsEq(t, x, y) & x.Head("select") & (x.n = 3) & x.k[1].Head("store") & (x.k[1].n = 4) THEN
			st := x.k[1];
			IF (x.k[2] = st.k[2]) & (y = st.k[3]) THEN RETURN ok END;
			IF (y = c.L3(c.tSelect, st.k[1], x.k[2])) & c.Distinct(prem, st.k[2], x.k[2]) THEN RETURN ok END
		END;
		IF IsEq(t, x, y) & (prem.len = 1) & Unit(prem.Get(0)(Clause), p) & p.Head("not") & (p.n = 2) & IsEq(p.k[1], st, cnd)
			& st.Head("select") & (st.n = 3) & st.k[1].Head("store") & (st.k[1].n = 4) & (cnd = c.L3(c.tSelect, st.k[1].k[1], st.k[2])) THEN
			IF (x = st.k[1].k[2]) & (y = st.k[2]) OR (y = st.k[1].k[2]) & (x = st.k[2]) THEN RETURN ok END
		END;
		RETURN hole
	END HoleCheck;

	PROCEDURE (c: Ctx) Rare (IN name: ARRAY OF CHAR; args: Term; prem: A.List; concl: Clause): INTEGER, NEW;
		VAR t, e: Term; r: INTEGER;
	BEGIN
		IF ~Unit(concl, t) THEN RETURN bad END;
		e := NIL;
		IF (name = "array-read-over-write") & (args.n = 4) THEN
			e := c.L3(c.tEq, c.L3(c.tSelect, c.L4(c.tStore, args.k[1], args.k[2], args.k[3]), args.k[2]), args.k[3])
		ELSIF (name = "ite-true-cond") & (args.n = 3) THEN e := c.L3(c.tEq, c.L4(c.tIte, c.tTrue, args.k[1], args.k[2]), args.k[1])
		ELSIF (name = "ite-false-cond") & (args.n = 3) THEN e := c.L3(c.tEq, c.L4(c.tIte, c.tFalse, args.k[1], args.k[2]), args.k[2])
		ELSIF (name = "eq-refl") & (args.n = 2) THEN e := c.L3(c.tEq, c.L3(c.tEq, args.k[1], args.k[1]), c.tTrue)
		ELSIF (name = "array-read-over-write2") & (args.n = 5) THEN
			(* (select (store a i e) j) = (select a j) при посылке (= (= i j) false) *)
			IF (prem.len # 1) OR ~Unit(prem.Get(0)(Clause), e) THEN RETURN bad END;
			IF (e # c.L3(c.tEq, c.L3(c.tEq, args.k[2], args.k[3]), c.tFalse)) & (e # c.L2(c.tNot, c.L3(c.tEq, args.k[2], args.k[3]))) THEN RETURN bad END;
			e := c.L3(c.tEq, c.L3(c.tSelect, c.L4(c.tStore, args.k[1], args.k[2], args.k[4]), args.k[3]), c.L3(c.tSelect, args.k[1], args.k[3]))
		END;
		IF e # NIL THEN IF e = t THEN RETURN ok ELSE RETURN bad END END;
		(* шаблоны, при несовпадении которых — семантическая проверка (форма аргументов может отличаться) *)
		IF c.RareTemplate(name, args, prem) = t THEN RETURN ok END;
		IF (name = "arith-mod-over-mod") & c.ModOverMod(t) THEN RETURN ok END;
		(* правила без шаблона: заключение проверяется семантически *)
		r := c.PropAny(prem, concl); IF r = ok THEN RETURN ok END;
		r := c.Arith(prem, concl); IF r = ok THEN RETURN ok END;
		r := c.Evaluate(concl); IF r = ok THEN RETURN ok END;
		r := PolyEq(concl); IF r = ok THEN RETURN ok END;
		RETURN hole
	END Rare;

	(* ---- статистика ---- *)

	PROCEDURE Count (IN rule: ARRAY OF CHAR; res: INTEGER);
		VAR p: ANYPTR; s: Stat;
	BEGIN
		p := stats.Get(rule);
		IF p = NIL THEN NEW(s); stats.Put(rule, s) ELSE s := p(Stat) END;
		INC(s.tot);
		IF res = ok THEN INC(s.ok) ELSIF res = hole THEN INC(s.hole) ELSE INC(s.bad) END
	END Count;

	PROCEDURE ResetStats*;
	BEGIN
		stats := ObvMap.New()
	END ResetStats;

	PROCEDURE Stats* (): Str;
	(** «правило<TAB>всего<TAB>проверено<TAB>дыр<TAB>отвергнуто» по строке на правило *)
		VAR b: ObvStr.Builder; i: INTEGER; key: ObvMap.Key; v: ANYPTR; x: LONGINT; s: Stat;
	BEGIN
		b := ObvStr.NewBuilder();
		FOR i := 0 TO stats.Slots() - 1 DO
			IF stats.At(i, key, v, x) THEN
				s := v(Stat);
				b.Add(key^); b.Char(09X); b.Int(s.tot); b.Char(09X); b.Int(s.ok); b.Char(09X); b.Int(s.hole); b.Char(09X); b.Int(s.bad); b.Char(0AX)
			END
		END;
		RETURN b.Done()
	END Stats;

	(* ---- доказательство ---- *)

	PROCEDURE ClauseOf (t: Term): Clause;
		VAR cl: Clause; i: INTEGER;
	BEGIN
		NEW(cl);
		IF t.Head("cl") THEN
			cl.n := t.n - 1; NEW(cl.l, t.n);
			FOR i := 1 TO t.n - 1 DO cl.l[i - 1] := t.k[i] END
		ELSE cl.n := 1; NEW(cl.l, 1); cl.l[0] := t
		END;
		RETURN cl
	END ClauseOf;

	PROCEDURE Subset (a, b: Clause): BOOLEAN;
	(* каждый литерал a есть в b (b — ослабление a) *)
		VAR i, j: INTEGER; f: BOOLEAN;
	BEGIN
		FOR i := 0 TO a.n - 1 DO f := FALSE; FOR j := 0 TO b.n - 1 DO IF a.l[i] = b.l[j] THEN f := TRUE END END; IF ~f THEN RETURN FALSE END END;
		RETURN TRUE
	END Subset;

	PROCEDURE Mentions (cl: Clause; s: Scope): BOOLEAN;
	(* дизъюнкция содержит имя переменной якоря s (хоть где — с запасом) *)
		VAR i, j: INTEGER; v: Term;
	BEGIN
		FOR j := 0 TO s.vars.len - 1 DO
			v := s.vars.Get(j)(Term);
			FOR i := 0 TO cl.n - 1 DO IF Occurs(cl.l[i], v.k[0].atom^) THEN RETURN TRUE END END
		END;
		RETURN FALSE
	END Mentions;

	PROCEDURE (c: Ctx) Lookup (IN id: ARRAY OF CHAR; OUT cl: Clause; OUT barrier: BOOLEAN): BOOLEAN, NEW;
	(* шаг из текущей или объемлющей области. Снаружи подвывода bind можно брать только дизъюнкцию без
		его переменных: тогда равенство под связыванием верно при любом их значении; иначе barrier *)
		VAR s, t: Scope; p: ANYPTR;
	BEGIN
		s := c.top; barrier := FALSE; cl := NIL;
		WHILE s # NIL DO
			p := s.steps.Get(id);
			IF p # NIL THEN
				cl := p(Clause); t := c.top;
				WHILE t # s DO IF t.bind & (~t.identity OR Mentions(cl, t)) THEN barrier := TRUE END; t := t.up END;
				RETURN TRUE
			END;
			s := s.up
		END;
		RETURN FALSE
	END Lookup;

	PROCEDURE (c: Ctx) Push (anchor: Str; args: Term), NEW;
		VAR s: Scope; i: INTEGER; a: Term;
	BEGIN
		NEW(s); s.anchor := anchor; s.steps := ObvMap.New(); s.assumes := A.NewNames(); s.asmTerms := A.NewList();
		s.vars := A.NewList(); s.last := NIL; s.up := c.top; s.bind := args # NIL; s.identity := TRUE;
		s.snames := A.NewNames(); s.svals := NIL; IF args # NIL THEN NEW(s.svals, args.n + 1) END;
		IF args # NIL THEN
			FOR i := 0 TO args.n - 1 DO
				a := args.k[i];
				IF a.Head(":=") & (a.n = 3) THEN
					IF ~((a.k[1].atom = NIL) & (a.k[1].n = 2) & (a.k[1].k[0] = a.k[2]) OR (a.k[1] = a.k[2])) THEN
						s.identity := FALSE;
						IF (a.k[1].atom = NIL) & (a.k[1].n = 2) & (a.k[1].k[0].atom # NIL) THEN
							s.svals[s.snames.len] := a.k[2]; s.snames.Add(a.k[1].k[0].atom)
						ELSE s.snames.Add(ObvStr.New(" "))	(* не переменная — подстановка не разбирается *)
						END
					END
				ELSIF (a.atom = NIL) & (a.n = 2) & (a.k[0].atom # NIL) THEN s.vars.Add(a); c.RegVar(a.k[0].atom^, a.k[1])
				ELSE s.identity := FALSE
				END
			END
		END;
		c.top := s
	END Push;

	PROCEDURE (c: Ctx) Bind (s: Scope; concl: Clause): INTEGER, NEW;
	(* (= (Q B φ) (Q B ψ)) из (= φ ψ) подвывода с тождественной подстановкой переменных B *)
		VAR t, l, r, inner, a, b: Term; i: INTEGER;
	BEGIN
		IF ~s.identity THEN RETURN hole END;
		IF ~Unit(concl, t) OR ~IsEq(t, l, r) OR (s.last = NIL) OR ~Unit(s.last, inner) OR ~IsEq(inner, a, b) THEN RETURN bad END;
		IF ~(l.Head("forall") OR l.Head("exists")) OR (l.n # 3) OR (r.n # 3) OR (r.k[0] # l.k[0]) THEN RETURN hole END;
		IF (l.k[1] # r.k[1]) OR (l.k[1].n # s.vars.len) THEN RETURN hole END;
		FOR i := 0 TO s.vars.len - 1 DO IF l.k[1].k[i] # s.vars.Get(i)(Term) THEN RETURN hole END END;
		IF (l.k[2] = a) & (r.k[2] = b) THEN RETURN ok END;
		RETURN bad
	END Bind;

	PROCEDURE (c: Ctx) CtxRefl (s: Scope; e: Term): BOOLEAN, NEW;
	(* e = (= a b) верно в контексте подстановки s: a[σ] совпадает с b (только подстановка самого s, объемлющие —
		тождественные, без захвата) *)
		VAR a, b, u: Term; capture: BOOLEAN; t: Scope; i: INTEGER;
	BEGIN
		IF ~IsEq(e, a, b) OR (s.snames.len = 0) THEN RETURN FALSE END;
		FOR i := 0 TO s.snames.len - 1 DO IF s.svals[i] = NIL THEN RETURN FALSE END END;
		t := s.up; WHILE t # NIL DO IF ~t.identity THEN RETURN FALSE END; t := t.up END;
		capture := FALSE; u := c.Subst(a, s.snames, s.svals, capture);
		RETURN ~capture & (u = b)
	END CtxRefl;

	PROCEDURE (c: Ctx) Sko (s: Scope; concl: Clause; forall: BOOLEAN): INTEGER, NEW;
	(* sko_forall / sko_exists (Alethe): (= (Q ((x S)) φ) ψ) из подвывода с подстановкой x := (choice ((x S)) ¬φ)
		(у exists — (choice ((x S)) φ)), последний шаг которого — (= φ ψ) в контексте, т. е. φ[σ] = ψ (проверяется
		заново, не по правилам подвывода). Одна переменная; иначе — дыра *)
		VAR t, l, r, inner, a, b, body, want: Term;
	BEGIN
		IF ~Unit(concl, t) OR ~IsEq(t, l, r) THEN RETURN bad END;
		IF (s.snames.len # 1) OR (s.vars.len # 0) OR (s.svals[0] = NIL) OR (s.last = NIL) OR ~Unit(s.last, inner) OR ~IsEq(inner, a, b) THEN RETURN hole END;
		IF forall & ~l.Head("forall") OR ~forall & ~l.Head("exists") OR (l.n # 3) OR (l.k[1].atom # NIL) OR (l.k[1].n # 1) THEN RETURN bad END;
		IF (l.k[1].k[0].atom # NIL) OR (l.k[1].k[0].n # 2) OR (l.k[1].k[0].k[0].atom = NIL) OR (l.k[1].k[0].k[0].atom^ # s.snames.Get(0)^) THEN RETURN bad END;
		body := l.k[2];
		IF forall THEN want := c.L3(c.Atom("choice"), l.k[1], c.L2(c.tNot, body)) ELSE want := c.L3(c.Atom("choice"), l.k[1], body) END;
		IF s.svals[0] # want THEN RETURN bad END;	(* выбор — не свидетель отрицания тела *)
		IF (a # body) OR (b # r) THEN RETURN bad END;
		IF c.CtxRefl(s, inner) THEN RETURN ok END;
		RETURN hole
	END Sko;

	PROCEDURE (c: Ctx) Subproof (s: Scope; concl: Clause; dis: Term): INTEGER, NEW;
		VAR want: Clause; i, j, n: INTEGER; f: BOOLEAN;
	BEGIN
		IF s.bind OR (s.last = NIL) THEN RETURN bad END;
		IF (dis = NIL) THEN n := 0 ELSE n := dis.n END;
		IF n # s.assumes.len THEN RETURN bad END;
		FOR i := 0 TO n - 1 DO	(* снимаются ровно допущения подвывода *)
			f := FALSE;
			FOR j := 0 TO n - 1 DO IF (dis.k[i].atom # NIL) & (dis.k[i].atom^ = s.assumes.Get(j)^) THEN f := TRUE END END;
			IF ~f THEN RETURN bad END
		END;
		NEW(want); want.n := n + s.last.n; NEW(want.l, want.n + 1);
		FOR i := 0 TO n - 1 DO want.l[i] := c.L2(c.tNot, s.asmTerms.Get(i)(Term)) END;
		FOR i := 0 TO s.last.n - 1 DO want.l[n + i] := s.last.l[i] END;
		IF Subset(want, concl) THEN RETURN ok END;	(* cvc5 пишет false вместо пустой последней дизъюнкции *)
		RETURN bad
	END Subproof;

	PROCEDURE (c: Ctx) CheckStep (IN rule: ARRAY OF CHAR; args, dis: Term; prem: A.List; concl: Clause; closed: Scope; OUT label: Str): INTEGER, NEW;
		VAR r: INTEGER; nm: Str; t: Term;
	BEGIN
		label := ObvStr.New(rule);
		IF closed # NIL THEN
			IF rule = "subproof" THEN RETURN c.Subproof(closed, concl, dis)
			ELSIF rule = "bind" THEN RETURN c.Bind(closed, concl)
			ELSIF rule = "sko_forall" THEN RETURN c.Sko(closed, concl, TRUE)
			ELSIF rule = "sko_exists" THEN RETURN c.Sko(closed, concl, FALSE)
			ELSE RETURN hole
			END
		END;
		IF (rule = "resolution") OR (rule = "th_resolution") OR (rule = "contraction") OR (rule = "reordering")
			OR (rule = "and") OR (rule = "or") OR (rule = "not_and") OR (rule = "not_or") OR (rule = "implies")
			OR (rule = "not_implies1") OR (rule = "not_implies2") OR (rule = "equiv1") OR (rule = "equiv2")
			OR (rule = "not_equiv1") OR (rule = "not_equiv2") OR (rule = "ite1") OR (rule = "ite2") OR (rule = "not_ite1")
			OR (rule = "not_ite2") OR (rule = "xor1") OR (rule = "xor2") OR (rule = "not_xor1") OR (rule = "not_xor2")
			OR (rule = "and_pos") OR (rule = "and_neg") OR (rule = "or_pos") OR (rule = "or_neg") OR (rule = "implies_pos")
			OR (rule = "implies_neg1") OR (rule = "implies_neg2") OR (rule = "equiv_pos1") OR (rule = "equiv_pos2")
			OR (rule = "equiv_neg1") OR (rule = "equiv_neg2") OR (rule = "ite_pos1") OR (rule = "ite_pos2")
			OR (rule = "ite_neg1") OR (rule = "ite_neg2") OR (rule = "xor_pos1") OR (rule = "xor_pos2") OR (rule = "xor_neg1")
			OR (rule = "xor_neg2") OR (rule = "not_not") OR (rule = "false") OR (rule = "true") OR (rule = "tautology")
			OR (rule = "weakening") OR (rule = "duplicated_literals") THEN
			RETURN c.PropAny(prem, concl)
		ELSIF (rule = "equiv_simplify") OR (rule = "implies_simplify") OR (rule = "not_simplify") OR (rule = "and_simplify")
			OR (rule = "or_simplify") OR (rule = "bool_simplify") OR (rule = "ite_simplify") OR (rule = "connective_def")
			OR (rule = "ac_simp") OR (rule = "comp_simplify") THEN
			r := c.PropAny(prem, concl); IF r = ok THEN RETURN ok END;
			r := c.Arith(prem, concl); IF r = ok THEN RETURN ok END;
			RETURN hole
		ELSIF rule = "refl" THEN
			IF Unit(concl, t) & t.Head("=") & (t.n = 3) & (t.k[1] = t.k[2]) THEN RETURN ok END;
			IF ~c.top.identity THEN	(* refl под подстановкой сколемизации: a[σ] = b *)
				IF Unit(concl, t) & c.CtxRefl(c.top, t) THEN RETURN ok END;
				RETURN hole
			END;
			RETURN bad
		ELSIF rule = "symm" THEN RETURN Symm(prem, concl, FALSE)
		ELSIF rule = "not_symm" THEN RETURN Symm(prem, concl, TRUE)
		ELSIF rule = "trans" THEN RETURN Trans(prem, concl)
		ELSIF rule = "cong" THEN RETURN Cong(prem, concl)
		ELSIF rule = "eq_reflexive" THEN
			IF Unit(concl, t) & t.Head("=") & (t.n = 3) & (t.k[1] = t.k[2]) THEN RETURN ok END;
			RETURN bad
		ELSIF rule = "eq_symmetric" THEN RETURN c.PropAny(prem, concl)	(* (= (= a b) (= b a)) — не пропозиционально *)
		ELSIF rule = "eq_transitive" THEN RETURN EqTransitive(concl)
		ELSIF rule = "eq_congruent" THEN RETURN c.EqCongruent(concl, FALSE)
		ELSIF rule = "eq_congruent_pred" THEN RETURN c.EqCongruent(concl, TRUE)
		ELSIF (rule = "la_generic") OR (rule = "la_disequality") OR (rule = "la_tautology") OR (rule = "la_mult_pos")
			OR (rule = "la_mult_neg") OR (rule = "la_rw_eq") OR (rule = "lia_generic") OR (rule = "poly_simp")
			OR (rule = "poly_simp_rel") OR (rule = "la_totality") THEN
			r := c.Arith(prem, concl);
			IF (r # ok) & (rule = "poly_simp") THEN r := PolyEq(concl) END;
			IF (r # ok) & ((rule = "la_mult_pos") OR (rule = "la_mult_neg")) THEN r := c.LaMult(concl, rule = "la_mult_pos") END;
			RETURN r
		ELSIF rule = "evaluate" THEN
			r := c.Evaluate(concl); IF r # hole THEN RETURN r END;
			RETURN c.Arith(prem, concl)
		ELSIF rule = "forall_inst" THEN RETURN c.ForallInst(concl, args)
		ELSIF rule = "qnt_join" THEN RETURN QntJoin(concl)
		ELSIF rule = "qnt_rm_unused" THEN RETURN QntRmUnused(concl)
		ELSIF rule = "rare_rewrite" THEN
			IF (args = NIL) OR (args.n < 1) OR (args.k[0].atom = NIL) THEN RETURN hole END;
			nm := args.k[0].atom; nm := ObvStr.Sub(nm^, 1, ObvStr.Len(nm^) - 2);
			label := ObvStr.New("rare_rewrite " + nm^);
			RETURN c.Rare(nm^, args, prem, concl)
		ELSIF rule = "hole" THEN
			(* дыра cvc5: принимается, только если CP сам проверил заключение (тавтология, арифметика,
				аксиомы массивов и ite); иначе — дыра *)
			IF (args # NIL) & (args.n >= 1) & (args.k[0].atom # NIL) THEN nm := args.k[0].atom; label := ObvStr.New("hole " + nm^)
			ELSE nm := NIL; label := ObvStr.New("hole")
			END;
			r := c.HoleCheck(prem, concl); IF r = ok THEN RETURN ok END;
			r := c.PropAny(prem, concl); IF r = ok THEN RETURN ok END;
			r := c.Arith(prem, concl); IF r = ok THEN RETURN ok END;
			RETURN hole
		END;
		RETURN hole
	END CheckStep;

	PROCEDURE CheckText* (IN problem, proof: ARRAY OF CHAR): INTEGER;
	(** проверка доказательства proof запроса problem: checked, holey, rejected, unparsed; пояснение — detail *)
		VAR c: Ctx; cmds: A.List; i, j, res, status, nholes: INTEGER; t, kw, args, dis, prems: Term;
			id, rule, label, firstHole: Str; cl, p: Clause; prem: A.List; barrier: BOOLEAN; closed: Scope; last: Clause;
			b: ObvStr.Builder;
	BEGIN
		IF stats = NIL THEN ResetStats END;
		c := NewCtx(); c.LoadProblem(problem);
		cmds := c.Parse(proof);
		IF (cmds.len = 1) & (cmds.Get(0)(Term).atom = NIL) & (cmds.Get(0)(Term).n > 0) & (cmds.Get(0)(Term).k[0].atom = NIL) THEN
			t := cmds.Get(0)(Term); cmds := A.NewList(); FOR i := 0 TO t.n - 1 DO cmds.Add(t.k[i]) END
		END;
		steps := cmds.len; detail := NIL;
		IF cmds.len = 0 THEN detail := ObvStr.New("empty proof"); RETURN unparsed END;
		c.top := NIL; c.Push(ObvStr.New(""), NIL);
		status := checked; nholes := 0; firstHole := NIL; last := NIL;
		FOR i := 0 TO cmds.len - 1 DO
			t := cmds.Get(i)(Term);
			IF (t.atom # NIL) OR (t.n < 2) OR (t.k[0].atom = NIL) THEN detail := ObvStr.New("malformed command"); RETURN unparsed END;
			IF t.Head("anchor") THEN
				args := NIL; id := NIL; j := 1;
				WHILE j + 1 < t.n DO
					kw := t.k[j];
					IF kw.Is(":step") & (t.k[j + 1].atom # NIL) THEN id := t.k[j + 1].atom
					ELSIF kw.Is(":args") THEN args := t.k[j + 1]
					END;
					INC(j, 2)
				END;
				IF id = NIL THEN detail := ObvStr.New("anchor without :step"); RETURN unparsed END;
				c.Push(id, args)
			ELSIF t.Head("assume") & (t.n = 3) & (t.k[1].atom # NIL) THEN
				id := t.k[1].atom; cl := ClauseOf(t.k[2]); cl.n := 1; NEW(cl.l, 1); cl.l[0] := t.k[2];
				IF c.top.up = NIL THEN
					IF ~c.accepted.Has(Key(t.k[2])^) THEN
						Count("assume", hole); INC(nholes); IF status = checked THEN status := holey END;
						IF firstHole = NIL THEN firstHole := ObvStr.New("assumption " + id^ + " is not an assertion of the query") END
					ELSE Count("assume", ok)
					END
				ELSIF c.top.bind THEN
					Count("assume", hole); INC(nholes); IF status = checked THEN status := holey END;
					IF firstHole = NIL THEN firstHole := ObvStr.New("assumption inside bind") END
				ELSE c.top.assumes.Add(id); c.top.asmTerms.Add(t.k[2])
				END;
				c.top.steps.Put(id^, cl); c.top.last := cl; last := cl
			ELSIF t.Head("step") & (t.n >= 3) & (t.k[1].atom # NIL) THEN
				id := t.k[1].atom; cl := ClauseOf(t.k[2]); rule := NIL; args := NIL; dis := NIL; prems := NIL; j := 3;
				WHILE j + 1 < t.n DO
					kw := t.k[j];
					IF kw.Is(":rule") THEN rule := t.k[j + 1].atom
					ELSIF kw.Is(":premises") THEN prems := t.k[j + 1]
					ELSIF kw.Is(":args") THEN args := t.k[j + 1]
					ELSIF kw.Is(":discharge") THEN dis := t.k[j + 1]
					END;
					INC(j, 2)
				END;
				IF rule = NIL THEN detail := ObvStr.New("step " + id^ + " without :rule"); RETURN unparsed END;
				closed := NIL;
				IF (c.top.up # NIL) & (c.top.anchor^ = id^) THEN closed := c.top; c.top := c.top.up END;
				prem := A.NewList(); barrier := FALSE; res := ok;
				IF prems # NIL THEN
					FOR j := 0 TO prems.n - 1 DO
						IF (prems.k[j].atom = NIL) OR ~c.Lookup(prems.k[j].atom^, p, barrier) THEN
							detail := ObvStr.New("step " + id^ + ": unknown premise"); RETURN rejected
						END;
						IF barrier THEN res := hole END;
						prem.Add(p)
					END
				END;
				IF res = ok THEN res := c.CheckStep(rule^, args, dis, prem, cl, closed, label)
				ELSE label := ObvStr.New(rule^ + " (premise outside bind)")
				END;
				Count(label^, res);
				IF res = bad THEN
					detail := ObvStr.New("step " + id^ + " (" + label^ + ") does not follow"); RETURN rejected
				ELSIF res = hole THEN
					INC(nholes); IF status = checked THEN status := holey END;
					IF firstHole = NIL THEN firstHole := ObvStr.New(label^ + " at " + id^) END
				END;
				c.top.steps.Put(id^, cl); c.top.last := cl; last := cl
			ELSE detail := ObvStr.New("unknown command"); RETURN unparsed
			END
		END;
		IF (c.top.up # NIL) OR (last = NIL) OR (last.n # 0) THEN
			detail := ObvStr.New("proof does not end with the empty clause"); RETURN rejected
		END;
		b := ObvStr.NewBuilder();
		IF status = checked THEN b.Add("CP: valid ("); b.Int(cmds.len); b.Add(" steps)")
		ELSE b.Add("CP: valid with "); b.Int(nholes); b.Add(" unchecked step(s), first: "); b.AddStr(firstHole)
		END;
		IF detail = NIL THEN detail := b.Done() END;
		RETURN status
	END CheckText;

BEGIN
	stats := NIL; gen0 := 0; detail := NIL; steps := 0
END ObvAlethe.
