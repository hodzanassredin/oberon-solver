MODULE ObvModInv;
(**
	Выводимые инварианты модуля (TASK.md, задача 24; docs/findings/sweep_2026-12-26.md, раздел 6) — по одному тексту
	модуля, без решателя; общий для ObvVc (допущение) и ObvStubGen ((*@ exported invariant *) в .def).

	Для глобала x без экспорта для записи (x*: его пишут и другие модули) и без SYSTEM.ADR свойство P из решётки
		указатель или процедурная переменная: x # NIL;
		целое (INTEGER, LONGINT, SHORTINT, BYTE): lo <= x <= hi, границы — константы,
	если
	1) каждая запись x в теле модуля и во всех процедурах (вложенных тоже) сама даёт значение с P:
		NEW(x) / NEW(x, n); x := y, y — глобал с тем же выводимым x # NIL (не в начальном отрезке тела, см. 2);
		x := P0, P0 — процедура (у процедурной переменной); x := c, c — целая константа (границы — min/max всех c);
		и x не передаётся на место VAR/OUT-параметра (в том числе INC/DEC/INCL/EXCL, SYSTEM.GET), не переменная FOR;
	2) P верно с того момента, когда может выполниться любая процедура модуля: начальный отрезок тела — операторы
		верхнего уровня до первого вызова (кроме NEW и чистых встроенных) — ставит x (NEW(x) / x := ...), либо
		значение по умолчанию удовлетворяет P (BlackBox обнуляет переменные модуля: 0 входит в [lo, hi]; NIL — нет).
	Тогда P верно в любой точке любой процедуры модуля, кроме тела модуля до конца начального отрезка: записи атомарны и
	сохраняют P, до конца начального отрезка ни одна процедура модуля (и никакой чужой код — импорты инициализированы
	раньше и модуль не видят, обратный вызов требует вызова) не выполняется. Отсюда и обратные вызовы: P верно в
	каждой точке, где может выполниться чужой код, — обязательств в точках вызова не нужно.
