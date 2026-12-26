MODULE ObvFarkasFind;
(** Поиск сертификата Фаркаша (TASK.md 14.1) — вне доверенной базы: результат
	проверяет ObvFarkas.Check. Метод — исключение Фурье — Моцкина с учётом
	множителей: каждая строка помнит, какой комбинацией исходных литералов она
	получена; строка без переменных вида 0 < 0 (или k <= 0 при k > 0) даёт лист.
	Равенства исключаются подстановкой. Если противоречия нет, дерево случаев:
	ветвление по последней ещё не разобранной дизъюнкции (цель — последнее
	утверждение запроса, её дизъюнкции разбираются первыми). Пределы — число строк,
	вызовов и глубина; неудача — «не проверено», вердикт не меняется. *)

	IMPORT ObvStr, A := ObvAst, B := ObvBig, F := ObvFarkas;

	CONST
		maxRows = 1200; maxCalls = 48; maxDepth = 8; maxWork = 400000; maxCuts = 24;
		maxBBNodes = 24; maxBBDepth = 6; maxBBVars = 16; maxProjRows = 400;	(* ветвление по целым (branch-and-bound) *)

	TYPE
		Vec = POINTER TO RECORD n: INTEGER; id: F.Ints; v: F.Rats END;
		Row = POINTER TO RECORD c: Vec; k: F.Rat; rel: INTEGER; m: Vec END;
		Bools = POINTER TO ARRAY OF BOOLEAN;

	VAR
		calls, work, limCalls, limDepth, limWork, bbNodes: INTEGER;
		bbOn*: BOOLEAN;	(** ветвление по целым в Find (TRUE; FALSE — для сравнения в тестах) *)
		rich: BOOLEAN;	(* распространение дизъюнкций и отсечения (14.3); FALSE — поиск 14.1 (уровень 0 в Certify) *)

	PROCEDURE NewVec (n: INTEGER): Vec;
		VAR v: Vec;
	BEGIN
		NEW(v); v.n := 0; NEW(v.id, n + 1); NEW(v.v, n + 1);
		RETURN v
	END NewVec;

	PROCEDURE Comb (a: Vec; IN sa: F.Rat; b: Vec; IN sb: F.Rat): Vec;
	(* sa·a + sb·b *)
		VAR r: Vec; i, j: INTEGER; p, q: F.Rat;
	BEGIN
		r := NewVec(a.n + b.n); i := 0; j := 0;
		WHILE (i < a.n) OR (j < b.n) DO
			IF (j >= b.n) OR (i < a.n) & (a.id[i] < b.id[j]) THEN
				F.Mul(sa, a.v[i], p); r.id[r.n] := a.id[i]; INC(i)
			ELSIF (i >= a.n) OR (b.id[j] < a.id[i]) THEN
				F.Mul(sb, b.v[j], p); r.id[r.n] := b.id[j]; INC(j)
			ELSE
				F.Mul(sa, a.v[i], p); F.Mul(sb, b.v[j], q); F.Add(p, q, p); r.id[r.n] := a.id[i]; INC(i); INC(j)
			END;
			IF F.Sign(p) # 0 THEN r.v[r.n] := p; INC(r.n) END
		END;
		INC(work, a.n + b.n);
		RETURN r
	END Comb;

	PROCEDURE Coef (v: Vec; id: INTEGER; OUT r: F.Rat);
		VAR i: INTEGER;
	BEGIN
		F.Int(0, r);
		FOR i := 0 TO v.n - 1 DO IF v.id[i] = id THEN r := v.v[i] END END
	END Coef;

	PROCEDURE CombRow (a: Row; IN sa: F.Rat; b: Row; IN sb: F.Rat): Row;
		VAR r: Row; p, q: F.Rat;
	BEGIN
		NEW(r); r.c := Comb(a.c, sa, b.c, sb); r.m := Comb(a.m, sa, b.m, sb);
		F.Mul(sa, a.k, p); F.Mul(sb, b.k, q); F.Add(p, q, r.k);
		IF (a.rel = F.lt) OR (b.rel = F.lt) THEN r.rel := F.lt
		ELSIF (a.rel = F.eq) & (b.rel = F.eq) THEN r.rel := F.eq
		ELSE r.rel := F.le
		END;
		RETURN r
	END CombRow;

	PROCEDURE Contra (r: Row): BOOLEAN;
	BEGIN
		RETURN (r.rel = F.le) & (F.Sign(r.k) > 0) OR (r.rel = F.lt) & (F.Sign(r.k) >= 0) OR (r.rel = F.eq) & (F.Sign(r.k) # 0)
	END Contra;

	PROCEDURE ToCert (r: Row): F.Cert;
		VAR c: F.Cert; i: INTEGER; x: F.Rat;
	BEGIN
		c := F.NewLeaf(r.m.n);
		FOR i := 0 TO r.m.n - 1 DO
			x := r.m.v[i]; IF (r.rel = F.eq) & (F.Sign(r.k) < 0) THEN F.Neg(x, x) END;
			c.Set(i, r.m.id[i], x)
		END;
		RETURN c
	END ToCert;

	PROCEDURE TightSmall (r: Row; OUT res: BOOLEAN): BOOLEAN;
	(* Tight в LONGINT; FALSE — длинные числа или переполнение (тогда — ObvBig) *)
		VAR i: INTEGER; m, g, x, kn, kd, n, d: LONGINT;
	BEGIN
		res := FALSE;
		IF ~F.Small(r.k, kn, kd) THEN RETURN FALSE END;
		m := kd;
		FOR i := 0 TO r.c.n - 1 DO
			IF ~F.Small(r.c.v[i], n, d) THEN RETURN FALSE END;
			m := m DIV F.Gcd(m, d);
			IF m > MAX(LONGINT) DIV 4 DIV d THEN RETURN FALSE END;
			m := m * d
		END;
		g := 0;
		FOR i := 0 TO r.c.n - 1 DO
			IF ~F.Small(r.c.v[i], n, d) OR (ABS(n) > MAX(LONGINT) DIV m) THEN RETURN FALSE END;
			g := F.Gcd(ABS(n * (m DIV d)), g)
		END;
		IF ABS(kn) > MAX(LONGINT) DIV m THEN RETURN FALSE END;
		x := kn * (m DIV kd);
		res := (g > 1) & (x MOD g # 0);
		RETURN TRUE
	END TightSmall;

	PROCEDURE Tight (w: F.Context; r: Row): BOOLEAN;
	(* строка над целыми переменными, которую целочисленное усиление (ObvFarkas.Derive) делает сильнее *)
		VAR i: INTEGER; m, g, q, rem: B.Int; res: BOOLEAN;
	BEGIN
		IF r.c.n = 0 THEN RETURN FALSE END;
		FOR i := 0 TO r.c.n - 1 DO IF ~w.IsIntVar(r.c.id[i]) THEN RETURN FALSE END END;
		IF r.rel = F.lt THEN RETURN TRUE END;
		IF TightSmall(r, res) THEN RETURN res END;
		m := F.Den(r.k);	(* НОК знаменателей *)
		FOR i := 0 TO r.c.n - 1 DO B.QuoRem(m, B.Gcd(m, F.Den(r.c.v[i])), q, rem); m := B.Mul(q, F.Den(r.c.v[i])) END;
		g := B.zero;
		FOR i := 0 TO r.c.n - 1 DO B.QuoRem(m, F.Den(r.c.v[i]), q, rem); g := B.Gcd(B.Mul(F.Num(r.c.v[i]), q), g) END;
		IF B.Cmp(g, B.one) <= 0 THEN RETURN FALSE END;
		B.QuoRem(m, F.Den(r.k), q, rem); B.QuoRem(B.Mul(F.Num(r.k), q), g, q, rem);
		RETURN ~B.IsZero(rem)
	END Tight;

	PROCEDURE Cut (VAR w: F.Context; r: Row; cuts: A.List): Row;
	(* отсечение Гомори по строке r: следствие в контексте w (новый литерал), строка над ним *)
		VAR l: F.Lin; nr: Row; one: F.Rat; j: INTEGER;
	BEGIN
		l := w.Derive(r.m.n, r.m.id, r.m.v); F.ovf := FALSE;
		IF l = NIL THEN RETURN r END;
		w := w.Extend(l); cuts.Add(r.m); F.Int(1, one);
		NEW(nr); nr.c := NewVec(l.n); FOR j := 0 TO l.n - 1 DO nr.c.id[j] := l.var[j]; nr.c.v[j] := l.c[j] END; nr.c.n := l.n;
		nr.k := l.k; nr.rel := l.rel; nr.m := NewVec(1); nr.m.id[0] := w.lits.len - 1; nr.m.v[0] := one; nr.m.n := 1;
		RETURN nr
	END Cut;

	PROCEDURE Wrap (leaf: F.Cert; cuts: A.List): F.Cert;
		VAR c: F.Cert; i, j: INTEGER; m: Vec;
	BEGIN
		c := leaf;
		FOR i := cuts.len - 1 TO 0 BY -1 DO
			m := cuts.Get(i)(Vec); c := F.NewCut(m.n, c);
			FOR j := 0 TO m.n - 1 DO c.Set(j, m.id[j], m.v[j]) END
		END;
		RETURN c
	END Wrap;

	PROCEDURE FM (ctx: F.Context): F.Cert;
		VAR rows, nr: A.List; i, j, x, best, nv: INTEGER; r, e, p, q: Row; l: F.Lin; one, a, s, cp, cn: F.Rat;
			pos, neg: F.Ints; cost, bc: LONGINT; w: F.Context; cuts: A.List;
	BEGIN
		w := ctx; cuts := A.NewList();
		F.ovf := FALSE; F.Int(1, one); nv := ctx.nv;
		rows := A.NewList();
		FOR i := 0 TO ctx.lits.len - 1 DO
			l := ctx.lits.Get(i)(F.Lin);
			NEW(r); r.c := NewVec(l.n); FOR j := 0 TO l.n - 1 DO r.c.id[j] := l.var[j]; r.c.v[j] := l.c[j] END; r.c.n := l.n;
			r.k := l.k; r.rel := l.rel; r.m := NewVec(1); r.m.id[0] := i; r.m.v[0] := one; r.m.n := 1;
			rows.Add(r)
		END;
		NEW(pos, nv + 1); NEW(neg, nv + 1);
		LOOP
			IF F.ovf OR (rows.len > maxRows) OR (work > limWork) THEN F.ovf := FALSE; RETURN NIL END;
			nr := A.NewList(); e := NIL;
			FOR i := 0 TO rows.len - 1 DO
				r := rows.Get(i)(Row);
				IF r.c.n = 0 THEN IF Contra(r) THEN RETURN Wrap(ToCert(r), cuts) END
				ELSE
					IF rich & (cuts.len < maxCuts) & ~F.ovf & Tight(w, r) THEN r := Cut(w, r, cuts) END;
					nr.Add(r); IF (e = NIL) & (r.rel = F.eq) THEN e := r END
				END
			END;
			rows := nr;
			IF rows.len = 0 THEN RETURN NIL END;
			nr := A.NewList();
			IF e # NIL THEN	(* подстановка равенства *)
				x := e.c.id[0]; a := e.c.v[0];
				FOR i := 0 TO rows.len - 1 DO
					r := rows.Get(i)(Row);
					IF r # e THEN
						Coef(r.c, x, s);
						IF F.Sign(s) # 0 THEN F.Inv(a, cp); F.Mul(s, cp, cp); F.Neg(cp, cp); r := CombRow(r, one, e, cp) END;
						nr.Add(r)
					END
				END
			ELSE	(* исключение переменной с наименьшим числом пар *)
				FOR i := 0 TO nv - 1 DO pos[i] := 0; neg[i] := 0 END;
				FOR i := 0 TO rows.len - 1 DO
					r := rows.Get(i)(Row);
					FOR j := 0 TO r.c.n - 1 DO IF F.Sign(r.c.v[j]) > 0 THEN INC(pos[r.c.id[j]]) ELSE INC(neg[r.c.id[j]]) END END
				END;
				best := -1; bc := 0;
				FOR i := 0 TO nv - 1 DO
					IF pos[i] + neg[i] > 0 THEN
						cost := LONG(pos[i]) * neg[i] - pos[i] - neg[i];
						IF (best < 0) OR (cost < bc) THEN best := i; bc := cost END
					END
				END;
				x := best;
				FOR i := 0 TO rows.len - 1 DO
					r := rows.Get(i)(Row); Coef(r.c, x, s); IF F.Sign(s) = 0 THEN nr.Add(r) END
				END;
				FOR i := 0 TO rows.len - 1 DO
					p := rows.Get(i)(Row); Coef(p.c, x, cp);
					IF F.Sign(cp) > 0 THEN
						FOR j := 0 TO rows.len - 1 DO
							q := rows.Get(j)(Row); Coef(q.c, x, cn);
							IF F.Sign(cn) < 0 THEN
								F.Neg(cn, cn); nr.Add(CombRow(p, cn, q, cp));
								IF nr.len > maxRows THEN RETURN NIL END
							END
						END
					END
				END
			END;
			rows := nr
		END
	END FM;

	PROCEDURE Br (ctx: F.Context; j, i: INTEGER): F.Context;
	(* ветвь с учётом работы (копия контекста) *)
	BEGIN
		INC(work, ctx.nv + ctx.lits.len + ctx.disj.len);
		RETURN ctx.Branch(j, i)
	END Br;

	PROCEDURE Close (ctx: F.Context; from, depth: INTEGER): F.Cert;
	(* закрыть контекст FM с разбором только дизъюнкций с номерами >= from (появились в этой ветви) *)
		VAR c, k: F.Cert; i: INTEGER;
	BEGIN
		c := FM(ctx);
		IF (c # NIL) OR (depth <= 0) OR (from >= ctx.disj.len) OR (work > limWork) THEN RETURN c END;
		c := F.NewSplit(from);
		FOR i := 0 TO ctx.Alts(from) - 1 DO
			k := Close(Br(ctx, from, i), from + 1, depth - 1);
			IF k = NIL THEN RETURN NIL END;
			c.AddKid(k)
		END;
		RETURN c
	END Close;

	PROCEDURE Search (ctx: F.Context; done: Bools; depth: INTEGER): F.Cert;
	(* FM; иначе распространение: дизъюнкция, все альтернативы которой кроме не более одной сразу закрываются FM,
		разбирается без роста глубины (узел с листьями и одним поддеревом); иначе ветвление по последней *)
		VAR c, k, top, last: F.Cert; j, i, t, open, lastAlt: INTEGER; d: Bools; again: BOOLEAN;
			br, openCtx: F.Context; leaves: ARRAY 9 OF F.Cert;
	BEGIN
		INC(calls); IF calls > limCalls THEN RETURN NIL END;
		c := FM(ctx); IF c # NIL THEN RETURN c END;
		NEW(d, ctx.disj.len + 1);
		FOR t := 0 TO LEN(d^) - 1 DO d[t] := (t < LEN(done^)) & done[t] END;
		done := d; top := NIL; last := NIL; lastAlt := -1;
		REPEAT
			again := FALSE; j := 0; IF ~rich THEN j := ctx.disj.len END;
			WHILE ~again & (j < ctx.disj.len) & (work <= limWork) DO
				IF ((j >= LEN(done^)) OR ~done[j]) & (ctx.Alts(j) <= LEN(leaves)) THEN
					open := 0; openCtx := NIL; i := 0;
					WHILE (open <= 1) & (i < ctx.Alts(j)) & (work <= limWork) DO
						br := Br(ctx, j, i); leaves[i] := Close(br, ctx.disj.len, 2);
						IF leaves[i] = NIL THEN INC(open); openCtx := br; t := i END;
						INC(i)
					END;
					IF (open <= 1) & (i = ctx.Alts(j)) THEN
						c := F.NewSplit(j);
						FOR i := 0 TO ctx.Alts(j) - 1 DO
							IF (open = 1) & (i = t) THEN c.AddKid(NIL) ELSE c.AddKid(leaves[i]) END
						END;
						IF top = NIL THEN top := c ELSE last.SetKid(lastAlt, c) END;
						IF open = 0 THEN RETURN top END;
						last := c; lastAlt := t; ctx := openCtx;
						NEW(d, ctx.disj.len + 1);
						FOR i := 0 TO LEN(d^) - 1 DO d[i] := (i < LEN(done^)) & done[i] END;
						d[j] := TRUE; done := d; again := TRUE
					END
				END;
				INC(j)
			END
		UNTIL ~again;
		IF depth >= limDepth THEN RETURN NIL END;
		j := ctx.disj.len - 1; WHILE (j >= 0) & (j < LEN(done^)) & done[j] DO DEC(j) END;
		IF j < 0 THEN RETURN NIL END;
		c := F.NewSplit(j);
		FOR i := 0 TO ctx.Alts(j) - 1 DO
			NEW(d, ctx.disj.len + 1);
			FOR t := 0 TO LEN(d^) - 1 DO d[t] := (t < LEN(done^)) & done[t] END;
			d[j] := TRUE;
			k := Search(Br(ctx, j, i), d, depth + 1);
			IF k = NIL THEN RETURN NIL END;
			c.AddKid(k)
		END;
		IF top = NIL THEN RETURN c END;
		last.SetKid(lastAlt, c);
		RETURN top
	END Search;

	(* ---- ветвление по целым (branch-and-bound) ---- *)

	PROCEDURE Floor (IN a: F.Rat; VAR r: F.Rat);
	BEGIN
		F.IntB(B.DivF(F.Num(a), F.Den(a)), r)
	END Floor;

	PROCEDURE Ceil (IN a: F.Rat; VAR r: F.Rat);
		VAR t: F.Rat;
	BEGIN
		F.Neg(a, t); Floor(t, t); F.Neg(t, r)
	END Ceil;

	PROCEDURE Proj (ctx: F.Context; x: INTEGER; VAR lo, hi: F.Rat; OUT hasLo, hasHi: BOOLEAN): BOOLEAN;
	(* рациональные границы x: исключение Фурье — Моцкина всех прочих переменных (без множителей);
		FALSE — предел работы или несовместность *)
		VAR rows, nr: A.List; i, j, y, best, nv: INTEGER; r, e, p, q: Row; l: F.Lin; one, a, s, cp, cn, b: F.Rat;
			pos, neg: F.Ints; cost, bc: LONGINT;
	BEGIN
		hasLo := FALSE; hasHi := FALSE; F.ovf := FALSE; F.Int(1, one); nv := ctx.nv; rows := A.NewList();
		FOR i := 0 TO ctx.lits.len - 1 DO
			l := ctx.lits.Get(i)(F.Lin);
			NEW(r); r.c := NewVec(l.n); FOR j := 0 TO l.n - 1 DO r.c.id[j] := l.var[j]; r.c.v[j] := l.c[j] END; r.c.n := l.n;
			r.k := l.k; r.rel := l.rel; r.m := NewVec(0); rows.Add(r)
		END;
		NEW(pos, nv + 1); NEW(neg, nv + 1);
		LOOP
			IF F.ovf OR (rows.len > maxProjRows) OR (work > limWork) THEN F.ovf := FALSE; RETURN FALSE END;
			nr := A.NewList(); e := NIL;
			FOR i := 0 TO rows.len - 1 DO
				r := rows.Get(i)(Row);
				IF r.c.n = 0 THEN IF Contra(r) THEN RETURN FALSE END
				ELSIF (r.c.n = 1) & (r.c.id[0] = x) THEN
					F.Inv(r.c.v[0], a); F.Mul(r.k, a, b); F.Neg(b, b);	(* a·x + k rel 0: граница -k/a *)
					IF (r.rel = F.eq) OR (F.Sign(r.c.v[0]) > 0) THEN
						IF ~hasHi OR (F.Cmp(b, hi) < 0) THEN hi := b; hasHi := TRUE END
					END;
					IF (r.rel = F.eq) OR (F.Sign(r.c.v[0]) < 0) THEN
						IF ~hasLo OR (F.Cmp(b, lo) > 0) THEN lo := b; hasLo := TRUE END
					END
				ELSE
					nr.Add(r);
					IF (e = NIL) & (r.rel = F.eq) THEN e := r END
				END
			END;
			rows := nr;
			IF rows.len = 0 THEN RETURN ~F.ovf END;
			nr := A.NewList();
			IF e # NIL THEN	(* подстановка равенства по переменной, отличной от x *)
				j := 0; WHILE e.c.id[j] = x DO INC(j) END;
				y := e.c.id[j]; a := e.c.v[j];
				FOR i := 0 TO rows.len - 1 DO
					r := rows.Get(i)(Row);
					IF r # e THEN
						Coef(r.c, y, s);
						IF F.Sign(s) # 0 THEN F.Inv(a, cp); F.Mul(s, cp, cp); F.Neg(cp, cp); r := CombRow(r, one, e, cp) END;
						nr.Add(r)
					END
				END
			ELSE
				FOR i := 0 TO nv - 1 DO pos[i] := 0; neg[i] := 0 END;
				FOR i := 0 TO rows.len - 1 DO
					r := rows.Get(i)(Row);
					FOR j := 0 TO r.c.n - 1 DO IF F.Sign(r.c.v[j]) > 0 THEN INC(pos[r.c.id[j]]) ELSE INC(neg[r.c.id[j]]) END END
				END;
				best := -1; bc := 0;
				FOR i := 0 TO nv - 1 DO
					IF (i # x) & (pos[i] + neg[i] > 0) THEN
						cost := LONG(pos[i]) * neg[i] - pos[i] - neg[i];
						IF (best < 0) OR (cost < bc) THEN best := i; bc := cost END
					END
				END;
				IF best < 0 THEN RETURN FALSE END;
				y := best;
				FOR i := 0 TO rows.len - 1 DO
					r := rows.Get(i)(Row); Coef(r.c, y, s); IF F.Sign(s) = 0 THEN nr.Add(r) END
				END;
				FOR i := 0 TO rows.len - 1 DO
					p := rows.Get(i)(Row); Coef(p.c, y, cp);
					IF F.Sign(cp) > 0 THEN
						FOR j := 0 TO rows.len - 1 DO
							q := rows.Get(j)(Row); Coef(q.c, y, cn);
							IF F.Sign(cn) < 0 THEN
								F.Neg(cn, cn); nr.Add(CombRow(p, cn, q, cp));
								IF nr.len > maxProjRows THEN RETURN FALSE END
							END
						END
					END
				END
			END;
			rows := nr
		END
	END Proj;

	PROCEDURE Pick (ctx: F.Context; OUT x: INTEGER; VAR k: F.Rat): BOOLEAN;
	(* целая переменная с конечными рациональными границами lo..hi и наименьшим числом целых в них, и точка
		ветвления k: обе ветви x <= k, x >= k + 1 сужают границы *)
		VAR v, seen: INTEGER; lo, hi, L, U, w, bw, one, two, t: F.Rat; hl, hh, found: BOOLEAN; used: POINTER TO ARRAY OF BOOLEAN;
			i, j: INTEGER; l: F.Lin;
	BEGIN
		x := -1; found := FALSE; F.Int(1, one); F.Int(2, two); seen := 0;
		NEW(used, ctx.nv + 1);
		FOR i := 0 TO ctx.lits.len - 1 DO l := ctx.lits.Get(i)(F.Lin); FOR j := 0 TO l.n - 1 DO used[l.var[j]] := TRUE END END;
		v := 0;
		WHILE (v < ctx.nv) & (seen < maxBBVars) & (work <= limWork) DO
			IF used[v] & ctx.IsIntVar(v) THEN
				INC(seen);
				IF Proj(ctx, v, lo, hi, hl, hh) & hl & hh THEN
					Ceil(lo, L); Floor(hi, U); F.Neg(L, t); F.Add(U, t, w);	(* U - L *)
					IF F.Sign(w) < 0 THEN x := v; k := U; RETURN TRUE END;	(* целых в lo..hi нет: обе ветви рационально несовместны *)
					IF (F.Sign(w) >= 0) & (F.Cmp(lo, hi) # 0) & (~found OR (F.Cmp(w, bw) < 0)) THEN
						found := TRUE; bw := w; x := v;
						IF F.Sign(w) > 0 THEN F.Add(L, U, t); F.Inv(two, w); F.Mul(t, w, t); Floor(t, k)	(* середина *)
						ELSIF F.Cmp(lo, L) < 0 THEN F.Neg(one, t); F.Add(L, t, k)	(* lo < L: x <= L - 1 | x >= L *)
						ELSE k := U	(* x <= U | x >= U + 1 *)
						END
					END
				END;
				F.ovf := FALSE
			END;
			INC(v)
		END;
		RETURN found
	END Pick;

	PROCEDURE BB (ctx: F.Context; depth: INTEGER): F.Cert;
	(* дерево ветвлений по целым над Search; узлы и глубина ограничены *)
		VAR c, lo, hi: F.Cert; d: Bools; x: INTEGER; k: F.Rat; l: F.Lin;
	BEGIN
		INC(bbNodes);
		calls := 0; NEW(d, 1); d[0] := FALSE;
		c := Search(ctx, d, 0);
		IF (c # NIL) OR (depth >= maxBBDepth) OR (bbNodes >= maxBBNodes) OR (work > limWork) THEN RETURN c END;
		IF ~Pick(ctx, x, k) THEN RETURN NIL END;
		l := ctx.Bound(x, k, TRUE); IF l = NIL THEN RETURN NIL END;
		lo := BB(ctx.Extend(l), depth + 1); IF lo = NIL THEN RETURN NIL END;
		l := ctx.Bound(x, k, FALSE); IF l = NIL THEN RETURN NIL END;
		hi := BB(ctx.Extend(l), depth + 1); IF hi = NIL THEN RETURN NIL END;
		RETURN F.NewIntSplit(x, k, lo, hi)
	END BB;

	PROCEDURE Find* (ctx: F.Context): F.Cert;
	(** сертификат несовместности или NIL; без него — ветвление по целым (branch-and-bound) *)
		VAR d: Bools; c: F.Cert;
	BEGIN
		calls := 0; work := 0; limCalls := maxCalls; limDepth := maxDepth; limWork := maxWork; NEW(d, 1); d[0] := FALSE;
		c := Search(ctx, d, 0);
		IF (c = NIL) & rich & bbOn & (work <= limWork) THEN bbNodes := 0; c := BB(ctx, 0) END;
		RETURN c
	END Find;

	PROCEDURE FindLimited* (ctx: F.Context; maxC, maxD: INTEGER): F.Cert;
	(** как Find, с другими пределами числа вызовов и глубины дерева случаев (леммы ядра CP, 14.4) *)
		VAR d: Bools;
	BEGIN
		calls := 0; work := 0; limCalls := maxC; limDepth := maxD; limWork := 20 * maxWork; NEW(d, 1); d[0] := FALSE;
		RETURN Search(ctx, d, 0)
	END FindLimited;

	PROCEDURE Certify* (script: ObvStr.Str): BOOLEAN;
	(** найти сертификат для запроса и проверить его независимо (новый контекст ObvFarkas того же уровня) *)
		VAR c: F.Cert; lv: INTEGER;
	BEGIN
		lv := 0;
		LOOP	(* сначала без лишних экземпляров аксиом: меньше дизъюнкций — быстрее поиск *)
			rich := lv >= 1; c := Find(F.LoadLevel(script, lv)); rich := TRUE;
			IF (c # NIL) & F.Check(F.LoadLevel(script, lv), c) THEN RETURN TRUE END;
			INC(lv); IF lv > 3 THEN RETURN FALSE END
		END
	END Certify;

BEGIN
	rich := TRUE; bbOn := TRUE
END ObvFarkasFind.
