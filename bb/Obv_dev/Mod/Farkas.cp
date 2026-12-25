MODULE Obv_devFarkas;
(** Тесты проверки сертификатов Фаркаша ObvFarkas и поиска ObvFarkasFind (TASK.md 14.1). *)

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
		VAR a, b, r: F.Rat;
	BEGIN
		F.ovf := FALSE; F.Make(6, -4, a);
		UnitAssert.True((a.n = -3) & (a.d = 2), "6/-4 = -3/2");
		F.Make(1, 3, b); F.Add(a, b, r);
		UnitAssert.True((r.n = -7) & (r.d = 6), "-3/2 + 1/3");
		F.Mul(a, b, r); UnitAssert.True((r.n = -1) & (r.d = 2), "-3/2 * 1/3");
		F.Int(MAX(LONGINT) DIV 2 + 1, a); F.Int(2, b); F.Mul(a, b, r);
		UnitAssert.True(F.ovf, "переполнение замечено"); F.ovf := FALSE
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

END Obv_devFarkas.