*)

	IMPORT ObvStr, A := ObvAst;

	CONST
		none* = 0; ptr* = 1; int* = 2; proc* = 3;

	TYPE
		Str = ObvStr.Str;

		Oracle* = POINTER TO ABSTRACT RECORD END;	(** семантика, которой нет в тексте: типы глобалов, режимы параметров *)

		Body* = POINTER TO RECORD
			stmts*: A.List;	(** операторы процедуры *)
			shadow*: A.Names	(** имена, которые в этой процедуре означают не глобал (параметры, локальные; NIL — нет) *)
		END;

		Inv* = POINTER TO RECORD
			name-: Str; kind-: INTEGER;
			lo-, hi-: LONGINT	(** kind = int *)
		END;

		Cand = POINTER TO RECORD
			name: Str; kind: INTEGER;
			ok, init, any: BOOLEAN;	(* any: была запись-константа (lo, hi заданы) *)
			lo, hi: LONGINT;
			deps: A.Names	(* x := y: y должен сохранить x # NIL *)
		END;

		Walk = RECORD
			o: Oracle;
			cands: A.List;	(* of Cand *)
			shadow: A.Names;
			prefix: BOOLEAN	(* оператор начального отрезка тела *)
		END;

	(** тип глобала: none, ptr, int, proc *)
	PROCEDURE (o: Oracle) Kind* (name: Str): INTEGER, NEW, ABSTRACT;
	(** аргумент i вызова callee может быть записан (VAR/OUT-параметр) или режим неизвестен *)
	PROCEDURE (o: Oracle) ByRef* (callee: A.Expr; i: INTEGER): BOOLEAN, NEW, ABSTRACT;
	(** e — процедура (значение не NIL) *)
	PROCEDURE (o: Oracle) ProcConst* (e: A.Expr): BOOLEAN, NEW, ABSTRACT;
	(** e — целая константа *)
	PROCEDURE (o: Oracle) ConstInt* (e: A.Expr; OUT val: LONGINT): BOOLEAN, NEW, ABSTRACT;

	PROCEDURE Shadowed (VAR w: Walk; IN name: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (w.shadow # NIL) & (w.shadow.Index(name) >= 0)
	END Shadowed;

	PROCEDURE Find (VAR w: Walk; e: A.Expr): Cand;
	(* e — имя глобала-кандидата (не затенённое) *)
		VAR i: INTEGER; c: Cand;
	BEGIN
		WHILE (e # NIL) & (e IS A.TypeGuard) DO e := e(A.TypeGuard).base END;
		IF (e = NIL) OR ~(e IS A.Ident) OR Shadowed(w, e(A.Ident).name^) THEN RETURN NIL END;
		FOR i := 0 TO w.cands.len - 1 DO
			c := w.cands.Get(i)(Cand); IF c.name^ = e(A.Ident).name^ THEN RETURN c END
		END;
		RETURN NIL
	END Find;

	PROCEDURE CalleeName (callee: A.Expr): Str;
	(* NEW, INC, ... и SYSTEM.X (Field или имя с точкой); иначе NIL *)
		VAR b: ObvStr.Builder;
	BEGIN
		IF callee IS A.Ident THEN RETURN callee(A.Ident).name
		ELSIF (callee IS A.Field) & (callee(A.Field).base IS A.Ident) & (callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
			b := ObvStr.NewBuilder(); b.Add("SYSTEM."); b.AddStr(callee(A.Field).name); RETURN b.Done()
		END;
		RETURN NIL
	END CalleeName;

	PROCEDURE Is (n: Str; IN s: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (n # NIL) & (n^ = s)
	END Is;

	PROCEDURE PureBuiltin (n: Str): BOOLEAN;
	(* встроенные, которые не зовут код модуля и чужой код (для начального отрезка тела) *)
	BEGIN
		RETURN Is(n, "NEW") OR Is(n, "LEN") OR Is(n, "ABS") OR Is(n, "ODD") OR Is(n, "ORD") OR Is(n, "CHR") OR Is(n, "MIN")
			OR Is(n, "MAX") OR Is(n, "SIZE") OR Is(n, "ASH") OR Is(n, "ENTIER") OR Is(n, "SHORT") OR Is(n, "LONG")
			OR Is(n, "CAP") OR Is(n, "INC") OR Is(n, "DEC") OR Is(n, "INCL") OR Is(n, "EXCL") OR Is(n, "BITS")
	END PureBuiltin;

	PROCEDURE WritesArg (n: Str; i: INTEGER): INTEGER;
	(* встроенная: 1 — аргумент i пишется, 0 — только читается, -1 — не встроенная (спросить Oracle) *)
	BEGIN
		IF Is(n, "INC") OR Is(n, "DEC") OR Is(n, "INCL") OR Is(n, "EXCL") OR Is(n, "NEW") THEN
			IF i = 0 THEN RETURN 1 ELSE RETURN 0 END
		ELSIF Is(n, "SYSTEM.GET") OR Is(n, "SYSTEM.GETREG") THEN IF i = 1 THEN RETURN 1 ELSE RETURN 0 END
		ELSIF Is(n, "COPY") THEN IF i = 1 THEN RETURN 1 ELSE RETURN 0 END
		ELSIF PureBuiltin(n) OR Is(n, "ASSERT") OR Is(n, "HALT") OR Is(n, "SYSTEM.VAL") OR Is(n, "SYSTEM.LSH")
			OR Is(n, "SYSTEM.ROT") OR Is(n, "SYSTEM.TYP") OR Is(n, "SYSTEM.PUT") OR Is(n, "SYSTEM.PUTREG") THEN RETURN 0
		END;
		RETURN -1
	END WritesArg;

	PROCEDURE^ Expr (VAR w: Walk; e: A.Expr; VAR calls: BOOLEAN);

	PROCEDURE RootCand (VAR w: Walk; e: A.Expr): Cand;
	(* корень обозначения e до первого ^ (SYSTEM.ADR(x), ADR(x.f)) *)
	BEGIN
		LOOP
			IF e = NIL THEN RETURN NIL
			ELSIF e IS A.Field THEN e := e(A.Field).base
			ELSIF e IS A.Index THEN e := e(A.Index).base
			ELSIF e IS A.TypeGuard THEN e := e(A.TypeGuard).base
			ELSE EXIT
			END
		END;
		RETURN Find(w, e)
	END RootCand;

	PROCEDURE Call (VAR w: Walk; callee: A.Expr; args: A.List; VAR calls: BOOLEAN);
		VAR n: Str; i, k: INTEGER; c: Cand; a: A.Expr;
	BEGIN
		n := CalleeName(callee);
		IF (callee IS A.Ident) & Shadowed(w, callee(A.Ident).name^) THEN n := NIL END;
		IF ~PureBuiltin(n) THEN calls := TRUE END;
		IF ~(callee IS A.Ident) THEN Expr(w, callee, calls) END;
		FOR i := 0 TO args.len - 1 DO
			a := args.Get(i)(A.Expr);
			IF Is(n, "ADR") OR Is(n, "SYSTEM.ADR") OR Is(n, "SYSTEM.VAL") THEN	(* адрес; обозначение SYSTEM.VAL(T, x) — VAR-аргумент, цель *)
				c := RootCand(w, a); IF c # NIL THEN c.ok := FALSE END END;
			c := Find(w, a);
			IF c # NIL THEN
				IF Is(n, "NEW") & (i = 0) THEN
					IF c.kind # ptr THEN c.ok := FALSE END
				ELSE
					k := WritesArg(n, i);
					IF (k = 1) OR (k = -1) & w.o.ByRef(callee, i) THEN c.ok := FALSE END
				END
			END;
			Expr(w, a, calls)
		END
	END Call;

	PROCEDURE Expr (VAR w: Walk; e: A.Expr; VAR calls: BOOLEAN);
		VAR i: INTEGER; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.Field DO Expr(w, e.base, calls)
		| e: A.Deref DO Expr(w, e.base, calls)
		| e: A.TypeGuard DO Expr(w, e.base, calls)
		| e: A.Index DO Expr(w, e.base, calls); Expr(w, e.index, calls)
		| e: A.CallExpr DO Call(w, e.callee, e.args, calls)
		| e: A.BinOp DO Expr(w, e.left, calls); Expr(w, e.right, calls)
		| e: A.UnOp DO Expr(w, e.operand, calls)
		| e: A.OldExpr DO Expr(w, e.inner, calls)
		| e: A.QuantExpr DO Expr(w, e.domain, calls); Expr(w, e.body, calls)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); Expr(w, se.first, calls); Expr(w, se.last, calls)
			END
		ELSE
		END
	END Expr;

	PROCEDURE Write (VAR w: Walk; c: Cand; rhs: A.Expr);
	(* запись x := rhs *)
		VAR y: Cand; val: LONGINT;
	BEGIN
		y := Find(w, rhs);
		IF y = c THEN RETURN END;	(* x := x *)
		CASE c.kind OF
		| ptr, proc:
			IF (c.kind = proc) & w.o.ProcConst(rhs) THEN
			ELSIF (y # NIL) & (y.kind = c.kind) & (~w.prefix OR y.init) THEN c.deps.Add(y.name)	(* в начальном отрезке — только после записи y *)
			ELSE c.ok := FALSE
			END
		| int:
			IF w.o.ConstInt(rhs, val) THEN
				IF ~c.any THEN c.lo := val; c.hi := val; c.any := TRUE
				ELSE c.lo := MIN(c.lo, val); c.hi := MAX(c.hi, val)
				END
			ELSE c.ok := FALSE
			END
		ELSE c.ok := FALSE
		END
	END Write;

	PROCEDURE^ Stmts (VAR w: Walk; l: A.List; VAR calls: BOOLEAN);

	PROCEDURE Stmt (VAR w: Walk; s: A.Stmt; VAR calls: BOOLEAN);
		VAR j: INTEGER; br: A.IfBranch; c: Cand; t: A.Expr; cb: A.CaseBranch; wb: A.WithBranch; lab: A.CaseLabel;
	BEGIN
		WITH s: A.Assign DO
			t := s.target;
			WHILE t IS A.TypeGuard DO t := t(A.TypeGuard).base END;
			c := Find(w, t);
			IF c # NIL THEN Write(w, c, s.value) ELSE Expr(w, s.target, calls) END;
			Expr(w, s.value, calls)
		| s: A.CallStmt DO Call(w, s.callee, s.args, calls)
		| s: A.Assert DO Expr(w, s.cond, calls)
		| s: A.If DO
			FOR j := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(j)(A.IfBranch); Expr(w, br.cond, calls); Stmts(w, br.body, calls)
			END;
			Stmts(w, s.elseBody, calls)
		| s: A.While DO Expr(w, s.cond, calls); Stmts(w, s.body, calls)
		| s: A.Repeat DO Stmts(w, s.body, calls); Expr(w, s.cond, calls)
		| s: A.Case DO
			Expr(w, s.expr, calls);
			FOR j := 0 TO s.branches.len - 1 DO
				cb := s.branches.Get(j)(A.CaseBranch); Stmts(w, cb.body, calls)
			END;
			Stmts(w, s.elseBody, calls)
		| s: A.For DO
			c := Find(w, s.var); IF c # NIL THEN c.ok := FALSE END;
			Expr(w, s.start, calls); Expr(w, s.end, calls); Expr(w, s.step, calls); Stmts(w, s.body, calls)
		| s: A.Return DO Expr(w, s.value, calls)
		| s: A.Loop DO Stmts(w, s.body, calls)
		| s: A.With DO
			FOR j := 0 TO s.branches.len - 1 DO wb := s.branches.Get(j)(A.WithBranch); Stmts(w, wb.body, calls) END;
			Stmts(w, s.elseBody, calls)
		ELSE
		END
	END Stmt;

	PROCEDURE Stmts (VAR w: Walk; l: A.List; VAR calls: BOOLEAN);
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO Stmt(w, l.Get(i)(A.Stmt), calls) END
	END Stmts;

	PROCEDURE Infer* (cands: A.Names; body: A.List; bodies: A.List; o: Oracle): A.List;
	(** cands — глобалы без x* и без SYSTEM.ADR (их отсеивает вызывающий; ADR в тексте отсеивается и здесь);
		body — тело модуля (NIL — нет); bodies — of Body: все процедуры модуля, вложенные тоже. Итог — of Inv *)
		VAR w: Walk; i, j: INTEGER; c, d: Cand; calls, changed: BOOLEAN; s: A.Stmt; t: A.Expr; out: A.List; inv: Inv;
			b: Body;
	BEGIN
		w.o := o; w.cands := A.NewList(); w.shadow := NIL; w.prefix := FALSE; out := A.NewList();
		FOR i := 0 TO cands.len - 1 DO
			NEW(c); c.name := cands.Get(i); c.kind := o.Kind(c.name); c.ok := c.kind # none; c.init := FALSE; c.any := FALSE;
			c.deps := A.NewNames();
			IF c.ok THEN w.cands.Add(c) END
		END;
		IF w.cands.len = 0 THEN RETURN out END;
		(* тело модуля: начальный отрезок без вызовов, затем остальное *)
		IF body # NIL THEN
			i := 0; calls := FALSE;
			WHILE (i < body.len) & ~calls DO
				s := body.Get(i)(A.Stmt); w.prefix := TRUE;
				Stmt(w, s, calls);
				IF ~calls THEN
					c := NIL;
					IF s IS A.Assign THEN
						t := s(A.Assign).target; WHILE t IS A.TypeGuard DO t := t(A.TypeGuard).base END; c := Find(w, t)
					ELSIF (s IS A.CallStmt) & Is(CalleeName(s(A.CallStmt).callee), "NEW") & (s(A.CallStmt).args.len >= 1) THEN
						c := Find(w, s(A.CallStmt).args.Get(0)(A.Expr))
					END;
					IF c # NIL THEN c.init := TRUE END
				END;
				INC(i)
			END;
			w.prefix := FALSE;	(* оператор, в котором встретился первый вызов, уже разобран как начальный: строже *)
			WHILE i < body.len DO Stmt(w, body.Get(i)(A.Stmt), calls); INC(i) END
		END;
		FOR i := 0 TO bodies.len - 1 DO
			b := bodies.Get(i)(Body); w.shadow := b.shadow; Stmts(w, b.stmts, calls)
		END;
		w.shadow := NIL;
		FOR i := 0 TO w.cands.len - 1 DO
			c := w.cands.Get(i)(Cand);
			IF (c.kind = ptr) OR (c.kind = proc) THEN c.ok := c.ok & c.init	(* NIL по умолчанию *)
			ELSIF c.kind = int THEN
				IF ~c.init THEN
					IF ~c.any THEN c.lo := 0; c.hi := 0; c.any := TRUE ELSE c.lo := MIN(c.lo, 0); c.hi := MAX(c.hi, 0) END
				END;
				c.ok := c.ok & c.any
			END
		END;
		REPEAT	(* x := y: x # NIL, только если y # NIL выведен *)
			changed := FALSE;
			FOR i := 0 TO w.cands.len - 1 DO
				c := w.cands.Get(i)(Cand);
				IF c.ok THEN
					FOR j := 0 TO c.deps.len - 1 DO
						d := Find(w, A.NewIdent(c.deps.Get(j), 0, 0));
						IF (d = NIL) OR ~d.ok THEN c.ok := FALSE; changed := TRUE END
					END
				END
			END
		UNTIL ~changed;
		FOR i := 0 TO w.cands.len - 1 DO
			c := w.cands.Get(i)(Cand);
			IF c.ok THEN NEW(inv); inv.name := c.name; inv.kind := c.kind; inv.lo := c.lo; inv.hi := c.hi; out.Add(inv) END
		END;
		RETURN out
	END Infer;

	PROCEDURE Text* (inv: Inv): Str;
	(** текст инварианта над именем глобала: "x # NIL", "(x >= lo) & (x <= hi)" *)
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		IF inv.kind = int THEN
			b.Add("("); b.AddStr(inv.name); b.Add(" >= "); b.Int(inv.lo); b.Add(") & (");
			b.AddStr(inv.name); b.Add(" <= "); b.Int(inv.hi); b.Add(")")
		ELSE b.AddStr(inv.name); b.Add(" # NIL")
		END;
		RETURN b.Done()
	END Text;

END ObvModInv.
