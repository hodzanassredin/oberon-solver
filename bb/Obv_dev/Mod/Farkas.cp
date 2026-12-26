MODULE Obv_devFarkas;
(** Тесты проверки сертификатов Фаркаша ObvFarkas и поиска ObvFarkasFind (TASK.md 14.1, 14.3). *)

	IMPORT UnitAssert, ObvStr, F := ObvFarkas, FF := ObvFarkasFind;

	PROCEDURE Ctx (IN s: ARRAY OF CHAR): F.Context;
	BEGIN
		RETURN F.Load(ObvStr.New(s))
	END Ctx;

	PROCEDURE Leaf2 (i: INTEGER; li: LONGINT; j: INTEGER; lj: LONGINT): F.Cert;
		VAR c: F.Cert; r: F.Rat;
	BEGIN
		c := F.NewLeaf(2); F.Int(li, r); c.Set(0, i, r); F.Int(lj, r); c.Set(1, j, r);
		RETURN c
	END Leaf2;

	PROCEDURE TestRat*;
		VAR a, b, r: F.Rat; n, d: LONGINT;
	BEGIN
		F.ovf := FALSE; F.Make(6, -4, a);
		UnitAssert.True(F.Small(a, n, d) & (n = -3) & (d = 2), "6/-4 = -3/2");
		F.Make(1, 3, b); F.Add(a, b, r);
		UnitAssert.True(F.Small(r, n, d) & (n = -7) & (d = 6), "-3/2 + 1/3");
		F.Mul(a, b, r); UnitAssert.True(F.Small(r, n, d) & (n = -1) & (d = 2), "-3/2 * 1/3");
		F.Int(MAX(LONGINT) DIV 2 + 1, a); F.Int(2, b); F.Mul(a, b, r);
		UnitAssert.True(~F.ovf & ~F.Small(r, n, d), "переполнение LONGINT — длинное число (ObvBig), не ovf")
	END TestRat;

	PROCEDURE TestValidLeaf*;
		VAR c: F.Context;
	BEGIN
		(* x <= 1, x >= 2: 1·(x - 1 <= 0) + 1·(2 - x <= 0) = 1 <= 0 *)
		c := Ctx("(declare-const x Real)(assert (<= x 1))(assert (>= x 2))");
		UnitAssert.EqualInt(2, c.lits.len, "два литерала");
		UnitAssert.True(F.Check(c, Leaf2(0, 1, 1, 1)), "верный сертификат принят");
		UnitAssert.True(~F.Check(c, Leaf2(0, 1, 1, 2)), "коэффициенты не сокращаются — отказ");
		UnitAssert.True(~F.Check(c, Leaf2(0, -1, 1, -1)), "отрицательный множитель у <= — отказ");
		UnitAssert.True(~F.Check(c, Leaf2(0, 1, 5, 1)), "нет такого литерала — отказ");
		UnitAssert.True(~F.Check(c, NIL), "NIL — отказ")
	END TestValidLeaf;

	PROCEDURE TestStrict*;
		VAR c: F.Context;
	BEGIN
		(* x < y, y <= x: сумма 0 < 0 *)
		c := Ctx("(declare-const x Real)(declare-const y Real)(assert (and (< x y) (<= y x)))");
		UnitAssert.True(F.Check(c, Leaf2(0, 1, 1, 1)), "0 < 0");
		c := Ctx("(declare-const x Real)(declare-const y Real)(assert (and (<= x y) (<= y x)))");
		UnitAssert.True(~F.Check(c, Leaf2(0, 1, 1, 1)), "0 <= 0 — не противоречие")
	END TestStrict;

	PROCEDURE TestIntRounding*;
		VAR c: F.Context; l: F.Cert; r: F.Rat;
	BEGIN
		(* над Int: 2x = 1 несовместно (НОД 2 не делит 1); над Real — совместно *)
		c := Ctx("(declare-const x Int)(assert (= (* 2 x) 1))");
		l := F.NewLeaf(1); F.Int(1, r); l.Set(0, 0, r);
		UnitAssert.True(F.Check(c, l), "Int: 2x = 1");
		c := Ctx("(declare-const x Real)(assert (= (* 2 x) 1))");
		UnitAssert.True(~F.Check(c, l), "Real: 2x = 1 совместно");
		UnitAssert.True(FF.Find(c) = NIL, "Real: поиск не находит");
		(* Int: 0 < x < 1 *)
		c := Ctx("(declare-const x Int)(assert (< 0 x))(assert (< x 1))");
		UnitAssert.True(F.Check(c, Leaf2(0, 1, 1, 1)), "Int: x > 0, x < 1")
	END TestIntRounding;

	PROCEDURE TestFindSplit*;
		VAR c: F.Context; k: F.Cert;
	BEGIN
		c := Ctx("(declare-const i Int)(declare-const n Int)(assert (and (>= n 0) (>= i 0) (<= i n) (not (< i n))))(assert (not (= i n)))");
		k := FF.Find(c);
		UnitAssert.True((k # NIL) & (k.split >= 0), "дерево случаев по i # n");
		UnitAssert.True(F.Check(Ctx("(declare-const i Int)(declare-const n Int)(assert (and (>= n 0) (>= i 0) (<= i n) (not (< i n))))(assert (not (= i n)))"), k), "проверено");
		UnitAssert.True(FF.Certify(ObvStr.New("(declare-const a Int)(declare-const i Int)(assert (and (>= a 0) (>= i 0) (< i a)))(assert (not (and (>= i 0) (< i a))))")), "границы массива");
		UnitAssert.True(~FF.Certify(ObvStr.New("(declare-const x Int)(assert (> x 0))(assert (not (> x 1)))")), "совместно — нет сертификата");
		(* сертификат для одного запроса не принимается для другого *)
		c := Ctx("(declare-const i Int)(declare-const n Int)(assert (and (>= n 0) (>= i 0) (<= i n) (< i n)))(assert (not (= i n)))");
		UnitAssert.True(~F.Check(c, k), "чужой сертификат — отказ")
	END TestFindSplit;

	PROCEDURE TestOpaque*;
	BEGIN
		(* (f x) и (div a 2) — непрозрачные переменные; кванторы пропускаются *)
		UnitAssert.True(FF.Certify(ObvStr.New("(declare-fun f (Int) Int)(declare-const a Int)(assert (forall ((y Int)) (> (f y) 0)))(assert (<= (+ (f 1) (div a 2)) 3))(assert (> (+ (div a 2) (* 2 (f 1)) (- (f 1))) 3))")), "непрозрачные термы");
		UnitAssert.True(~FF.Certify(ObvStr.New("(declare-fun f (Int) Int)(assert (forall ((y Int)) (> (f y) 0)))(assert (< (f 1) 0))")), "квантор не используется")
	END TestOpaque;

	PROCEDURE Cert (IN s: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN FF.Certify(ObvStr.New(s))
	END Cert;

	PROCEDURE TestBool*;
	BEGIN
		UnitAssert.True(Cert("(declare-const p Bool)(assert p)(assert (not p))"), "p и ~p");
		UnitAssert.True(Cert("(declare-const p Bool)(declare-const x Int)(assert (>= x 0))(assert (= p (< x 0)))(assert p)"), "p = (x < 0), x >= 0");
		UnitAssert.True(~Cert("(declare-const p Bool)(declare-const q Bool)(assert (or p q))(assert (not p))"), "совместно");
		UnitAssert.True(Cert("(declare-const a (Array Int Int))(declare-const b (Array Int Int))(assert (= a b))(assert (not (= a b)))"), "равенство термов другого сорта");
		UnitAssert.True(Cert("(declare-const p Bool)(declare-const x Int)(assert (ite p (> x 0) (> x 1)))(assert (< x 0))"), "булев ite")
	END TestBool;

	PROCEDURE TestDivMod*;
	BEGIN
		UnitAssert.True(Cert("(declare-const q Int)(assert (>= q 0))(assert (< (div q 8) 0))"), "q >= 0 -> q div 8 >= 0");
		UnitAssert.True(Cert("(assert (not (= (div 7 2) 3)))"), "7 div 2 = 3");
		UnitAssert.True(~Cert("(assert (not (= (div 7 2) 4)))"), "7 div 2 # 4 — истина, нет сертификата");
		UnitAssert.True(~Cert("(assert (not (= (mod (- 7) 2) (- 1))))"), "-7 mod 2 # -1");
		UnitAssert.True(~Cert("(declare-const x Int)(assert (= (mod x 3) 2))"), "x mod 3 = 2 совместно");
		UnitAssert.True(Cert("(declare-const x Int)(assert (= (mod x 3) 3))"), "x mod 3 < 3")
	END TestDivMod;

	PROCEDURE TestArrays*;
	BEGIN
		UnitAssert.True(Cert("(declare-const a (Array Int Int))(declare-const i Int)(declare-const v Int)(assert (not (= (select (store a i v) i) v)))"), "чтение записанного");
		UnitAssert.True(~Cert("(declare-const a (Array Int Int))(declare-const i Int)(declare-const j Int)(declare-const v Int)(assert (not (= (select (store a i v) j) v)))"), "другой индекс — совместно");
		UnitAssert.True(Cert("(declare-const a (Array Int Int))(declare-const i Int)(declare-const v Int)(assert (not (= (select (store a i v) (+ i 1)) (select a (+ i 1)))))"), "чтение мимо записи");
		UnitAssert.True(Cert("(declare-const a (Array Int Int))(declare-const i Int)(declare-const j Int)(assert (= i j))(assert (not (= (select a i) (select a j))))"), "конгруэнция select");
		UnitAssert.True(Cert("(declare-const t (Array Int Int))(declare-const i Int)(declare-const j Int)(assert (not (and (= (select (store (store t i (select t j)) j (select t i)) i) (select t j)) (= (select (store (store t i (select t j)) j (select t i)) j) (select t i)))))"), "обмен элементов")
	END TestArrays;

	PROCEDURE TestUnfold*;
	BEGIN
		UnitAssert.True(Cert("(define-fun-rec f ((x Int)) Int (ite (<= x 0) 0 (+ 1 (f (- x 1)))))(assert (not (= (f 0) 0)))"), "f(0) = 0 развёрткой");
		UnitAssert.True(~Cert("(define-fun-rec f ((x Int)) Int (ite (<= x 0) 0 (+ 1 (f (- x 1)))))(assert (not (= (f 1) 0)))"), "f(1) # 0 — нет сертификата");
		UnitAssert.True(Cert("(define-fun g ((x Int) (y Int)) Int (- x y))(declare-const y Int)(declare-const x Int)(assert (not (= (g y x) (- y x))))"), "подстановка без захвата имён параметров")
	END TestUnfold;

	PROCEDURE TestCut*;
		VAR c: F.Context; k, l: F.Cert; r: F.Rat;
	BEGIN
		(* x + z = 0, z - x = 1: 2z = 1 над Int несовместно только после отсечения из суммы *)
		c := Ctx("(declare-const x Int)(declare-const z Int)(assert (= (+ x z) 0))(assert (= (- z x) 1))");
		l := F.NewLeaf(1); F.Int(1, r); l.Set(0, 2, r);
		k := F.NewCut(2, l); F.Int(1, r); k.Set(0, 0, r); k.Set(1, 1, r);
		UnitAssert.True(F.Check(c, k), "отсечение 2z = 1");
		UnitAssert.True(~F.Check(Ctx("(declare-const x Real)(declare-const z Real)(assert (= (+ x z) 0))(assert (= (- z x) 1))"), k), "Real — отказ");
		UnitAssert.True(Cert("(declare-const x Int)(declare-const z Int)(assert (= (+ x z) 0))(assert (= (- z x) 1))"), "поиск находит отсечение");
		(* неравенства: x - y <= 0 с множителем -1 — отказ *)
		c := Ctx("(declare-const x Int)(declare-const y Int)(assert (<= x y))(assert (>= x (+ y 1)))");
		l := F.NewLeaf(1); F.Int(1, r); l.Set(0, 2, r);
		k := F.NewCut(1, l); F.Int(-1, r); k.Set(0, 0, r);
		UnitAssert.True(~F.Check(c, k), "отрицательный множитель неравенства в отсечении — отказ");
		UnitAssert.True(Cert("(declare-const q Int)(declare-const m Int)(assert (= q (+ (* 4 m) 1)))(assert (= q (* 4 (+ m 1))))"), "4m + 1 = 4m + 4")
	END TestCut;

	PROCEDURE Both (IN s: ARRAY OF CHAR; IN msg: ARRAY OF CHAR);
	(* без ветвления по целым сертификата нет, с ним — есть и проверен *)
	BEGIN
		FF.bbOn := FALSE; UnitAssert.True(~Cert(s), msg + ": без ветвления");
		FF.bbOn := TRUE; UnitAssert.True(Cert(s), msg + ": с ветвлением")
	END Both;

	PROCEDURE TestBranchBound*;
	(* x - 5y = -6 и 0.9 <= x <= 1: исключение y над рациональными теряет делимость (x = 1, 5y = 7);
		нужен узел x_v <= k | x_v >= k + 1 *)
		CONST
			q = "(declare-const x Int)(declare-const y Int)(assert (<= 0 y))(assert (<= y 4))(assert (<= (- 6) (- x (* 5 y))))(assert (<= (* 2 (- x (* 5 y))) (- 11)))(assert (<= 9 (* 10 x)))(assert (<= x 1))";
			qr = "(declare-const x Real)(declare-const y Real)(assert (<= 0 y))(assert (<= y 4))(assert (<= (- 6) (- x (* 5 y))))(assert (<= (* 2 (- x (* 5 y))) (- 11)))(assert (<= 9 (* 10 x)))(assert (<= x 1))";
		VAR k, f: F.Cert; h, one: F.Rat;
	BEGIN
		Both(q, "x - 5y = -6, x = 1");
		Both("(declare-const x Int)(declare-const y Int)(declare-const z Int)(assert (= (+ (* 3 x) (* 5 y)) (+ (* 7 z) 2)))(assert (<= 0 x))(assert (<= x 1))(assert (<= 0 y))(assert (<= y 1))(assert (<= 0 z))(assert (<= z 1))", "3x + 5y = 7z + 2 на {0, 1}");
		UnitAssert.True(~Cert("(declare-const x Int)(declare-const y Int)(assert (<= 0 y))(assert (<= y 4))(assert (<= (- 6) (- x (* 5 y))))(assert (<= (* 2 (- x (* 5 y))) (- 11)))(assert (<= 9 (* 10 x)))(assert (<= x 4))"), "x = 4, y = 2 — совместно, сертификата нет");
		k := FF.Find(Ctx(q));
		UnitAssert.True((k # NIL) & (k.split = -3), "узел ветвления по целому");
		IF (k = NIL) OR (k.split # -3) THEN RETURN END;
		UnitAssert.True(F.Check(Ctx(q), k), "дерево ветвлений проверено");
		UnitAssert.True(~F.Check(Ctx(qr), k), "Real — ветвление по целому отвергнуто");
		F.Make(1, 2, h); f := F.NewIntSplit(k.bv, h, k.kids.Get(0)(F.Cert), k.kids.Get(1)(F.Cert));
		UnitAssert.True(~F.Check(Ctx(q), f), "нецелая граница — отказ");
		F.Int(1, one); F.Add(k.bk, one, h); f := F.NewIntSplit(k.bv, h, k.kids.Get(0)(F.Cert), k.kids.Get(1)(F.Cert));
		UnitAssert.True(~F.Check(Ctx(q), f), "сдвинутая граница — поддеревья не сходятся");
		f := F.NewIntSplit(k.bv, k.bk, k.kids.Get(1)(F.Cert), k.kids.Get(0)(F.Cert));
		UnitAssert.True(~F.Check(Ctx(q), f), "ветви переставлены — отказ");
		f := F.NewIntSplit(k.bv, k.bk, k.kids.Get(0)(F.Cert), NIL);
		UnitAssert.True(~F.Check(Ctx(q), f), "нет второй ветви — отказ");
		f := F.NewIntSplit(k.bv + 100, k.bk, k.kids.Get(0)(F.Cert), k.kids.Get(1)(F.Cert));
		UnitAssert.True(~F.Check(Ctx(q), f), "нет такой переменной — отказ")
	END TestBranchBound;

END Obv_devFarkas.
