MODULE ObvLemmaProve;
(** Поиск доказательств лемм для ядра CP (TASK.md 14.4) — вне доверенной базы:
	только применяет правила ObvLemmaKernel; лемма доказана, если ядро закрыло корень.

	Порядок попыток: (1) снять кванторы и посылки (Intro), лист; (2) на каждом уровне
	forall (изнутри наружу) — индукция: по рекурсивному вызову F(ā) цели (мера — мера F
	из ObvVc.MeasureOf над ā, примеры — рекурсивные вызовы тела F), затем по каждой
	целой переменной x (мера x, пример x-1) и паре (x, y) (мера y-x, примеры y-1, x+1);
	после индукции — Intro, развёртка вызовов F цели и лист.
	Если лист не закрылся: развёртка второго уровня (вызовы в равенствах развёртки), затем обобщение
	(TASK.md открытая задача 9) — Cases по сравнениям гипотезы индукции; в ветке, где она неприменима, общий
	не-переменный рекурсивный аргумент e пары вызовов F(..e..) заменяется новой переменной (Generalize, Cut,
	лемма доказывается индукцией в контексте, суженном Weaken). Конъюнкции гипотез с кванторами — AndE.
	Лист: Arith; затем с примерами кванторных гипотез (термы — целые константы и индексы
	select), нормализацией произведений (NormEq) и конгруэнциями пар вызовов (Congr). *)

	IMPORT ObvStr, ObvMap, A := ObvAst, X := ObvSexp, S := ObvSmt, K := ObvLemmaKernel, Vc := ObvVc;

	CONST
		maxInst = 24; maxCongr = 16; maxUnfold2 = 8;

	TYPE
		Str = ObvStr.Str;

	VAR
		lastMethod: Str;
		bld: S.SmtBuilder;	(* построитель текущей леммы (меры и тела функций) *)
		genDepth: INTEGER;	(* вложенность обобщения (не больше 1) *)
		genUsed: BOOLEAN;	(* доказательство использовало обобщение *)

	PROCEDURE Cat (a: Str; IN b: ARRAY OF CHAR): Str;
		VAR s: ObvStr.Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.AddStr(a); s.Add(b); RETURN s.Done()
	END Cat;

	PROCEDURE Head (t: X.Node): Str;
	BEGIN
		IF (t.atom = NIL) & (t.Len() >= 1) & (t.Kid(0).atom # NIL) THEN RETURN t.Kid(0).atom END;
		RETURN NIL
	END Head;

	PROCEDURE IsQuant (t: X.Node): BOOLEAN;
		VAR h: Str;
	BEGIN
		h := Head(t);
		RETURN (h # NIL) & ((h^ = "forall") OR (h^ = "exists"))
	END IsQuant;

	PROCEDURE AddUnique (l: A.List; seen: ObvMap.Map; t: X.Node);
		VAR s: Str;
	BEGIN
		s := X.ToStr(t);
		IF ~seen.Has(s^) THEN seen.Put(s^, NIL); l.Add(t) END
	END AddUnique;

	PROCEDURE Calls (t: X.Node; r: K.Root; IN only: ARRAY OF CHAR; out: A.List; seen: ObvMap.Map);
	(* вызовы функций построителя и select вне кванторов (only # "" — только эта голова) *)
		VAR h: Str; i: INTEGER;
	BEGIN
		IF (t.atom # NIL) OR IsQuant(t) THEN RETURN END;
		h := Head(t);
		FOR i := 1 TO t.Len() - 1 DO Calls(t.Kid(i), r, only, out, seen) END;
		IF (h # NIL) & ((only = "") & ((h^ = "select") OR r.IsFun(h^)) OR (only # "") & (h^ = only)) THEN AddUnique(out, seen, t) END
	END Calls;

	PROCEDURE Sel (t: X.Node; out: A.List);
		VAR i: INTEGER;
	BEGIN
		IF (t.atom # NIL) OR IsQuant(t) THEN RETURN END;
		FOR i := 0 TO t.Len() - 1 DO Sel(t.Kid(i), out) END;
		IF t.HeadIs("select") THEN out.Add(t) END
	END Sel;

	PROCEDURE Products (t: X.Node; out: A.List; seen: ObvMap.Map);
		VAR h: Str; i: INTEGER;
	BEGIN
		IF (t.atom # NIL) OR IsQuant(t) THEN RETURN END;
		FOR i := 1 TO t.Len() - 1 DO Products(t.Kid(i), out, seen) END;
		h := Head(t);
		IF (h # NIL) & (h^ = "*") THEN AddUnique(out, seen, t) END
	END Products;

	PROCEDURE Canon (t: X.Node): X.Node;
	(* произведение с множителями по возрастанию текста *)
		VAR r: X.Node; ks: POINTER TO ARRAY OF X.Node; i, j, n: INTEGER; x: X.Node;
	BEGIN
		n := t.Len() - 1; NEW(ks, n);
		FOR i := 0 TO n - 1 DO ks[i] := t.Kid(i + 1) END;
		FOR i := 1 TO n - 1 DO
			j := i; x := ks[i];
			WHILE (j > 0) & (X.ToStr(x)^ < X.ToStr(ks[j - 1])^) DO ks[j] := ks[j - 1]; DEC(j) END;
			ks[j] := x
		END;
		r := X.List(); r.Add(X.AtomS("*")); FOR i := 0 TO n - 1 DO r.Add(ks[i]) END;
		RETURN r
	END Canon;

	PROCEDURE SubstVars (t: X.Node; names: A.Names; vals: A.List): X.Node;
	(* подстановка (без кванторов в t — тела мер и аргументы) *)
		VAR i: INTEGER; r: X.Node;
	BEGIN
		IF t.atom # NIL THEN
			FOR i := 0 TO names.len - 1 DO IF t.atom^ = names.Get(i)^ THEN RETURN vals.Get(i)(X.Node) END END;
			RETURN t
		END;
		r := X.List(); FOR i := 0 TO t.Len() - 1 DO r.Add(SubstVars(t.Kid(i), names, vals)) END;
		RETURN r
	END SubstVars;

	PROCEDURE Useful (h, t: X.Node; known: ObvMap.Map): BOOLEAN;
	(* пример forall x. B при x := t полезен, если все select в B[t] уже встречаются *)
		VAR b: X.Node; l, v: A.List; names: A.Names; i: INTEGER;
	BEGIN
		b := h.Kid(2); names := A.NewNames(); names.Add(h.Kid(1).Kid(0).Kid(0).atom); v := A.NewList(); v.Add(t);
		b := SubstVars(b, names, v); l := A.NewList(); Sel(b, l);
		FOR i := 0 TO l.len - 1 DO IF ~known.Has(X.ToStr(l.Get(i)(X.Node))^) THEN RETURN FALSE END END;
		RETURN l.len > 0
	END Useful;

	PROCEDURE Leaf (g: K.Goal; r: K.Root): BOOLEAN;
		VAR g2: K.Goal; i, j, a, b, n, cnt: INTEGER; terms, calls, prods, tl: A.List; seen: ObvMap.Map; h, t, bd: X.Node;
			nm, srt: Str; c: X.Node; known: ObvMap.Map;
	BEGIN
		IF K.Arith(g) THEN RETURN TRUE END;
		(* целые термы-кандидаты: константы Int и индексы select *)
		terms := A.NewList(); seen := ObvMap.New();
		FOR i := 0 TO g.NConsts() - 1 DO g.Const(i, nm, srt); IF srt^ = "Int" THEN AddUnique(terms, seen, X.Atom(nm)) END END;
		calls := A.NewList();
		FOR i := 0 TO g.NHyps() - 1 DO Calls(g.Hyp(i), r, "select", calls, ObvMap.New()) END;
		Calls(g.Target(), r, "select", calls, ObvMap.New());
		known := ObvMap.New();
		FOR i := 0 TO calls.len - 1 DO AddUnique(terms, seen, calls.Get(i)(X.Node).Kid(2)); known.Put(X.ToStr(calls.Get(i)(X.Node))^, NIL) END;
		g2 := g; cnt := 0; n := g.NHyps();
		FOR i := 0 TO n - 1 DO
			h := g.Hyp(i);
			WHILE h.HeadIs("!") DO h := h.Kid(1) END;
			IF h.HeadIs("forall") & (h.Kid(1).Len() = 1) & h.Kid(1).Kid(0).Kid(1).Is("Int") THEN
				j := 0;
				WHILE (j < terms.len) & (cnt < maxInst) & (g2 # NIL) DO
					IF Useful(h, terms.Get(j)(X.Node), known) THEN tl := A.NewList(); tl.Add(terms.Get(j)); g2 := K.Inst(g2, i, tl); INC(cnt) END;
					INC(j)
				END
			ELSIF h.HeadIs("forall") & (h.Kid(1).Len() = 2) & h.Kid(1).Kid(0).Kid(1).Is("Int") & h.Kid(1).Kid(1).Kid(1).Is("Int") THEN
				a := 0;
				WHILE (a < terms.len) & (cnt < maxInst) & (g2 # NIL) DO
					b := 0;
					WHILE (b < terms.len) & (cnt < maxInst) & (g2 # NIL) DO
						tl := A.NewList(); tl.Add(terms.Get(a)); tl.Add(terms.Get(b)); g2 := K.Inst(g2, i, tl); INC(cnt); INC(b)
					END;
					INC(a)
				END
			END
		END;
		IF g2 = NIL THEN g2 := g END;
		(* произведения — к нормальной форме *)
		prods := A.NewList(); seen := ObvMap.New();
		FOR i := 0 TO g2.NHyps() - 1 DO Products(g2.Hyp(i), prods, seen) END;
		Products(g2.Target(), prods, seen);
		FOR i := 0 TO prods.len - 1 DO
			t := prods.Get(i)(X.Node); c := Canon(t);
			IF X.ToStr(c)^ # X.ToStr(t)^ THEN bd := t; h := g2.Target(); g := K.NormEq(g2, bd, c); IF g # NIL THEN g2 := g END END
		END;
		IF (cnt > 0) OR (prods.len > 0) THEN IF K.Arith(g2) THEN RETURN TRUE END END;
		(* конгруэнции пар вызовов с одной головой *)
		calls := A.NewList(); seen := ObvMap.New();
		FOR i := 0 TO g2.NHyps() - 1 DO
			h := g2.Hyp(i); WHILE h.HeadIs("!") DO h := h.Kid(1) END;
			Calls(h, r, "", calls, seen)
		END;
		Calls(g2.Target(), r, "", calls, seen);
		cnt := 0;
		FOR a := 0 TO calls.len - 1 DO
			FOR b := a + 1 TO calls.len - 1 DO
				h := calls.Get(a)(X.Node); t := calls.Get(b)(X.Node);
				IF (cnt < maxCongr) & (Head(h)^ = Head(t)^) & (h.Len() = t.Len()) & (h.Len() >= 2) & X.Equal(h.Kid(1), t.Kid(1)) THEN
					g := K.Congr(g2, h, t); IF g # NIL THEN g2 := g; INC(cnt) END
				END
			END
		END;
		RETURN (cnt > 0) & K.Arith(g2)
	END Leaf;

	PROCEDURE HasQuant (t: X.Node): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF t.atom # NIL THEN RETURN FALSE END;
		IF IsQuant(t) THEN RETURN TRUE END;
		FOR i := 0 TO t.Len() - 1 DO IF HasQuant(t.Kid(i)) THEN RETURN TRUE END END;
		RETURN FALSE
	END HasQuant;

	PROCEDURE SplitHyps (g: K.Goal): K.Goal;
	(* конъюнкции гипотез с кванторами — на части (AndE): примеры кванторов берёт лист *)
		VAR i: INTEGER; h: X.Node; n: K.Goal;
	BEGIN
		i := 0;
		WHILE i < g.NHyps() DO
			h := g.Hyp(i); WHILE h.HeadIs("!") DO h := h.Kid(1) END;
			IF h.HeadIs("and") & HasQuant(h) THEN n := K.AndE(g, i); IF n # NIL THEN g := n END END;
			INC(i)
		END;
		RETURN g
	END SplitHyps;

	PROCEDURE IntroAll (g: K.Goal; stages: A.List): K.Goal;
	(* Intro до упора; stages — цели перед каждым forall *)
		VAR n: K.Goal;
	BEGIN
		LOOP
			IF (stages # NIL) & g.Target().HeadIs("forall") THEN stages.Add(g) END;
			n := K.Intro(g); IF n = NIL THEN RETURN SplitHyps(g) END;
			g := n
		END
	END IntroAll;

	PROCEDURE ^ ByCalls (g: K.Goal; r: K.Root; b: S.SmtBuilder): BOOLEAN;

	PROCEDURE Replace (t: X.Node; j: INTEGER; v: X.Node): X.Node;
		VAR n: X.Node; i: INTEGER;
	BEGIN
		n := X.List(); FOR i := 0 TO t.Len() - 1 DO IF i = j THEN n.Add(v) ELSE n.Add(t.Kid(i)) END END;
		RETURN n
	END Replace;

	PROCEDURE Generalize (g: K.Goal; r: K.Root; lo, hi: INTEGER): BOOLEAN;
	(* обобщение (в духе Бойера — Мура): у пары вызовов F(..e..) и F(..e..) с общим не-переменным термом e
		в рекурсивной позиции e заменяется новой переменной t с ограничением e <= t (или t <= e);
		лемма forall t. ограничение => (= F(..t..) F(..t..)) вводится Cut, доказывается индукцией по мере F,
		затем её пример при t := e — лист исходной цели *)
		VAR calls, recs, tl: A.List; seen: ObvMap.Map; i, a, b, j, d: INTEGER; h, ca, cb, e, tv, lm, bnd, rc: X.Node;
			f: S.FunDef; lem, rest, g2: K.Goal; srt: Str; ok, rec: BOOLEAN; keep: POINTER TO ARRAY OF BOOLEAN;
	BEGIN
		calls := A.NewList(); seen := ObvMap.New();
		FOR i := 0 TO g.NHyps() - 1 DO h := g.Hyp(i); WHILE h.HeadIs("!") DO h := h.Kid(1) END; Calls(h, r, "", calls, seen) END;
		Calls(g.Target(), r, "", calls, seen);
		tv := X.AtomS("gen_t");
		FOR a := 0 TO calls.len - 1 DO
			FOR b := a + 1 TO calls.len - 1 DO
				ca := calls.Get(a)(X.Node); cb := calls.Get(b)(X.Node);
				IF ~ca.HeadIs("select") & (Head(ca)^ = Head(cb)^) & (ca.Len() = cb.Len()) THEN
					f := bld.Fun(Head(ca)^);
					IF (f # NIL) & (f.fnames.len = ca.Len() - 1) THEN
						recs := A.NewList(); Calls(X.ParseOne(f.body^), r, f.name^, recs, ObvMap.New());
						FOR j := 1 TO ca.Len() - 1 DO
							e := ca.Kid(j); rec := FALSE;
							FOR i := 0 TO recs.len - 1 DO
								rc := recs.Get(i)(X.Node); IF ~rc.Kid(j).Is(f.fnames.Get(j - 1)^) THEN rec := TRUE END
							END;
							srt := g.SortOf(e);
							IF rec & (e.atom = NIL) & X.Equal(e, cb.Kid(j)) & (srt # NIL) & (srt^ = "Int") THEN
								FOR d := 0 TO 1 DO
									IF d = 0 THEN bnd := X.L3(X.AtomS("<="), e, tv) ELSE bnd := X.L3(X.AtomS("<="), tv, e) END;
									lm := X.List(); lm.Add(X.AtomS("forall")); h := X.List(); h.Add(X.L2(tv, X.AtomS("Int"))); lm.Add(h);
									lm.Add(X.L3(X.AtomS("=>"), bnd, X.L3(X.AtomS("="), Replace(ca, j, tv), Replace(cb, j, tv))));
									K.Cut(g, lm, lem, rest);
									IF lem # NIL THEN
										(* лемма — в чистом контексте: гипотезы самой цели (lo..hi-1) и разбор случая (последняя) *)
										NEW(keep, lem.NHyps()); FOR i := 0 TO lem.NHyps() - 1 DO keep[i] := (i >= lo) & (i < hi) OR (i = lem.NHyps() - 1) END;
										lem := K.Weaken(lem, keep^);
										IF lem # NIL THEN
										INC(genDepth); ok := ByCalls(lem, r, bld); DEC(genDepth);
										IF ok THEN
											tl := A.NewList(); tl.Add(e); g2 := K.Inst(rest, rest.NHyps() - 1, tl);
											IF (g2 # NIL) & Leaf(g2, r) THEN genUsed := TRUE; RETURN TRUE END
										END
										END
									END
								END
							END
						END
					END
				END
			END
		END;
		RETURN FALSE
	END Generalize;

	PROCEDURE Atoms (t: X.Node; g: K.Goal; out: A.List; seen: ObvMap.Map);
	(* сравнения целых вне кванторов *)
		VAR h, s: Str; i: INTEGER;
	BEGIN
		IF (t.atom # NIL) OR IsQuant(t) THEN RETURN END;
		h := Head(t); IF h = NIL THEN RETURN END;
		IF (h^ = "and") OR (h^ = "or") OR (h^ = "not") OR (h^ = "=>") OR (h^ = "!") THEN
			FOR i := 1 TO t.Len() - 1 DO Atoms(t.Kid(i), g, out, seen) END
		ELSIF ((h^ = "<=") OR (h^ = "<") OR (h^ = ">=") OR (h^ = ">") OR (h^ = "=")) & (t.Len() = 3) THEN
			s := g.SortOf(t.Kid(1));
			IF (s # NIL) & (s^ = "Int") THEN AddUnique(out, seen, t) END
		END
	END Atoms;

	PROCEDURE SplitGen (g: K.Goal; r: K.Root; base, nih, hi: INTEGER; gen: BOOLEAN): BOOLEAN;
	(* шаг индукции не закрылся: разбор случаев по сравнениям гипотез индукции (base..base+nih-1); в ветке,
		где гипотеза неприменима, — обобщение (Generalize) *)
		VAR atoms: A.List; seen: ObvMap.Map; i: INTEGER; yes, no: K.Goal;
	BEGIN
		atoms := A.NewList(); seen := ObvMap.New();
		FOR i := base TO base + nih - 1 DO
			IF i < g.NHyps() THEN Atoms(g.Hyp(i), g, atoms, seen) END
		END;
		FOR i := 0 TO atoms.len - 1 DO
			K.Cases(g, atoms.Get(i)(X.Node), yes, no);
			IF (yes # NIL) & Leaf(yes, r) & (Leaf(no, r) OR gen & Generalize(no, r, base + nih, hi)) THEN RETURN TRUE END
		END;
		RETURN FALSE
	END SplitGen;

	PROCEDURE TryInduct (g: K.Goal; r: K.Root; mu: X.Node; inst: A.List; call: X.Node): BOOLEAN;
	(* call # NIL — вызов над переменными квантора: после индукции развернуть его над новыми константами *)
		VAR gi, gl, g1: K.Goal; names: A.Names; vl, calls: A.List; i, n, base, nih, nin, k: INTEGER; t, c: X.Node; nm, srt: Str; done, seen: ObvMap.Map;
	BEGIN
		t := g.Target(); n := t.Kid(1).Len();
		gi := K.Induct(g, mu, inst); IF gi = NIL THEN RETURN FALSE END;
		IF call # NIL THEN
			names := A.NewNames(); vl := A.NewList(); base := gi.NConsts() - n;
			FOR i := 0 TO n - 1 DO names.Add(t.Kid(1).Kid(i).Kid(0).atom); gi.Const(base + i, nm, srt); vl.Add(X.Atom(nm)) END;
			call := SubstVars(call, names, vl)
		END;
		nih := gi.NHyps() - g.NHyps();
		gl := IntroAll(gi, NIL);
		nin := gl.NHyps();
		IF call # NIL THEN gi := K.Unfold(gl, call); IF gi # NIL THEN gl := gi END END;
		(* развернуть вызовы определений цели (кроме уже развёрнутого) *)
		calls := A.NewList(); Calls(gl.Target(), r, "", calls, ObvMap.New());
		FOR i := 0 TO calls.len - 1 DO
			IF ~calls.Get(i)(X.Node).HeadIs("select") & ((call = NIL) OR ~X.Equal(call, calls.Get(i)(X.Node))) THEN
				gi := K.Unfold(gl, calls.Get(i)(X.Node)); IF gi # NIL THEN gl := gi END
			END
		END;
		IF Leaf(gl, r) THEN RETURN TRUE END;
		g1 := gl;	(* разбор случаев с обобщением — без второго уровня (меньше ite в листьях) *)
		(* второй уровень: вызовы в равенствах развёртки (не больше maxUnfold2) *)
		done := ObvMap.New(); FOR i := 0 TO calls.len - 1 DO done.Put(X.ToStr(calls.Get(i)(X.Node))^, NIL) END;
		IF call # NIL THEN done.Put(X.ToStr(call)^, NIL) END;
		calls := A.NewList(); seen := ObvMap.New();
		FOR i := nin TO gl.NHyps() - 1 DO Calls(gl.Hyp(i).Kid(2), r, "", calls, seen) END;
		k := 0;
		FOR i := 0 TO calls.len - 1 DO
			c := calls.Get(i)(X.Node);
			IF ~c.HeadIs("select") & ~done.Has(X.ToStr(c)^) & (k < maxUnfold2) THEN
				gi := K.Unfold(gl, c); IF gi # NIL THEN gl := gi; INC(k) END
			END
		END;
		IF (k > 0) & Leaf(gl, r) THEN RETURN TRUE END;
		RETURN (genDepth = 0) & (SplitGen(g1, r, g.NHyps(), nih, nin, TRUE) OR (k > 0) & SplitGen(gl, r, g.NHyps(), nih, nin, FALSE))
	END TryInduct;

	PROCEDURE Binders (t: X.Node; OUT names: A.Names; OUT sorts: A.Names);
		VAR i: INTEGER;
	BEGIN
		names := A.NewNames(); sorts := A.NewNames();
		FOR i := 0 TO t.Kid(1).Len() - 1 DO
			names.Add(t.Kid(1).Kid(i).Kid(0).atom); sorts.Add(X.ToStr(t.Kid(1).Kid(i).Kid(1)))
		END
	END Binders;

	PROCEDURE ByCalls (g: K.Goal; r: K.Root; b: S.SmtBuilder): BOOLEAN;
	(* индукция по рекурсивным вызовам цели forall x̄. B *)
		VAR t, call, body, rc, mu: X.Node; names, sorts, params: A.Names; calls, recs, inst, tl, args: A.List;
			i, j, k, p: INTEGER; f: S.FunDef; m: Str; ok, any: BOOLEAN;
	BEGIN
		t := g.Target(); Binders(t, names, sorts);
		calls := A.NewList(); body := t.Kid(2); WHILE body.HeadIs("!") DO body := body.Kid(1) END;
		Calls(body, r, "", calls, ObvMap.New());
		FOR i := 0 TO calls.len - 1 DO
			call := calls.Get(i)(X.Node); f := b.Fun(Head(call)^);
			IF f # NIL THEN m := Vc.MeasureOf(f.name^) ELSE m := NIL END;
			IF (f # NIL) & (m # NIL) & (f.fnames.len = call.Len() - 1) THEN
				params := f.fnames; args := A.NewList(); FOR j := 1 TO call.Len() - 1 DO args.Add(call.Kid(j)) END;
				mu := SubstVars(X.ParseOne(m^), params, args);
				recs := A.NewList(); Calls(X.ParseOne(f.body^), r, f.name^, recs, ObvMap.New());
				inst := A.NewList(); any := FALSE;
				FOR j := 0 TO recs.len - 1 DO
					rc := recs.Get(j)(X.Node); ok := TRUE; tl := A.NewList();
					FOR k := 0 TO names.len - 1 DO tl.Add(X.AtomS(names.Get(k)^)) END;
					FOR p := 0 TO params.len - 1 DO
						IF X.Equal(rc.Kid(p + 1), X.AtomS(params.Get(p)^)) THEN (* без изменения *)
						ELSE
							k := 0; WHILE (k < names.len) & ~args.Get(p)(X.Node).Is(names.Get(k)^) DO INC(k) END;
							IF k < names.len THEN tl.Set(k, SubstVars(rc.Kid(p + 1), params, args)); any := TRUE ELSE ok := FALSE END
						END
					END;
					IF ok THEN inst.Add(tl) END
				END;
				IF any & TryInduct(g, r, mu, inst, call) THEN
					lastMethod := ObvStr.New("induction on the measure of ");
					lastMethod := Cat(lastMethod, f.name^);
					RETURN TRUE
				END
			END
		END;
		RETURN FALSE
	END ByCalls;

	PROCEDURE ByVars (g: K.Goal; r: K.Root): BOOLEAN;
		VAR t: X.Node; names, sorts: A.Names; i, j, k: INTEGER; inst, tl: A.List;

		PROCEDURE Tuple (at: INTEGER; v: X.Node): A.List;
			VAR l: A.List; q: INTEGER;
		BEGIN
			l := A.NewList(); FOR q := 0 TO names.len - 1 DO IF q = at THEN l.Add(v) ELSE l.Add(X.AtomS(names.Get(q)^)) END END;
			RETURN l
		END Tuple;

	BEGIN
		t := g.Target(); Binders(t, names, sorts);
		FOR i := 0 TO names.len - 1 DO
			IF sorts.Get(i)^ = "Int" THEN
				FOR j := 0 TO names.len - 1 DO
					IF (j # i) & (sorts.Get(j)^ = "Int") THEN	(* мера x_j - x_i *)
						FOR k := 0 TO 1 DO
							inst := A.NewList();
							IF k = 0 THEN tl := Tuple(j, X.L3(X.AtomS("-"), X.AtomS(names.Get(j)^), X.AtomS("1")))
							ELSE tl := Tuple(i, X.L3(X.AtomS("+"), X.AtomS(names.Get(i)^), X.AtomS("1")))
							END;
							inst.Add(tl);
							IF TryInduct(g, r, X.L3(X.AtomS("-"), X.AtomS(names.Get(j)^), X.AtomS(names.Get(i)^)), inst, NIL) THEN
								lastMethod := Cat(Cat(Cat(ObvStr.New("induction on "), names.Get(j)^), " - "), names.Get(i)^); RETURN TRUE
							END
						END
					END
				END;
				inst := A.NewList(); inst.Add(Tuple(i, X.L3(X.AtomS("-"), X.AtomS(names.Get(i)^), X.AtomS("1"))));
				IF TryInduct(g, r, X.AtomS(names.Get(i)^), inst, NIL) THEN
					lastMethod := Cat(ObvStr.New("induction on "), names.Get(i)^); RETURN TRUE
				END
			END
		END;
		RETURN FALSE
	END ByVars;

	PROCEDURE Prove* (b: S.SmtBuilder; goal: Str; OUT method, msg: Str): BOOLEAN;
	(** TRUE — ядро CP закрыло лемму goal (method — найденная схема); иначе msg — причина *)
		VAR r: K.Root; top, last: K.Goal; stages: A.List; i: INTEGER;
	BEGIN
		method := NIL; msg := NIL; lastMethod := NIL; bld := b; genDepth := 0; genUsed := FALSE;
		r := K.Start(b, goal); top := r.Top();
		IF top = NIL THEN msg := r.err; RETURN FALSE END;
		stages := A.NewList();
		last := IntroAll(top, stages);
		IF Leaf(last, r) THEN lastMethod := ObvStr.New("linear arithmetic")
		ELSE
			i := stages.len - 1;
			WHILE (i >= 0) & ~K.Proved(r) DO
				IF ~ByCalls(stages.Get(i)(K.Goal), r, b) THEN
					IF ByVars(stages.Get(i)(K.Goal), r) THEN END
				END;
				DEC(i)
			END
		END;
		IF K.Proved(r) THEN
			method := lastMethod; IF method = NIL THEN method := ObvStr.New("kernel") END;
			IF genUsed THEN method := Cat(method, " with generalization") END;
			RETURN TRUE
		END;
		msg := ObvStr.New("no kernel proof found (induction on measures and variables, linear arithmetic)");
		RETURN FALSE
	END Prove;

END ObvLemmaProve.
