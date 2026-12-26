MODULE Obv_devAlethe;
(** Тесты проверки доказательств Alethe на CP ObvAlethe (TASK.md 14.2): по правилу верное
	доказательство принимается, подделанный шаг отвергается (или, где проверщик неполон, — дыра). *)

	IMPORT UnitAssert, AL := ObvAlethe;

	CONST
		pq = "(declare-const p Bool)(declare-const q Bool)(declare-const r Bool)";
		fx = "(declare-fun f (Int) Int)(declare-const a Int)(declare-const b Int)(declare-const c Int)";
		fl = "(declare-const x Int)(declare-const y Real)(declare-const p Bool)(declare-const q Bool)(declare-const r Bool)(declare-fun f (Int) Int)(declare-const a Int)(declare-const b Int)(declare-const c Int)(assert false)";

	PROCEDURE Is (st: INTEGER; IN problem, proof, msg: ARRAY OF CHAR);
	BEGIN
		UnitAssert.EqualInt(st, AL.CheckText(problem, proof), msg)
	END Is;

	PROCEDURE Step (st: INTEGER; IN step, msg: ARRAY OF CHAR);
	(* один шаг t1 в доказательстве из (assert false) *)
	BEGIN
		Is(st, fl, "(assume a0 false)" + step + "(step t9 (cl) :rule resolution :premises (a0))", msg)
	END Step;

	PROCEDURE TestResolution*;
		CONST q = pq + "(assert (or p q))(assert (not p))(assert (not q))";
	BEGIN
		Is(AL.checked, q, "(assume a0 (or p q))(assume a1 (not p))(assume a2 (not q))(step t1 (cl p q) :rule or :premises (a0))(step t2 (cl) :rule resolution :premises (t1 a1 a2))", "резолюция");
		Is(AL.rejected, q, "(assume a0 (or p q))(assume a1 (not p))(assume a2 (not q))(step t1 (cl p q) :rule or :premises (a0))(step t2 (cl) :rule resolution :premises (t1 a1))", "подделка: пропущена посылка");
		Is(AL.rejected, q, "(assume a0 (or p q))(assume a1 (not p))(assume a2 (not q))(step t1 (cl p) :rule or :premises (a0))(step t2 (cl) :rule resolution :premises (t1 a1))", "подделка: or теряет литерал");
		Is(AL.holey, q, "(assume a0 (or p q r))(assume a1 (not p))(assume a2 (not q))(step t1 (cl) :rule hole :premises (a0 a1 a2))", "hole и чужое допущение — дыры");
		Is(AL.rejected, q, "(assume a0 (or p q))(step t1 (cl p q) :rule or :premises (a0))", "не пустая дизъюнкция в конце");
		Is(AL.rejected, q, "(assume a0 (or p q))(step t1 (cl) :rule resolution :premises (a5))", "неизвестная посылка")
	END TestResolution;

	PROCEDURE TestTautologies*;
	BEGIN
		Step(AL.checked, "(step t1 (cl (not (and p q)) q) :rule and_pos :args (1))", "and_pos");
		Step(AL.rejected, "(step t1 (cl (not (and p q)) r) :rule and_pos :args (1))", "and_pos подделка");
		Step(AL.checked, "(step t1 (cl (not (= p q)) (not p) q) :rule equiv_pos2)", "equiv_pos2");
		Step(AL.rejected, "(step t1 (cl (not (= p q)) p q) :rule equiv_pos2)", "equiv_pos2 подделка");
		Step(AL.checked, "(step t1 (cl (not (ite p q r)) (not p) q) :rule ite_pos2)", "ite_pos2");
		Step(AL.checked, "(step t1 (cl (= (=> p false) (not p))) :rule implies_simplify)", "implies_simplify");
		Step(AL.checked, '(step t1 (cl (= (and p (and q r)) (and r q p))) :rule hole :args ("ACI_NORM" (= (and p (and q r)) (and r q p))))', "ACI_NORM как тавтология");
		Step(AL.holey, '(step t1 (cl (= (and p q) (or p q))) :rule hole :args ("ACI_NORM" (= (and p q) (or p q))))', "ACI_NORM не тавтология — дыра");
		Step(AL.holey, "(step t1 (cl (= x 1)) :rule trust)", "неизвестное правило — дыра")
	END TestTautologies;

	PROCEDURE TestEquality*;
		CONST q = fx + "(assert (= a b))(assert (= b c))(assert (not (= (f a) (f c))))";
	BEGIN
		Is(AL.checked, q, "(assume a0 (= a b))(assume a1 (= b c))(assume a2 (not (= (f a) (f c))))(step t1 (cl (= a c)) :rule trans :premises (a0 a1))(step t2 (cl (= (f a) (f c))) :rule cong :premises (t1))(step t3 (cl) :rule resolution :premises (a2 t2))", "trans, cong");
		Is(AL.rejected, q, "(assume a0 (= a b))(assume a1 (= b c))(assume a2 (not (= (f a) (f c))))(step t1 (cl (= a c)) :rule trans :premises (a0))(step t2 (cl (= (f a) (f c))) :rule cong :premises (t1))(step t3 (cl) :rule resolution :premises (a2 t2))", "trans подделка");
		Is(AL.rejected, q, "(assume a0 (= a b))(assume a1 (= b c))(assume a2 (not (= (f a) (f c))))(step t2 (cl (= (f a) (f c))) :rule cong :premises (a0))(step t3 (cl) :rule resolution :premises (a2 t2))", "cong подделка");
		Is(AL.checked, q, "(assume a0 (= a b))(assume a1 (= b c))(assume a2 (not (= (f a) (f c))))(step t0 (cl (= b a)) :rule symm :premises (a0))(step t1 (cl (= a c)) :rule trans :premises (t0 a1))(step t2 (cl (= (f a) (f c))) :rule cong :premises (t1))(step t3 (cl) :rule resolution :premises (a2 t2))", "symm, обращённая посылка trans");
		Step(AL.checked, "(step t1 (cl (= x x)) :rule refl)", "refl");
		Step(AL.rejected, "(step t1 (cl (= x 1)) :rule refl)", "refl подделка");
		Step(AL.checked, "(step t1 (cl (not (= a b)) (= (f a) (f b))) :rule eq_congruent)", "eq_congruent");
		Step(AL.rejected, "(step t1 (cl (not (= a b)) (= (f a) (f c))) :rule eq_congruent)", "eq_congruent подделка")
	END TestEquality;

	PROCEDURE TestArith*;
		CONST q = "(declare-const x Int)(assert (> x 2))(assert (< x 1))";
			qr = "(declare-const x Real)(assert (> x 0))(assert (< x 1))";
	BEGIN
		Is(AL.checked, q, "(assume a0 (> x 2))(assume a1 (< x 1))(step t1 (cl (not (> x 2)) (not (< x 1))) :rule la_generic :args (1 1))(step t2 (cl) :rule resolution :premises (t1 a0 a1))", "la_generic (Фаркаш)");
		Is(AL.holey, qr, "(assume a0 (> x 0))(assume a1 (< x 1))(step t1 (cl (not (> x 0)) (not (< x 1))) :rule la_generic :args (1 1))(step t2 (cl) :rule resolution :premises (t1 a0 a1))", "la_generic подделка (Real) — не принят");
		Is(AL.checked, "(declare-const x Int)(assert (> x 0))(assert (< x 1))", "(assume a0 (> x 0))(assume a1 (< x 1))(step t1 (cl (not (> x 0)) (not (< x 1))) :rule la_generic :args (1 1))(step t2 (cl) :rule resolution :premises (t1 a0 a1))", "то же над Int — целочисленное усиление");
		Step(AL.checked, "(step t1 (cl (or (= x 0) (not (<= x 0)) (not (<= 0 x)))) :rule la_disequality)", "la_disequality");
		Step(AL.checked, "(step t1 (cl (=> (and (> 2 0) (< x 1)) (< (* 2 x) (* 2 1)))) :rule la_mult_pos)", "la_mult_pos");
		Step(AL.checked, "(step t1 (cl (=> (and (< -1 0) (>= x 1)) (<= (* -1 x) (* -1 1)))) :rule la_mult_neg)", "la_mult_neg");
		Step(AL.checked, "(step t1 (cl (= (* (+ x 1) x) (+ (* x x) x))) :rule poly_simp)", "poly_simp нелинейный");
		Step(AL.holey, "(step t1 (cl (= (* (+ x 1) x) (+ (* x x) 1))) :rule poly_simp)", "poly_simp подделка — не принят");
		Step(AL.checked, "(step t1 (cl (= (+ 1 (* 2 3)) 7)) :rule evaluate)", "evaluate");
		Step(AL.checked, "(step t1 (cl (= (mod (- 7) 2) 1)) :rule evaluate)", "evaluate mod");
		Step(AL.rejected, "(step t1 (cl (= (+ 1 2) 4)) :rule evaluate)", "evaluate подделка");
		Step(AL.checked, "(step t1 (cl (= (>= 0 0) true)) :rule evaluate)", "evaluate Bool")
	END TestArith;

	PROCEDURE TestRare*;
	BEGIN
		Step(AL.checked, '(step t1 (cl (= (<= x 3) (not (>= x (+ 3 1))))) :rule rare_rewrite :args ("arith-leq-norm" x 3))', "arith-leq-norm над Int");
		Step(AL.holey, '(step t1 (cl (= (<= y 3.0) (not (>= y (+ 3.0 1.0))))) :rule rare_rewrite :args ("arith-leq-norm" y 3.0))', "arith-leq-norm над Real неверно — не принят");
		Step(AL.checked, '(step t1 (cl (= (not (not (> x 1))) (> x 1))) :rule rare_rewrite :args ("bool-double-not-elim" (> x 1)))', "bool-double-not-elim");
		Step(AL.checked, '(step t1 (cl (= (< x 3) (not (>= x 3)))) :rule rare_rewrite :args ("arith-elim-lt" x 3))', "arith-elim-lt");
		Is(AL.checked, "(declare-const m (Array Int Int))(declare-const i Int)(assert false)", '(assume a0 false)(step t1 (cl (= (select (store m i 5) i) 5)) :rule rare_rewrite :args ("array-read-over-write" m i 5))(step t2 (cl) :rule resolution :premises (a0))', "array-read-over-write");
		Is(AL.rejected, "(declare-const m (Array Int Int))(declare-const i Int)(assert false)", '(assume a0 false)(step t1 (cl (= (select (store m i 5) i) 6)) :rule rare_rewrite :args ("array-read-over-write" m i 5))(step t2 (cl) :rule resolution :premises (a0))', "array-read-over-write подделка");
		Step(AL.checked, '(step t1 (cl (and (<= (* 8 (div x 8)) x) (< x (* 8 (+ (div x 8) 1))))) :rule hole :args ("ARITH_REDUCTION" (div x 8)))', "дыра ARITH_REDUCTION проверена аксиомами div");
		Step(AL.holey, '(step t1 (cl (< x (* 8 (div x 8)))) :rule hole :args ("ARITH_REDUCTION" (div x 8)))', "ложная дыра div не принята");
		Step(AL.checked, "(step t1 (cl (ite p (= (ite p a b) a) (= (ite p a b) b))) :rule hole)", "аксиома ite");
		Step(AL.holey, "(step t1 (cl (ite p (= (ite p a b) b) (= (ite p a b) a))) :rule hole)", "ложная аксиома ite не принята");
		Is(AL.checked, "(declare-const m (Array Int Int))(declare-const i Int)(declare-const j Int)(assert (not (= i j)))(assert false)", '(assume a0 (not (= i j)))(assume a1 false)(step t1 (cl (= (store (store m i 1) j 2) (store (store m j 2) i 1))) :rule rare_rewrite :premises (a0) :args ("array-store-swap" m i j 1 2))(step t2 (cl) :rule resolution :premises (a1))', "array-store-swap при i # j");
		Is(AL.holey, "(declare-const m (Array Int Int))(declare-const i Int)(declare-const j Int)(assert false)", '(assume a1 false)(step t1 (cl (= (store (store m i 1) j 2) (store (store m j 2) i 1))) :rule rare_rewrite :args ("array-store-swap" m i j 1 2))(step t2 (cl) :rule resolution :premises (a1))', "array-store-swap без посылки — не принят");
		Is(AL.checked, "(declare-fun P (Int) Bool)(assert (forall ((z Int)) (! (P z) :pattern ((P z)) :qid q1)))(assert (not (P 3)))", "(assume a0 (forall ((z Int)) (P z)))(assume a1 (not (P 3)))(step t1 (cl (or (not (forall ((z Int)) (P z))) (P 3))) :rule forall_inst :args (3))(step t2 (cl (not (forall ((z Int)) (P z))) (P 3)) :rule or :premises (t1))(step t3 (cl) :rule resolution :premises (t2 a0 a1))", "допущение без аннотаций (! ... :pattern)")
	END TestRare;

	PROCEDURE TestQuantifiers*;
		CONST q = "(declare-fun P (Int) Bool)(assert (forall ((z Int)) (P z)))(assert (not (P 3)))";
			pre = "(assume a0 (forall ((z Int)) (P z)))(assume a1 (not (P 3)))";
			post = "(step t2 (cl (not (forall ((z Int)) (P z))) (P 3)) :rule or :premises (t1))(step t3 (cl) :rule resolution :premises (t2 a0 a1))";
			b = "(declare-const w Int)(assert (forall ((z Int)) (> (+ z 1) z)))(assert (not (forall ((z Int)) (> (+ 1 z) z))))";
			bpre = "(assume a0 (forall ((z Int)) (> (+ z 1) z)))(assume a1 (not (forall ((z Int)) (> (+ 1 z) z))))(anchor :step t2 :args ((z Int) (:= (z Int) z)))";
			bpost = "(step t2.t2 (cl (= z z)) :rule refl)(step t2.t3 (cl (= (> (+ z 1) z) (> (+ 1 z) z))) :rule cong :premises (t2.t1 t2.t2))(step t2 (cl (= (forall ((z Int)) (> (+ z 1) z)) (forall ((z Int)) (> (+ 1 z) z)))) :rule bind)(step t3 (cl (not (= (forall ((z Int)) (> (+ z 1) z)) (forall ((z Int)) (> (+ 1 z) z)))) (not (forall ((z Int)) (> (+ z 1) z))) (forall ((z Int)) (> (+ 1 z) z))) :rule equiv_pos2)(step t4 (cl) :rule resolution :premises (t3 t2 a0 a1))";
	BEGIN
		Is(AL.checked, q, pre + "(step t1 (cl (or (not (forall ((z Int)) (P z))) (P 3))) :rule forall_inst :args (3))" + post, "forall_inst");
		Is(AL.rejected, q, pre + "(step t1 (cl (or (not (forall ((z Int)) (P z))) (P 3))) :rule forall_inst :args (4))" + post, "forall_inst подделка");
		Is(AL.rejected, q, pre + "(step t1 (cl (or (not (forall ((z Int)) (P z))) (P 3))) :rule forall_inst :args (3.0))" + post, "forall_inst: сорт аргумента");
		Is(AL.checked, b, bpre + "(step t2.t1 (cl (= (+ z 1) (+ 1 z))) :rule poly_simp)" + bpost, "bind");
		Is(AL.holey, b + "(assert (= z 0))", "(assume a5 (= z 0))" + bpre + "(step t2.t1 (cl (= (+ z 1) (+ 1 z))) :rule poly_simp :premises (a5))" + bpost, "bind: посылка снаружи с переменной z — дыра")
	END TestQuantifiers;

	PROCEDURE TestSkolem*;
	(* sko_forall / sko_exists: x := (choice ((x S)) ¬φ), последний шаг подвывода — φ[σ] = ψ; refl в контексте подстановки *)
		CONST
			ch = "(choice ((z Int)) (not (> z a)))";
			anc = "(anchor :step t2 :args ((:= (z Int) " + ch + ")))";
			body = "(step t2.t1 (cl (= (> z a) (> " + ch + " a))) :rule refl)";
	BEGIN
		Step(AL.checked, anc + body + "(step t2 (cl (= (forall ((z Int)) (> z a)) (> " + ch + " a))) :rule sko_forall)", "sko_forall");
		Step(AL.checked, "(anchor :step t2 :args ((:= (z Int) (choice ((z Int)) (> z a)))))(step t2.t1 (cl (= (> z a) (> (choice ((z Int)) (> z a)) a))) :rule refl)(step t2 (cl (= (exists ((z Int)) (> z a)) (> (choice ((z Int)) (> z a)) a))) :rule sko_exists)", "sko_exists");
		Step(AL.rejected, "(anchor :step t2 :args ((:= (z Int) (choice ((z Int)) (> z a)))))(step t2.t1 (cl (= (> z a) (> (choice ((z Int)) (> z a)) a))) :rule refl)(step t2 (cl (= (forall ((z Int)) (> z a)) (> (choice ((z Int)) (> z a)) a))) :rule sko_forall)", "sko_forall: выбор не свидетель отрицания — подделка");
		Step(AL.rejected, anc + body + "(step t2 (cl (= (forall ((z Int)) (> z a)) (> b a))) :rule sko_forall)", "sko_forall: заключение не из подвывода — подделка");
		Step(AL.holey, anc + "(step t2.t1 (cl (= (> z a) (> b a))) :rule refl)(step t2 (cl (= (forall ((z Int)) (> z a)) (> b a))) :rule sko_forall)", "refl в контексте: a[σ] # b — не принят");
		Step(AL.rejected, anc + body + "(step t2 (cl (= (forall ((z Int)) (> z b)) (> " + ch + " a))) :rule sko_forall)", "sko_forall: другое тело — подделка")
	END TestSkolem;

	PROCEDURE TestArithHoles*;
	(* mod поверх mod, abs, знак произведения *)
	BEGIN
		Step(AL.checked, '(step t1 (cl (= (mod (+ a (mod (+ b c) 7)) 7) (mod (+ a (+ b c)) 7))) :rule rare_rewrite :args ("arith-mod-over-mod" 7 (rare-list a) (+ b c) rare-list))', "arith-mod-over-mod");
		Step(AL.checked, '(step t1 (cl (= (mod (* 3 (mod b 7)) 7) (mod (* 3 b) 7))) :rule rare_rewrite :args ("arith-mod-over-mod" 7 b))', "arith-mod-over-mod под умножением");
		Step(AL.holey, '(step t1 (cl (= (mod (+ a (mod b 5)) 7) (mod (+ a b) 7))) :rule rare_rewrite :args ("arith-mod-over-mod" 7 (rare-list a) b rare-list))', "arith-mod-over-mod: другой модуль — не принят");
		Step(AL.holey, '(step t1 (cl (= (mod (div (mod b 7) 2) 7) (mod (div b 2) 7))) :rule rare_rewrite :args ("arith-mod-over-mod" 7 b))', "arith-mod-over-mod под div — не принят");
		Step(AL.checked, '(step t1 (cl (= (= (abs a) (abs b)) (or (= a b) (= a (- b))))) :rule rare_rewrite :args ("arith-abs-eq" a b))', "arith-abs-eq");
		Step(AL.holey, '(step t1 (cl (= (= (abs a) (abs b)) (= a b))) :rule rare_rewrite :args ("arith-abs-eq" a b))', "arith-abs-eq подделка — не принят");
		Step(AL.checked, '(step t1 (cl (= (> (abs a) (abs b)) (ite (>= a 0) (ite (>= b 0) (> a b) (> a (- b))) (ite (>= b 0) (> (- a) b) (> (- a) (- b)))))) :rule rare_rewrite :args ("arith-abs-int-gt" a b))', "arith-abs-int-gt");
		Step(AL.holey, '(step t1 (cl (= (> (abs a) (abs b)) (ite (>= a 0) (ite (>= b 0) (> a b) (> a b)) (ite (>= b 0) (> (- a) b) (> (- a) (- b)))))) :rule rare_rewrite :args ("arith-abs-int-gt" a b))', "arith-abs-int-gt подделка — не принят");
		Step(AL.checked, '(step t1 (cl (>= (abs (- a 1)) (- 1 a))) :rule rare_rewrite :args ("arith-abs-ge" a))', "abs по определению (Фаркаш)");
		Step(AL.checked, '(step t1 (cl (=> (not (= a 0)) (> (* a a) 0))) :rule hole :args ("ARITH_MULT_SIGN" (not (= a 0)) (* a a)))', "ARITH_MULT_SIGN, чётная степень");
		Step(AL.checked, '(step t1 (cl (=> (and (< a 0) (> b 0)) (< (* a b) 0))) :rule hole :args ("ARITH_MULT_SIGN" (and (< a 0) (> b 0)) (* a b)))', "ARITH_MULT_SIGN, разные знаки");
		Step(AL.holey, '(step t1 (cl (=> (not (= a 0)) (> (* a b) 0))) :rule hole :args ("ARITH_MULT_SIGN" (not (= a 0)) (* a b)))', "ARITH_MULT_SIGN: сомножитель без литерала — не принят");
		Step(AL.holey, '(step t1 (cl (=> (< a 0) (> (* a a a) 0))) :rule hole :args ("ARITH_MULT_SIGN" (< a 0) (* a a a)))', "ARITH_MULT_SIGN: неверный знак — не принят");
		Step(AL.holey, '(step t1 (cl (=> (not (= a 0)) (> (* a a a) 0))) :rule hole :args ("ARITH_MULT_SIGN" (not (= a 0)) (* a a a)))', "ARITH_MULT_SIGN: нечётная степень при a # 0 — не принят")
	END TestArithHoles;

	PROCEDURE TestMiniscope*;
	(* дыра cvc5 без идентификатора: вынос дизъюнкта без связанных переменных из-под forall *)
	BEGIN
		Step(AL.checked, "(step t1 (cl (= (forall ((z Int)) (or p (or (> z a) (< z b)))) (or p (forall ((z Int)) (or (> z a) (< z b)))))) :rule hole)", "миниатюризация");
		Step(AL.checked, "(step t1 (cl (= (or p (forall ((z Int)) (or (> z a) (< z b)))) (forall ((z Int)) (or p (> z a) (< z b))))) :rule hole)", "миниатюризация, обратное равенство");
		Step(AL.holey, "(step t1 (cl (= (forall ((z Int)) (or (> z 0) (or (> z a) (< z b)))) (or (> z 0) (forall ((z Int)) (or (> z a) (< z b)))))) :rule hole)", "вынесен дизъюнкт со связанной переменной — не принят");
		Step(AL.holey, "(step t1 (cl (= (forall ((z Int)) (or p (> z a))) (or p (forall ((z Int)) (or (> z a) (< z b)))))) :rule hole)", "лишний дизъюнкт под квантором — не принят")
	END TestMiniscope;

	PROCEDURE TestSubproof*;
		CONST q = pq + "(assert (and p (not p)))";
	BEGIN
		Is(AL.checked, q, "(assume a0 (and p (not p)))(anchor :step t1)(assume t1.a0 (not q))(assume t1.a1 q)(step t1.t1 (cl) :rule resolution :premises (t1.a0 t1.a1))(step t1 (cl (not (not q)) (not q) false) :rule subproof :discharge (t1.a0 t1.a1))(step t2 (cl p) :rule and :premises (a0))(step t3 (cl (not p)) :rule and :premises (a0))(step t4 (cl) :rule resolution :premises (t2 t3))", "subproof");
		Is(AL.rejected, q, "(assume a0 (and p (not p)))(anchor :step t1)(assume t1.a0 (not q))(assume t1.a1 q)(step t1.t1 (cl) :rule resolution :premises (t1.a0 t1.a1))(step t1 (cl (not q)) :rule subproof :discharge (t1.a1))(step t2 (cl p) :rule and :premises (a0))(step t3 (cl (not p)) :rule and :premises (a0))(step t4 (cl) :rule resolution :premises (t2 t3))", "subproof: снято не всё");
		Is(AL.rejected, q, "(assume a0 (and p (not p)))(anchor :step t1)(assume t1.a0 q)(step t1.t1 (cl q) :rule resolution :premises (t1.a0))(step t1 (cl (not q) q) :rule subproof :discharge (t1.a0))(step t2 (cl) :rule resolution :premises (t1.t1))", "шаг подвывода снаружи не виден")
	END TestSubproof;

END Obv_devAlethe.
