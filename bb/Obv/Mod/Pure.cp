MODULE ObvPure;
(** Режим --pure (pure.py) без верификатора: контракты из кода по
	соглашениям (ведущие ASSERT — requires, замыкающие — ensures, снимки —
	old, процедуры <T>Inv — инварианты типов, кандидаты decreases из условия
	цикла) превращаются в аннотации, затем обычный семантический анализ.
	Кандидат, на котором анализ падает (ошибка в строке цикла), отбрасывается,
	как в verify_pure. *)

	IMPORT ObvStr, ObvMap, ObvErrors, A := ObvAst, T := ObvTypes, C := ObvSemCore, ObvStubs, ObvSema, ObvSemDump,
		ObvO7Parse, ObvPrinter, ObvRolesCP, ObvRoles;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;
		Builder = ObvStr.Builder;

		Ctx = RECORD
			sigs: Map;	(** имя процедуры -> Flags *)
			info: ObvSemDump.PureInfo
		END;
		Flags = POINTER TO RECORD byVar: POINTER TO ARRAY OF BOOLEAN END;

		Subst = RECORD
			resultLocal: Str;
			snapshots: Map;	(** имя -> A.Expr *)
			consts: Map;
			ok: BOOLEAN;
			reason: Str
		END;

	VAR
		cpDialect*: BOOLEAN;	(** --dialect cp (M8): роли ведущих/замыкающих ASSERT — по кодам трапов (ObvRolesCP) *)
		cpErr: ObvErrors.Error;

	(* --- обходы -------------------------------------------------------- *)

	PROCEDURE ObvScopesAll (body: A.List): A.List;
		VAR out: A.List;

		PROCEDURE Rec (l: A.List);
			VAR i, j: INTEGER; s: A.Stmt;
		BEGIN
			FOR i := 0 TO l.len - 1 DO
				s := l.Get(i)(A.Stmt); out.Add(s);
				WITH s: A.If DO
					FOR j := 0 TO s.branches.len - 1 DO Rec(s.branches.Get(j)(A.IfBranch).body) END;
					Rec(s.elseBody)
				| s: A.Case DO
					FOR j := 0 TO s.branches.len - 1 DO Rec(s.branches.Get(j)(A.CaseBranch).body) END;
					Rec(s.elseBody)
				| s: A.While DO Rec(s.body)
				| s: A.Repeat DO Rec(s.body)
				| s: A.For DO Rec(s.body)
				ELSE
				END
			END
		END Rec;

	BEGIN
		out := A.NewList(); Rec(body);
		RETURN out
	END ObvScopesAll;

	PROCEDURE ObvScopesCopy (m: Map): Map;
		VAR r: Map;
	BEGIN
		r := C.NewSet(); C.InclKeys(r, m);
		RETURN r
	END ObvScopesCopy;

	PROCEDURE Strings_IntToString (i: INTEGER; OUT s: ARRAY OF CHAR);
		VAR b: Builder; t: Str;
	BEGIN
		b := ObvStr.NewBuilder(); b.Int(i); t := b.Done(); s := t^$
	END Strings_IntToString;


	PROCEDURE Walk (e: A.Expr; idents: Map; VAR hasCall: BOOLEAN);
	(* _walk по выражению: все Ident (и имена вызываемых), есть ли CallExpr *)
		VAR i: INTEGER; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.Ident DO IF idents # NIL THEN C.Incl(idents, e.name) END
		| e: A.Field DO Walk(e.base, idents, hasCall)
		| e: A.Deref DO Walk(e.base, idents, hasCall)
		| e: A.TypeGuard DO Walk(e.base, idents, hasCall)
		| e: A.Index DO Walk(e.base, idents, hasCall); Walk(e.index, idents, hasCall)
		| e: A.CallExpr DO
			hasCall := TRUE; Walk(e.callee, idents, hasCall);
			FOR i := 0 TO e.args.len - 1 DO Walk(e.args.Get(i)(A.Expr), idents, hasCall) END
		| e: A.BinOp DO Walk(e.left, idents, hasCall); Walk(e.right, idents, hasCall)
		| e: A.UnOp DO Walk(e.operand, idents, hasCall)
		| e: A.OldExpr DO Walk(e.inner, idents, hasCall)
		| e: A.QuantExpr DO Walk(e.domain, idents, hasCall); Walk(e.body, idents, hasCall)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); Walk(se.first, idents, hasCall); Walk(se.last, idents, hasCall)
			END
		ELSE
		END
	END Walk;

	PROCEDURE FreeIdents* (e: A.Expr): Map;
		VAR s: Map; h: BOOLEAN;
	BEGIN
		s := C.NewSet(); h := FALSE; Walk(e, s, h);
		RETURN s
	END FreeIdents;

	PROCEDURE HasCall (e: A.Expr): BOOLEAN;
		VAR h: BOOLEAN;
	BEGIN
		h := FALSE; Walk(e, NIL, h);
		RETURN h
	END HasCall;

	PROCEDURE Meets* (a, b: Map): BOOLEAN;
	(* a & b не пусто *)
		VAR i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		FOR i := 0 TO a.Slots() - 1 DO IF a.At(i, k, v, x) & b.Has(k^) THEN RETURN TRUE END END;
		RETURN FALSE
	END Meets;

	PROCEDURE Root (e: A.Expr): Str;
		VAR id: A.Ident;
	BEGIN
		id := ObvSema.RootIdent(e);
		IF id # NIL THEN RETURN id.name END;
		RETURN NIL
	END Root;

	PROCEDURE CallsIn (e: A.Expr; out: A.List);
	(* все CallExpr в e (порядок не важен) *)
		VAR i: INTEGER; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.Field DO CallsIn(e.base, out)
		| e: A.Deref DO CallsIn(e.base, out)
		| e: A.TypeGuard DO CallsIn(e.base, out)
		| e: A.Index DO CallsIn(e.base, out); CallsIn(e.index, out)
		| e: A.CallExpr DO
			out.Add(e); CallsIn(e.callee, out);
			FOR i := 0 TO e.args.len - 1 DO CallsIn(e.args.Get(i)(A.Expr), out) END
		| e: A.BinOp DO CallsIn(e.left, out); CallsIn(e.right, out)
		| e: A.UnOp DO CallsIn(e.operand, out)
		| e: A.OldExpr DO CallsIn(e.inner, out)
		| e: A.QuantExpr DO CallsIn(e.domain, out); CallsIn(e.body, out)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); CallsIn(se.first, out); CallsIn(se.last, out)
			END
		ELSE
		END
	END CallsIn;

	PROCEDURE CallWrites (VAR c: Ctx; callee: A.Expr; args: A.List; out: Map);
		VAR fl: Flags; x: ANYPTR; k: INTEGER; n, r: Str;
	BEGIN
		fl := NIL;
		IF callee IS A.Ident THEN
			n := callee(A.Ident).name;
			IF (n^ = "LEN") OR (n^ = "ABS") OR (n^ = "ODD") OR (n^ = "ORD") OR (n^ = "CHR") THEN RETURN END;
			x := c.sigs.Get(n^); IF x # NIL THEN fl := x(Flags) END
		END;
		FOR k := 0 TO args.len - 1 DO
			IF (fl # NIL) & (k < LEN(fl.byVar^) - 1) & ~fl.byVar[k] THEN (* value parameter *)
			ELSE r := Root(args.Get(k)(A.Expr)); IF (r # NIL) & (r^ # "") THEN C.Incl(out, r) END
			END
		END
	END CallWrites;

	PROCEDURE ExprCallWrites (VAR c: Ctx; e: A.Expr; out: Map);
		VAR calls: A.List; i: INTEGER; ce: A.CallExpr;
	BEGIN
		calls := A.NewList(); CallsIn(e, calls);
		FOR i := 0 TO calls.len - 1 DO ce := calls.Get(i)(A.CallExpr); CallWrites(c, ce.callee, ce.args, out) END
	END ExprCallWrites;

	PROCEDURE InList (l: A.List; x: ANYPTR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN FALSE END;
		FOR i := 0 TO l.len - 1 DO IF l.Get(i) = x THEN RETURN TRUE END END;
		RETURN FALSE
	END InList;

	PROCEDURE WrittenRoots (VAR c: Ctx; body: A.List; skip: A.List): Map;
		VAR out: Map; sts: A.List; i, j: INTEGER; s: A.Stmt; r: Str;
	BEGIN
		out := C.NewSet(); sts := ObvScopesAll(body);
		FOR i := 0 TO sts.len - 1 DO
			s := sts.Get(i)(A.Stmt);
			IF ~InList(skip, s) THEN
				WITH s: A.Assign DO
					r := Root(s.target); IF (r # NIL) & (r^ # "") THEN C.Incl(out, r) END;
					ExprCallWrites(c, s.target, out); ExprCallWrites(c, s.value, out)
				| s: A.For DO C.Incl(out, s.var.name)
				| s: A.CallStmt DO
					CallWrites(c, s.callee, s.args, out);
					ExprCallWrites(c, s.callee, out);
					FOR j := 0 TO s.args.len - 1 DO ExprCallWrites(c, s.args.Get(j)(A.Expr), out) END
				| s: A.Assert DO ExprCallWrites(c, s.cond, out); ExprCallWrites(c, s.trap, out)
				| s: A.Return DO ExprCallWrites(c, s.value, out)
				ELSE
				END
			END
		END;
		FOR i := 0 TO sts.len - 1 DO
			s := sts.Get(i)(A.Stmt);
			WITH s: A.If DO FOR j := 0 TO s.branches.len - 1 DO ExprCallWrites(c, s.branches.Get(j)(A.IfBranch).cond, out) END
			| s: A.While DO ExprCallWrites(c, s.cond, out)
			| s: A.Repeat DO ExprCallWrites(c, s.cond, out)
			ELSE
			END
		END;
		RETURN out
	END WrittenRoots;

	PROCEDURE IsSnapshotValue (e: A.Expr): BOOLEAN;
		VAR ce: A.CallExpr;
	BEGIN
		IF e IS A.CallExpr THEN
			ce := e(A.CallExpr);
			RETURN (ce.callee IS A.Ident) & (ce.callee(A.Ident).name^ = "LEN") & (ce.args.len = 1)
				& (Root(ce.args.Get(0)(A.Expr)) # NIL) & ~HasCall(ce.args.Get(0)(A.Expr))
		END;
		RETURN (Root(e) # NIL) & ~HasCall(e)
	END IsSnapshotValue;

	PROCEDURE Src (e: A.Expr; b: Builder);
		VAR err: ObvErrors.Error;
	BEGIN
		ObvPrinter.ExprToSource(e, b, err)
	END Src;

	PROCEDURE SrcStr (e: A.Expr): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); Src(e, b);
		RETURN b.Done()
	END SrcStr;

	(* --- _replace ------------------------------------------------------ *)

	PROCEDURE ^ Copy (e: A.Expr; VAR s: Subst; mode: INTEGER): A.Expr;

	PROCEDURE SnapFn (e: A.Expr; VAR s: Subst): A.Expr;
		VAR x: ANYPTR;
	BEGIN
		IF e IS A.Ident THEN x := s.snapshots.Get(e(A.Ident).name^); IF x # NIL THEN RETURN x(A.Expr) END END;
		RETURN NIL
	END SnapFn;

	PROCEDURE SubstFn (e: A.Expr; VAR s: Subst): A.Expr;
		VAR root: Str; inner: Map; i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; bad: BOOLEAN; b: Builder;
			repl: A.Expr;
	BEGIN
		IF ~((e IS A.Ident) OR (e IS A.Field) OR (e IS A.Index) OR (e IS A.Deref) OR (e IS A.TypeGuard)) THEN RETURN NIL END;
		root := Root(e);
		IF root = NIL THEN RETURN NIL END;
		IF (s.resultLocal # NIL) & (root^ = s.resultLocal^) & (e IS A.Ident) THEN RETURN A.NewIdent(C.S("result"), e.line, e.col) END;
		IF s.snapshots.Has(root^) THEN
			inner := FreeIdents(e); bad := FALSE;
			FOR i := 0 TO inner.Slots() - 1 DO
				IF inner.At(i, k, v, x) & (k^ # root^) & ~s.snapshots.Has(k^) & ~s.consts.Has(k^) THEN bad := TRUE END
			END;
			IF bad THEN s.ok := FALSE; s.reason := C.S("index of an old value reads a current value"); RETURN NIL END;
			repl := Copy(e, s, 1);
			b := ObvStr.NewBuilder(); b.Add("old ("); Src(repl, b); b.Char(")");
			RETURN A.NewIdent(b.Done(), e.line, e.col)
		END;
		RETURN NIL
	END SubstFn;

	PROCEDURE Copy (e: A.Expr; VAR s: Subst; mode: INTEGER): A.Expr;
	(* _replace: mode 0 — subst поста, mode 1 — снимки вместо идентификаторов *)
		VAR r: A.Expr; i: INTEGER; f: A.Field; ix: A.Index; d: A.Deref; tg: A.TypeGuard; ce: A.CallExpr;
			q: A.QuantExpr; o: A.OldExpr; sl: A.SetLit;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		IF mode = 0 THEN r := SubstFn(e, s) ELSE r := SnapFn(e, s) END;
		IF r # NIL THEN RETURN r END;
		WITH e: A.Field DO NEW(f); f^ := e^; f.base := Copy(e.base, s, mode); RETURN f
		| e: A.Index DO NEW(ix); ix^ := e^; ix.base := Copy(e.base, s, mode); ix.index := Copy(e.index, s, mode); RETURN ix
		| e: A.Deref DO NEW(d); d^ := e^; d.base := Copy(e.base, s, mode); RETURN d
		| e: A.TypeGuard DO NEW(tg); tg^ := e^; tg.base := Copy(e.base, s, mode); RETURN tg
		| e: A.CallExpr DO
			NEW(ce); ce^ := e^; ce.callee := Copy(e.callee, s, mode); ce.args := A.NewList();
			FOR i := 0 TO e.args.len - 1 DO ce.args.Add(Copy(e.args.Get(i)(A.Expr), s, mode)) END;
			RETURN ce
		| e: A.BinOp DO RETURN A.NewBinOp(e.op, Copy(e.left, s, mode), Copy(e.right, s, mode), e.line, e.col)
		| e: A.UnOp DO RETURN A.NewUnOp(e.op, Copy(e.operand, s, mode), e.line, e.col)
		| e: A.QuantExpr DO NEW(q); q^ := e^; q.domain := Copy(e.domain, s, mode); q.body := Copy(e.body, s, mode); RETURN q
		| e: A.OldExpr DO NEW(o); o^ := e^; o.inner := Copy(e.inner, s, mode); RETURN o
		ELSE RETURN e
		END
	END Copy;

	(* --- кандидаты ранжирующих функций --------------------------------- *)

	PROCEDURE Conjuncts (e: A.Expr; IN op: ARRAY OF CHAR; out: A.List);
	BEGIN
		IF (e IS A.BinOp) & (e(A.BinOp).op^ = op) THEN
			Conjuncts(e(A.BinOp).left, op, out); Conjuncts(e(A.BinOp).right, op, out)
		ELSE out.Add(e)
		END
	END Conjuncts;

	PROCEDURE Negate (IN op: ARRAY OF CHAR; OUT r: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		IF op = "<" THEN r := ">=" ELSIF op = "<=" THEN r := ">" ELSIF op = ">" THEN r := "<="
		ELSIF op = ">=" THEN r := "<" ELSIF op = "=" THEN r := "#" ELSIF op = "#" THEN r := "="
		ELSE r := ""; RETURN FALSE
		END;
		RETURN TRUE
	END Negate;

	PROCEDURE RankingCandidates* (cond: A.Expr; until: BOOLEAN; written: Map): A.Names;
		VAR parts, cmps: A.List; i, j: INTEGER; part: A.BinOp; op: ARRAY 4 OF CHAR; c: A.BinOp; out: A.Names;
			l, r: A.Expr; fi: Map; a, b: Str; x: Builder; pass: INTEGER;

		PROCEDURE Add (s: Str);
		BEGIN
			IF out.Index(s^) < 0 THEN out.Add(s) END
		END Add;

		PROCEDURE Lit (e: A.Expr): BOOLEAN;
		BEGIN
			RETURN (e IS A.CharLit) OR (e IS A.StrLit) OR (e IS A.SetLit) OR (e IS A.RealLit)	(* множество, REAL — не мера *)
		END Lit;

		PROCEDURE Diff (p, q: Str; plusOne: BOOLEAN): Str;
		BEGIN
			x := ObvStr.NewBuilder(); x.AddStr(p); x.Add(" - "); x.AddStr(q); IF plusOne THEN x.Add(" + 1") END;
			RETURN x.Done()
		END Diff;

	BEGIN
		parts := A.NewList(); cmps := A.NewList(); out := A.NewNames();
		IF until THEN Conjuncts(cond, "OR", parts) ELSE Conjuncts(cond, "&", parts) END;
		FOR i := 0 TO parts.len - 1 DO
			IF parts.Get(i) IS A.BinOp THEN
				part := parts.Get(i)(A.BinOp);
				IF until THEN
					IF Negate(part.op^, op) THEN cmps.Add(A.NewBinOp(C.S(op), part.left, part.right, part.line, part.col)) END
				ELSIF (part.op^ = "<") OR (part.op^ = "<=") OR (part.op^ = ">") OR (part.op^ = ">=") OR (part.op^ = "#") THEN
					cmps.Add(part)
				END
			END
		END;
		FOR pass := 0 TO 1 DO	(* сначала сравнения без целого литерала (устойчивая сортировка) *)
			FOR i := 0 TO cmps.len - 1 DO
				c := cmps.Get(i)(A.BinOp); l := c.left; r := c.right;
				IF ~Lit(l) & ~Lit(r) & (((l IS A.IntLit) OR (r IS A.IntLit)) = (pass = 1)) THEN
					fi := FreeIdents(l); C.InclKeys(fi, FreeIdents(r));
					IF (written = NIL) OR Meets(fi, written) THEN
						a := SrcStr(l); b := SrcStr(r);
						IF c.op^ = "<" THEN Add(Diff(b, a, FALSE))
						ELSIF c.op^ = "<=" THEN Add(Diff(b, a, TRUE))
						ELSIF c.op^ = ">" THEN Add(Diff(a, b, FALSE))
						ELSIF c.op^ = ">=" THEN Add(Diff(a, b, TRUE))
						ELSIF c.op^ = "#" THEN Add(Diff(b, a, FALSE)); Add(Diff(a, b, FALSE))
						END
					END
				END
			END
		END;
		RETURN out
	END RankingCandidates;

	(* --- преобразование ------------------------------------------------ *)

	PROCEDURE RejectAnnotations* (src: Str; OUT err: ObvErrors.Error);
		VAR i, line, lastNl: INTEGER;
	BEGIN
		err := NIL; i := 0; line := 1; lastNl := -1;
		WHILE (src[i] # 0X) & ~((src[i] = "(") & (src[i + 1] = "*") & (src[i + 2] = "@")) DO
			IF src[i] = 0AX THEN INC(line); lastNl := i END;
			INC(i)
		END;
		IF src[i] # 0X THEN
			err := ObvErrors.NewS(ObvErrors.semantic, "--pure: (*@ ... *) annotations are not allowed; contracts come from code only",
				line, i - lastNl)
		END
	END RejectAnnotations;

	PROCEDURE AllProcs (l: A.List; out: A.List);
		VAR i: INTEGER; pd: A.ProcDecl;
	BEGIN
		FOR i := 0 TO l.len - 1 DO pd := l.Get(i)(A.ProcDecl); out.Add(pd); AllProcs(pd.nested, out) END
	END AllProcs;

	PROCEDURE AssertCallees (m: A.Module; procs: A.List): Map;
		VAR names: Map; i, j, k: INTEGER; sts, calls: A.List; s: ANYPTR; ce: A.CallExpr;

		PROCEDURE Scan (body: A.List);
		BEGIN
			sts := ObvScopesAll(body);
			FOR j := 0 TO sts.len - 1 DO
				s := sts.Get(j);
				IF s IS A.Assert THEN
					calls := A.NewList(); CallsIn(s(A.Assert).cond, calls);
					FOR k := 0 TO calls.len - 1 DO
						ce := calls.Get(k)(A.CallExpr); IF ce.callee IS A.Ident THEN C.Incl(names, ce.callee(A.Ident).name) END
					END
				END
			END
		END Scan;

	BEGIN
		names := C.NewSet();
		FOR i := 0 TO procs.len - 1 DO Scan(procs.Get(i)(A.ProcDecl).body) END;
		Scan(m.body);
		RETURN names
	END AssertCallees;

	PROCEDURE HelperShaped (pd: A.ProcDecl): BOOLEAN;
	(* --dialect cp: форма помощника спецификаций (ObvHelpers.Analyze) по синтаксису: функция, локальные
		INTEGER/BOOLEAN, тело — присваивания, не больше одного WHILE из ASSERT и присваиваний, затем RETURN *)
		VAR i, j, loops: INTEGER; x: ANYPTR; t: A.TypeExpr;

		PROCEDURE Basic (t: A.TypeExpr): BOOLEAN;
		BEGIN
			RETURN (t IS A.NamedType) & ((t(A.NamedType).name^ = "INTEGER") OR (t(A.NamedType).name^ = "BOOLEAN"))
		END Basic;

	BEGIN
		IF (pd.returnType = NIL) OR ~Basic(pd.returnType) OR (pd.nested.len > 0) THEN RETURN FALSE END;
		FOR i := 0 TO pd.vars.len - 1 DO IF ~Basic(pd.vars.Get(i)(A.VarDecl).type) THEN RETURN FALSE END END;
		FOR i := 0 TO pd.params.len - 1 DO
			IF pd.params.Get(i)(A.Param).byVar THEN RETURN FALSE END;
			t := pd.params.Get(i)(A.Param).type;
			IF ~Basic(t) & ~(t IS A.ArrayType) THEN RETURN FALSE END
		END;
		IF (pd.body.len = 0) OR ~(pd.body.Get(pd.body.len - 1) IS A.Return) THEN RETURN FALSE END;
		loops := 0;
		FOR i := 0 TO pd.body.len - 2 DO
			x := pd.body.Get(i);
			IF x IS A.While THEN
				INC(loops);
				FOR j := 0 TO x(A.While).body.len - 1 DO
					IF ~((x(A.While).body.Get(j) IS A.Assign) OR (x(A.While).body.Get(j) IS A.Assert)) THEN RETURN FALSE END
				END
			ELSIF ~(x IS A.Assign) THEN RETURN FALSE
			END
		END;
		RETURN loops <= 1
	END HelperShaped;

	PROCEDURE DropNonHelpers (procs: A.List; helpers: Map);
		VAR i: INTEGER; pd: A.ProcDecl;
	BEGIN
		FOR i := 0 TO procs.len - 1 DO
			pd := procs.Get(i)(A.ProcDecl);
			IF helpers.Has(pd.name^) & ~HelperShaped(pd) THEN IF helpers.Delete(pd.name^) THEN END END
		END
	END DropNonHelpers;

	PROCEDURE IsQualified (n: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (n[i] # 0X) & (n[i] # ".") DO INC(i) END;
		RETURN n[i] = "."
	END IsQualified;

	PROCEDURE IsSystem (n: Str): BOOLEAN;
	BEGIN
		RETURN (n[0] = "S") & (n[1] = "Y") & (n[2] = "S") & (n[3] = "T") & (n[4] = "E") & (n[5] = "M") & (n[6] = ".")
	END IsSystem;

	PROCEDURE Unresolvable (e: A.Expr): BOOLEAN;
	(* --dialect cp: в выражении есть M.x (не SYSTEM), IS, литерал REAL или имя old/result *)
		VAR i: INTEGER; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.Ident DO	(* old, result — имена CP, а в тексте контракта — синтаксис спецификаций *)
			RETURN IsQualified(e.name) & ~IsSystem(e.name) OR (e.name^ = "old") OR (e.name^ = "result")
		| e: A.Field DO RETURN Unresolvable(e.base)
		| e: A.Deref DO RETURN Unresolvable(e.base)
		| e: A.TypeGuard DO RETURN Unresolvable(e.base)
		| e: A.RealLit DO RETURN TRUE	(* текст контракта не печатает литерал REAL *)
		| e: A.Index DO RETURN Unresolvable(e.base) OR Unresolvable(e.index)
		| e: A.CallExpr DO
			IF Unresolvable(e.callee) THEN RETURN TRUE END;
			FOR i := 0 TO e.args.len - 1 DO IF Unresolvable(e.args.Get(i)(A.Expr)) THEN RETURN TRUE END END;
			RETURN FALSE
		| e: A.BinOp DO RETURN (e.op^ = "IS") OR Unresolvable(e.left) OR Unresolvable(e.right)
		| e: A.UnOp DO RETURN Unresolvable(e.operand)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem);
				IF Unresolvable(se.first) OR Unresolvable(se.last) THEN RETURN TRUE END
			END;
			RETURN FALSE
		ELSE RETURN FALSE
		END
	END Unresolvable;

	PROCEDURE CallsNonHelper (e: A.Expr; procNames, helpers: Map): BOOLEAN;
		VAR calls: A.List; i: INTEGER; ce: A.CallExpr; n: Str;
	BEGIN
		calls := A.NewList(); CallsIn(e, calls);
		FOR i := 0 TO calls.len - 1 DO
			ce := calls.Get(i)(A.CallExpr);
			IF (ce.callee IS A.Ident) & procNames.Has(ce.callee(A.Ident).name^) & ~helpers.Has(ce.callee(A.Ident).name^) THEN RETURN TRUE END;
			(* CP: функция импорта M.F(), метод x.F(), вызов результата — не помощник: ASSERT — проверка *)
			IF cpDialect & (ce.callee IS A.Ident) & IsQualified(ce.callee(A.Ident).name) & ~IsSystem(ce.callee(A.Ident).name)
				& ~helpers.Has(ce.callee(A.Ident).name^) THEN RETURN TRUE
			END;
			IF cpDialect & ~(ce.callee IS A.Ident)
				& ~((ce.callee IS A.Field) & (ce.callee(A.Field).base IS A.Ident) & (ce.callee(A.Field).base(A.Ident).name^ = "SYSTEM")) THEN
				RETURN TRUE
			END;
			(* CP: язык спецификаций (ObvSemCore.CheckRec) знает только LEN(x), ORD, CHR, ABS, ODD, помощники и
				SYSTEM.GET/SIZE/VAL; MAX(T), MIN(T), LEN(x, n), SYSTEM.ADR … — ASSERT остаётся проверкой (ADR 0012 п. 43) *)
			IF cpDialect & (ce.callee IS A.Ident) & ~IsQualified(ce.callee(A.Ident).name)
				& ~(procNames.Has(ce.callee(A.Ident).name^) & helpers.Has(ce.callee(A.Ident).name^)) THEN
				n := ce.callee(A.Ident).name;
				IF ~((n^ = "LEN") & (ce.args.len = 1) OR (n^ = "ORD") OR (n^ = "CHR") OR (n^ = "ABS") OR (n^ = "ODD")) THEN RETURN TRUE END
			END;
			IF cpDialect & (ce.callee IS A.Field) & (ce.callee(A.Field).base IS A.Ident) & (ce.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
				n := ce.callee(A.Field).name;
				IF ~((n^ = "GET") OR (n^ = "SIZE") OR (n^ = "VAL")) THEN RETURN TRUE END
			END
		END;
		RETURN FALSE
	END CallsNonHelper;

	PROCEDURE LinkInvariants (m: A.Module; info: ObvSemDump.PureInfo): Map;
		VAR records: A.List; linked: Map; i, j, k: INTEGER; td: A.TypeDecl; pd: A.ProcDecl; prm: A.Param; ok, match: BOOLEAN;
			b: Builder;

		PROCEDURE NameIs (IN n: ARRAY OF CHAR; tn: Str): BOOLEAN;
			VAR x: Builder; y: Builder;
		BEGIN
			x := ObvStr.NewBuilder(); x.AddStr(tn); x.Add("Inv"); y := ObvStr.NewBuilder(); y.AddStr(tn); y.Add("Invariant");
			RETURN (x.Done()^ = n) OR (y.Done()^ = n) OR (records.len = 1) & ((n = "Inv") OR (n = "Invariant"))
		END NameIs;

	BEGIN
		records := A.NewList(); linked := C.NewSet();
		FOR i := 0 TO m.types.len - 1 DO
			td := m.types.Get(i)(A.TypeDecl); IF td.type IS A.RecordType THEN records.Add(td) END
		END;
		FOR i := 0 TO records.len - 1 DO
			td := records.Get(i)(A.TypeDecl); match := FALSE; j := 0;
			WHILE ~match & (j < m.procs.len) DO
				pd := m.procs.Get(j)(A.ProcDecl);
				IF NameIs(pd.name^, td.name) & (pd.returnType = NIL) & (pd.params.len = 1) THEN
					prm := pd.params.Get(0)(A.Param);
					IF prm.byVar & (prm.type IS A.NamedType) & (prm.type(A.NamedType).name^ = td.name^) THEN
						ok := pd.body.len > 0;
						FOR k := 0 TO pd.body.len - 1 DO IF ~(pd.body.Get(k) IS A.Assert) THEN ok := FALSE END END;
						IF ok THEN
							b := ObvStr.NewBuilder(); b.Add("invariant: "); b.AddStr(pd.name);
							td.annotations.Add(A.NewAnnotation(b.Done(), td.line, td.col));
							info.linkTypes.Add(td.name); info.linkProcs.Add(pd.name);
							C.Incl(linked, pd.name); match := TRUE
						END
					END
				END;
				INC(j)
			END
		END;
		RETURN linked
	END LinkInvariants;

	PROCEDURE NewClause (info: ObvSemDump.PureInfo; proc: Str; line: INTEGER; IN role: ARRAY OF CHAR; text, reason: Str);
		VAR c: ObvSemDump.Clause;
	BEGIN
		NEW(c); c.proc := proc; c.line := line; c.role := C.S(role); c.text := text; c.reason := reason;
		info.clauses.Add(c)
	END NewClause;

	PROCEDURE PurifyProc (VAR c: Ctx; pd: A.ProcDecl; globals, consts, invProcs, helpers: Map);
		VAR i, j, start, end: INTEGER; g2, c2, locals, valueParams, snapshots, others, mvp, fi, rem: Map; resultLocal: Str;
			prefix, pre, post, blocks: A.List; s: A.Stmt; ret: A.Expr; a: A.Assert; asg: A.Assign; name, text, src: Str;
			sub: Subst; nc: A.Expr; b: Builder; names: A.Names; k: ObvMap.Key; v: ANYPTR; x: LONGINT;

		PROCEDURE IsInvCall (st: A.Stmt): BOOLEAN;
		BEGIN
			RETURN (st IS A.CallStmt) & (st(A.CallStmt).callee IS A.Ident) & invProcs.Has(st(A.CallStmt).callee(A.Ident).name^)
		END IsInvCall;

	BEGIN
		FOR i := 0 TO pd.nested.len - 1 DO
			g2 := ObvScopesCopy(globals); c2 := ObvScopesCopy(consts);
			FOR j := 0 TO pd.params.len - 1 DO C.Incl(g2, pd.params.Get(j)(A.Param).name) END;
			FOR j := 0 TO pd.vars.len - 1 DO C.Incl(g2, pd.vars.Get(j)(A.VarDecl).name) END;
			FOR j := 0 TO pd.consts.len - 1 DO C.Incl(c2, pd.consts.Get(j)(A.ConstDecl).name) END;
			PurifyProc(c, pd.nested.Get(i)(A.ProcDecl), g2, c2, invProcs, helpers)
		END;
		IF invProcs.Has(pd.name^) OR helpers.Has(pd.name^) OR pd.headingOnly THEN RETURN END;
		locals := C.NewSet(); FOR j := 0 TO pd.vars.len - 1 DO C.Incl(locals, pd.vars.Get(j)(A.VarDecl).name) END;
		valueParams := C.NewSet();
		FOR j := 0 TO pd.params.len - 1 DO IF ~pd.params.Get(j)(A.Param).byVar THEN C.Incl(valueParams, pd.params.Get(j)(A.Param).name) END END;
		resultLocal := NIL;
		IF (pd.returnType # NIL) & (pd.body.len > 0) & (pd.body.Get(pd.body.len - 1) IS A.Return) THEN
			ret := pd.body.Get(pd.body.len - 1)(A.Return).value;
			IF (ret # NIL) & (ret IS A.Ident) & locals.Has(ret(A.Ident).name^) THEN resultLocal := ret(A.Ident).name END
		END;
		snapshots := ObvMap.New(); prefix := A.NewList(); pre := A.NewList();
		i := 0;
		LOOP
			IF i >= pd.body.len THEN EXIT END;
			s := pd.body.Get(i)(A.Stmt);
			IF s IS A.Assert THEN
				IF ~cpDialect OR (ObvRolesCP.Class(s(A.Assert).code) = ObvRolesCP.pre) THEN pre.Add(s) END;
				prefix.Add(s)
			ELSIF IsInvCall(s) THEN prefix.Add(s)
			ELSIF (s IS A.Assign) & (s(A.Assign).target IS A.Ident) THEN
				asg := s(A.Assign); name := asg.target(A.Ident).name;
				IF locals.Has(name^) & ~snapshots.Has(name^) & ((resultLocal = NIL) OR (name^ # resultLocal^))
					& IsSnapshotValue(asg.value) & ~Meets(FreeIdents(asg.value), locals) THEN
					snapshots.Put(name^, asg.value); prefix.Add(s)
				ELSE EXIT
				END
			ELSE EXIT
			END;
			INC(i)
		END;
		others := WrittenRoots(c, pd.body, prefix);
		names := C.Keys(snapshots);
		FOR j := 0 TO names.len - 1 DO IF others.Has(names.Get(j)^) THEN IF snapshots.Delete(names.Get(j)^) THEN END END END;
		blocks := A.NewList();
		FOR j := 0 TO pre.len - 1 DO
			a := pre.Get(j)(A.Assert); text := SrcStr(a.cond);
			IF Meets(FreeIdents(a.cond), locals) THEN
				NewClause(c.info, pd.name, a.line, "check", text, C.S("mentions a local"))
			ELSIF cpDialect & CallsNonHelper(a.cond, c.sigs, helpers) THEN
				NewClause(c.info, pd.name, a.line, "check", text, C.S("calls a procedure that is not a specification helper"))
			ELSIF cpDialect & Unresolvable(a.cond) THEN
				(* имя импорта M.x или проверка типа (IS, охрана) — язык контрактов их не разрешает: ASSERT остаётся
					ведущим (--safety: допущение в корне, проверка при встраивании), вызывающие без встраивания его не проверяют *)
				NewClause(c.info, pd.name, a.line, "check", text, C.S("mentions an imported name, IS or a REAL literal"))
			ELSE
				a.tag := C.S("requires");
				blocks.Add(A.NewAnnotation(C.Cat("requires: ", text^), a.line, a.col));
				NewClause(c.info, pd.name, a.line, "requires", text, NIL)
			END
		END;
		end := pd.body.len;
		IF (pd.returnType # NIL) & (pd.body.len > 0) & (pd.body.Get(pd.body.len - 1) IS A.Return) THEN DEC(end) END;
		start := end;
		WHILE (start > prefix.len) & ((pd.body.Get(start - 1) IS A.Assert) OR IsInvCall(pd.body.Get(start - 1)(A.Stmt))) DO DEC(start) END;
		post := A.NewList();
		FOR j := start TO end - 1 DO
			IF (pd.body.Get(j) IS A.Assert)
				& (~cpDialect OR (ObvRolesCP.Class(pd.body.Get(j)(A.Assert).code) = ObvRolesCP.post)) THEN post.Add(pd.body.Get(j)) END
		END;
		IF cpDialect & (cpErr = NIL) THEN
			(* позиции кодов пред- и постусловий (ADR 0011) *)
			FOR j := 0 TO pd.body.len - 1 DO
				IF (cpErr = NIL) & (pd.body.Get(j) IS A.Assert) THEN
					a := pd.body.Get(j)(A.Assert);
					IF (ObvRolesCP.Class(a.code) = ObvRolesCP.pre) & ~InList(pre, a)
						OR (ObvRolesCP.Class(a.code) = ObvRolesCP.post) & ~InList(post, a) THEN
						ObvRolesCP.Check(a)	(* код пред-/постусловия не на месте: проверка (трап BlackBox) *)
					END
				END
			END
		END;
		mvp := C.NewSet(); others := WrittenRoots(c, pd.body, NIL);
		FOR j := 0 TO valueParams.Slots() - 1 DO
			IF valueParams.At(j, k, v, x) & others.Has(k^) THEN mvp.Put(k^, NIL) END
		END;
		FOR j := 0 TO post.len - 1 DO
			a := post.Get(j)(A.Assert); src := SrcStr(a.cond);
			sub.resultLocal := resultLocal; sub.snapshots := snapshots; sub.consts := consts; sub.ok := TRUE; sub.reason := NIL;
			nc := Copy(a.cond, sub, 0);
			text := SrcStr(nc);
			fi := FreeIdents(nc);
			rem := C.NewSet();
			FOR i := 0 TO fi.Slots() - 1 DO IF fi.At(i, k, v, x) & locals.Has(k^) THEN rem.Put(k^, NIL) END END;
			IF sub.ok & (rem.Count() > 0) THEN
				names := C.SortedKeys(rem); b := ObvStr.NewBuilder(); b.Add("mentions local(s) ");
				FOR i := 0 TO names.len - 1 DO IF i > 0 THEN b.Add(", ") END; b.AddStr(names.Get(i)) END;
				sub.ok := FALSE; sub.reason := b.Done()
			END;
			IF sub.ok & Meets(fi, mvp) THEN sub.ok := FALSE; sub.reason := C.S("mentions a value parameter that the body changes") END;
			IF sub.ok & cpDialect & CallsNonHelper(a.cond, c.sigs, helpers) THEN
				sub.ok := FALSE; sub.reason := C.S("calls a procedure that is not a specification helper")
			ELSIF sub.ok & cpDialect & Unresolvable(a.cond) THEN
				sub.ok := FALSE; sub.reason := C.S("mentions an imported name, IS or a REAL literal")
			END;
			IF ~sub.ok THEN NewClause(c.info, pd.name, a.line, "check", src, sub.reason)
			ELSE
				a.tag := C.S("ensures");
				blocks.Add(A.NewAnnotation(C.Cat("ensures: ", text^), a.line, a.col));
				NewClause(c.info, pd.name, a.line, "ensures", text, NIL)
			END
		END;
		pd.annotations.AddAll(blocks)
	END PurifyProc;

	PROCEDURE CollectLoops (VAR c: Ctx; proc: Str; body: A.List);
		VAR sts: A.List; i: INTEGER; s: ANYPTR; lp: ObvSemDump.Loop;
	BEGIN
		sts := ObvScopesAll(body);
		FOR i := 0 TO sts.len - 1 DO
			s := sts.Get(i);
			IF (s IS A.While) OR (s IS A.Repeat) THEN
				NEW(lp); lp.proc := proc; lp.stmt := s(A.Stmt); lp.chosen := NIL;
				IF s IS A.While THEN lp.candidates := RankingCandidates(s(A.While).cond, FALSE, WrittenRoots(c, s(A.While).body, NIL))
				ELSE lp.candidates := RankingCandidates(s(A.Repeat).cond, TRUE, WrittenRoots(c, s(A.Repeat).body, NIL))
				END;
				c.info.loops.Add(lp)
			END
		END
	END CollectLoops;

	PROCEDURE LoopBody (s: A.Stmt): A.List;
	BEGIN
		IF s IS A.While THEN RETURN s(A.While).body END;
		RETURN s(A.Repeat).body
	END LoopBody;

	PROCEDURE Purify* (m: A.Module; choices: Map; OUT info: ObvSemDump.PureInfo; OUT err: ObvErrors.Error);
	(** purify: choices — индекс цикла (как строка) -> номер кандидата, -1 — без варианта *)
		VAR c: Ctx; inv, helpers, globals, consts: Map; procs: A.List; i, j: INTEGER; pd: A.ProcDecl; fl: Flags;
			lp: ObvSemDump.Loop; choice: LONGINT; key: ARRAY 16 OF CHAR; la, fa: A.LoopAnnotation; e: A.Expr;
			k: ObvMap.Key; v: ANYPTR; x: LONGINT; tl: A.BoolLit;
	BEGIN
		err := NIL; cpErr := NIL;
		info := ObvSemDump.NewPureInfo(); c.info := info; c.sigs := ObvMap.New();
		IF cpDialect THEN ObvRolesCP.Classify(m, err); IF err # NIL THEN RETURN END END;
		inv := LinkInvariants(m, info);
		procs := A.NewList(); AllProcs(m.procs, procs);
		helpers := AssertCallees(m, procs);
		FOR i := 0 TO inv.Slots() - 1 DO IF inv.At(i, k, v, x) & helpers.Delete(k^) THEN END END;
		IF cpDialect THEN DropNonHelpers(procs, helpers) END;
		info.helpers := helpers;
		globals := C.NewSet(); FOR i := 0 TO m.vars.len - 1 DO C.Incl(globals, m.vars.Get(i)(A.VarDecl).name) END;
		consts := C.NewSet(); FOR i := 0 TO m.consts.len - 1 DO C.Incl(consts, m.consts.Get(i)(A.ConstDecl).name) END;
		FOR i := 0 TO procs.len - 1 DO
			pd := procs.Get(i)(A.ProcDecl);
			NEW(fl); NEW(fl.byVar, pd.params.len + 1); fl.byVar[pd.params.len] := FALSE;
			FOR j := 0 TO pd.params.len - 1 DO fl.byVar[j] := pd.params.Get(j)(A.Param).byVar END;
			c.sigs.Put(pd.name^, fl)
		END;
		FOR i := 0 TO m.procs.len - 1 DO PurifyProc(c, m.procs.Get(i)(A.ProcDecl), globals, consts, inv, helpers) END;
		IF cpErr # NIL THEN err := cpErr; RETURN END;
		FOR i := 0 TO procs.len - 1 DO pd := procs.Get(i)(A.ProcDecl); CollectLoops(c, pd.name, pd.body) END;
		CollectLoops(c, C.S("<module>"), m.body);
		FOR i := 0 TO info.loops.len - 1 DO
			lp := info.loops.Get(i)(ObvSemDump.Loop);
			Strings_IntToString(i, key);
			IF ~choices.GetInt(key, choice) THEN
				IF lp.candidates.len > 0 THEN choice := 0 ELSE choice := -1 END
			END;
			e := NIL;
			IF (choice >= 0) & (choice < lp.candidates.len) THEN
				lp.chosen := lp.candidates.Get(SHORT(choice));
				ObvO7Parse.ParseSpecExpression(lp.chosen, lp.stmt.line, e, err);
				IF err # NIL THEN RETURN END
			END;
			IF lp.stmt IS A.While THEN fa := lp.stmt(A.While).loopAnnotation ELSE fa := lp.stmt(A.Repeat).loopAnnotation END;
			IF (fa # NIL) & (fa.variant # NIL) THEN e := fa.variant; lp.chosen := NIL END;	(* Formal.Decreases (ObvFormal) *)
			NEW(la); la.invariants := A.NewList(); la.variant := e; la.pureNoVariant := e = NIL;
			IF fa # NIL THEN la.invariants.AddAll(fa.invariants) END;	(* Formal.Invariant *)
			IF cpDialect & (ObvRoles.LeadingInvariants(LoopBody(lp.stmt)).len = 0) THEN	(* CP без инвариантов цикла: TRUE (ADR 0012) — переменные цикла забываются на входе *)
				NEW(tl); tl.value := TRUE; A.SetPos(tl, lp.stmt.line, lp.stmt.col); la.invariants.Add(tl)
			END;
			IF e # NIL THEN la.variantLine := lp.stmt.line; la.variantCol := lp.stmt.col END;
			IF (fa # NIL) & (fa.variant # NIL) THEN la.variantLine := fa.variantLine; la.variantCol := fa.variantCol END;
			IF lp.stmt IS A.While THEN lp.stmt(A.While).loopAnnotation := la ELSE lp.stmt(A.Repeat).loopAnnotation := la END
		END
	END Purify;

	PROCEDURE AnalyzePure* (src: Str; stubs: A.Names; OUT info: ObvSema.ModuleInfo; OUT pinfo: ObvSemDump.PureInfo;
		OUT err: ObvErrors.Error);
	(** analyze_pure (semdump.py): reject_annotations, затем purify + анализ, пока кандидат decreases ломает анализ *)
		VAR choices: Map; m: A.Module; i, line: INTEGER; bad: BOOLEAN; lp: ObvSemDump.Loop; key: ARRAY 16 OF CHAR;
			ch: LONGINT;
	BEGIN
		info := NIL; pinfo := NIL;
		RejectAnnotations(src, err); IF err # NIL THEN RETURN END;
		choices := ObvMap.New();
		LOOP
			ObvO7Parse.ParseModule(src, m, err); IF err # NIL THEN RETURN END;
			Purify(m, choices, pinfo, err); IF err # NIL THEN RETURN END;
			ObvSema.Analyze(m, C.S("<input>"), ObvStubs.NewLoader(stubs), info);
			err := T.err;
			IF err = NIL THEN RETURN END;
			IF err.kind # ObvErrors.semantic THEN RETURN END;
			line := err.line; bad := FALSE;
			FOR i := 0 TO pinfo.loops.len - 1 DO
				lp := pinfo.loops.Get(i)(ObvSemDump.Loop);
				IF (lp.chosen # NIL) & (lp.stmt.line = line) THEN
					bad := TRUE;
					Strings_IntToString(i, key);
					IF ~choices.GetInt(key, ch) OR (ch < 0) THEN ch := 0 END;
					INC(ch);
					IF ch >= lp.candidates.len THEN ch := -1 END;
					choices.PutInt(key, ch)
				END
			END;
			IF ~bad THEN RETURN END;
			T.Reset()
		END
	END AnalyzePure;

END ObvPure.
