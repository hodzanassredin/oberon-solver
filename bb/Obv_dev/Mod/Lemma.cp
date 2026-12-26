MODULE Obv_devLemma;
(** Тесты ядра CP для лемм ObvLemmaKernel и поиска ObvLemmaProve (TASK.md 14.4):
	правила принимают только звуковые шаги, лист — только с проверенным сертификатом. *)

	IMPORT UnitAssert, ObvStr, A := ObvAst, X := ObvSexp, S := ObvSmt, K := ObvLemmaKernel, P := ObvLemmaProve;

	PROCEDURE N (IN s: ARRAY OF CHAR): X.Node;
	BEGIN
		RETURN X.ParseOne(s)
	END N;

	PROCEDURE Builder (): S.SmtBuilder;
	(* f(n) = ite(n <= 0, 0, f(n - 1) + 1) *)
		VAR b: S.SmtBuilder; fn, fs: A.Names;
	BEGIN
		b := S.NewBuilder(); fn := A.NewNames(); fs := A.NewNames();
		fn.Add(ObvStr.New("f_n")); fs.Add(ObvStr.New("Int"));
		b.SetFun("f", fn, fs, ObvStr.New("Int"), ObvStr.New("(ite (<= f_n 0) 0 (+ (f (- f_n 1)) 1))"));
		RETURN b
	END Builder;

	PROCEDURE Start (IN goal: ARRAY OF CHAR): K.Root;
	BEGIN
		RETURN K.Start(Builder(), ObvStr.New(goal))
	END Start;

	PROCEDURE Intros (g: K.Goal): K.Goal;
		VAR n: K.Goal;
	BEGIN
		LOOP n := K.Intro(g); IF n = NIL THEN RETURN g END; g := n END
	END Intros;

	PROCEDURE One (IN t: ARRAY OF CHAR): A.List;
		VAR l, r: A.List;
	BEGIN
		l := A.NewList(); l.Add(N(t)); r := A.NewList(); r.Add(l);
		RETURN r
	END One;

	PROCEDURE TestArith*;
		VAR r: K.Root;
	BEGIN
		r := Start("(forall ((x Int)) (=> (< 0 x) (<= 1 x)))");
		UnitAssert.True(K.Arith(Intros(r.Top())), "целое x > 0 даёт x >= 1");
		UnitAssert.True(K.Proved(r), "корень закрыт");
		r := Start("(forall ((x Int)) (=> (<= 0 x) (<= 1 x)))");
		UnitAssert.True(~K.Arith(Intros(r.Top())), "ложная цель не закрывается");
		UnitAssert.True(~K.Proved(r), "ложная лемма не доказана")
	END TestArith;

	PROCEDURE TestInduct*;
		VAR r: K.Root; g, h: K.Goal; nm, srt: ObvStr.Str;
	BEGIN
		r := Start("(forall ((n Int)) (=> (<= 0 n) (= (f n) n)))");
		g := K.Induct(r.Top(), N("n"), One("(- n 1)"));
		UnitAssert.True(g # NIL, "индукция по n принята");
		g := Intros(g); g.Const(0, nm, srt);
		h := K.Unfold(g, X.L2(X.AtomS("f"), X.Atom(nm)));
		UnitAssert.True(h # NIL, "развёртка f");
		UnitAssert.True(K.Arith(h), "шаг индукции — арифметика");
		UnitAssert.True(K.Proved(r), "f(n) = n доказано");
		(* без примера гипотезы индукции шаг не закрывается *)
		r := Start("(forall ((n Int)) (=> (<= 0 n) (= (f n) n)))");
		g := Intros(K.Induct(r.Top(), N("n"), A.NewList())); g.Const(0, nm, srt);
		h := K.Unfold(g, X.L2(X.AtomS("f"), X.Atom(nm)));
		UnitAssert.True(~K.Arith(h), "без гипотезы индукции — отказ");
		UnitAssert.True(~K.Proved(r), "не доказано")
	END TestInduct;

	PROCEDURE TestInductRejects*;
		VAR r: K.Root;
	BEGIN
		r := Start("(forall ((n Int)) (=> (<= 0 n) (= (f n) n)))");
		UnitAssert.True(K.Induct(r.Top(), N("(<= n 0)"), One("(- n 1)")) = NIL, "мера Bool — отказ");
		UnitAssert.True(K.Induct(r.Top(), N("n"), One("true")) = NIL, "пример не того сорта — отказ");
		UnitAssert.True(K.Induct(r.Top(), N("m"), One("(- n 1)")) = NIL, "мера со свободной переменной — отказ");
		UnitAssert.True(K.Induct(Intros(r.Top()), N("n"), One("(- n 1)")) = NIL, "цель без forall — отказ");
		UnitAssert.True(~K.Proved(r), "ничего не доказано")
	END TestInductRejects;

	PROCEDURE TestRules*;
		VAR r: K.Root; g, y, n: K.Goal; t: X.Node;
	BEGIN
		r := Start("(forall ((a (Array Int Int)) (b (Array Int Int)) (i Int) (j Int)) (=> (= i j) (= (select a i) (select a j))))");
		g := Intros(r.Top());
		UnitAssert.True(K.Unfold(g, N("(select a!0 i!2)")) = NIL, "select — не определение");
		UnitAssert.True(K.Congr(g, N("(select a!0 i!2)"), N("(f i!2)")) = NIL, "разные головы — отказ");
		UnitAssert.True(K.Congr(g, N("(select a!0 i!2)"), N("(select b!1 i!2)")) = NIL, "разные массивы — отказ");
		(* ObvFarkas сам добавляет конгруэнцию select (TASK.md 14.3), так что Arith закрыл бы g и без Congr *)
		y := K.Congr(g, N("(select a!0 i!2)"), N("(select a!0 j!3)"));
		UnitAssert.True((y # NIL) & K.Arith(y), "конгруэнция select");
		UnitAssert.True(K.Proved(r), "доказано");
		(* копии: изменение узла клиента не меняет цель ядра *)
		t := g.Target(); t.Add(X.AtomS("junk"));
		UnitAssert.True(g.Target().Len() = 3, "цель ядра не изменилась");
		(* Cases: закрыта одна ветвь — корень открыт *)
		r := Start("(forall ((x Int)) (<= 0 (* x x)))");
		g := Intros(r.Top()); K.Cases(g, N("(<= 0 x!0)"), y, n);
		UnitAssert.True((y # NIL) & (n # NIL), "Cases");
		UnitAssert.True(~K.Arith(y) & ~K.Proved(r), "нелинейная цель не закрыта арифметикой");
		UnitAssert.True(K.Start(Builder(), ObvStr.New("(forall ((x Real)) (<= x x))")).Top() = NIL, "Real — вне фрагмента")
	END TestRules;

	PROCEDURE TestCutWeaken*;
	(* TASK.md open task 9: Cut (лемма + modus ponens), Weaken (меньше гипотез), AndE (части конъюнкции) *)
		VAR r: K.Root; g, l, rest, w: K.Goal; keep: ARRAY 4 OF BOOLEAN;
	BEGIN
		r := Start("(forall ((x Int)) (=> (and (<= 2 x) (<= x 9)) (<= 1 x)))");
		g := Intros(r.Top());
		UnitAssert.True(g.NHyps() = 1, "одна гипотеза-конъюнкция");
		UnitAssert.True(K.AndE(g, 5) = NIL, "AndE: нет гипотезы");
		w := K.AndE(g, 0); UnitAssert.True((w # NIL) & (w.NHyps() = 3), "AndE: две части");
		UnitAssert.True(K.AndE(w, 1) = NIL, "AndE: не конъюнкция — отказ");
		K.Cut(g, N("(forall ((y Int)) (<= y 1))"), l, rest);
		UnitAssert.True((l # NIL) & (rest # NIL), "Cut ложной леммы принят");
		UnitAssert.True(~K.Arith(l) & ~K.Proved(r), "ложная лемма не закрыта — корень открыт");
		K.Cut(g, N("(foo x!0)"), l, rest); UnitAssert.True((l = NIL) & (rest = NIL), "Cut вне фрагмента — отказ");
		K.Cut(g, N("(<= 2 x!0)"), l, rest);
		UnitAssert.True(rest.NHyps() = 2, "Cut: лемма — гипотеза остатка");
		keep[0] := FALSE; keep[1] := TRUE; keep[2] := FALSE; keep[3] := FALSE;
		w := K.Weaken(rest, keep); UnitAssert.True((w # NIL) & (w.NHyps() = 1), "Weaken: одна гипотеза");
		UnitAssert.True(K.Arith(w), "остаток из леммы");
		UnitAssert.True(~K.Proved(r), "лемма ещё не доказана — корень открыт");
		keep[0] := FALSE; w := K.Weaken(l, keep); UnitAssert.True((w # NIL) & (w.NHyps() = 0), "Weaken: без гипотез");
		UnitAssert.True(~K.Arith(w), "лемма без гипотез не закрыта");
		UnitAssert.True(K.Arith(l), "лемма из гипотезы");
		UnitAssert.True(K.Proved(r), "обе ветви Cut закрыты — доказано")
	END TestCutWeaken;

	PROCEDURE TestNormEq*;
		VAR r: K.Root; g, h: K.Goal;
	BEGIN
		UnitAssert.True(K.SamePoly(N("(* (+ x 1) (+ x 1))"), N("(+ (* x x) (* 2 x) 1)")), "(x+1)^2");
		UnitAssert.True(~K.SamePoly(N("(* x x)"), N("(* x y)")), "x*x # x*y");
		r := Start("(forall ((x Int) (y Int)) (= (* x (+ y 1)) (+ x (* y x))))");
		g := Intros(r.Top());
		UnitAssert.True(~K.Arith(g), "произведения — непрозрачные термы");
		UnitAssert.True(K.NormEq(g, N("(* x!0 y!1)"), N("(* y!1 x!0)")) # NIL, "x*y = y*x");
		UnitAssert.True(K.NormEq(g, N("(* x!0 x!0)"), N("(* x!0 y!1)")) = NIL, "разные многочлены — отказ");
		h := K.NormEq(g, N("(* x!0 (+ y!1 1))"), N("(+ x!0 (* y!1 x!0))"));
		UnitAssert.True((h # NIL) & K.Arith(h), "нормальная форма закрывает цель");
		UnitAssert.True(K.Proved(r), "доказано")
	END TestNormEq;

	PROCEDURE TestForged*;
		VAR r: K.Root; g: K.Goal;
	BEGIN
		r := Start("(forall ((x Int)) (<= 1 x))");
		NEW(g);
		UnitAssert.True(~K.Arith(g) & (K.Intro(g) = NIL), "цель не от ядра — отказ");
		UnitAssert.True(~K.Proved(r), "не доказано")
	END TestForged;

	PROCEDURE TestProver*;
		VAR m, msg: ObvStr.Str;
	BEGIN
		UnitAssert.True(P.Prove(Builder(), ObvStr.New("(forall ((n Int)) (=> (<= 0 n) (= (f n) n)))"), m, msg), "поиск: индукция");
		UnitAssert.True(~P.Prove(Builder(), ObvStr.New("(forall ((n Int)) (=> (<= 0 n) (= (f n) (+ n 1))))"), m, msg), "ложная лемма");
		UnitAssert.True(msg # NIL, "причина отказа")
	END TestProver;

END Obv_devLemma.
