MODULE ObvLemmaKernel;
(** Ядро CP для лемм модуля (TASK.md 14.4) — доверенная база (TCB.md, «леммы ядром CP»).
	Лемма после ObvVc — замкнутый SMT-терм (forall ...) над define-fun-rec sf_F (10.2).
	Ядро в стиле LCF: цели (Goal) создаёт только этот модуль; клиент (поиск
	ObvLemmaProve, вне TCB) лишь применяет к ним правила. Каждое правило проверяет
	свои аргументы и даёт подцели; лист закрывает Arith. Лемма доказана, если
	корень закрыт: есть применение правила, все подцели которого закрыты.

	Секвент: константы (имя -> сорт), гипотезы, цель. Фрагмент: сорта Int, Bool,
	(Array Int Int); операции и/или/не/=>, =, distinct, сравнения, + - *, div, mod,
	ite, select, store, вызовы функций построителя (define-fun / define-fun-rec), forall/exists,
	аннотации (! t ...). Цель вне фрагмента — отказ на Start.

	Правила (все звуковые для любых аргументов, прошедших проверку сортов):
		Intro: снять (! t ...); forall — новые константы; (=> A B) и (or (not A) B) —
			гипотеза A, цель B.
		Induct(μ, примеры): цель forall x̄. B; μ — терм Int над x̄ и константами;
			для каждого примера t̄ (термы над x̄ и константами, сорта как у x̄) гипотеза
			(=> (and (<= 0 μ[t̄]) (< μ[t̄] μ[x̄])) B[t̄]), цель B[x̄] (x̄ — новые константы).
			Звукость: полная индукция по μ(x̄) ∈ N; при μ(x̄) < 0 гипотезы пусты.
		Unfold(F(ā)): гипотеза (= F(ā) тело_F[ā]) — равенство определения (доверие к
			define-fun-rec то же, что у Z3: мера проверена ObvVc.MeasureReport).
		Inst(i, t̄): гипотеза i = forall x̄. B даёт B[t̄].
		Congr(s, t): s = f(ā), t = f(b̄), f — select или функция построителя; гипотеза
			(=> (and (= a_i b_i)...) (= s t)) (массивные аргументы обязаны совпадать).
		NormEq(s, t): термы Int с одной нормальной формой многочлена (кольцо Z,
			непрозрачные подтермы — по тексту) — гипотеза (= s t).
		Cases(c): две подцели — с гипотезой c и с (not c).
		AndE(i): гипотеза i = (and A1 ... An) даёт гипотезы A1, ..., An.
		Weaken(n̄): подцель с гипотезами n̄ (подмножество) и той же целью.
		Cut(c): две подцели — цель c (те же гипотезы) и исходная цель с гипотезой c
			(c — формула Bool над константами цели, в том числе forall; звукость — modus ponens).
		Arith: гипотезы и отрицание цели (вне кванторов) после выноса ite
			(Int: новая константа v и (or (and c (= v a)) (and (not c) (= v b)));
			Bool: (or (and c a) (and (not c) b))) — запрос SMT-LIB; сертификат ищет
			ObvFarkasFind (вне TCB), проверяет ObvFarkas.Check (TCB, 14.1, с целочисленным
			усилением и деревом случаев по дизъюнкциям).

	Узлы, переданные клиентом, копируются; клиенту отдаются копии (X.Node изменяем).
	Имена новых констант содержат «!», имена связанных переменных — нет (иначе отказ):
	подстановка термов над константами под кванторы не захватывает переменных. *)

	IMPORT ObvStr, ObvMap, A := ObvAst, X := ObvSexp, S := ObvSmt, B := ObvBig, Fk := ObvFarkas, FF := ObvFarkasFind;

	CONST
		intS = "Int"; boolS = "Bool"; arrS = "(Array Int Int)";

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;
		Box = POINTER TO RECORD s: Str END;

		Fun = POINTER TO RECORD
			name: Str; params, sorts: A.Names; ret: Str; body: X.Node
		END;

		Root* = POINTER TO RECORD
			funs: Map;	(* имя -> Fun *)
			seq: INTEGER;
			top: Goal;
			err-: Str;	(** причина последнего отказа правила *)
			steps-: INTEGER	(** число принятых правил *)
		END;

		Goal* = POINTER TO RECORD
			root: Root;
			consts: Map;	(* имя -> Box(сорт) *)
			names: A.Names;	(* константы по порядку *)
			hyps: A.List;	(* of X.Node *)
			goal: X.Node;
			closed: BOOLEAN;
			alts: A.List	(* of A.List of Goal *)
		END;

		Mono = POINTER TO RECORD key: Str; c: B.Int END;	(* коэффициент — длинное целое ObvBig *)


	(* ---- общие ---- *)

	PROCEDURE Fail (r: Root; IN a, b: ARRAY OF CHAR);
		VAR s: ObvStr.Builder;
	BEGIN
		IF r = NIL THEN RETURN END;
		s := ObvStr.NewBuilder(); s.Add(a); s.Add(b); r.err := s.Done()
	END Fail;

	PROCEDURE Copy (n: X.Node): X.Node;
		VAR r: X.Node; i: INTEGER;
	BEGIN
		IF n = NIL THEN RETURN NIL END;
		IF n.atom # NIL THEN RETURN X.Atom(ObvStr.New(n.atom^)) END;
		r := X.List(); FOR i := 0 TO n.Len() - 1 DO r.Add(Copy(n.Kid(i))) END;
		RETURN r
	END Copy;

	PROCEDURE Head (t: X.Node): Str;
	BEGIN
		IF (t.atom = NIL) & (t.Len() >= 1) & (t.Kid(0).atom # NIL) THEN RETURN t.Kid(0).atom END;
		RETURN NIL
	END Head;

	PROCEDURE IsNumeral (IN s: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF s[0] = 0X THEN RETURN FALSE END;
		i := 0; WHILE s[i] # 0X DO IF (s[i] < "0") OR (s[i] > "9") THEN RETURN FALSE END; INC(i) END;
		RETURN TRUE	(* любой длины: коэффициенты — ObvBig *)
	END IsNumeral;

	PROCEDURE HasBang (IN s: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE s[i] # 0X DO IF s[i] = "!" THEN RETURN TRUE END; INC(i) END;
		RETURN FALSE
	END HasBang;

	PROCEDURE A1 (IN s: ARRAY OF CHAR): X.Node;
	BEGIN
		RETURN X.AtomS(s)
	END A1;

	PROCEDURE Strip (t: X.Node): X.Node;
	BEGIN
		WHILE (t.atom = NIL) & (t.Len() >= 2) & t.Kid(0).Is("!") DO t := t.Kid(1) END;
		RETURN t
	END Strip;

	PROCEDURE CopyMap (m: Map): Map;
		VAR r: Map; j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		r := ObvMap.New();
		FOR j := 0 TO m.Slots() - 1 DO IF m.At(j, k, v, x) THEN r.Put(k^, v) END END;
		RETURN r
	END CopyMap;

	PROCEDURE PutSort (m: Map; IN name: ARRAY OF CHAR; s: Str);
		VAR b: Box;
	BEGIN
		NEW(b); b.s := s; m.Put(name, b)
	END PutSort;

	PROCEDURE GetSort (m: Map; IN name: ARRAY OF CHAR): Str;
		VAR v: ANYPTR;
	BEGIN
		v := m.Get(name); IF v = NIL THEN RETURN NIL END;
		RETURN v(Box).s
	END GetSort;

	PROCEDURE SortName (t: X.Node): Str;
	(* сорт из узла объявления; NIL — вне фрагмента *)
		VAR s: Str;
	BEGIN
		s := X.ToStr(t);
		IF (s^ = intS) OR (s^ = boolS) OR (s^ = arrS) THEN RETURN s END;
		RETURN NIL
	END SortName;

	(* ---- сорта ---- *)

	PROCEDURE (r: Root) Sort (t: X.Node; env: Map): Str, NEW;
	(* env: имя -> Box (константы и связанные); NIL — терм вне фрагмента или ошибка сортов *)
		VAR h, s, s2: Str; i: INTEGER; e: Map; b: X.Node; f: ANYPTR; fn: Fun;

		PROCEDURE All (from: INTEGER; IN want: ARRAY OF CHAR): BOOLEAN;
			VAR j: INTEGER; q: Str;
		BEGIN
			IF t.Len() <= from THEN RETURN FALSE END;
			FOR j := from TO t.Len() - 1 DO q := r.Sort(t.Kid(j), env); IF (q = NIL) OR (q^ # want) THEN RETURN FALSE END END;
			RETURN TRUE
		END All;

	BEGIN
		IF t.atom # NIL THEN
			IF IsNumeral(t.atom^) THEN RETURN ObvStr.New(intS) END;
			IF (t.atom^ = "true") OR (t.atom^ = "false") THEN RETURN ObvStr.New(boolS) END;
			RETURN GetSort(env, t.atom^)
		END;
		h := Head(t); IF h = NIL THEN RETURN NIL END;
		IF h^ = "!" THEN
			IF t.Len() < 2 THEN RETURN NIL END;
			RETURN r.Sort(t.Kid(1), env)
		ELSIF (h^ = "forall") OR (h^ = "exists") THEN
			IF (t.Len() # 3) OR (t.Kid(1).atom # NIL) OR (t.Kid(1).Len() = 0) THEN RETURN NIL END;
			e := CopyMap(env);
			FOR i := 0 TO t.Kid(1).Len() - 1 DO
				b := t.Kid(1).Kid(i);
				IF (b.atom # NIL) OR (b.Len() # 2) OR (b.Kid(0).atom = NIL) OR HasBang(b.Kid(0).atom^) THEN RETURN NIL END;
				s := SortName(b.Kid(1)); IF s = NIL THEN RETURN NIL END;
				PutSort(e, b.Kid(0).atom^, s)
			END;
			s := r.Sort(t.Kid(2), e);
			IF (s # NIL) & (s^ = boolS) THEN RETURN s END;
			RETURN NIL
		ELSIF h^ = "not" THEN
			IF (t.Len() = 2) & All(1, boolS) THEN RETURN ObvStr.New(boolS) END
		ELSIF (h^ = "and") OR (h^ = "or") THEN
			IF All(1, boolS) THEN RETURN ObvStr.New(boolS) END
		ELSIF h^ = "=>" THEN
			IF (t.Len() = 3) & All(1, boolS) THEN RETURN ObvStr.New(boolS) END
		ELSIF (h^ = "=") OR (h^ = "distinct") THEN
			IF t.Len() = 3 THEN
				s := r.Sort(t.Kid(1), env); s2 := r.Sort(t.Kid(2), env);
				IF (s # NIL) & (s2 # NIL) & (s^ = s2^) THEN RETURN ObvStr.New(boolS) END
			END
		ELSIF (h^ = "<") OR (h^ = "<=") OR (h^ = ">") OR (h^ = ">=") THEN
			IF (t.Len() = 3) & All(1, intS) THEN RETURN ObvStr.New(boolS) END
		ELSIF (h^ = "+") OR (h^ = "-") THEN
			IF All(1, intS) THEN RETURN ObvStr.New(intS) END
		ELSIF h^ = "*" THEN
			IF (t.Len() >= 3) & All(1, intS) THEN RETURN ObvStr.New(intS) END
		ELSIF (h^ = "div") OR (h^ = "mod") THEN
			IF (t.Len() = 3) & All(1, intS) THEN RETURN ObvStr.New(intS) END
		ELSIF h^ = "ite" THEN
			IF t.Len() = 4 THEN
				s := r.Sort(t.Kid(1), env);
				IF (s # NIL) & (s^ = boolS) THEN
					s := r.Sort(t.Kid(2), env); s2 := r.Sort(t.Kid(3), env);
					IF (s # NIL) & (s2 # NIL) & (s^ = s2^) THEN RETURN s END
				END
			END
		ELSIF h^ = "select" THEN
			IF t.Len() = 3 THEN
				s := r.Sort(t.Kid(1), env); s2 := r.Sort(t.Kid(2), env);
				IF (s # NIL) & (s2 # NIL) & (s^ = arrS) & (s2^ = intS) THEN RETURN ObvStr.New(intS) END
			END
		ELSIF h^ = "store" THEN
			IF (t.Len() = 4) & All(2, intS) THEN
				s := r.Sort(t.Kid(1), env);
				IF (s # NIL) & (s^ = arrS) THEN RETURN s END
			END
		ELSE
			f := r.funs.Get(h^);
			IF f # NIL THEN
				fn := f(Fun);
				IF t.Len() - 1 # fn.params.len THEN RETURN NIL END;
				FOR i := 0 TO fn.params.len - 1 DO
					s := r.Sort(t.Kid(i + 1), env);
					IF (s = NIL) OR (s^ # fn.sorts.Get(i)^) THEN RETURN NIL END
				END;
				RETURN fn.ret
			END
		END;
		RETURN NIL
	END Sort;

	(* ---- подстановка ---- *)

	PROCEDURE Subst (t: X.Node; m: Map): X.Node;
	(* одновременная подстановка m: имя -> X.Node; связанные имена заслоняют *)
		VAR r: X.Node; i: INTEGER; v: ANYPTR; h: Str; m2: Map; ok: BOOLEAN; k: ObvMap.Key; x: LONGINT; b: X.Node;
	BEGIN
		IF t.atom # NIL THEN
			v := m.Get(t.atom^); IF v # NIL THEN RETURN Copy(v(X.Node)) END;
			RETURN Copy(t)
		END;
		h := Head(t);
		IF (h # NIL) & (h^ = "!") & (t.Len() >= 2) THEN
			r := X.List(); r.Add(Copy(t.Kid(0))); r.Add(Subst(t.Kid(1), m));
			FOR i := 2 TO t.Len() - 1 DO r.Add(Copy(t.Kid(i))) END;
			RETURN r
		END;
		IF (h # NIL) & ((h^ = "forall") OR (h^ = "exists")) & (t.Len() = 3) THEN
			m2 := CopyMap(m); ok := TRUE;
			FOR i := 0 TO t.Kid(1).Len() - 1 DO
				b := t.Kid(1).Kid(i);
				IF (b.atom = NIL) & (b.Len() >= 1) & (b.Kid(0).atom # NIL) & m2.Has(b.Kid(0).atom^) THEN
					ok := m2.Delete(b.Kid(0).atom^)
				END
			END;
			r := X.List(); r.Add(Copy(t.Kid(0))); r.Add(Copy(t.Kid(1))); r.Add(Subst(t.Kid(2), m2));
			RETURN r
		END;
		r := X.List(); FOR i := 0 TO t.Len() - 1 DO r.Add(Subst(t.Kid(i), m)) END;
		RETURN r
	END Subst;

	(* ---- цели ---- *)

	PROCEDURE (g: Goal) Env (): Map, NEW;
	BEGIN
		RETURN CopyMap(g.consts)
	END Env;

	PROCEDURE NewGoal (r: Root; consts: Map; names: A.Names; hyps: A.List; goal: X.Node): Goal;
		VAR g: Goal;
	BEGIN
		NEW(g); g.root := r; g.consts := consts; g.names := names; g.hyps := hyps; g.goal := goal;
		g.closed := FALSE; g.alts := A.NewList();
		RETURN g
	END NewGoal;

	PROCEDURE Valid (g: Goal): BOOLEAN;
	BEGIN
		RETURN (g # NIL) & (g.root # NIL)
	END Valid;

	PROCEDURE CopyNames (n: A.Names): A.Names;
		VAR r: A.Names; i: INTEGER;
	BEGIN
		r := A.NewNames(); FOR i := 0 TO n.len - 1 DO r.Add(n.Get(i)) END;
		RETURN r
	END CopyNames;

	PROCEDURE Child (g: Goal; hyp: X.Node; goal: X.Node): Goal;
	(* g с ещё одной гипотезой hyp (если не NIL) и целью goal *)
		VAR h: A.List;
	BEGIN
		h := g.hyps.Copy(); IF hyp # NIL THEN h.Add(hyp) END;
		RETURN NewGoal(g.root, CopyMap(g.consts), CopyNames(g.names), h, goal)
	END Child;

	PROCEDURE Commit (g: Goal; kids: A.List);
	BEGIN
		g.alts.Add(kids); INC(g.root.steps)
	END Commit;

	PROCEDURE Single (g: Goal; k: Goal): Goal;
		VAR l: A.List;
	BEGIN
		l := A.NewList(); l.Add(k); Commit(g, l);
		RETURN k
	END Single;

	PROCEDURE (r: Root) Fresh (IN base: ARRAY OF CHAR): Str, NEW;
		VAR s: ObvStr.Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.Add(base); s.Char("!"); s.Int(r.seq); INC(r.seq);
		RETURN s.Done()
	END Fresh;

	PROCEDURE (r: Root) Term (t: X.Node; env: Map; IN want: ARRAY OF CHAR; IN what: ARRAY OF CHAR): X.Node, NEW;
	(* копия терма клиента сорта want ("" — любой из фрагмента); NIL — отказ *)
		VAR c: X.Node; s: Str;
	BEGIN
		IF t = NIL THEN Fail(r, what, ": missing term"); RETURN NIL END;
		c := Copy(t); s := r.Sort(c, env);
		IF s = NIL THEN Fail(r, what, ": term is ill-sorted or outside the fragment"); RETURN NIL END;
		IF (want # "") & (s^ # want) THEN Fail(r, what, ": term has a wrong sort"); RETURN NIL END;
		RETURN c
	END Term;

	(* ---- начало ---- *)

	PROCEDURE Start* (b: S.SmtBuilder; goal: Str): Root;
	(** корень доказательства леммы goal; err — причина, если цель вне фрагмента (top = NIL) *)
		VAR r: Root; i, j: INTEGER; f: S.FunDef; fn: Fun; node: X.Node; env: Map; s: Str; ok: BOOLEAN;
	BEGIN
		NEW(r); r.funs := ObvMap.New(); r.seq := 0; r.err := NIL; r.top := NIL; r.steps := 0;
		ok := TRUE;
		FOR i := 0 TO b.funs.len - 1 DO
			f := b.funs.Get(i)(S.FunDef);
			NEW(fn); fn.name := ObvStr.New(f.name^); fn.params := A.NewNames(); fn.sorts := A.NewNames();
			fn.ret := SortName(X.ParseOne(f.ret^)); fn.body := X.ParseOne(f.body^);
			IF (fn.ret = NIL) OR (fn.body = NIL) OR HasBang(f.name^) THEN ok := FALSE END;
			FOR j := 0 TO f.fnames.len - 1 DO
				fn.params.Add(ObvStr.New(f.fnames.Get(j)^));
				s := SortName(X.ParseOne(f.fsorts.Get(j)^));
				IF (s = NIL) OR HasBang(f.fnames.Get(j)^) THEN ok := FALSE; s := ObvStr.New("?") END;
				fn.sorts.Add(s)
			END;
			IF ok THEN r.funs.Put(fn.name^, fn) END
		END;
		(* тела определений — в том же фрагменте (иначе функция исключена) *)
		FOR i := 0 TO b.funs.len - 1 DO
			f := b.funs.Get(i)(S.FunDef);
			IF r.funs.Has(f.name^) THEN
				fn := r.funs.Get(f.name^)(Fun); env := ObvMap.New();
				FOR j := 0 TO fn.params.len - 1 DO PutSort(env, fn.params.Get(j)^, fn.sorts.Get(j)) END;
				s := r.Sort(fn.body, env);
				IF (s = NIL) OR (s^ # fn.ret^) THEN ok := r.funs.Delete(f.name^) END
			END
		END;
		node := X.ParseOne(goal^);
		IF node = NIL THEN Fail(r, "cannot parse the lemma", ""); RETURN r END;
		s := r.Sort(node, ObvMap.New());
		IF (s = NIL) OR (s^ # boolS) THEN Fail(r, "lemma is outside the kernel fragment", ""); RETURN r END;
		r.top := NewGoal(r, ObvMap.New(), A.NewNames(), A.NewList(), node);
		RETURN r
	END Start;

	PROCEDURE (r: Root) Top* (): Goal, NEW;
	BEGIN
		RETURN r.top
	END Top;

	(* ---- доступ к цели (копии) ---- *)

	PROCEDURE (g: Goal) Target* (): X.Node, NEW;
	BEGIN
		RETURN Copy(g.goal)
	END Target;

	PROCEDURE (g: Goal) NHyps* (): INTEGER, NEW;
	BEGIN
		RETURN g.hyps.len
	END NHyps;

	PROCEDURE (g: Goal) Hyp* (i: INTEGER): X.Node, NEW;
	BEGIN
		RETURN Copy(g.hyps.Get(i)(X.Node))
	END Hyp;

	PROCEDURE (g: Goal) NConsts* (): INTEGER, NEW;
	BEGIN
		RETURN g.names.len
	END NConsts;

	PROCEDURE (g: Goal) Const* (i: INTEGER; OUT name, sort: Str), NEW;
	BEGIN
		name := ObvStr.New(g.names.Get(i)^); sort := ObvStr.New(GetSort(g.consts, name^)^)
	END Const;

	PROCEDURE (g: Goal) SortOf* (t: X.Node): Str, NEW;
	(** сорт терма над константами цели; NIL — вне фрагмента *)
	BEGIN
		RETURN g.root.Sort(Copy(t), g.consts)
	END SortOf;

	PROCEDURE (r: Root) IsFun* (IN name: ARRAY OF CHAR): BOOLEAN, NEW;
	BEGIN
		RETURN r.funs.Has(name)
	END IsFun;

	(* ---- правила ---- *)

	PROCEDURE Intro* (g: Goal): Goal;
	(** один шаг: (! t) / forall / => / (or (not A) B) *)
		VAR t, b: X.Node; k: Goal; m: Map; i: INTEGER; nm, s: Str; h: Str;
	BEGIN
		IF ~Valid(g) THEN RETURN NIL END;
		t := g.goal; h := Head(t);
		IF h = NIL THEN Fail(g.root, "Intro: nothing to introduce", ""); RETURN NIL END;
		IF h^ = "!" THEN RETURN Single(g, Child(g, NIL, Strip(t)))
		ELSIF h^ = "forall" THEN
			k := Child(g, NIL, NIL); m := ObvMap.New();
			FOR i := 0 TO t.Kid(1).Len() - 1 DO
				b := t.Kid(1).Kid(i);
				nm := g.root.Fresh(b.Kid(0).atom^); s := SortName(b.Kid(1));
				PutSort(k.consts, nm^, s); k.names.Add(nm); m.Put(b.Kid(0).atom^, X.Atom(nm))
			END;
			k.goal := Subst(t.Kid(2), m);
			RETURN Single(g, k)
		ELSIF (h^ = "=>") & (t.Len() = 3) THEN RETURN Single(g, Child(g, t.Kid(1), t.Kid(2)))
		ELSIF (h^ = "or") & (t.Len() = 3) & t.Kid(1).HeadIs("not") & (t.Kid(1).Len() = 2) THEN
			RETURN Single(g, Child(g, t.Kid(1).Kid(1), t.Kid(2)))
		END;
		Fail(g.root, "Intro: nothing to introduce", ""); RETURN NIL
	END Intro;

	PROCEDURE Induct* (g: Goal; measure: X.Node; inst: A.List): Goal;
	(** полная индукция по μ >= 0 для цели forall x̄. B; inst — список A.List термов t̄ над x̄ *)
		VAR t, b, mu, muX, muT, body, ih, ti: X.Node; benv: Map; k: Goal; sub, subT: Map; i, j, n: INTEGER;
			nm, s: Str; tl: A.List; names: A.Names; sorts: A.Names; r: Root;
	BEGIN
		IF ~Valid(g) THEN RETURN NIL END;
		r := g.root; t := g.goal;
		IF ~t.HeadIs("forall") THEN Fail(r, "Induct: goal is not a forall", ""); RETURN NIL END;
		benv := CopyMap(g.consts); names := A.NewNames(); sorts := A.NewNames();
		n := t.Kid(1).Len();
		FOR i := 0 TO n - 1 DO
			b := t.Kid(1).Kid(i); names.Add(b.Kid(0).atom); sorts.Add(SortName(b.Kid(1)));
			PutSort(benv, b.Kid(0).atom^, sorts.Get(i))
		END;
		mu := r.Term(measure, benv, intS, "Induct measure"); IF mu = NIL THEN RETURN NIL END;
		k := Child(g, NIL, NIL); sub := ObvMap.New();
		FOR i := 0 TO n - 1 DO
			nm := r.Fresh(names.Get(i)^); PutSort(k.consts, nm^, sorts.Get(i)); k.names.Add(nm); sub.Put(names.Get(i)^, X.Atom(nm))
		END;
		body := t.Kid(2);
		muX := Subst(mu, sub);
		FOR j := 0 TO inst.len - 1 DO
			tl := inst.Get(j)(A.List);
			IF tl.len # n THEN Fail(r, "Induct: instance arity differs from the quantifier", ""); RETURN NIL END;
			subT := ObvMap.New();
			FOR i := 0 TO n - 1 DO
				ti := r.Term(tl.Get(i)(X.Node), benv, sorts.Get(i)^, "Induct instance"); IF ti = NIL THEN RETURN NIL END;
				subT.Put(names.Get(i)^, Subst(ti, sub))
			END;
			muT := Subst(mu, subT);
			ih := X.L3(A1("=>"), X.L3(A1("and"), X.L3(A1("<="), A1("0"), muT), X.L3(A1("<"), Copy(muT), Copy(muX))), Subst(body, subT));
			k.hyps.Add(ih)
		END;
		k.goal := Subst(body, sub);
		s := r.Sort(k.goal, k.consts); IF (s = NIL) OR (s^ # boolS) THEN Fail(r, "Induct: internal sort error", ""); RETURN NIL END;
		RETURN Single(g, k)
	END Induct;

	PROCEDURE Unfold* (g: Goal; call: X.Node): Goal;
	(** гипотеза (= F(ā) тело_F[ā]) *)
		VAR c: X.Node; f: ANYPTR; fn: Fun; m: Map; i: INTEGER; r: Root;
	BEGIN
		IF ~Valid(g) THEN RETURN NIL END;
		r := g.root;
		c := r.Term(call, g.consts, "", "Unfold"); IF c = NIL THEN RETURN NIL END;
		IF (c.atom # NIL) OR (Head(c) = NIL) THEN Fail(r, "Unfold: not a function call", ""); RETURN NIL END;
		f := r.funs.Get(Head(c)^); IF f = NIL THEN Fail(r, "Unfold: not a defined function: ", Head(c)^); RETURN NIL END;
		fn := f(Fun); m := ObvMap.New();
		FOR i := 0 TO fn.params.len - 1 DO m.Put(fn.params.Get(i)^, c.Kid(i + 1)) END;
		RETURN Single(g, Child(g, X.L3(A1("="), c, Subst(fn.body, m)), g.goal))
	END Unfold;

	PROCEDURE Inst* (g: Goal; hyp: INTEGER; terms: A.List): Goal;
	(** гипотеза hyp = forall x̄. B даёт B[t̄] *)
		VAR h, b, ti: X.Node; m: Map; i: INTEGER; r: Root;
	BEGIN
		IF ~Valid(g) THEN RETURN NIL END;
		r := g.root;
		IF (hyp < 0) OR (hyp >= g.hyps.len) THEN Fail(r, "Inst: no such hypothesis", ""); RETURN NIL END;
		h := Strip(g.hyps.Get(hyp)(X.Node));
		IF ~h.HeadIs("forall") THEN Fail(r, "Inst: hypothesis is not a forall", ""); RETURN NIL END;
		IF h.Kid(1).Len() # terms.len THEN Fail(r, "Inst: wrong number of terms", ""); RETURN NIL END;
		m := ObvMap.New();
		FOR i := 0 TO terms.len - 1 DO
			b := h.Kid(1).Kid(i);
			ti := r.Term(terms.Get(i)(X.Node), g.consts, SortName(b.Kid(1))^, "Inst"); IF ti = NIL THEN RETURN NIL END;
			m.Put(b.Kid(0).atom^, ti)
		END;
		RETURN Single(g, Child(g, Subst(h.Kid(2), m), g.goal))
	END Inst;

	PROCEDURE Congr* (g: Goal; s, t: X.Node): Goal;
	(** (=> (and (= a_i b_i) ...) (= f(ā) f(b̄))) *)
		VAR a, b, eqs, fact: X.Node; h: Str; i: INTEGER; r: Root; srt: Str;
	BEGIN
		IF ~Valid(g) THEN RETURN NIL END;
		r := g.root;
		a := r.Term(s, g.consts, "", "Congr"); IF a = NIL THEN RETURN NIL END;
		b := r.Term(t, g.consts, "", "Congr"); IF b = NIL THEN RETURN NIL END;
		h := Head(a);
		IF (h = NIL) OR (Head(b) = NIL) OR (h^ # Head(b)^) OR (a.Len() # b.Len()) THEN Fail(r, "Congr: terms have different heads", ""); RETURN NIL END;
		IF (h^ # "select") & ~r.funs.Has(h^) THEN Fail(r, "Congr: head is not select or a defined function: ", h^); RETURN NIL END;
		eqs := X.List(); eqs.Add(A1("and"));
		FOR i := 1 TO a.Len() - 1 DO
			IF ~X.Equal(a.Kid(i), b.Kid(i)) THEN
				srt := r.Sort(a.Kid(i), g.consts);
				IF srt^ = arrS THEN Fail(r, "Congr: array arguments differ", ""); RETURN NIL END;
				eqs.Add(X.L3(A1("="), Copy(a.Kid(i)), Copy(b.Kid(i))))
			END
		END;
		IF eqs.Len() = 1 THEN fact := X.L3(A1("="), a, b)
		ELSE fact := X.L3(A1("=>"), eqs, X.L3(A1("="), a, b))
		END;
		RETURN Single(g, Child(g, fact, g.goal))
	END Congr;

	(* многочлены: список Mono, упорядочен по key, c # 0 *)

	PROCEDURE NewMono (key: Str; c: B.Int): Mono;
		VAR m: Mono;
	BEGIN
		NEW(m); m.key := key; m.c := c; RETURN m
	END NewMono;

	PROCEDURE Less (a, b: Str): BOOLEAN;
	BEGIN
		RETURN a^ < b^
	END Less;

	PROCEDURE PAdd (p, q: A.List; sq: LONGINT): A.List;
	(* p + sq·q *)
		VAR r: A.List; i, j: INTEGER; a, b: Mono; c, bs: B.Int;
	BEGIN
		r := A.NewList(); i := 0; j := 0; bs := B.FromLong(sq);
		WHILE (i < p.len) OR (j < q.len) DO
			IF j >= q.len THEN a := p.Get(i)(Mono); r.Add(NewMono(a.key, a.c)); INC(i)
			ELSIF i >= p.len THEN b := q.Get(j)(Mono); r.Add(NewMono(b.key, B.Mul(bs, b.c))); INC(j)
			ELSE
				a := p.Get(i)(Mono); b := q.Get(j)(Mono);
				IF a.key^ = b.key^ THEN
					c := B.Add(a.c, B.Mul(bs, b.c)); IF ~B.IsZero(c) THEN r.Add(NewMono(a.key, c)) END; INC(i); INC(j)
				ELSIF Less(a.key, b.key) THEN r.Add(NewMono(a.key, a.c)); INC(i)
				ELSE r.Add(NewMono(b.key, B.Mul(bs, b.c))); INC(j)
				END
			END
		END;
		RETURN r
	END PAdd;

	PROCEDURE MulKey (a, b: Str): Str;
	(* ключ монома — отсортированные множители через 1X; "" — константа *)
		VAR fs: POINTER TO ARRAY OF Str; n, i, j: INTEGER; s: ObvStr.Builder; t: Str;

		PROCEDURE Push (x: Str);
			VAR na: POINTER TO ARRAY OF Str; q: INTEGER;
		BEGIN
			IF n = LEN(fs^) THEN NEW(na, 2 * n); FOR q := 0 TO n - 1 DO na[q] := fs[q] END; fs := na END;
			fs[n] := x; INC(n)
		END Push;

		PROCEDURE Split (k: Str);
			VAR p, q: INTEGER;
		BEGIN
			IF k^ = "" THEN RETURN END;
			p := 0;
			WHILE k[p] # 0X DO
				q := p; WHILE (k[q] # 0X) & (k[q] # 1X) DO INC(q) END;
				Push(ObvStr.Sub(k^, p, q - p));
				IF k[q] = 1X THEN p := q + 1 ELSE p := q END
			END
		END Split;

	BEGIN
		NEW(fs, 4); n := 0; Split(a); Split(b);
		FOR i := 1 TO n - 1 DO	(* вставками *)
			j := i; t := fs[i];
			WHILE (j > 0) & Less(t, fs[j - 1]) DO fs[j] := fs[j - 1]; DEC(j) END;
			fs[j] := t
		END;
		s := ObvStr.NewBuilder();
		FOR i := 0 TO n - 1 DO IF i > 0 THEN s.Char(1X) END; s.AddStr(fs[i]) END;
		RETURN s.Done()
	END MulKey;

	PROCEDURE PMul (p, q: A.List): A.List;
		VAR r, one: A.List; i, j: INTEGER; a, b: Mono;
	BEGIN
		r := A.NewList();
		FOR i := 0 TO p.len - 1 DO
			a := p.Get(i)(Mono);
			FOR j := 0 TO q.len - 1 DO
				b := q.Get(j)(Mono);
				one := A.NewList(); one.Add(NewMono(MulKey(a.key, b.key), B.Mul(a.c, b.c)));
				r := PAdd(r, one, 1)
			END
		END;
		RETURN r
	END PMul;

	PROCEDURE Poly (t: X.Node): A.List;
		VAR p: A.List; h: Str; i: INTEGER; x: B.Int;
	BEGIN
		t := Strip(t); p := A.NewList();
		IF (t.atom # NIL) & IsNumeral(t.atom^) & B.Parse(t.atom^, x) THEN
			IF ~B.IsZero(x) THEN p.Add(NewMono(ObvStr.New(""), x)) END;
			RETURN p
		END;
		h := Head(t);
		IF (h # NIL) & (h^ = "+") THEN
			FOR i := 1 TO t.Len() - 1 DO p := PAdd(p, Poly(t.Kid(i)), 1) END; RETURN p
		ELSIF (h # NIL) & (h^ = "-") THEN
			IF t.Len() = 2 THEN RETURN PAdd(p, Poly(t.Kid(1)), -1) END;
			p := Poly(t.Kid(1)); FOR i := 2 TO t.Len() - 1 DO p := PAdd(p, Poly(t.Kid(i)), -1) END; RETURN p
		ELSIF (h # NIL) & (h^ = "*") THEN
			p := Poly(t.Kid(1)); FOR i := 2 TO t.Len() - 1 DO p := PMul(p, Poly(t.Kid(i))) END; RETURN p
		END;
		p.Add(NewMono(X.ToStr(t), B.one)); RETURN p
	END Poly;

	PROCEDURE SamePoly* (s, t: X.Node): BOOLEAN;
	(** равенство нормальных форм многочленов (кольцо Z, коэффициенты ObvBig) *)
		VAR p, q, d: A.List;
	BEGIN
		p := Poly(s); q := Poly(t); d := PAdd(p, q, -1);
		RETURN d.len = 0
	END SamePoly;

	PROCEDURE NormEq* (g: Goal; s, t: X.Node): Goal;
	(** гипотеза (= s t), если s и t — один многочлен *)
		VAR a, b: X.Node; r: Root;
	BEGIN
		IF ~Valid(g) THEN RETURN NIL END;
		r := g.root;
		a := r.Term(s, g.consts, intS, "NormEq"); IF a = NIL THEN RETURN NIL END;
		b := r.Term(t, g.consts, intS, "NormEq"); IF b = NIL THEN RETURN NIL END;
		IF ~SamePoly(a, b) THEN Fail(r, "NormEq: polynomials differ", ""); RETURN NIL END;
		RETURN Single(g, Child(g, X.L3(A1("="), a, b), g.goal))
	END NormEq;

	PROCEDURE Cases* (g: Goal; c: X.Node; OUT yes, no: Goal);
	(** подцели с гипотезой c и с (not c) *)
		VAR k: X.Node; l: A.List;
	BEGIN
		yes := NIL; no := NIL;
		IF ~Valid(g) THEN RETURN END;
		k := g.root.Term(c, g.consts, boolS, "Cases"); IF k = NIL THEN RETURN END;
		yes := Child(g, k, g.goal); no := Child(g, X.L2(A1("not"), Copy(k)), g.goal);
		l := A.NewList(); l.Add(yes); l.Add(no); Commit(g, l)
	END Cases;

	PROCEDURE AndE* (g: Goal; hyp: INTEGER): Goal;
	(** гипотеза hyp = (and A1 ... An) даёт гипотезы A1 ... An *)
		VAR h: X.Node; k: Goal; i: INTEGER; r: Root;
	BEGIN
		IF ~Valid(g) THEN RETURN NIL END;
		r := g.root;
		IF (hyp < 0) OR (hyp >= g.hyps.len) THEN Fail(r, "AndE: no such hypothesis", ""); RETURN NIL END;
		h := Strip(g.hyps.Get(hyp)(X.Node));
		IF ~h.HeadIs("and") THEN Fail(r, "AndE: hypothesis is not a conjunction", ""); RETURN NIL END;
		k := Child(g, NIL, g.goal);
		FOR i := 1 TO h.Len() - 1 DO k.hyps.Add(Copy(h.Kid(i))) END;
		RETURN Single(g, k)
	END AndE;

	PROCEDURE Weaken* (g: Goal; IN keep: ARRAY OF BOOLEAN): Goal;
	(** подцель только с гипотезами i, где keep[i], и той же целью *)
		VAR k: Goal; i: INTEGER;
	BEGIN
		IF ~Valid(g) THEN RETURN NIL END;
		IF LEN(keep) < g.hyps.len THEN Fail(g.root, "Weaken: short mask", ""); RETURN NIL END;
		k := NewGoal(g.root, CopyMap(g.consts), CopyNames(g.names), A.NewList(), g.goal);
		FOR i := 0 TO g.hyps.len - 1 DO IF keep[i] THEN k.hyps.Add(g.hyps.Get(i)) END END;
		RETURN Single(g, k)
	END Weaken;

	PROCEDURE Cut* (g: Goal; c: X.Node; OUT lemma, rest: Goal);
	(** подцели: c при тех же гипотезах и исходная цель с гипотезой c *)
		VAR k: X.Node; l: A.List;
	BEGIN
		lemma := NIL; rest := NIL;
		IF ~Valid(g) THEN RETURN END;
		k := g.root.Term(c, g.consts, boolS, "Cut"); IF k = NIL THEN RETURN END;
		lemma := Child(g, NIL, k); rest := Child(g, Copy(k), g.goal);
		l := A.NewList(); l.Add(lemma); l.Add(rest); Commit(g, l)
	END Cut;

	(* ---- арифметический лист ---- *)

	PROCEDURE (r: Root) Lift (t: X.Node; env: Map; facts: A.List; script: ObvStr.Builder): X.Node, NEW;
	(* вынос ite вне кванторов; новые константы Int объявляются в script *)
		VAR h, s: Str; n, c, a, b, v: X.Node; i: INTEGER; nm: Str;
	BEGIN
		IF t.atom # NIL THEN RETURN Copy(t) END;
		h := Head(t);
		IF (h # NIL) & ((h^ = "forall") OR (h^ = "exists")) THEN RETURN Copy(t) END;
		IF (h # NIL) & (h^ = "!") THEN RETURN r.Lift(t.Kid(1), env, facts, script) END;
		n := X.List(); FOR i := 0 TO t.Len() - 1 DO n.Add(r.Lift(t.Kid(i), env, facts, script)) END;
		IF (h # NIL) & (h^ = "ite") & (n.Len() = 4) THEN
			c := n.Kid(1); a := n.Kid(2); b := n.Kid(3);
			s := r.Sort(a, env);
			IF (s # NIL) & (s^ = intS) THEN
				nm := r.Fresh("ite"); v := X.Atom(nm); PutSort(env, nm^, ObvStr.New(intS));
				script.Add("(declare-const "); script.AddStr(nm); script.Add(" Int)"); script.Char(0AX);
				facts.Add(X.L3(A1("or"), X.L3(A1("and"), Copy(c), X.L3(A1("="), Copy(v), a)),
					X.L3(A1("and"), X.L2(A1("not"), Copy(c)), X.L3(A1("="), Copy(v), b))));
				RETURN v
			ELSIF (s # NIL) & (s^ = boolS) THEN
				RETURN X.L3(A1("or"), X.L3(A1("and"), Copy(c), a), X.L3(A1("and"), X.L2(A1("not"), Copy(c)), b))
			END
		END;
		RETURN n
	END Lift;

	PROCEDURE (g: Goal) Script* (): Str, NEW;
	(** запрос SMT-LIB листа Arith (детерминированный текст) *)
		VAR s: ObvStr.Builder; env: Map; facts: A.List; i, j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
			body: A.List; t: X.Node; fn: Fun;
	BEGIN
		s := ObvStr.NewBuilder(); env := CopyMap(g.consts); facts := A.NewList(); body := A.NewList();
		FOR i := 0 TO g.names.len - 1 DO
			IF GetSort(g.consts, g.names.Get(i)^)^ = intS THEN
				s.Add("(declare-const "); s.AddStr(g.names.Get(i)); s.Add(" Int)"); s.Char(0AX)
			END
		END;
		s.Add("(declare-fun select () Int)"); s.Char(0AX);	(* во фрагменте select всегда Int *)
		FOR j := 0 TO g.root.funs.Slots() - 1 DO
			IF g.root.funs.At(j, k, v, x) THEN
				fn := v(Fun);
				IF fn.ret^ = intS THEN s.Add("(declare-fun "); s.AddStr(fn.name); s.Add(" () Int)"); s.Char(0AX) END
			END
		END;
		FOR i := 0 TO g.hyps.len - 1 DO body.Add(g.root.Lift(g.hyps.Get(i)(X.Node), env, facts, s)) END;
		body.Add(X.L2(A1("not"), g.root.Lift(g.goal, env, facts, s)));
		FOR i := 0 TO facts.len - 1 DO s.Add("(assert "); s.AddStr(X.ToStr(facts.Get(i)(X.Node))); s.Char(")"); s.Char(0AX) END;
		FOR i := 0 TO body.len - 1 DO s.Add("(assert "); s.AddStr(X.ToStr(body.Get(i)(X.Node))); s.Char(")"); s.Char(0AX) END;
		RETURN s.Done()
	END Script;

	PROCEDURE Arith* (g: Goal): BOOLEAN;
	(** закрыть цель линейной арифметикой: сертификат Фаркаша, проверенный ObvFarkas.Check *)
		VAR script: Str; cert: Fk.Cert; seq: INTEGER;
	BEGIN
		IF ~Valid(g) THEN RETURN FALSE END;
		seq := g.root.seq;
		script := g.Script();
		g.root.seq := seq;	(* имена ite!k листа не видны вне запроса *)
		cert := FF.FindLimited(Fk.Load(script), 4000, 40);
		IF (cert = NIL) OR ~Fk.Check(Fk.Load(script), cert) THEN Fail(g.root, "Arith: no Farkas certificate", ""); RETURN FALSE END;
		g.closed := TRUE; INC(g.root.steps);
		RETURN TRUE
	END Arith;

	PROCEDURE Closed (g: Goal): BOOLEAN;
		VAR i, j: INTEGER; kids: A.List; all: BOOLEAN;
	BEGIN
		IF g.closed THEN RETURN TRUE END;
		FOR i := 0 TO g.alts.len - 1 DO
			kids := g.alts.Get(i)(A.List); all := TRUE;
			FOR j := 0 TO kids.len - 1 DO IF ~Closed(kids.Get(j)(Goal)) THEN all := FALSE END END;
			IF all THEN g.closed := TRUE; RETURN TRUE END
		END;
		RETURN FALSE
	END Closed;

	PROCEDURE (g: Goal) IsClosed* (): BOOLEAN, NEW;
	BEGIN
		RETURN Valid(g) & Closed(g)
	END IsClosed;

	PROCEDURE Proved* (r: Root): BOOLEAN;
	(** лемма доказана: корень закрыт *)
	BEGIN
		RETURN (r # NIL) & (r.top # NIL) & Closed(r.top)
	END Proved;

END ObvLemmaKernel.
