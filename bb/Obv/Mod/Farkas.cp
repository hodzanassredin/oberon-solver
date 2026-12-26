MODULE ObvFarkas;
(** Проверка сертификатов Фаркаша для линейной арифметики (TASK.md 14.1) — доверенная
	база (TCB.md, «проверка Фаркаша»). Поиск сертификата — ObvFarkasFind, вне TCB:
	этот модуль только проверяет готовую комбинацию.

	Запрос SMT-LIB (как его получает z3) читается так: из каждого (assert t) берётся
	булева структура верхнего уровня (and/or/not/=>, без захода под кванторы и let);
	литералы-сравнения линейных термов над Int/Real дают ограничения вида
	Σ a·x + k {<=, <, =} 0, всё прочее отбрасывается (отбросить гипотезу — безопасно:
	противоречие в подмножестве — противоречие во всём). Нелинейный подтерм
	(div, mod, select, вызов функции, ...) — непрозрачная переменная по своему тексту
	(закрытый терм: одинаковый текст — одинаковое значение). Дизъюнкции копятся
	отдельно; ветвление по ним — узел сертификата (дерево случаев).

	Для ограничения, все переменные которого целые (объявлены Int), — целочисленное
	усиление: приведение к целым коэффициентам, a < b -> a + 1 <= b, деление на НОД
	коэффициентов с округлением свободного члена (отсечение Гомори для одного
	неравенства); равенство с НОД, не делящим свободный член, — противоречие.

	Лист сертификата: множители λ_i (λ_i >= 0 для <=, <; любого знака для =);
	проверяется, что Σ λ_i·(Σ a·x + k) имеет все коэффициенты 0, а свободный член
	K > 0 или K = 0 при λ_i > 0 у строгого неравенства — то есть 0 < 0 или хуже.

	Арифметика — точные рациональные числа: LONGINT с проверкой переполнения, при переполнении —
	длинные целые ObvBig (TASK.md 14.3 c). ovf — деление на 0 или число длиннее maxDigits цифр:
	литерал отброшен / сертификат не принят (статус unchecked, вердикт не меняется). *)

	IMPORT ObvStr, ObvMap, B := ObvBig, A := ObvAst, X := ObvSexp;

	CONST
		le* = 0; lt* = 1; eq* = 2;
		big = MAX(LONGINT);
		maxDigits = 64;	(* предел длины числителя/знаменателя: 64 цифры ObvBig по 30 бит; длиннее — ovf *)
		maxCongr = 64;	(* предел экземпляров конгруэнции select на запрос *)
		maxUlev = 2; maxUnfolds = 64;	(* развёртка определений: глубина и число на запрос *)

	TYPE
		Str = ObvStr.Str;
		Rat* = RECORD	(** точное рациональное (результат — VAR, не OUT: OUT обнулил бы указатели совпадающего IN-аргумента); поля скрыты, доступ — Sign, IsInt, Num, Den, Small, Same, Cmp *)
			n, d: LONGINT;	(* bn = NIL: значение n/d, d > 0, НОД(|n|, d) = 1, |n|, d <= MAX(LONGINT) *)
			bn, bd: B.Int	(* иначе bn/bd (ObvBig), bd > 0, НОД 1, и число не представимо в первом виде *)
		END;
		Rats* = POINTER TO ARRAY OF Rat;
		Ints* = POINTER TO ARRAY OF INTEGER;
		Bools = POINTER TO ARRAY OF BOOLEAN;

		Lin* = POINTER TO RECORD	(** Σ c[i]·x_var[i] + k rel 0; var по возрастанию, c # 0 *)
			n-: INTEGER; var-: Ints; c-: Rats;
			k-: Rat; rel-: INTEGER
		END;

		Context* = POINTER TO RECORD
			vars: ObvMap.Map;	(* текст терма -> номер *)
			vint: Bools;	(* переменная целая *)
			nv-: INTEGER;
			decl: ObvMap.Map;	(* символ -> 1 Int, 2 Real (результат функции) *)
			inst: ObvMap.Map;	(* термы, для которых уже добавлены экземпляры аксиом (Load) *)
			sels: A.List;	(* замкнутые термы (select b j), по одному на текст (конгруэнция, Load) *)
			defs: ObvMap.Map;	(* имя define-fun(-rec) -> его узел (развёртка, Load) *)
			ulev, unfolds: INTEGER;	(* уровень вложенности развёртки, число развёрток *)
			level: INTEGER;	(* 0 — как 14.1; 1 — булевы литералы, равенства любых сортов, div/mod; 2 — и select/store, ite,
				конгруэнция; 3 — и развёртка *)
			lits-: A.List;	(** of Lin *)
			disj-: A.List	(** of A.List of X.Node — альтернативы, каждая берётся как истинная *)
		END;

		Cert* = POINTER TO RECORD
			split-: INTEGER;	(** -1 — лист; -2 — отсечение (Derive по idx/lam, одно поддерево kids[0]);
				-3 — ветвление по целому (branch-and-bound): x_bv <= bk | x_bv >= bk + 1, kids[0], kids[1]; >= 0 — номер дизъюнкции *)
			bv-: INTEGER; bk-: Rat;	(** ветвление по целому: целая переменная и целая граница *)
			kids-: A.List;	(** of Cert, по альтернативам *)
			n-: INTEGER; idx-: Ints; lam-: Rats	(** лист: λ у литерала idx[i] *)
		END;

		Acc = POINTER TO RECORD n: INTEGER; id: Ints; c: Rats; k: Rat END;

	VAR
		ovf*: BOOLEAN;	(** недопустимая операция (деление на 0) или число длиннее maxDigits (сбрасывает вызывающий) *)
		ovfSeen*: BOOLEAN;	(** было ovf с последнего сброса вызывающим (замер охвата, 14.3) *)

	(* ---- рациональные числа ---- *)

	PROCEDURE Gcd* (a, b: LONGINT): LONGINT;	(** a, b >= 0 *)
		VAR t: LONGINT;
	BEGIN
		WHILE b # 0 DO t := a MOD b; a := b; b := t END;
		RETURN a
	END Gcd;

	PROCEDURE MulS (a, b: LONGINT; OUT r: LONGINT): BOOLEAN;
	(* r = a·b, если |a·b| <= MAX(LONGINT); |a|, |b| <= MAX(LONGINT) *)
	BEGIN
		r := 0;
		IF (a = 0) OR (b = 0) THEN RETURN TRUE END;
		IF ABS(a) > big DIV ABS(b) THEN RETURN FALSE END;
		r := a * b; RETURN TRUE
	END MulS;

	PROCEDURE AddS (a, b: LONGINT; OUT r: LONGINT): BOOLEAN;
	BEGIN
		r := 0;
		IF (b > 0) & (a > big - b) OR (b < 0) & (a < -big - b) THEN RETURN FALSE END;
		r := a + b; RETURN TRUE
	END AddS;

	PROCEDURE Over;
	BEGIN
		ovf := TRUE; ovfSeen := TRUE
	END Over;

	PROCEDURE Num* (IN a: Rat): B.Int;
	(** числитель (знак — знак числа) *)
	BEGIN
		IF a.bn # NIL THEN RETURN a.bn END;
		RETURN B.FromLong(a.n)
	END Num;

	PROCEDURE Den* (IN a: Rat): B.Int;
	(** знаменатель > 0 *)
	BEGIN
		IF a.bn # NIL THEN RETURN a.bd END;
		RETURN B.FromLong(a.d)
	END Den;

	PROCEDURE FromBig* (n, d: B.Int; VAR r: Rat);
	(** n/d в несократимом виде; d = 0 или числа длиннее maxDigits цифр ObvBig — ovf (r = 0) *)
		VAR g, q, rem: B.Int; x, y: LONGINT;
	BEGIN
		r.n := 0; r.d := 1; r.bn := NIL; r.bd := NIL;
		IF ovf THEN RETURN END;
		IF B.IsZero(d) THEN Over; RETURN END;
		IF B.Sign(d) < 0 THEN n := B.Neg(n); d := B.Neg(d) END;
		g := B.Gcd(n, d);
		IF B.Cmp(g, B.one) > 0 THEN B.QuoRem(n, g, q, rem); n := q; B.QuoRem(d, g, q, rem); d := q END;
		IF B.ToLong(n, x) & B.ToLong(d, y) THEN r.n := x; r.d := y
		ELSIF (B.Len(n) > maxDigits) OR (B.Len(d) > maxDigits) THEN Over
		ELSE r.bn := n; r.bd := d
		END
	END FromBig;

	PROCEDURE Make* (n, d: LONGINT; VAR r: Rat);
	(** n/d в несократимом виде; d = 0 — ovf *)
		VAR g: LONGINT;
	BEGIN
		r.bn := NIL; r.bd := NIL;
		IF d = 0 THEN Over END;
		IF ovf THEN r.n := 0; r.d := 1; RETURN END;
		IF (n = MIN(LONGINT)) OR (d = MIN(LONGINT)) THEN FromBig(B.FromLong(n), B.FromLong(d), r); RETURN END;
		IF d < 0 THEN n := -n; d := -d END;
		g := Gcd(ABS(n), d); IF g > 1 THEN n := n DIV g; d := d DIV g END;
		r.n := n; r.d := d
	END Make;

	PROCEDURE IntB* (x: B.Int; VAR r: Rat);
	BEGIN
		FromBig(x, B.one, r)
	END IntB;

	PROCEDURE Int* (x: LONGINT; VAR r: Rat);
	BEGIN
		Make(x, 1, r)
	END Int;

	PROCEDURE Add* (IN a, b: Rat; VAR r: Rat);
		VAR g, n, d, x, y: LONGINT;
	BEGIN
		IF (a.bn = NIL) & (b.bn = NIL) THEN
			g := Gcd(a.d, b.d);
			IF MulS(a.n, b.d DIV g, x) & MulS(b.n, a.d DIV g, y) & AddS(x, y, n) & MulS(a.d, b.d DIV g, d) THEN
				Make(n, d, r); RETURN
			END
		END;
		FromBig(B.Add(B.Mul(Num(a), Den(b)), B.Mul(Num(b), Den(a))), B.Mul(Den(a), Den(b)), r)
	END Add;

	PROCEDURE Mul* (IN a, b: Rat; VAR r: Rat);
		VAR g1, g2, n, d: LONGINT;
	BEGIN
		IF (a.bn = NIL) & (b.bn = NIL) THEN
			IF (a.n = 0) OR (b.n = 0) THEN Make(0, 1, r); RETURN END;
			g1 := Gcd(ABS(a.n), b.d); g2 := Gcd(ABS(b.n), a.d);
			IF MulS(a.n DIV g1, b.n DIV g2, n) & MulS(a.d DIV g2, b.d DIV g1, d) THEN Make(n, d, r); RETURN END
		END;
		FromBig(B.Mul(Num(a), Num(b)), B.Mul(Den(a), Den(b)), r)
	END Mul;

	PROCEDURE Neg* (IN a: Rat; VAR r: Rat);
	BEGIN
		IF a.bn = NIL THEN r.n := -a.n; r.d := a.d; r.bn := NIL; r.bd := NIL	(* |n| <= MAX(LONGINT) *)
		ELSE r.n := 0; r.d := 1; r.bn := B.Neg(a.bn); r.bd := a.bd
		END
	END Neg;

	PROCEDURE Inv* (IN a: Rat; VAR r: Rat);
	(** 1/a; a = 0 — ovf *)
	BEGIN
		IF a.bn = NIL THEN Make(a.d, a.n, r) ELSE FromBig(a.bd, a.bn, r) END
	END Inv;

	PROCEDURE Sign* (IN a: Rat): INTEGER;
	BEGIN
		IF a.bn # NIL THEN RETURN B.Sign(a.bn)
		ELSIF a.n > 0 THEN RETURN 1
		ELSIF a.n < 0 THEN RETURN -1
		ELSE RETURN 0
		END
	END Sign;

	PROCEDURE IsInt* (IN a: Rat): BOOLEAN;
	(** знаменатель 1 *)
	BEGIN
		IF a.bn # NIL THEN RETURN B.Eq(a.bd, B.one) END;
		RETURN a.d = 1
	END IsInt;

	PROCEDURE Same* (IN a, b: Rat): BOOLEAN;
	BEGIN
		IF (a.bn = NIL) & (b.bn = NIL) THEN RETURN (a.n = b.n) & (a.d = b.d) END;
		RETURN B.Eq(Num(a), Num(b)) & B.Eq(Den(a), Den(b))	(* несократимый вид однозначен *)
	END Same;

	PROCEDURE Cmp* (IN a, b: Rat): INTEGER;
	(** знак a - b (знаменатели > 0) *)
	BEGIN
		RETURN B.Cmp(B.Mul(Num(a), Den(b)), B.Mul(Num(b), Den(a)))
	END Cmp;

	PROCEDURE Small* (IN a: Rat; OUT n, d: LONGINT): BOOLEAN;
	(** a = n/d с n, d в LONGINT (вид без ObvBig) *)
	BEGIN
		n := a.n; d := a.d; RETURN a.bn = NIL
	END Small;

	PROCEDURE Valid (IN a: Rat): BOOLEAN;
	(* инвариант представления: знаменатель > 0 *)
	BEGIN
		IF a.bn # NIL THEN RETURN (a.bd # NIL) & (B.Sign(a.bd) > 0) END;
		RETURN a.d > 0
	END Valid;

	(* ---- линейные ограничения ---- *)

	PROCEDURE (c: Context) Var (t: X.Node; isInt: BOOLEAN): INTEGER, NEW;
		VAR key: Str; x: LONGINT; nb: Bools; i: INTEGER;
	BEGIN
		key := X.ToStr(t);
		IF c.vars.GetInt(key^, x) THEN RETURN SHORT(x) END;
		IF c.nv = LEN(c.vint^) THEN
			NEW(nb, 2 * c.nv + 8); FOR i := 0 TO c.nv - 1 DO nb[i] := c.vint[i] END; c.vint := nb
		END;
		c.vint[c.nv] := isInt; c.vars.PutInt(key^, c.nv); INC(c.nv);
		RETURN c.nv - 1
	END Var;

	PROCEDURE Decimal* (IN s: ARRAY OF CHAR; OUT r: Rat): BOOLEAN;
	(** цифры с необязательной одной точкой (numeral/decimal SMT-LIB), любой длины; ovf — длиннее maxDigits *)
		VAR i, j: INTEGER; dot: BOOLEAN; t: POINTER TO ARRAY OF CHAR; n, d, ten: B.Int;
	BEGIN
		Int(0, r);
		IF (s[0] < "0") OR (s[0] > "9") THEN RETURN FALSE END;
		NEW(t, LEN(s) + 1); dot := FALSE; i := 0; j := 0; d := B.one; ten := B.FromLong(10);
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			IF s[i] = "." THEN IF dot THEN RETURN FALSE END; dot := TRUE
			ELSIF (s[i] >= "0") & (s[i] <= "9") THEN
				t[j] := s[i]; INC(j); IF dot THEN d := B.Mul(d, ten) END
			ELSE RETURN FALSE
			END;
			INC(i)
		END;
		t[j] := 0X;
		IF ~B.Parse(t^, n) THEN RETURN FALSE END;
		FromBig(n, d, r);
		RETURN TRUE
	END Decimal;

	PROCEDURE Head (t: X.Node): Str;
	BEGIN
		IF (t.atom = NIL) & (t.Len() >= 2) & (t.Kid(0).atom # NIL) THEN RETURN t.Kid(0).atom END;
		RETURN NIL
	END Head;

	PROCEDURE Const (t: X.Node; OUT r: Rat): BOOLEAN;
	(* числовая константа: numeral, (- c), (- c ...), (+ c ...), (mul c ...), (/ c c), (to_real c) *)
		VAR h: Str; i: INTEGER; q: Rat;
	BEGIN
		IF t.atom # NIL THEN RETURN Decimal(t.atom^, r) END;
		h := Head(t); IF h = NIL THEN RETURN FALSE END;
		IF ~Const(t.Kid(1), r) THEN RETURN FALSE END;
		IF (h^ = "-") & (t.Len() = 2) THEN Neg(r, r); RETURN TRUE END;
		IF (h^ = "to_real") & (t.Len() = 2) THEN RETURN TRUE END;
		IF (h^ # "+") & (h^ # "-") & (h^ # "*") & ((h^ # "/") OR (t.Len() # 3)) THEN RETURN FALSE END;
		FOR i := 2 TO t.Len() - 1 DO
			IF ~Const(t.Kid(i), q) THEN RETURN FALSE END;
			IF h^ = "+" THEN Add(r, q, r)
			ELSIF h^ = "-" THEN Neg(q, q); Add(r, q, r)
			ELSIF h^ = "*" THEN Mul(r, q, r)
			ELSE IF Sign(q) = 0 THEN RETURN FALSE END; Inv(q, q); Mul(r, q, r)
			END
		END;
		RETURN TRUE
	END Const;

	PROCEDURE (c: Context) IsInt (t: X.Node): BOOLEAN, NEW;
	(* сорт непрозрачного терма — Int (иначе считается Real: слабее, безопасно) *)
		VAR h: Str; x: LONGINT;
	BEGIN
		IF t.atom # NIL THEN RETURN c.decl.GetInt(t.atom^, x) & (x = 1) END;
		h := Head(t); IF h = NIL THEN RETURN FALSE END;
		IF (h^ = "div") OR (h^ = "mod") OR (h^ = "to_int") THEN RETURN TRUE END;
		RETURN c.decl.GetInt(h^, x) & (x = 1)
	END IsInt;

	PROCEDURE (c: Context) IsNum (t: X.Node): BOOLEAN, NEW;
	(* терм заведомо числовой: число, арифметика, символ/функция с результатом Int/Real *)
		VAR h: Str; x: LONGINT; r: Rat;
	BEGIN
		IF t.atom # NIL THEN RETURN Decimal(t.atom^, r) OR c.decl.GetInt(t.atom^, x) & ((x = 1) OR (x = 2)) END;
		h := Head(t); IF h = NIL THEN RETURN FALSE END;
		IF (h^ = "+") OR (h^ = "-") OR (h^ = "*") OR (h^ = "/") OR (h^ = "div") OR (h^ = "mod")
			OR (h^ = "to_real") OR (h^ = "to_int") THEN RETURN TRUE END;
		RETURN c.decl.GetInt(h^, x) & ((x = 1) OR (x = 2))
	END IsNum;

	PROCEDURE (c: Context) IsBool (t: X.Node): BOOLEAN, NEW;
	(* терм заведомо булев: true/false, символ или функция сорта Bool, связка, сравнение, квантор, ite с булевой ветвью *)
		VAR h: Str; x: LONGINT;
	BEGIN
		IF t.atom # NIL THEN RETURN (t.atom^ = "true") OR (t.atom^ = "false") OR c.decl.GetInt(t.atom^, x) & (x = 4) END;
		h := Head(t); IF h = NIL THEN RETURN FALSE END;
		IF (h^ = "and") OR (h^ = "or") OR (h^ = "not") OR (h^ = "=>") OR (h^ = "<=") OR (h^ = "<") OR (h^ = ">=")
			OR (h^ = ">") OR (h^ = "=") OR (h^ = "distinct") OR (h^ = "forall") OR (h^ = "exists") THEN RETURN TRUE END;
		IF (h^ = "ite") & (t.Len() = 4) THEN RETURN c.IsBool(t.Kid(2)) OR c.IsBool(t.Kid(3)) END;
		RETURN c.decl.GetInt(h^, x) & (x = 4)
	END IsBool;

	PROCEDURE Put (acc: Acc; id: INTEGER; IN s: Rat);
		VAR i: INTEGER; ni: Ints; nc: Rats;
	BEGIN
		IF acc.n = LEN(acc.id^) THEN
			NEW(ni, 2 * acc.n + 4); NEW(nc, 2 * acc.n + 4);
			FOR i := 0 TO acc.n - 1 DO ni[i] := acc.id[i]; nc[i] := acc.c[i] END;
			acc.id := ni; acc.c := nc
		END;
		acc.id[acc.n] := id; acc.c[acc.n] := s; INC(acc.n)
	END Put;

	PROCEDURE (c: Context) Term (t: X.Node; IN s: Rat; acc: Acc), NEW;
	(* acc += s·t *)
		VAR h: Str; r, s2, prod: Rat; i, nc: INTEGER; other: X.Node;
	BEGIN
		IF Const(t, r) THEN Mul(s, r, r); Add(acc.k, r, acc.k); RETURN END;
		h := Head(t);
		IF h # NIL THEN
			IF h^ = "+" THEN
				FOR i := 1 TO t.Len() - 1 DO c.Term(t.Kid(i), s, acc) END; RETURN
			ELSIF h^ = "-" THEN
				Neg(s, s2);
				IF t.Len() = 2 THEN c.Term(t.Kid(1), s2, acc)
				ELSE c.Term(t.Kid(1), s, acc); FOR i := 2 TO t.Len() - 1 DO c.Term(t.Kid(i), s2, acc) END
				END;
				RETURN
			ELSIF h^ = "*" THEN
				Int(1, prod); other := NIL; nc := 0;
				FOR i := 1 TO t.Len() - 1 DO
					IF Const(t.Kid(i), r) THEN Mul(prod, r, prod) ELSE other := t.Kid(i); INC(nc) END
				END;
				IF nc = 1 THEN Mul(s, prod, s2); c.Term(other, s2, acc); RETURN END
			ELSIF (h^ = "/") & (t.Len() = 3) & Const(t.Kid(2), r) & (Sign(r) # 0) THEN
				Inv(r, r); Mul(s, r, s2); c.Term(t.Kid(1), s2, acc); RETURN
			ELSIF (h^ = "to_real") & (t.Len() = 2) THEN
				c.Term(t.Kid(1), s, acc); RETURN
			END
		END;
		Put(acc, c.Var(t, c.IsInt(t)), s)
	END Term;

	PROCEDURE StrengthenSmall (l: Lin): BOOLEAN;
	(* целочисленное усиление l в LONGINT (быстрый путь); FALSE — длинные числа или переполнение, l не тронут *)
		VAR i, rel: INTEGER; m, g, kk: LONGINT; cn: POINTER TO ARRAY OF LONGINT;
	BEGIN
		IF l.k.bn # NIL THEN RETURN FALSE END;
		FOR i := 0 TO l.n - 1 DO IF l.c[i].bn # NIL THEN RETURN FALSE END END;
		m := l.k.d;	(* НОК знаменателей *)
		FOR i := 0 TO l.n - 1 DO g := Gcd(m, l.c[i].d); IF ~MulS(m DIV g, l.c[i].d, m) THEN RETURN FALSE END END;
		NEW(cn, l.n + 1);
		FOR i := 0 TO l.n - 1 DO IF ~MulS(l.c[i].n, m DIV l.c[i].d, cn[i]) THEN RETURN FALSE END END;
		IF ~MulS(l.k.n, m DIV l.k.d, kk) THEN RETURN FALSE END;
		rel := l.rel; IF rel = lt THEN IF ~AddS(kk, 1, kk) THEN RETURN FALSE END; rel := le END;
		g := 0; FOR i := 0 TO l.n - 1 DO g := Gcd(ABS(cn[i]), g) END;
		IF g > 1 THEN
			IF (rel = eq) & (kk MOD g # 0) THEN l.n := 0; Int(1, l.k); l.rel := le; RETURN TRUE END;	(* g·y = -k без целых решений *)
			FOR i := 0 TO l.n - 1 DO cn[i] := cn[i] DIV g END;
			IF rel = le THEN kk := -((-kk) DIV g) ELSE kk := kk DIV g END	(* ceil(k/g); у = — точно *)
		END;
		FOR i := 0 TO l.n - 1 DO Int(cn[i], l.c[i]) END;
		Int(kk, l.k); l.rel := rel;
		RETURN TRUE
	END StrengthenSmall;

	PROCEDURE (c: Context) Finish (acc: Acc; rel: INTEGER): Lin, NEW;
	(* сортировка и слияние, целочисленное усиление; NIL при ovf *)
		VAR l: Lin; i, j, n, id: INTEGER; s: Rat; allInt: BOOLEAN; m, g, x, q, rem: B.Int;
	BEGIN
		FOR i := 1 TO acc.n - 1 DO	(* вставками по номеру *)
			j := i; id := acc.id[i]; s := acc.c[i];
			WHILE (j > 0) & (acc.id[j - 1] > id) DO acc.id[j] := acc.id[j - 1]; acc.c[j] := acc.c[j - 1]; DEC(j) END;
			acc.id[j] := id; acc.c[j] := s
		END;
		NEW(l); NEW(l.var, acc.n + 1); NEW(l.c, acc.n + 1); n := 0; i := 0;
		WHILE i < acc.n DO
			s := acc.c[i]; j := i + 1;
			WHILE (j < acc.n) & (acc.id[j] = acc.id[i]) DO Add(s, acc.c[j], s); INC(j) END;
			IF Sign(s) # 0 THEN l.var[n] := acc.id[i]; l.c[n] := s; INC(n) END;
			i := j
		END;
		l.n := n; l.k := acc.k; l.rel := rel;
		allInt := TRUE; FOR i := 0 TO n - 1 DO IF ~c.vint[l.var[i]] THEN allInt := FALSE END END;
		IF allInt & ~StrengthenSmall(l) THEN	(* длинный путь — то же над ObvBig *)
			m := Den(l.k);	(* НОК знаменателей *)
			FOR i := 0 TO n - 1 DO B.QuoRem(m, B.Gcd(m, Den(l.c[i])), q, rem); m := B.Mul(q, Den(l.c[i])) END;
			FOR i := 0 TO n - 1 DO B.QuoRem(m, Den(l.c[i]), q, rem); IntB(B.Mul(Num(l.c[i]), q), l.c[i]) END;
			B.QuoRem(m, Den(l.k), q, rem); IntB(B.Mul(Num(l.k), q), l.k);
			IF l.rel = lt THEN IntB(B.Add(Num(l.k), B.one), l.k); l.rel := le END;
			g := B.zero; FOR i := 0 TO n - 1 DO g := B.Gcd(Num(l.c[i]), g) END;
			IF ~ovf & (B.Cmp(g, B.one) > 0) THEN
				x := Num(l.k); B.QuoRem(x, g, q, rem);
				IF (l.rel = eq) & ~B.IsZero(rem) THEN l.n := 0; Int(1, l.k); l.rel := le	(* g·y = -x без целых решений *)
				ELSE
					FOR i := 0 TO n - 1 DO B.QuoRem(Num(l.c[i]), g, q, rem); IntB(q, l.c[i]) END;
					IF l.rel = le THEN IntB(B.Neg(B.DivF(B.Neg(x), g)), l.k) ELSE IntB(B.DivF(x, g), l.k) END	(* ceil(x/g); у = — точно *)
				END
			END
		END;
		IF ovf THEN RETURN NIL END;
		RETURN l
	END Finish;

	PROCEDURE NewAcc (): Acc;
		VAR acc: Acc;
	BEGIN
		NEW(acc); acc.n := 0; NEW(acc.id, 4); NEW(acc.c, 4); Int(0, acc.k);
		RETURN acc
	END NewAcc;

	PROCEDURE (c: Context) Compare (t: X.Node; IN op: ARRAY OF CHAR; pos: BOOLEAN), NEW;
	(* t = (op a b): e = a - b; литерал с полярностью pos *)
		VAR acc: Acc; one, mone: Rat; rel: INTEGER; flip: BOOLEAN; l: Lin;
	BEGIN
		ovf := FALSE;
		Int(1, one); Int(-1, mone);
		IF op = "<=" THEN flip := ~pos; IF pos THEN rel := le ELSE rel := lt END	(* a <= b: e <= 0; ~: -e < 0 *)
		ELSIF op = "<" THEN flip := ~pos; IF pos THEN rel := lt ELSE rel := le END
		ELSIF op = ">=" THEN flip := pos; IF pos THEN rel := le ELSE rel := lt END	(* -e <= 0; ~: e < 0 *)
		ELSIF op = ">" THEN flip := pos; IF pos THEN rel := lt ELSE rel := le END
		ELSE flip := FALSE; rel := eq
		END;
		acc := NewAcc();
		IF flip THEN c.Term(t.Kid(1), mone, acc); c.Term(t.Kid(2), one, acc)
		ELSE c.Term(t.Kid(1), one, acc); c.Term(t.Kid(2), mone, acc)
		END;
		IF ~ovf THEN l := c.Finish(acc, rel); IF l # NIL THEN c.lits.Add(l) END END;
		ovf := FALSE
	END Compare;

	PROCEDURE Not (t: X.Node): X.Node;
	BEGIN
		RETURN X.L2(X.AtomS("not"), t)
	END Not;

	PROCEDURE And (a, b: X.Node): X.Node;
	BEGIN
		RETURN X.L3(X.AtomS("and"), a, b)
	END And;

	PROCEDURE Eq (a, b: X.Node): X.Node;
	BEGIN
		RETURN X.L3(X.AtomS("="), a, b)
	END Eq;

	PROCEDURE (c: Context) BoolLit (t: X.Node; pos: BOOLEAN), NEW;
	(* непрозрачный булев терм t: переменная b_t со значением 1 (истина) или 0 (ложь); t: 1 - b_t <= 0, ~t: b_t <= 0.
		Модель запроса даёт модель ограничений (b_t := 0/1), поэтому литерал можно добавить. *)
		VAR acc: Acc; one: Rat; l: Lin; v: INTEGER;
	BEGIN
		ovf := FALSE; acc := NewAcc(); v := c.Var(t, TRUE);
		IF pos THEN Int(-1, one); Put(acc, v, one); Int(1, acc.k) ELSE Int(1, one); Put(acc, v, one) END;
		l := c.Finish(acc, le); IF l # NIL THEN c.lits.Add(l) END;
		ovf := FALSE
	END BoolLit;

	PROCEDURE (c: Context) Alt2 (a, b: X.Node), NEW;
	BEGIN
		c.disj.Add(A.NewList()); c.disj.Get(c.disj.len - 1)(A.List).Add(a); c.disj.Get(c.disj.len - 1)(A.List).Add(b)
	END Alt2;

	PROCEDURE (c: Context) False, NEW;
	(* литерал 1 <= 0 *)
		VAR l: Lin;
	BEGIN
		NEW(l); l.n := 0; NEW(l.var, 1); NEW(l.c, 1); Int(1, l.k); l.rel := le; c.lits.Add(l)
	END False;

	PROCEDURE (c: Context) Fact* (t: X.Node; pos: BOOLEAN), NEW;
	(** добавить формулу t (pos) или её отрицание (~pos) *)
		VAR h: Str; i: INTEGER; alts: A.List;
	BEGIN
		IF t.atom # NIL THEN
			IF (t.atom^ = "false") & pos OR (t.atom^ = "true") & ~pos THEN c.False
			ELSIF (t.atom^ # "false") & (t.atom^ # "true") & (c.level >= 1) THEN c.BoolLit(t, pos)
			END;
			RETURN
		END;
		h := Head(t); IF h = NIL THEN RETURN END;
		IF (h^ = "not") & (t.Len() = 2) THEN c.Fact(t.Kid(1), ~pos)
		ELSIF (h^ = "!") THEN c.Fact(t.Kid(1), pos)
		ELSIF (h^ = "and") & pos OR (h^ = "or") & ~pos THEN
			FOR i := 1 TO t.Len() - 1 DO c.Fact(t.Kid(i), pos) END
		ELSIF (h^ = "and") OR (h^ = "or") THEN
			alts := A.NewList();
			FOR i := 1 TO t.Len() - 1 DO IF pos THEN alts.Add(t.Kid(i)) ELSE alts.Add(Not(t.Kid(i))) END END;
			IF alts.len = 1 THEN c.Fact(alts.Get(0)(X.Node), TRUE) ELSE c.disj.Add(alts) END
		ELSIF (h^ = "=>") & (t.Len() = 3) THEN
			IF pos THEN alts := A.NewList(); alts.Add(Not(t.Kid(1))); alts.Add(t.Kid(2)); c.disj.Add(alts)
			ELSE c.Fact(t.Kid(1), TRUE); c.Fact(t.Kid(2), FALSE)
			END
		ELSIF ((h^ = "<=") OR (h^ = "<") OR (h^ = ">=") OR (h^ = ">")) & (t.Len() = 3) THEN c.Compare(t, h^, pos)
		ELSIF (c.level < 1) & ((h^ = "=") OR (h^ = "distinct")) & (t.Len() = 3) & ~c.IsNum(t.Kid(1)) & ~c.IsNum(t.Kid(2)) THEN
			(* уровень 0 (как 14.1): равенства нечисловых термов отбрасываются *)
		ELSIF (c.level < 1) & ~(((h^ = "=") OR (h^ = "distinct")) & (t.Len() = 3)) & (h^ # "!") & (h^ # "and") & (h^ # "or") & (h^ # "=>") THEN
			(* уровень 0: прочие литералы отбрасываются *)
		ELSIF (h^ = "ite") & (t.Len() = 4) THEN	(* булев ite: (c и a) или (~c и b) *)
			IF pos THEN c.Alt2(And(t.Kid(1), t.Kid(2)), And(Not(t.Kid(1)), t.Kid(3)))
			ELSE c.Alt2(And(t.Kid(1), Not(t.Kid(2))), And(Not(t.Kid(1)), Not(t.Kid(3))))
			END
		ELSIF ((h^ = "=") OR (h^ = "distinct")) & (t.Len() = 3) & (c.level >= 1) & (c.IsBool(t.Kid(1)) OR c.IsBool(t.Kid(2))) THEN
			(* равенство булевых — эквивалентность *)
			IF (h^ = "=") = pos THEN c.Alt2(And(t.Kid(1), t.Kid(2)), And(Not(t.Kid(1)), Not(t.Kid(2))))
			ELSE c.Alt2(And(t.Kid(1), Not(t.Kid(2))), And(Not(t.Kid(1)), t.Kid(2)))
			END
		ELSIF ((h^ = "=") OR (h^ = "distinct")) & (t.Len() = 3) THEN
			(* числа — линейно; термы прочих сортов (массивы, ...) — непрозрачные значения: равные термы получают
				одно число, различные — разные, так что модель запроса даёт модель ограничений *)
			IF (h^ = "=") = pos THEN c.Compare(t, "=", TRUE)
			ELSE	(* a # b: a < b или a > b *)
				alts := A.NewList();
				alts.Add(X.L3(X.AtomS("<"), t.Kid(1), t.Kid(2))); alts.Add(X.L3(X.AtomS(">"), t.Kid(1), t.Kid(2)));
				c.disj.Add(alts)
			END
		ELSIF (h^ # "!") & (h^ # "and") & (h^ # "or") & (h^ # "=>") THEN
			c.BoolLit(t, pos)	(* прочее в позиции формулы — булев терм (квантор, let, предикат, select из массива Bool) *)
		END
	END Fact;

	(* ---- экземпляры аксиом на термах запроса (TASK.md 14.3) ----
		Добавляются самим проверщиком при чтении запроса, только для замкнутых подтермов утверждений (без захода
		под forall/exists/let/lambda/match), поэтому каждый экземпляр — истинная формула в любой модели запроса:
		  (div a k), (mod a k), k — целая константа # 0: a = k·(div a k) + (mod a k), 0 <= (mod a k) <= |k| - 1;
		  (select (store b i v) j): (i = j и терм = v) или (i # j и терм = (select b j)) — чтение после записи,
		    новый терм (select b j) разбирается так же;
		  (ite p a b) в позиции терма: (p и терм = a) или (~p и терм = b). *)

	PROCEDURE Binder (t: X.Node): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF t.atom # NIL THEN
			RETURN (t.atom^ = "forall") OR (t.atom^ = "exists") OR (t.atom^ = "let") OR (t.atom^ = "lambda") OR (t.atom^ = "match")
		END;
		FOR i := 0 TO t.Len() - 1 DO IF Binder(t.Kid(i)) THEN RETURN TRUE END END;
		RETURN FALSE
	END Binder;

	PROCEDURE (c: Context) Unfold (def, call: X.Node): X.Node, NEW;
	(* (define-fun[-rec] f ((p S) ...) R body), call = (f a ...): body[p := a] — истинное равенство f(a) = body[a]
		в любой модели запроса (определение — его утверждение); тело со связыванием — NIL. Подстановка в два шага
		(параметры -> свежие имена -> аргументы), чтобы аргумент с именем параметра не подставлялся повторно. *)
		VAR ps, body: X.Node; i: INTEGER; b: ObvStr.Builder; fresh: Str;
	BEGIN
		ps := def.Kid(2); body := def.Kid(4);
		IF (ps.atom # NIL) OR (ps.Len() # call.Len() - 1) OR Binder(body) THEN RETURN NIL END;
		FOR i := 0 TO ps.Len() - 1 DO
			IF (ps.Kid(i).atom # NIL) OR (ps.Kid(i).Len() # 2) OR (ps.Kid(i).Kid(0).atom = NIL) THEN RETURN NIL END
		END;
		FOR i := 0 TO ps.Len() - 1 DO
			b := ObvStr.NewBuilder(); b.Add("@@p"); b.Int(i); fresh := b.Done();
			body := X.Subst(body, ps.Kid(i).Kid(0).atom^, X.Atom(fresh))
		END;
		FOR i := 0 TO ps.Len() - 1 DO
			b := ObvStr.NewBuilder(); b.Add("@@p"); b.Int(i); fresh := b.Done();
			body := X.Subst(body, fresh^, call.Kid(i + 1))
		END;
		RETURN body
	END Unfold;

	PROCEDURE (c: Context) Inst (t: X.Node), NEW;
		VAR h: Str; i: INTEGER; k, ak: Rat; key: Str; d, m, sel, a, b: X.Node; acc: Acc; one, mone: Rat; l: Lin;
	BEGIN
		IF t.atom # NIL THEN RETURN END;
		h := Head(t);
		IF (h # NIL) & ((h^ = "forall") OR (h^ = "exists") OR (h^ = "let") OR (h^ = "lambda") OR (h^ = "match")) THEN RETURN END;
		FOR i := 0 TO t.Len() - 1 DO c.Inst(t.Kid(i)) END;
		IF h = NIL THEN RETURN END;
		IF ((h^ = "div") OR (h^ = "mod")) & (t.Len() = 3) & (c.level >= 1) & Const(t.Kid(2), k) & IsInt(k) & (Sign(k) # 0) THEN
			d := X.L3(X.AtomS("div"), t.Kid(1), t.Kid(2)); key := X.ToStr(d);
			IF ~c.inst.Has(key^) THEN
				c.inst.PutInt(key^, 1); m := X.L3(X.AtomS("mod"), t.Kid(1), t.Kid(2));
				ovf := FALSE; Int(1, one); Int(-1, mone); IF Sign(k) < 0 THEN Neg(k, ak) ELSE ak := k END;
				acc := NewAcc(); c.Term(t.Kid(1), one, acc); Neg(k, k); c.Term(d, k, acc); c.Term(m, mone, acc);
				IF ~ovf THEN l := c.Finish(acc, eq); IF l # NIL THEN c.lits.Add(l) END END;	(* a - k·d - m = 0 *)
				ovf := FALSE; acc := NewAcc(); c.Term(m, mone, acc);
				IF ~ovf THEN l := c.Finish(acc, le); IF l # NIL THEN c.lits.Add(l) END END;	(* -m <= 0 *)
				ovf := FALSE; acc := NewAcc(); c.Term(m, one, acc); Neg(ak, acc.k); Add(acc.k, one, acc.k);
				IF ~ovf THEN l := c.Finish(acc, le); IF l # NIL THEN c.lits.Add(l) END END;	(* m - (|k| - 1) <= 0 *)
				ovf := FALSE
			END
		ELSIF (h^ = "select") & (t.Len() = 3) & (c.level >= 2) THEN
			key := X.ToStr(t);
			IF ~c.inst.Has(key^) THEN
				c.inst.PutInt(key^, 1); c.sels.Add(t)
			END;
			IF (Head(t.Kid(1)) # NIL) & (Head(t.Kid(1))^ = "store") & (t.Kid(1).Len() = 4) & ~c.inst.Has("row " + key^) THEN
				c.inst.PutInt("row " + key^, 1);
				a := t.Kid(1); sel := X.L3(X.AtomS("select"), a.Kid(1), t.Kid(2));
				c.Alt2(And(Eq(a.Kid(2), t.Kid(2)), Eq(t, a.Kid(3))), And(Not(Eq(a.Kid(2), t.Kid(2))), Eq(t, sel)));
				c.Inst(sel)
			END
		ELSIF (c.level >= 3) & c.defs.Has(h^) & (c.ulev < maxUlev) & (c.unfolds < maxUnfolds) THEN
			key := X.ToStr(t);
			IF ~c.inst.Has(key^) THEN
				c.inst.PutInt(key^, 1); b := c.Unfold(c.defs.Get(h^)(X.Node), t);
				IF b # NIL THEN
					INC(c.unfolds); c.Fact(Eq(t, b), TRUE);
					INC(c.ulev); c.Inst(b); DEC(c.ulev)
				END
			END
		ELSIF (h^ = "ite") & (t.Len() = 4) & (c.level >= 2) THEN
			key := X.ToStr(t);
			IF ~c.inst.Has(key^) THEN
				c.inst.PutInt(key^, 1); a := t.Kid(2); b := t.Kid(3);
				c.Alt2(And(t.Kid(1), Eq(t, a)), And(Not(t.Kid(1)), Eq(t, b)))
			END
		END
	END Inst;

	PROCEDURE (c: Context) Copy (): Context, NEW;
		VAR r: Context; k: INTEGER; key: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		NEW(r); r.vars := ObvMap.New();
		FOR k := 0 TO c.vars.Slots() - 1 DO IF c.vars.At(k, key, v, x) THEN r.vars.PutInt(key^, x) END END;
		NEW(r.vint, LEN(c.vint^)); FOR k := 0 TO c.nv - 1 DO r.vint[k] := c.vint[k] END;
		r.nv := c.nv; r.decl := c.decl; r.inst := c.inst; r.sels := c.sels; r.level := c.level; r.defs := c.defs; r.lits := c.lits.Copy(); r.disj := c.disj.Copy();
		RETURN r
	END Copy;

	PROCEDURE (c: Context) Alts* (j: INTEGER): INTEGER, NEW;
	BEGIN
		RETURN c.disj.Get(j)(A.List).len
	END Alts;

	PROCEDURE (c: Context) Branch* (j, i: INTEGER): Context, NEW;
	(** копия контекста с истинной альтернативой i дизъюнкции j *)
		VAR r: Context; k: INTEGER; key: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		r := c.Copy();
		r.Fact(c.disj.Get(j)(A.List).Get(i)(X.Node), TRUE);
		RETURN r
	END Branch;

	PROCEDURE (c: Context) IsIntVar* (v: INTEGER): BOOLEAN, NEW;
	(** переменная v целая (для целочисленного усиления) *)
	BEGIN
		RETURN (v >= 0) & (v < c.nv) & c.vint[v]
	END IsIntVar;

	PROCEDURE (c: Context) Derive* (n: INTEGER; idx: Ints; lam: Rats): Lin, NEW;
	(** отсечение (TASK.md 14.3): Σ lam[i]·lits[idx[i]] (lam >= 0 у неравенств) — следствие литералов; если все его
		переменные целые, Finish усиливает его до целых коэффициентов с округлением свободного члена (Гомори).
		NIL — неверные множители или переполнение; только равенства — следствие-равенство *)
		VAR acc: Acc; i, j: INTEGER; l: Lin; p: Rat; rel: INTEGER; any: BOOLEAN;
	BEGIN
		ovf := FALSE; acc := NewAcc(); rel := le; any := FALSE;
		FOR i := 0 TO n - 1 DO
			IF (idx[i] < 0) OR (idx[i] >= c.lits.len) OR ~Valid(lam[i]) THEN RETURN NIL END;
			l := c.lits.Get(idx[i])(Lin);
			IF (l.rel # eq) & (Sign(lam[i]) < 0) THEN RETURN NIL END;
			IF Sign(lam[i]) # 0 THEN
				IF l.rel # eq THEN any := TRUE END;
				IF l.rel = lt THEN rel := lt END;
				FOR j := 0 TO l.n - 1 DO Mul(lam[i], l.c[j], p); Put(acc, l.var[j], p) END;
				Mul(lam[i], l.k, p); Add(acc.k, p, acc.k)
			END
		END;
		IF ovf THEN ovf := FALSE; RETURN NIL END;
		IF ~any THEN rel := eq END;	(* сумма равенств — равенство (Finish: НОД, не делящий свободный член, — противоречие) *)
		l := c.Finish(acc, rel); ovf := FALSE;
		RETURN l
	END Derive;

	PROCEDURE (c: Context) Extend* (l: Lin): Context, NEW;
	(** копия контекста с ещё одним литералом (следствием, полученным Derive) *)
		VAR r: Context;
	BEGIN
		r := c.Copy(); r.lits.Add(l);
		RETURN r
	END Extend;

	(* ---- чтение запроса ---- *)

	PROCEDURE Parse (IN s: ARRAY OF CHAR): A.List;
	(* S-выражения SMT-LIB: ; комментарии, |символ|, "строка" — атомы *)
		VAR stack: A.List; i, j: INTEGER; n, top: X.Node; q: CHAR;
	BEGIN
		stack := A.NewList(); stack.Add(X.List()); i := 0;
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			IF s[i] = "(" THEN stack.Add(X.List()); INC(i)
			ELSIF s[i] = ")" THEN
				IF stack.len > 1 THEN n := stack.Pop()(X.Node); stack.Get(stack.len - 1)(X.Node).Add(n) END;
				INC(i)
			ELSIF s[i] = ";" THEN WHILE (s[i] # 0X) & (s[i] # 0AX) DO INC(i) END
			ELSIF ObvStr.IsSpace(s[i]) THEN INC(i)
			ELSE
				j := i;
				IF (s[j] = "|") OR (s[j] = '"') THEN q := s[j]; INC(j); WHILE (s[j] # 0X) & (s[j] # q) DO INC(j) END; IF s[j] # 0X THEN INC(j) END
				ELSE WHILE (s[j] # 0X) & (s[j] # "(") & (s[j] # ")") & (s[j] # ";") & ~ObvStr.IsSpace(s[j]) DO INC(j) END
				END;
				top := stack.Get(stack.len - 1)(X.Node); top.Add(X.Atom(ObvStr.Sub(s, i, j - i)));
				i := j
			END
		END;
		RETURN stack.Get(0)(X.Node).kids
	END Parse;

	PROCEDURE (c: Context) Congr, NEW;
	(* конгруэнция select: для замкнутых (select b i), (select b j) с одним текстом b — (i # j) или равны *)
		VAR i, j, n: INTEGER; s, u: X.Node; arr: POINTER TO ARRAY OF Str;
	BEGIN
		n := 0; IF c.sels.len < 2 THEN RETURN END;
		NEW(arr, c.sels.len);
		FOR i := 0 TO c.sels.len - 1 DO arr[i] := X.ToStr(c.sels.Get(i)(X.Node).Kid(1)) END;
		i := 0;
		WHILE (i < c.sels.len) & (i < 512) & (n < maxCongr) DO
			s := c.sels.Get(i)(X.Node); j := i + 1;
			WHILE (j < c.sels.len) & (n < maxCongr) DO
				IF arr[i]^ = arr[j]^ THEN u := c.sels.Get(j)(X.Node); c.Alt2(Not(Eq(s.Kid(2), u.Kid(2))), Eq(s, u)); INC(n) END;
				INC(j)
			END;
			INC(i)
		END
	END Congr;

	PROCEDURE LoadLevel* (script: Str; level: INTEGER): Context;
	(** контекст запроса: объявления (сорт Int/Real/Bool) и утверждения; экземпляры аксиом до уровня level
		(0 — только линейные литералы, как в 14.1; 1 — булевы литералы, равенства любых сортов, div/mod на константу;
		2 — и чтение после записи, ite, конгруэнция select; 3 — и развёртка определений).
		Каждый уровень звуковой; уровень — часть сертификата (проверять на контексте того же уровня). *)
		VAR c: Context; top: A.List; i, k: INTEGER; t, srt: X.Node; h: Str;
	BEGIN
		NEW(c); c.vars := ObvMap.New(); NEW(c.vint, 16); c.nv := 0; c.decl := ObvMap.New(); c.inst := ObvMap.New(); c.sels := A.NewList();
		c.defs := ObvMap.New(); c.ulev := 0; c.unfolds := 0; c.level := level;
		c.lits := A.NewList(); c.disj := A.NewList();
		top := Parse(script^);
		FOR i := 0 TO top.len - 1 DO
			t := top.Get(i)(X.Node); h := Head(t);
			IF h # NIL THEN
				IF (h^ = "assert") & (t.Len() = 2) THEN c.Fact(t.Kid(1), TRUE); c.Inst(t.Kid(1))
				ELSIF (h^ = "declare-const") & (t.Len() = 3) OR ((h^ = "declare-fun") OR (h^ = "define-fun") OR (h^ = "define-fun-rec")) & (t.Len() >= 4) THEN
					IF h^ = "declare-const" THEN srt := t.Kid(2) ELSE srt := t.Kid(3) END;
					IF ((h^ = "define-fun") OR (h^ = "define-fun-rec")) & (t.Len() = 5) & (t.Kid(1).atom # NIL) THEN c.defs.Put(t.Kid(1).atom^, t) END;
					IF t.Kid(1).atom # NIL THEN
						IF srt.Is("Int") THEN k := 1 ELSIF srt.Is("Real") THEN k := 2 ELSIF srt.Is("Bool") THEN k := 4 ELSE k := 0 END;
						IF k > 0 THEN c.decl.PutInt(t.Kid(1).atom^, k) ELSIF c.decl.Has(t.Kid(1).atom^) THEN c.decl.PutInt(t.Kid(1).atom^, 3) END
					END
				END
			END
		END;
		k := c.disj.len; IF level >= 2 THEN c.Congr END;
		IF c.disj.len > k THEN	(* конгруэнции — в начало: поиск ветвится сначала по последним (цель) *)
			top := A.NewList();
			FOR i := k TO c.disj.len - 1 DO top.Add(c.disj.Get(i)) END;
			FOR i := 0 TO k - 1 DO top.Add(c.disj.Get(i)) END;
			c.disj := top
		END;
		RETURN c
	END LoadLevel;

	PROCEDURE Load* (script: Str): Context;
	(** LoadLevel(script, 3) *)
	BEGIN
		RETURN LoadLevel(script, 3)
	END Load;

	(* ---- сертификат ---- *)

	PROCEDURE NewLeaf* (n: INTEGER): Cert;
		VAR c: Cert;
	BEGIN
		NEW(c); c.split := -1; c.kids := NIL; c.n := n; NEW(c.idx, n + 1); NEW(c.lam, n + 1);
		RETURN c
	END NewLeaf;

	PROCEDURE (c: Cert) Set* (i, idx: INTEGER; IN lam: Rat), NEW;
	BEGIN
		c.idx[i] := idx; c.lam[i] := lam
	END Set;

	PROCEDURE NewCut* (n: INTEGER; kid: Cert): Cert;
	(** отсечение: множители задаются Set, kid — сертификат контекста с добавленным следствием *)
		VAR c: Cert;
	BEGIN
		c := NewLeaf(n); c.split := -2; c.kids := A.NewList(); c.kids.Add(kid);
		RETURN c
	END NewCut;

	PROCEDURE NewSplit* (j: INTEGER): Cert;
		VAR c: Cert;
	BEGIN
		NEW(c); c.split := j; c.kids := A.NewList(); c.n := 0;
		RETURN c
	END NewSplit;

	PROCEDURE NewIntSplit* (v: INTEGER; IN k: Rat; lo, hi: Cert): Cert;
	(** ветвление по целому: lo — сертификат контекста с x_v - k <= 0, hi — с k + 1 - x_v <= 0 (литерал добавляется
		последним, как Extend) *)
		VAR c: Cert;
	BEGIN
		NEW(c); c.split := -3; c.kids := A.NewList(); c.kids.Add(lo); c.kids.Add(hi); c.n := 0; c.bv := v; c.bk := k;
		RETURN c
	END NewIntSplit;

	PROCEDURE (c: Context) Bound* (v: INTEGER; IN k: Rat; upper: BOOLEAN): Lin, NEW;
	(** литерал ветви: upper — x_v - k <= 0, иначе k + 1 - x_v <= 0; NIL — v не целая переменная, k не целое или ovf *)
		VAR l: Lin; one: Rat;
	BEGIN
		IF ~c.IsIntVar(v) OR ~Valid(k) OR ~IsInt(k) THEN RETURN NIL END;
		ovf := FALSE; NEW(l); l.n := 1; NEW(l.var, 1); NEW(l.c, 1); l.var[0] := v; l.rel := le;
		IF upper THEN Int(1, l.c[0]); Neg(k, l.k)
		ELSE Int(-1, l.c[0]); Int(1, one); Add(k, one, l.k)
		END;
		IF ovf THEN ovf := FALSE; RETURN NIL END;
		RETURN l
	END Bound;

	PROCEDURE (c: Cert) AddKid* (k: Cert), NEW;
	BEGIN
		c.kids.Add(k)
	END AddKid;

	PROCEDURE (c: Cert) SetKid* (i: INTEGER; k: Cert), NEW;
	BEGIN
		c.kids.Set(i, k)
	END SetKid;

	PROCEDURE (c: Context) Leaf (cert: Cert): BOOLEAN, NEW;
		VAR sum: Rats; k, p: Rat; i, j: INTEGER; l: Lin; strict: BOOLEAN;
	BEGIN
		ovf := FALSE; NEW(sum, c.nv + 1); FOR i := 0 TO c.nv DO Int(0, sum[i]) END;
		Int(0, k); strict := FALSE;
		FOR i := 0 TO cert.n - 1 DO
			IF (cert.idx[i] < 0) OR (cert.idx[i] >= c.lits.len) OR ~Valid(cert.lam[i]) THEN RETURN FALSE END;
			l := c.lits.Get(cert.idx[i])(Lin);
			IF (l.rel # eq) & (Sign(cert.lam[i]) < 0) THEN RETURN FALSE END;
			IF Sign(cert.lam[i]) # 0 THEN
				IF l.rel = lt THEN strict := TRUE END;
				FOR j := 0 TO l.n - 1 DO Mul(cert.lam[i], l.c[j], p); Add(sum[l.var[j]], p, sum[l.var[j]]) END;
				Mul(cert.lam[i], l.k, p); Add(k, p, k)
			END
		END;
		IF ovf THEN ovf := FALSE; RETURN FALSE END;
		FOR i := 0 TO c.nv - 1 DO IF Sign(sum[i]) # 0 THEN RETURN FALSE END END;
		RETURN (Sign(k) > 0) OR (Sign(k) = 0) & strict
	END Leaf;

	PROCEDURE Check* (c: Context; cert: Cert): BOOLEAN;
	(** сертификат доказывает несовместность контекста *)
		VAR i: INTEGER; l: Lin;
	BEGIN
		IF cert = NIL THEN RETURN FALSE END;
		IF cert.split = -1 THEN RETURN c.Leaf(cert) END;
		IF cert.split = -2 THEN
			IF (cert.kids.len # 1) OR (cert.kids.Get(0) = NIL) OR ~(cert.kids.Get(0) IS Cert) THEN RETURN FALSE END;
			l := c.Derive(cert.n, cert.idx, cert.lam); IF l = NIL THEN RETURN FALSE END;
			RETURN Check(c.Extend(l), cert.kids.Get(0)(Cert))
		END;
		IF cert.split = -3 THEN	(* x <= k или x >= k + 1 — для целого x и целого k одно из двух верно *)
			IF (cert.kids.len # 2) OR (cert.kids.Get(0) = NIL) OR ~(cert.kids.Get(0) IS Cert)
				OR (cert.kids.Get(1) = NIL) OR ~(cert.kids.Get(1) IS Cert) THEN RETURN FALSE END;
			l := c.Bound(cert.bv, cert.bk, TRUE); IF l = NIL THEN RETURN FALSE END;
			IF ~Check(c.Extend(l), cert.kids.Get(0)(Cert)) THEN RETURN FALSE END;
			l := c.Bound(cert.bv, cert.bk, FALSE); IF l = NIL THEN RETURN FALSE END;
			RETURN Check(c.Extend(l), cert.kids.Get(1)(Cert))
		END;
		IF cert.split < 0 THEN RETURN FALSE END;
		IF (cert.split >= c.disj.len) OR (cert.kids.len # c.Alts(cert.split)) THEN RETURN FALSE END;
		FOR i := 0 TO cert.kids.len - 1 DO
			IF (cert.kids.Get(i) = NIL) OR ~(cert.kids.Get(i) IS Cert) THEN RETURN FALSE END;
			IF ~Check(c.Branch(cert.split, i), cert.kids.Get(i)(Cert)) THEN RETURN FALSE END
		END;
		RETURN TRUE
	END Check;

END ObvFarkas.
