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

	Арифметика — точные рациональные числа над LONGINT с проверкой переполнения;
	переполнение (ovf) — литерал отброшен / сертификат не принят (статус unchecked,
	вердикт не меняется). *)

	IMPORT ObvStr, ObvMap, A := ObvAst, X := ObvSexp;

	CONST
		le* = 0; lt* = 1; eq* = 2;
		big = MAX(LONGINT);

	TYPE
		Str = ObvStr.Str;
		Rat* = RECORD n-, d-: LONGINT END;	(** d > 0, НОД(n, d) = 1 *)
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
			lits-: A.List;	(** of Lin *)
			disj-: A.List	(** of A.List of X.Node — альтернативы, каждая берётся как истинная *)
		END;

		Cert* = POINTER TO RECORD
			split-: INTEGER;	(** < 0 — лист; иначе номер дизъюнкции *)
			kids-: A.List;	(** of Cert, по альтернативам *)
			n-: INTEGER; idx-: Ints; lam-: Rats	(** лист: λ у литерала idx[i] *)
		END;

		Acc = POINTER TO RECORD n: INTEGER; id: Ints; c: Rats; k: Rat END;

	VAR
		ovf*: BOOLEAN;	(** переполнение LONGINT в последней операции (сбрасывает вызывающий) *)

	(* ---- рациональные числа ---- *)

	PROCEDURE Gcd* (a, b: LONGINT): LONGINT;	(** a, b >= 0 *)
		VAR t: LONGINT;
	BEGIN
		WHILE b # 0 DO t := a MOD b; a := b; b := t END;
		RETURN a
	END Gcd;

	PROCEDURE MulI (a, b: LONGINT): LONGINT;
	BEGIN
		IF (a = 0) OR (b = 0) THEN RETURN 0 END;
		IF ABS(a) > big DIV ABS(b) THEN ovf := TRUE; RETURN 0 END;
		RETURN a * b
	END MulI;

	PROCEDURE AddI (a, b: LONGINT): LONGINT;
	BEGIN
		IF (b > 0) & (a > big - b) OR (b < 0) & (a < -big - b) THEN ovf := TRUE; RETURN 0 END;
		RETURN a + b
	END AddI;

	PROCEDURE Make* (n, d: LONGINT; OUT r: Rat);
	(** n/d в несократимом виде; d = 0 — ovf *)
		VAR g: LONGINT;
	BEGIN
		IF d = 0 THEN ovf := TRUE END;
		IF ovf THEN r.n := 0; r.d := 1; RETURN END;
		IF d < 0 THEN n := -n; d := -d END;
		g := Gcd(ABS(n), d); IF g > 1 THEN n := n DIV g; d := d DIV g END;
		r.n := n; r.d := d
	END Make;

	PROCEDURE Add* (IN a, b: Rat; OUT r: Rat);
		VAR g, n, d: LONGINT;
	BEGIN
		g := Gcd(a.d, b.d);
		n := AddI(MulI(a.n, b.d DIV g), MulI(b.n, a.d DIV g)); d := MulI(a.d, b.d DIV g);
		Make(n, d, r)
	END Add;

	PROCEDURE Mul* (IN a, b: Rat; OUT r: Rat);
		VAR g1, g2: LONGINT;
	BEGIN
		IF (a.n = 0) OR (b.n = 0) THEN r.n := 0; r.d := 1; RETURN END;
		g1 := Gcd(ABS(a.n), b.d); g2 := Gcd(ABS(b.n), a.d);
		Make(MulI(a.n DIV g1, b.n DIV g2), MulI(a.d DIV g2, b.d DIV g1), r)
	END Mul;

	PROCEDURE Neg* (IN a: Rat; OUT r: Rat);
	BEGIN
		r.n := -a.n; r.d := a.d
	END Neg;

	PROCEDURE Inv* (IN a: Rat; OUT r: Rat);
	BEGIN
		Make(a.d, a.n, r)
	END Inv;

	PROCEDURE Int* (x: LONGINT; OUT r: Rat);
	BEGIN
		r.n := x; r.d := 1
	END Int;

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

	PROCEDURE Numeral (IN s: ARRAY OF CHAR; OUT r: Rat): BOOLEAN;
		VAR i: INTEGER; n, d: LONGINT; dot: BOOLEAN;
	BEGIN
		IF (s[0] < "0") OR (s[0] > "9") THEN RETURN FALSE END;
		n := 0; d := 1; dot := FALSE; i := 0;
		WHILE s[i] # 0X DO
			IF s[i] = "." THEN IF dot THEN RETURN FALSE END; dot := TRUE
			ELSIF (s[i] >= "0") & (s[i] <= "9") THEN
				n := AddI(MulI(n, 10), ORD(s[i]) - ORD("0")); IF dot THEN d := MulI(d, 10) END
			ELSE RETURN FALSE
			END;
			INC(i)
		END;
		Make(n, d, r);
		RETURN TRUE
	END Numeral;

	PROCEDURE Head (t: X.Node): Str;
	BEGIN
		IF (t.atom = NIL) & (t.Len() >= 2) & (t.Kid(0).atom # NIL) THEN RETURN t.Kid(0).atom END;
		RETURN NIL
	END Head;

	PROCEDURE Const (t: X.Node; OUT r: Rat): BOOLEAN;
	(* числовая константа: numeral, (- c), (- c ...), (+ c ...), (mul c ...), (/ c c), (to_real c) *)
		VAR h: Str; i: INTEGER; q: Rat;
	BEGIN
		IF t.atom # NIL THEN RETURN Numeral(t.atom^, r) END;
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
			ELSE IF q.n = 0 THEN RETURN FALSE END; Inv(q, q); Mul(r, q, r)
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
		IF t.atom # NIL THEN RETURN Numeral(t.atom^, r) OR c.decl.GetInt(t.atom^, x) END;
		h := Head(t); IF h = NIL THEN RETURN FALSE END;
		IF (h^ = "+") OR (h^ = "-") OR (h^ = "*") OR (h^ = "/") OR (h^ = "div") OR (h^ = "mod")
			OR (h^ = "to_real") OR (h^ = "to_int") THEN RETURN TRUE END;
		RETURN c.decl.GetInt(h^, x)
	END IsNum;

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
			ELSIF (h^ = "/") & (t.Len() = 3) & Const(t.Kid(2), r) & (r.n # 0) THEN
				Inv(r, r); Mul(s, r, s2); c.Term(t.Kid(1), s2, acc); RETURN
			ELSIF (h^ = "to_real") & (t.Len() = 2) THEN
				c.Term(t.Kid(1), s, acc); RETURN
			END
		END;
		Put(acc, c.Var(t, c.IsInt(t)), s)
	END Term;

	PROCEDURE (c: Context) Finish (acc: Acc; rel: INTEGER): Lin, NEW;
	(* сортировка и слияние, целочисленное усиление; NIL при ovf *)
		VAR l: Lin; i, j, n, id: INTEGER; s: Rat; allInt: BOOLEAN; m, g, x: LONGINT;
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
			IF s.n # 0 THEN l.var[n] := acc.id[i]; l.c[n] := s; INC(n) END;
			i := j
		END;
		l.n := n; l.k := acc.k; l.rel := rel;
		allInt := TRUE; FOR i := 0 TO n - 1 DO IF ~c.vint[l.var[i]] THEN allInt := FALSE END END;
		IF allInt THEN
			m := l.k.d; FOR i := 0 TO n - 1 DO m := MulI(m DIV Gcd(m, l.c[i].d), l.c[i].d) END;
			FOR i := 0 TO n - 1 DO Int(MulI(l.c[i].n, m DIV l.c[i].d), l.c[i]) END;
			Int(MulI(l.k.n, m DIV l.k.d), l.k);
			IF l.rel = lt THEN Int(AddI(l.k.n, 1), l.k); l.rel := le END;
			g := 0; FOR i := 0 TO n - 1 DO g := Gcd(ABS(l.c[i].n), g) END;
			IF g > 1 THEN
				x := l.k.n;
				IF (l.rel = eq) & (x MOD g # 0) THEN l.n := 0; Int(1, l.k); l.rel := le	(* g·y = -x без целых решений *)
				ELSE
					FOR i := 0 TO n - 1 DO Int(l.c[i].n DIV g, l.c[i]) END;
					IF l.rel = le THEN Int(-((-x) DIV g), l.k) ELSE Int(x DIV g, l.k) END	(* ceil(x/g) *)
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
			IF (t.atom^ = "false") & pos OR (t.atom^ = "true") & ~pos THEN c.False END;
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
		ELSIF ((h^ = "=") OR (h^ = "distinct")) & (t.Len() = 3) & (c.IsNum(t.Kid(1)) OR c.IsNum(t.Kid(2))) THEN
			IF (h^ = "=") = pos THEN c.Compare(t, "=", TRUE)
			ELSE	(* a # b: a < b или a > b *)
				alts := A.NewList();
				alts.Add(X.L3(X.AtomS("<"), t.Kid(1), t.Kid(2))); alts.Add(X.L3(X.AtomS(">"), t.Kid(1), t.Kid(2)));
				c.disj.Add(alts)
			END
		END
	END Fact;

	PROCEDURE (c: Context) Alts* (j: INTEGER): INTEGER, NEW;
	BEGIN
		RETURN c.disj.Get(j)(A.List).len
	END Alts;

	PROCEDURE (c: Context) Branch* (j, i: INTEGER): Context, NEW;
	(** копия контекста с истинной альтернативой i дизъюнкции j *)
		VAR r: Context; k: INTEGER; key: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		NEW(r); r.vars := ObvMap.New();
		FOR k := 0 TO c.vars.Slots() - 1 DO IF c.vars.At(k, key, v, x) THEN r.vars.PutInt(key^, x) END END;
		NEW(r.vint, LEN(c.vint^)); FOR k := 0 TO c.nv - 1 DO r.vint[k] := c.vint[k] END;
		r.nv := c.nv; r.decl := c.decl; r.lits := c.lits.Copy(); r.disj := c.disj.Copy();
		r.Fact(c.disj.Get(j)(A.List).Get(i)(X.Node), TRUE);
		RETURN r
	END Branch;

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

	PROCEDURE Load* (script: Str): Context;
	(** контекст запроса: объявления (сорт Int/Real) и утверждения *)
		VAR c: Context; top: A.List; i, k: INTEGER; t, srt: X.Node; h: Str;
	BEGIN
		NEW(c); c.vars := ObvMap.New(); NEW(c.vint, 16); c.nv := 0; c.decl := ObvMap.New();
		c.lits := A.NewList(); c.disj := A.NewList();
		top := Parse(script^);
		FOR i := 0 TO top.len - 1 DO
			t := top.Get(i)(X.Node); h := Head(t);
			IF h # NIL THEN
				IF (h^ = "assert") & (t.Len() = 2) THEN c.Fact(t.Kid(1), TRUE)
				ELSIF (h^ = "declare-const") & (t.Len() = 3) OR ((h^ = "declare-fun") OR (h^ = "define-fun")) & (t.Len() >= 4) THEN
					IF h^ = "declare-const" THEN srt := t.Kid(2) ELSE srt := t.Kid(3) END;
					IF t.Kid(1).atom # NIL THEN
						IF srt.Is("Int") THEN k := 1 ELSIF srt.Is("Real") THEN k := 2 ELSE k := 0 END;
						IF k > 0 THEN c.decl.PutInt(t.Kid(1).atom^, k) ELSIF c.decl.Has(t.Kid(1).atom^) THEN c.decl.PutInt(t.Kid(1).atom^, 3) END
					END
				END
			END
		END;
		RETURN c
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

	PROCEDURE NewSplit* (j: INTEGER): Cert;
		VAR c: Cert;
	BEGIN
		NEW(c); c.split := j; c.kids := A.NewList(); c.n := 0;
		RETURN c
	END NewSplit;

	PROCEDURE (c: Cert) AddKid* (k: Cert), NEW;
	BEGIN
		c.kids.Add(k)
	END AddKid;

	PROCEDURE (c: Context) Leaf (cert: Cert): BOOLEAN, NEW;
		VAR sum: Rats; k, p: Rat; i, j: INTEGER; l: Lin; strict: BOOLEAN;
	BEGIN
		ovf := FALSE; NEW(sum, c.nv + 1); FOR i := 0 TO c.nv DO Int(0, sum[i]) END;
		Int(0, k); strict := FALSE;
		FOR i := 0 TO cert.n - 1 DO
			IF (cert.idx[i] < 0) OR (cert.idx[i] >= c.lits.len) OR (cert.lam[i].d <= 0) THEN RETURN FALSE END;
			l := c.lits.Get(cert.idx[i])(Lin);
			IF (l.rel # eq) & (cert.lam[i].n < 0) THEN RETURN FALSE END;
			IF cert.lam[i].n # 0 THEN
				IF l.rel = lt THEN strict := TRUE END;
				FOR j := 0 TO l.n - 1 DO Mul(cert.lam[i], l.c[j], p); Add(sum[l.var[j]], p, sum[l.var[j]]) END;
				Mul(cert.lam[i], l.k, p); Add(k, p, k)
			END
		END;
		IF ovf THEN ovf := FALSE; RETURN FALSE END;
		FOR i := 0 TO c.nv - 1 DO IF sum[i].n # 0 THEN RETURN FALSE END END;
		RETURN (k.n > 0) OR (k.n = 0) & strict
	END Leaf;

	PROCEDURE Check* (c: Context; cert: Cert): BOOLEAN;
	(** сертификат доказывает несовместность контекста *)
		VAR i: INTEGER;
	BEGIN
		IF cert = NIL THEN RETURN FALSE END;
		IF cert.split < 0 THEN RETURN c.Leaf(cert) END;
		IF (cert.split >= c.disj.len) OR (cert.kids.len # c.Alts(cert.split)) THEN RETURN FALSE END;
		FOR i := 0 TO cert.kids.len - 1 DO
			IF ~Check(c.Branch(cert.split, i), cert.kids.Get(i)(Cert)) THEN RETURN FALSE END
		END;
		RETURN TRUE
	END Check;

END ObvFarkas.
