MODULE Obv_devBig;
(** Тесты длинной арифметики ObvBig и рациональных ObvFarkas.Rat (TASK.md 14.3 c): граничные
	случаи, случайная сверка с LONGINT там, где результат помещается, и алгебраические тождества
	за пределами LONGINT. Генератор псевдослучайных чисел — детерминированный (LCG). *)

	IMPORT UnitAssert, ObvStr, X := ObvSexp, B := ObvBig, F := ObvFarkas, FF := ObvFarkasFind, AL := ObvAlethe, LK := ObvLemmaKernel;

	VAR seed: LONGINT;

	PROCEDURE Next (): LONGINT;
	BEGIN
		seed := (seed * 6364136223846793005 + 1442695040888963407);	(* LCG по модулю 2^64 (переполнение заворачивается) *)
		RETURN seed
	END Next;

	PROCEDURE Rnd (bitsN: INTEGER): LONGINT;
	(* случайное со знаком, |x| < 2^bitsN, bitsN <= 62 *)
		VAR x: LONGINT;
	BEGIN
		x := ASH(Next(), -1) MOD ASH(LONG(1), bitsN);
		IF ODD(ASH(Next(), -7)) THEN x := -x END;
		RETURN x
	END Rnd;

	PROCEDURE RndBig (digits: INTEGER): B.Int;
	(* случайное длинное: digits кусков по 2^40 *)
		VAR r: B.Int; i: INTEGER;
	BEGIN
		r := B.zero;
		FOR i := 1 TO digits DO r := B.Add(B.Mul(r, B.FromLong(ASH(LONG(1), 40))), B.FromLong(ABS(Rnd(40)))) END;
		IF ODD(ASH(Next(), -9)) THEN r := B.Neg(r) END;
		RETURN r
	END RndBig;

	PROCEDURE Is (a: B.Int; IN s: ARRAY OF CHAR): BOOLEAN;
		VAR t: ObvStr.Str;
	BEGIN
		t := B.ToStr(a); RETURN t^ = s
	END Is;

	PROCEDURE P (IN s: ARRAY OF CHAR): B.Int;
		VAR a: B.Int;
	BEGIN
		ASSERT(B.Parse(s, a)); RETURN a
	END P;

	PROCEDURE TestEdges*;
		VAR a, q, r: B.Int; x: LONGINT;
	BEGIN
		UnitAssert.True(Is(B.zero, "0") & (B.Sign(B.zero) = 0), "ноль");
		UnitAssert.True(Is(B.Neg(B.zero), "0") & (B.Sign(B.Neg(B.zero)) = 0), "-0 = 0");
		a := B.FromLong(MIN(LONGINT));
		UnitAssert.True(Is(a, "-9223372036854775808"), "MIN(LONGINT)");
		UnitAssert.True(~B.ToLong(a, x), "MIN(LONGINT) не в малом виде");
		UnitAssert.True(Is(B.FromLong(MAX(LONGINT)), "9223372036854775807"), "MAX(LONGINT)");
		UnitAssert.True(B.ToLong(B.FromLong(-MAX(LONGINT)), x) & (x = -MAX(LONGINT)), "-MAX туда и обратно");
		UnitAssert.True(Is(B.Neg(a), "9223372036854775808"), "-MIN = 2^63");
		UnitAssert.True(Is(B.Mul(a, a), "85070591730234615865843651857942052864"), "MIN^2 = 2^126");
		UnitAssert.True(Is(B.Add(a, B.FromLong(MAX(LONGINT))), "-1"), "MIN + MAX = -1");
		UnitAssert.True(Is(B.Mul(B.FromLong(ASH(LONG(1), 62)), B.FromLong(4)), "18446744073709551616"), "2^62·4 = 2^64");
		UnitAssert.True(Is(P("-000123"), "-123") & Is(P("-0"), "0"), "разбор: ведущие нули, -0");
		UnitAssert.True(~B.Parse("", a) & ~B.Parse("-", a) & ~B.Parse("12a", a) & ~B.Parse("1.5", a), "разбор: отказы");
		UnitAssert.True(Is(P("1000000000"), "1000000000") & Is(P("999999999999999999"), "999999999999999999"), "границы кусков 10^9");
		UnitAssert.True(Is(P("1073741824"), "1073741824") & (B.Len(P("1073741824")) = 2) & (B.Len(P("1073741823")) = 1), "граница цифры 2^30");
		(* деление со знаками: усечение и евклидово *)
		B.QuoRem(B.FromLong(-7), B.FromLong(2), q, r); UnitAssert.True(Is(q, "-3") & Is(r, "-1"), "-7 quo 2");
		B.QuoRem(B.FromLong(7), B.FromLong(-2), q, r); UnitAssert.True(Is(q, "-3") & Is(r, "1"), "7 quo -2");
		B.DivModE(B.FromLong(-7), B.FromLong(2), q, r); UnitAssert.True(Is(q, "-4") & Is(r, "1"), "-7 div 2 = -4, mod 1");
		B.DivModE(B.FromLong(-7), B.FromLong(-2), q, r); UnitAssert.True(Is(q, "4") & Is(r, "1"), "-7 div -2 = 4, mod 1");
		B.DivModE(B.FromLong(7), B.FromLong(-2), q, r); UnitAssert.True(Is(q, "-3") & Is(r, "1"), "7 div -2 = -3, mod 1");
		UnitAssert.True(Is(B.DivF(B.FromLong(-7), B.FromLong(2)), "-4") & Is(B.DivF(B.FromLong(7), B.FromLong(-2)), "-4")
			& Is(B.DivF(B.FromLong(6), B.FromLong(-2)), "-3"), "floor");
		B.QuoRem(P("340282366920938463463374607431768211456"), P("18446744073709551616"), q, r);
		UnitAssert.True(Is(q, "18446744073709551616") & Is(r, "0"), "2^128 / 2^64");
		B.QuoRem(P("-340282366920938463463374607431768211457"), P("18446744073709551616"), q, r);
		UnitAssert.True(Is(q, "-18446744073709551616") & Is(r, "-1"), "-(2^128+1) quo 2^64");
		UnitAssert.True(Is(B.Gcd(B.zero, B.zero), "0") & Is(B.Gcd(B.zero, B.FromLong(-5)), "5"), "НОД с нулём");
		UnitAssert.True(Is(B.Gcd(B.FromLong(MIN(LONGINT)), B.FromLong(6)), "2"), "НОД(MIN, 6)");
		UnitAssert.True((B.Cmp(B.FromLong(-1), B.zero) < 0) & (B.Cmp(P("-18446744073709551616"), B.FromLong(MIN(LONGINT))) < 0)
			& (B.Cmp(P("18446744073709551616"), B.FromLong(MAX(LONGINT))) > 0), "сравнение")
	END TestEdges;

	PROCEDURE TestVsLongint*;
	(* случайные операнды; сверка с LONGINT, где результат заведомо помещается *)
		VAR i, k: INTEGER; x, y, z, qq, rr: LONGINT; a, b, q, r: B.Int;
	BEGIN
		seed := 12345;
		FOR i := 1 TO 3000 DO
			k := 1 + SHORT(ABS(Next()) MOD 31);
			x := Rnd(k); y := Rnd(1 + SHORT(ABS(Next()) MOD 31));
			IF i MOD 50 = 0 THEN x := Rnd(62); y := Rnd(62) END;
			a := B.FromLong(x); b := B.FromLong(y);
			UnitAssert.True(B.ToLong(a, z) & (z = x), "FromLong/ToLong");
			UnitAssert.True(B.ToLong(B.Add(a, b), z) & (z = x + y), "Add");
			UnitAssert.True(B.ToLong(B.Sub(a, b), z) & (z = x - y), "Sub");
			IF (ABS(x) < 40000000H) & (ABS(y) < 40000000H) OR (ABS(x) < 10000H) & (ABS(y) < ASH(LONG(1), 46)) THEN
				UnitAssert.True(B.ToLong(B.Mul(a, b), z) & (z = x * y), "Mul")
			END;
			IF y # 0 THEN
				B.DivModE(a, b, q, r);
				UnitAssert.True(B.ToLong(q, qq) & B.ToLong(r, rr) & (qq * y + rr = x) & (rr >= 0) & (rr < ABS(y)), "div/mod");
				B.QuoRem(a, b, q, r);
				UnitAssert.True(B.ToLong(q, qq) & B.ToLong(r, rr) & (qq * y + rr = x) & (ABS(rr) < ABS(y))
					& ((rr = 0) OR ((rr < 0) = (x < 0))), "quo/rem");
				UnitAssert.True(B.ToLong(B.DivF(a, b), z), "DivF мал");
				IF y > 0 THEN UnitAssert.True((z * y <= x) & (x < z * y + y), "DivF, y > 0")
				ELSE UnitAssert.True((z * y >= x) & (x > z * y + y), "DivF, y < 0")
				END;
				IF y > 0 THEN UnitAssert.True(z = x DIV y, "DivF = DIV") END
			END;
			UnitAssert.True(((B.Cmp(a, b) < 0) = (x < y)) & ((B.Cmp(a, b) = 0) = (x = y)), "Cmp");
			UnitAssert.True(B.ToLong(B.Gcd(a, b), z) & (z = F.Gcd(ABS(x), ABS(y))), "Gcd");
			UnitAssert.True(Is(P(B.ToStr(a)^), B.ToStr(a)^), "Parse(ToStr)")
		END
	END TestVsLongint;

	PROCEDURE TestIdentities*;
	(* за пределами LONGINT: кольцевые тождества, деление с остатком, НОД *)
		VAR i, k1, k2, k3: INTEGER; a, b, c, q, r, g, qa, qb, ra, rb: B.Int;
	BEGIN
		seed := 987654321;
		FOR i := 1 TO 400 DO
			a := RndBig(1 + i MOD 7); b := RndBig(1 + (i DIV 7) MOD 5); c := RndBig(1 + i MOD 3);
			IF i MOD 11 = 0 THEN b := B.FromLong(Rnd(20)) END;
			UnitAssert.True(B.Eq(B.Sub(B.Add(a, b), b), a), "(a + b) - b = a");
			UnitAssert.True(B.Eq(B.Add(a, b), B.Add(b, a)), "a + b = b + a");
			UnitAssert.True(B.Eq(B.Mul(a, b), B.Mul(b, a)), "ab = ba");
			UnitAssert.True(B.Eq(B.Mul(a, B.Add(b, c)), B.Add(B.Mul(a, b), B.Mul(a, c))), "a(b + c) = ab + ac");
			UnitAssert.True(B.Eq(B.Mul(B.Mul(a, b), c), B.Mul(a, B.Mul(b, c))), "(ab)c = a(bc)");
			UnitAssert.True(B.Eq(B.Neg(B.Neg(a)), a) & B.IsZero(B.Add(a, B.Neg(a))), "--a = a, a - a = 0");
			IF ~B.IsZero(b) THEN
				B.QuoRem(a, b, q, r);
				UnitAssert.True(B.Eq(B.Add(B.Mul(q, b), r), a), "a = qb + r (усечение)");
				UnitAssert.True((B.Cmp(B.Abs(r), B.Abs(b)) < 0) & ((B.Sign(r) = 0) OR (B.Sign(r) = B.Sign(a))), "|r| < |b|, знак r");
				B.DivModE(a, b, q, r);
				UnitAssert.True(B.Eq(B.Add(B.Mul(q, b), r), a) & (B.Sign(r) >= 0) & (B.Cmp(r, B.Abs(b)) < 0), "евклидово");
				B.QuoRem(B.Mul(a, b), b, q, r);
				UnitAssert.True(B.Eq(q, a) & B.IsZero(r), "ab / b = a");
				g := B.Gcd(a, b);
				B.QuoRem(a, g, qa, ra); B.QuoRem(b, g, qb, rb);
				UnitAssert.True(B.IsZero(ra) & B.IsZero(rb), "НОД делит оба");
				UnitAssert.True(B.Eq(B.Gcd(qa, qb), B.one), "после деления на НОД — взаимно просты");
				UnitAssert.True(B.Eq(B.Gcd(B.Mul(a, c), B.Mul(b, c)), B.Abs(B.Mul(g, c))) OR B.IsZero(c), "НОД(ac, bc) = |c|·НОД(a, b)")
			END;
			UnitAssert.True(B.Eq(P(B.ToStr(a)^), a), "Parse(ToStr)");
			k1 := B.Cmp(a, b); k2 := B.Cmp(b, a); k3 := B.Sign(B.Sub(a, b));
			UnitAssert.True((k1 = -k2) & (k1 = k3), "Cmp согласован с Sub")
		END
	END TestIdentities;

	PROCEDURE TestRat*;
		VAR a, b, c, r, s: F.Rat; n, d: LONGINT; t: ObvStr.Str;
	BEGIN
		F.ovf := FALSE;
		F.Int(MAX(LONGINT) DIV 2 + 1, a); F.Int(2, b); F.Mul(a, b, r);
		UnitAssert.True(~F.ovf & ~F.Small(r, n, d), "2^63 — длинное, не ovf");
		t := B.ToStr(F.Num(r)); UnitAssert.True(t^ = "9223372036854775808", "2^63");
		F.Inv(b, c); F.Mul(r, c, s); UnitAssert.True(F.Small(s, n, d) & (n = MAX(LONGINT) DIV 2 + 1) & (d = 1), "обратно в малый вид");
		F.Int(MIN(LONGINT), a); UnitAssert.True(~F.Small(a, n, d) & (F.Sign(a) < 0) & F.IsInt(a), "MIN(LONGINT) — длинное");
		F.Neg(a, b); F.Add(a, b, r); UnitAssert.True(F.Small(r, n, d) & (n = 0) & (d = 1), "MIN + -MIN = 0");
		F.Make(MIN(LONGINT), MIN(LONGINT), r); UnitAssert.True(F.Small(r, n, d) & (n = 1) & (d = 1), "MIN/MIN = 1");
		F.Make(3, MIN(LONGINT), r); UnitAssert.True((F.Sign(r) < 0) & ~F.IsInt(r), "3/MIN < 0");
		F.Make(1, MAX(LONGINT), a); F.Make(1, MAX(LONGINT) - 1, b); F.Add(a, b, r);	(* знаменатель ~2^126 *)
		F.Neg(b, c); F.Add(r, c, s); UnitAssert.True(F.Same(s, a) & F.Small(s, n, d), "(a + b) - b = a через длинные");
		UnitAssert.True((F.Cmp(a, b) < 0) & (F.Cmp(b, a) > 0) & (F.Cmp(a, a) = 0), "Cmp");
		UnitAssert.True(F.Decimal("123456789012345678901234567890.5", r) & ~F.IsInt(r), "длинный десятичный");
		t := B.ToStr(F.Num(r)); UnitAssert.True(t^ = "246913578024691357802469135781", "числитель сокращён");
		t := B.ToStr(F.Den(r)); UnitAssert.True(t^ = "2", "знаменатель 2");
		F.Int(0, a); F.Inv(a, r); UnitAssert.True(F.ovf, "1/0 — ovf"); F.ovf := FALSE;
		F.Int(MAX(LONGINT), a); r := a;	(* рост сверх maxDigits — ovf *)
		WHILE ~F.ovf DO F.Mul(r, r, r) END;
		UnitAssert.True(F.ovf, "предел длины"); F.ovf := FALSE
	END TestRat;

	PROCEDURE TestCheckers*;
	(* проверщики на числах за пределом LONGINT: Фаркаш, evaluate Alethe, NormEq ядра лемм *)
		CONST
			q = "(declare-const x Int)(assert (>= x 4611686018427387904))(assert (<= (* 4 x) 18446744073709551615))";
			qr = "(declare-const x Real)(assert (>= x 4611686018427387904))(assert (<= (* 4 x) 18446744073709551615))";
			ev = "(declare-const p Bool)(assert false)";
		VAR c: F.Context; l: F.Cert; r: F.Rat;
	BEGIN
		F.ovf := FALSE;	(* флаг общий: предыдущие тесты могли его оставить *)
		(* над Real: 4·(2^62 - x) + (4x - 2^64 + 1) = 1 > 0 *)
		c := F.Load(ObvStr.New(qr));
		UnitAssert.EqualInt(2, c.lits.len, "два литерала с константами 2^62, 2^64 - 1");
		l := F.NewLeaf(2); F.Int(4, r); l.Set(0, 0, r); F.Int(1, r); l.Set(1, 1, r);
		UnitAssert.True(F.Check(c, l), "сертификат с длинным свободным членом принят");
		l := F.NewLeaf(2); F.Int(3, r); l.Set(0, 0, r); F.Int(1, r); l.Set(1, 1, r);
		UnitAssert.True(~F.Check(c, l), "подделка (3 вместо 4) отвергнута");
		UnitAssert.True(F.Check(c, FF.Find(c)), "поиск находит сертификат");
		(* над Int усиление делит 4x - 2^64 + 1 <= 0 на 4 с округлением: x - 2^62 + 1 <= 0; тогда хватает 1, 1 *)
		c := F.Load(ObvStr.New(q));
		l := F.NewLeaf(2); F.Int(1, r); l.Set(0, 0, r); F.Int(1, r); l.Set(1, 1, r);
		UnitAssert.True(F.Check(c, l), "Int: округление длинного свободного члена");
		UnitAssert.True(F.Check(c, FF.Find(c)), "Int: поиск");
		c := F.Load(ObvStr.New("(declare-const x Int)(assert (>= x 4611686018427387904))(assert (<= (* 4 x) 18446744073709551616))"));
		UnitAssert.True(~F.Check(c, FF.Find(c)), "совместно (4x = 2^64) — сертификата нет");
		UnitAssert.EqualInt(AL.checked, AL.CheckText(ev, "(assume a0 false)(step t1 (cl (= (* 4611686018427387904 4) 18446744073709551616)) :rule evaluate)(step t9 (cl) :rule resolution :premises (a0))"), "evaluate: 2^62·4");
		UnitAssert.EqualInt(AL.rejected, AL.CheckText(ev, "(assume a0 false)(step t1 (cl (= (* 4611686018427387904 4) 18446744073709551615)) :rule evaluate)(step t9 (cl) :rule resolution :premises (a0))"), "evaluate: подделка");
		UnitAssert.EqualInt(AL.checked, AL.CheckText(ev, "(assume a0 false)(step t1 (cl (= (mod (- 18446744073709551617) 18446744073709551616) 18446744073709551615)) :rule evaluate)(step t9 (cl) :rule resolution :premises (a0))"), "evaluate: mod длинных");
		UnitAssert.True(LK.SamePoly(X.L3(X.AtomS("*"), X.AtomS("4611686018427387904"), X.AtomS("4")), X.AtomS("18446744073709551616")), "NormEq: 2^62·4 = 2^64");
		UnitAssert.True(~LK.SamePoly(X.L3(X.AtomS("*"), X.AtomS("4611686018427387904"), X.AtomS("8")), X.AtomS("0")), "NormEq: 2^65 # 0 (без заворачивания)")
	END TestCheckers;

BEGIN
	seed := 1
END Obv_devBig.
