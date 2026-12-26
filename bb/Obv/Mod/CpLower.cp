MODULE ObvCpLower;
(** Сведение операторов Component Pascal (--dialect cp) к подмножеству Oberon-07
	(ADR 0012). Разбор в режиме CP даёт узлы ObvAst.Loop, Exit, With и RETURN
	в любом месте тела; здесь они заменяются структурными операторами с
	флагами, и дальше конвейер (семантика, роли, VC) работает с обычным AST.

	- досрочный RETURN e: cpRes := e; cpRet := TRUE, а остаток
	  последовательности — под IF ~cpRet THEN ... END; циклы с выходом
	  получают ~cpRet в условии (REPEAT — cpRet OR ... в UNTIL); FOR с выходом
	  становится WHILE с временной границей (CP вычисляет границу один раз).
	  В конце функции — RETURN cpRes и, если последний оператор тела не RETURN,
	  ASSERT(cpRet): функция без RETURN в CP — трап;
	- LOOP B END: cpExitN := FALSE; WHILE ~cpExitN DO B' END, EXIT — cpExitN := TRUE;
	- WITH v: T DO S | ... ELSE S0 END: IF v IS T THEN S[v := v(T)] ... ELSE S0 END,
	  без ELSE — ELSE ASSERT(FALSE) (трап CP при несовпадении).
	ASSERT с кодом 20..99 в остатке после досрочного выхода выполняется только
	на пути без выхода: он становится проверкой (код снимается), иначе роли CP
	(ObvRolesCP) отвергли бы его позицию. Преобразование сохраняет семантику
	исполнения CP; новые локальные — в списке vars процедуры. *)

	IMPORT ObvStr, ObvMap, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Ctx = POINTER TO RECORD
			ret, res, exit: Str;	(* флаги и результат; NIL — нет *)
			vars: A.List;	(* куда добавлять локальные (A.VarDecl) *)
			n: INTEGER;
			err: Str; errLine, errCol: INTEGER
		END;
		Methods = POINTER TO RECORD
			names, types, kinds, aliases: A.Names;
			byKey: ObvMap.Map;	(* "R.M" (R — запись типа приёмника, RecName) -> индекс в names *)
			specs: ObvMap.Map;	(* "T_M_Contract" -> A.ProcDecl (dynSpec): спецификации методов *)
			havoc: ObvMap.Map;	(* "T_M_Contract" -> A.ProcDecl (dynSpec без предложений): открытый метод без спецификации (LinkContracts) *)
			m: A.Module;
			scope: Scope	(* объявления обрабатываемой процедуры и объемлющих (статический тип получателя) *)
		END;
		Scope = POINTER TO RECORD pd: A.ProcDecl; up: Scope END;

	(* --- построители ------------------------------------------------------ *)

	PROCEDURE Id (IN name: ARRAY OF CHAR; line, col: INTEGER): A.Ident;
	BEGIN
		RETURN A.NewIdent(ObvStr.New(name), line, col)
	END Id;

	PROCEDURE IdS (name: Str; line, col: INTEGER): A.Ident;
	BEGIN
		RETURN A.NewIdent(name, line, col)
	END IdS;

	PROCEDURE Bool (v: BOOLEAN; line, col: INTEGER): A.BoolLit;
		VAR b: A.BoolLit;
	BEGIN
		NEW(b); b.value := v; A.SetPos(b, line, col);
		RETURN b
	END Bool;

	PROCEDURE Asg (target, value: A.Expr; line, col: INTEGER): A.Assign;
		VAR a: A.Assign;
	BEGIN
		NEW(a); a.target := target; a.value := value; A.SetPos(a, line, col);
		RETURN a
	END Asg;

	PROCEDURE SetFlag (name: Str; v: BOOLEAN; line, col: INTEGER): A.Assign;
	BEGIN
		RETURN Asg(IdS(name, line, col), Bool(v, line, col), line, col)
	END SetFlag;

	PROCEDURE Not (e: A.Expr): A.Expr;
	BEGIN
		RETURN A.NewUnOp(ObvStr.New("~"), e, e.line, e.col)
	END Not;

	PROCEDURE And (a, b: A.Expr): A.Expr;
	BEGIN
		IF a = NIL THEN RETURN b ELSIF b = NIL THEN RETURN a END;
		RETURN A.NewBinOp(ObvStr.New("&"), a, b, a.line, a.col)
	END And;

	PROCEDURE Or (a, b: A.Expr): A.Expr;
	BEGIN
		IF a = NIL THEN RETURN b ELSIF b = NIL THEN RETURN a END;
		RETURN A.NewBinOp(ObvStr.New("OR"), a, b, a.line, a.col)
	END Or;

	PROCEDURE If1 (cond: A.Expr; body: A.List; line, col: INTEGER): A.If;
		VAR s: A.If; br: A.IfBranch;
	BEGIN
		NEW(s); A.SetPos(s, line, col); s.branches := A.NewList(); s.elseBody := A.NewList();
		NEW(br); br.cond := cond; br.body := body; s.branches.Add(br);
		RETURN s
	END If1;

	PROCEDURE NamedT (IN name: ARRAY OF CHAR; line, col: INTEGER): A.NamedType;
		VAR t: A.NamedType;
	BEGIN
		NEW(t); t.name := ObvStr.New(name); A.SetPos(t, line, col);
		RETURN t
	END NamedT;

	PROCEDURE NameT (n: Str): A.NamedType;
		VAR t: A.NamedType;
	BEGIN
		NEW(t); t.name := n; RETURN t
	END NameT;

	PROCEDURE (c: Ctx) Local (IN prefix: ARRAY OF CHAR; t: A.TypeExpr; line, col: INTEGER): Str, NEW;
		VAR b: ObvStr.Builder; v: A.VarDecl; name: Str;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(prefix);
		IF c.n > 0 THEN b.Int(c.n) END;
		INC(c.n);
		name := b.Done();
		NEW(v); v.name := name; v.type := t; v.exported := FALSE; A.SetPos(v, line, col);
		c.vars.Add(v);
		RETURN name
	END Local;

	PROCEDURE (c: Ctx) Fail (IN msg: ARRAY OF CHAR; line, col: INTEGER), NEW;
	BEGIN
		IF c.err = NIL THEN c.err := ObvStr.New(msg); c.errLine := line; c.errCol := col END
	END Fail;

	(* --- обход ------------------------------------------------------------ *)

	PROCEDURE^ HasIn (l: A.List; ret, exit: BOOLEAN): BOOLEAN;

	PROCEDURE Has (s: A.Stmt; ret, exit: BOOLEAN): BOOLEAN;
	(* есть RETURN (ret) или EXIT текущего цикла (exit) *)
		VAR i: INTEGER;
	BEGIN
		IF s = NIL THEN RETURN FALSE END;
		WITH s: A.Return DO RETURN ret
		| s: A.Exit DO RETURN exit
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO
				IF HasIn(s.branches.Get(i)(A.IfBranch).body, ret, exit) THEN RETURN TRUE END
			END;
			RETURN HasIn(s.elseBody, ret, exit)
		| s: A.Case DO
			FOR i := 0 TO s.branches.len - 1 DO
				IF HasIn(s.branches.Get(i)(A.CaseBranch).body, ret, exit) THEN RETURN TRUE END
			END;
			RETURN HasIn(s.elseBody, ret, exit)
		| s: A.With DO
			FOR i := 0 TO s.branches.len - 1 DO
				IF HasIn(s.branches.Get(i)(A.WithBranch).body, ret, exit) THEN RETURN TRUE END
			END;
			RETURN HasIn(s.elseBody, ret, exit)
		| s: A.While DO RETURN HasIn(s.body, ret, exit)
		| s: A.Repeat DO RETURN HasIn(s.body, ret, exit)
		| s: A.For DO RETURN HasIn(s.body, ret, exit)
		| s: A.Loop DO RETURN HasIn(s.body, ret, FALSE)	(* EXIT внутри — свой цикл *)
		ELSE RETURN FALSE
		END
	END Has;

	PROCEDURE HasIn (l: A.List; ret, exit: BOOLEAN): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN FALSE END;
		FOR i := 0 TO l.len - 1 DO
			IF Has(l.Get(i)(A.Stmt), ret, exit) THEN RETURN TRUE END
		END;
		RETURN FALSE
	END HasIn;

	PROCEDURE^ HasCpIn (l: A.List): BOOLEAN;

	PROCEDURE HasCp (s: A.Stmt): BOOLEAN;
	(* есть LOOP/EXIT/WITH/RETURN где-то внутри *)
		VAR i: INTEGER;
	BEGIN
		IF s = NIL THEN RETURN FALSE END;
		WITH s: A.Return DO RETURN TRUE
		| s: A.Exit DO RETURN TRUE
		| s: A.Loop DO RETURN TRUE
		| s: A.With DO RETURN TRUE
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO
				IF HasCpIn(s.branches.Get(i)(A.IfBranch).body) THEN RETURN TRUE END
			END;
			RETURN HasCpIn(s.elseBody)
		| s: A.Case DO
			FOR i := 0 TO s.branches.len - 1 DO
				IF HasCpIn(s.branches.Get(i)(A.CaseBranch).body) THEN RETURN TRUE END
			END;
			RETURN HasCpIn(s.elseBody)
		| s: A.While DO RETURN HasCpIn(s.body)
		| s: A.Repeat DO RETURN HasCpIn(s.body)
		| s: A.For DO RETURN HasCpIn(s.body)
		ELSE RETURN FALSE
		END
	END HasCp;

	PROCEDURE HasCpIn (l: A.List): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN FALSE END;
		FOR i := 0 TO l.len - 1 DO
			IF HasCp(l.Get(i)(A.Stmt)) THEN RETURN TRUE END
		END;
		RETURN FALSE
	END HasCpIn;

	(* --- подстановка WITH: v -> v(T) -------------------------------------- *)

	PROCEDURE^ SubstList (l: A.List; name, tn: Str);

	PROCEDURE SubstE (e: A.Expr; name, tn: Str): A.Expr;
		VAR g: A.TypeGuard; i: INTEGER; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Ident DO
			IF e.name^ = name^ THEN
				NEW(g); g.base := e; g.typeName := tn; A.SetPos(g, e.line, e.col);
				RETURN g
			END
		| e: A.Field DO e.base := SubstE(e.base, name, tn)
		| e: A.Index DO e.base := SubstE(e.base, name, tn); e.index := SubstE(e.index, name, tn)
		| e: A.Deref DO e.base := SubstE(e.base, name, tn)
		| e: A.TypeGuard DO e.base := SubstE(e.base, name, tn)
		| e: A.CallExpr DO
			e.callee := SubstE(e.callee, name, tn);
			FOR i := 0 TO e.args.len - 1 DO e.args.Set(i, SubstE(e.args.Get(i)(A.Expr), name, tn)) END
		| e: A.BinOp DO
			e.left := SubstE(e.left, name, tn);
			IF e.op^ # "IS" THEN e.right := SubstE(e.right, name, tn) END
		| e: A.UnOp DO e.operand := SubstE(e.operand, name, tn)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem);
				se.first := SubstE(se.first, name, tn); se.last := SubstE(se.last, name, tn)
			END
		ELSE
		END;
		RETURN e
	END SubstE;

	PROCEDURE SubstS (s: A.Stmt; name, tn: Str);
		VAR i: INTEGER; br: A.IfBranch; wb: A.WithBranch;
	BEGIN
		WITH s: A.Assign DO s.target := SubstE(s.target, name, tn); s.value := SubstE(s.value, name, tn)
		| s: A.CallStmt DO
			s.callee := SubstE(s.callee, name, tn);
			FOR i := 0 TO s.args.len - 1 DO s.args.Set(i, SubstE(s.args.Get(i)(A.Expr), name, tn)) END
		| s: A.Assert DO s.cond := SubstE(s.cond, name, tn)
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(i)(A.IfBranch); br.cond := SubstE(br.cond, name, tn); SubstList(br.body, name, tn)
			END;
			SubstList(s.elseBody, name, tn)
		| s: A.Case DO
			s.expr := SubstE(s.expr, name, tn);
			FOR i := 0 TO s.branches.len - 1 DO SubstList(s.branches.Get(i)(A.CaseBranch).body, name, tn) END;
			SubstList(s.elseBody, name, tn)
		| s: A.While DO s.cond := SubstE(s.cond, name, tn); SubstList(s.body, name, tn)
		| s: A.Repeat DO s.cond := SubstE(s.cond, name, tn); SubstList(s.body, name, tn)
		| s: A.For DO s.start := SubstE(s.start, name, tn); s.end := SubstE(s.end, name, tn); SubstList(s.body, name, tn)
		| s: A.Return DO s.value := SubstE(s.value, name, tn)
		| s: A.Loop DO SubstList(s.body, name, tn)
		| s: A.With DO
			FOR i := 0 TO s.branches.len - 1 DO
				wb := s.branches.Get(i)(A.WithBranch);
				IF wb.var.name^ # name^ THEN SubstList(wb.body, name, tn) END
			END;
			SubstList(s.elseBody, name, tn)
		ELSE
		END
	END SubstS;

	PROCEDURE SubstList (l: A.List; name, tn: Str);
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO SubstS(l.Get(i)(A.Stmt), name, tn) END
	END SubstList;

	(* --- сведение --------------------------------------------------------- *)

	PROCEDURE (c: Ctx) Jumps (s: A.Stmt): BOOLEAN, NEW;
	BEGIN
		RETURN Has(s, c.ret # NIL, c.exit # NIL)
	END Jumps;

	PROCEDURE (c: Ctx) Guard (line, col: INTEGER): A.Expr, NEW;
	(* путь продолжается: ни RETURN, ни EXIT текущего цикла *)
		VAR g: A.Expr;
	BEGIN
		g := NIL;
		IF c.ret # NIL THEN g := Not(IdS(c.ret, line, col)) END;
		IF c.exit # NIL THEN g := And(g, Not(IdS(c.exit, line, col))) END;
		RETURN g
	END Guard;

	PROCEDURE (c: Ctx) Jumped (line, col: INTEGER): A.Expr, NEW;
		VAR g: A.Expr;
	BEGIN
		g := NIL;
		IF c.ret # NIL THEN g := IdS(c.ret, line, col) END;
		IF c.exit # NIL THEN g := Or(g, IdS(c.exit, line, col)) END;
		RETURN g
	END Jumped;

	PROCEDURE Demote (l: A.List);
	(* ASSERT пред-/постусловия под охраной выхода — проверка *)
		VAR i: INTEGER; x: ANYPTR;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			x := l.Get(i);
			IF (x IS A.Assert) & (x(A.Assert).trap # NIL) & (x(A.Assert).trap IS A.IntLit)
				& (x(A.Assert).trap(A.IntLit).value >= 20) & (x(A.Assert).trap(A.IntLit).value <= 99) THEN
				x(A.Assert).trap := NIL
			END
		END
	END Demote;

	PROCEDURE^ (c: Ctx) Seq (l: A.List): A.List, NEW;
	PROCEDURE^ One (s: A.Stmt): A.List;

	PROCEDURE StepSign (e: A.Expr): INTEGER;
	BEGIN
		IF e = NIL THEN RETURN 1 END;
		IF e IS A.IntLit THEN
			IF e(A.IntLit).value < 0 THEN RETURN -1 ELSE RETURN 1 END
		END;
		IF (e IS A.UnOp) & (e(A.UnOp).op^ = "-") THEN RETURN -1 END;
		RETURN 1
	END StepSign;

	PROCEDURE (c: Ctx) Stmt (s: A.Stmt; out: A.List), NEW;
		VAR i: INTEGER; br: A.IfBranch; ifs: A.If; wb: A.WithBranch; w: A.While; flag, lim, saved, loName: Str;
			cond, step, lo, lo2, lo3, hi: A.Expr; op1, op2: ARRAY 4 OF CHAR; body: A.List; one: A.IntLit; as: A.Assert; jumps: BOOLEAN;
	BEGIN
		WITH s: A.Return DO
			IF c.ret = NIL THEN out.Add(s); RETURN END;
			IF s.value # NIL THEN
				IF c.res = NIL THEN c.Fail("proper procedure: RETURN must not have a value", s.line, s.col); RETURN END;
				out.Add(Asg(IdS(c.res, s.line, s.col), s.value, s.line, s.col))
			ELSIF c.res # NIL THEN c.Fail("function must return a value", s.line, s.col); RETURN
			END;
			out.Add(SetFlag(c.ret, TRUE, s.line, s.col))
		| s: A.Exit DO
			IF c.exit = NIL THEN c.Fail("EXIT outside of a LOOP", s.line, s.col); RETURN END;
			out.Add(SetFlag(c.exit, TRUE, s.line, s.col))
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO br := s.branches.Get(i)(A.IfBranch); br.body := c.Seq(br.body) END;
			s.elseBody := c.Seq(s.elseBody); out.Add(s)
		| s: A.Case DO
			FOR i := 0 TO s.branches.len - 1 DO
				s.branches.Get(i)(A.CaseBranch).body := c.Seq(s.branches.Get(i)(A.CaseBranch).body)
			END;
			s.elseBody := c.Seq(s.elseBody); out.Add(s)
		| s: A.While DO
			jumps := HasIn(s.body, c.ret # NIL, c.exit # NIL);
			s.body := c.Seq(s.body);
			IF jumps THEN s.cond := And(c.Guard(s.line, s.col), s.cond) END;
			out.Add(s)
		| s: A.Repeat DO
			jumps := HasIn(s.body, c.ret # NIL, c.exit # NIL);
			s.body := c.Seq(s.body);
			IF jumps THEN s.cond := Or(c.Jumped(s.line, s.col), s.cond) END;
			out.Add(s)
		| s: A.For DO
			jumps := HasIn(s.body, c.ret # NIL, c.exit # NIL);
			IF ~jumps THEN s.body := c.Seq(s.body); out.Add(s); RETURN END;
			(* FOR v := a TO b BY k DO B END с выходом: v := a; lim := b; WHILE g & (v <= lim) DO B'; IF g THEN v := v + k END END;
				инварианты головы, как у ObvVc.ExecFor: v >= lo и (v = lo) OR (v - k <= lim) (шаг < 0: <=, >=), lo — a или cpLo *)
			IF s.start IS A.IntLit THEN lo := s.start
			ELSE
				loName := c.Local("cpLo", NamedT("INTEGER", s.line, s.col), s.line, s.col);
				out.Add(Asg(IdS(loName, s.line, s.col), s.start, s.line, s.col));
				lo := IdS(loName, s.line, s.col)
			END;
			out.Add(Asg(IdS(s.var.name, s.line, s.col), lo, s.line, s.col));
			IF s.end IS A.IntLit THEN cond := s.end
			ELSE
				lim := c.Local("cpLim", NamedT("INTEGER", s.line, s.col), s.line, s.col);
				out.Add(Asg(IdS(lim, s.line, s.col), s.end, s.line, s.col));
				cond := IdS(lim, s.line, s.col)
			END;
			IF StepSign(s.step) > 0 THEN cond := A.NewBinOp(ObvStr.New("<="), IdS(s.var.name, s.line, s.col), cond, s.line, s.col)
			ELSE cond := A.NewBinOp(ObvStr.New(">="), IdS(s.var.name, s.line, s.col), cond, s.line, s.col)
			END;
			step := s.step;
			IF step = NIL THEN NEW(one); one.value := 1; A.SetPos(one, s.line, s.col); step := one END;
			body := c.Seq(s.body);
			body.Add(If1(c.Guard(s.line, s.col),
				One(Asg(IdS(s.var.name, s.line, s.col),
					A.NewBinOp(ObvStr.New("+"), IdS(s.var.name, s.line, s.col), step, s.line, s.col), s.line, s.col)),
				s.line, s.col));
			NEW(w); A.SetPos(w, s.line, s.col); w.cond := And(c.Guard(s.line, s.col), cond); w.body := body;
			w.loopAnnotation := s.loopAnnotation; w.fromFor := TRUE;
			IF w.loopAnnotation = NIL THEN NEW(w.loopAnnotation); w.loopAnnotation.invariants := A.NewList() END;
			IF StepSign(s.step) > 0 THEN op1 := "<="; op2 := ">=" ELSE op1 := ">="; op2 := "<=" END;
			IF lo IS A.IntLit THEN lo2 := lo; lo3 := lo ELSE lo2 := IdS(loName, s.line, s.col); lo3 := IdS(loName, s.line, s.col) END;
			IF s.end IS A.IntLit THEN hi := s.end ELSE hi := IdS(lim, s.line, s.col) END;
			w.loopAnnotation.invariants.Add(A.NewBinOp(ObvStr.New(op2), IdS(s.var.name, s.line, s.col), lo2, s.line, s.col));
			w.loopAnnotation.invariants.Add(A.NewBinOp(ObvStr.New("OR"),
				A.NewBinOp(ObvStr.New("="), IdS(s.var.name, s.line, s.col), lo3, s.line, s.col),
				A.NewBinOp(ObvStr.New(op1), A.NewBinOp(ObvStr.New("-"), IdS(s.var.name, s.line, s.col), step, s.line, s.col),
					hi, s.line, s.col), s.line, s.col));
			out.Add(w)
		| s: A.Loop DO
			flag := c.Local("cpExit", NamedT("BOOLEAN", s.line, s.col), s.line, s.col);
			saved := c.exit; c.exit := flag;
			body := c.Seq(s.body);
			cond := c.Guard(s.line, s.col);
			c.exit := saved;
			IF (c.ret # NIL) & ~HasIn(s.body, TRUE, FALSE) THEN cond := Not(IdS(flag, s.line, s.col)) END;
			out.Add(SetFlag(flag, FALSE, s.line, s.col));
			NEW(w); A.SetPos(w, s.line, s.col); w.cond := cond; w.body := body; w.loopAnnotation := NIL;
			out.Add(w)
		| s: A.With DO
			NEW(ifs); A.SetPos(ifs, s.line, s.col); ifs.branches := A.NewList();
			FOR i := 0 TO s.branches.len - 1 DO
				wb := s.branches.Get(i)(A.WithBranch);
				SubstList(wb.body, wb.var.name, wb.typeName);
				NEW(br);
				br.cond := A.NewBinOp(ObvStr.New("IS"), IdS(wb.var.name, wb.var.line, wb.var.col),
					IdS(wb.typeName, wb.var.line, wb.var.col), wb.var.line, wb.var.col);
				br.body := c.Seq(wb.body);
				ifs.branches.Add(br)
			END;
			IF s.hasElse THEN ifs.elseBody := c.Seq(s.elseBody)
			ELSE
				NEW(as); A.SetPos(as, s.line, s.col); as.cond := Bool(FALSE, s.line, s.col); as.trap := NIL; as.tag := NIL;
				ifs.elseBody := One(as)
			END;
			out.Add(ifs)
		ELSE out.Add(s)
		END
	END Stmt;

	PROCEDURE One (s: A.Stmt): A.List;
		VAR l: A.List;
	BEGIN
		l := A.NewList(); l.Add(s);
		RETURN l
	END One;

	PROCEDURE (c: Ctx) Seq (l: A.List): A.List, NEW;
		VAR out, rest: A.List; i, j: INTEGER; s: A.Stmt; jumps: BOOLEAN;
	BEGIN
		out := A.NewList();
		IF l = NIL THEN RETURN out END;
		i := 0;
		WHILE i < l.len DO
			s := l.Get(i)(A.Stmt);
			jumps := c.Jumps(s);
			c.Stmt(s, out);
			IF (i < l.len - 1) & jumps THEN
				rest := A.NewList();
				FOR j := i + 1 TO l.len - 1 DO rest.Add(l.Get(j)) END;
				rest := c.Seq(rest);
				Demote(rest);
				out.Add(If1(c.Guard(s.line, s.col), rest, s.line, s.col));
				i := l.len
			ELSE INC(i)
			END
		END;
		RETURN out
	END Seq;

	PROCEDURE NewCtx (vars: A.List): Ctx;
		VAR c: Ctx;
	BEGIN
		NEW(c); c.vars := vars; c.n := 0; c.ret := NIL; c.res := NIL; c.exit := NIL; c.err := NIL;
		RETURN c
	END NewCtx;

	PROCEDURE LowerProc* (pr: A.ProcDecl; body: A.List; OUT err: Str; OUT line, col: INTEGER);
	(** Тело body процедуры pr (RETURN, LOOP, EXIT, WITH где угодно) — в pr.body. *)
		VAR c: Ctx; i, k, last: INTEGER; early: BOOLEAN; out, rest: A.List; as: A.Assert; r: A.Return;
			pl, pc: INTEGER;
	BEGIN
		err := NIL; line := 0; col := 0;
		c := NewCtx(pr.vars);
		pl := pr.line; pc := pr.col;
		IF body.len > 0 THEN pl := body.Get(body.len - 1)(A.Stmt).line; pc := body.Get(body.len - 1)(A.Stmt).col END;
		last := body.len - 1;
		early := FALSE;
		FOR i := 0 TO body.len - 1 DO
			IF (i # last) OR ~(body.Get(i) IS A.Return) THEN
				IF Has(body.Get(i)(A.Stmt), TRUE, FALSE) THEN early := TRUE END
			END
		END;
		IF ~early & (pr.returnType # NIL) & ((last < 0) OR ~(body.Get(last) IS A.Return)) THEN early := TRUE END;
		IF ~early THEN
			(* только завершающий RETURN: он остаётся (у собственной процедуры — снимается) *)
			IF (last >= 0) & (body.Get(last) IS A.Return) & (pr.returnType = NIL) THEN
				IF body.Get(last)(A.Return).value # NIL THEN
					err := ObvStr.New("proper procedure: RETURN must not have a value");
					line := body.Get(last)(A.Return).line; col := body.Get(last)(A.Return).col; RETURN
				END;
				rest := A.NewList(); FOR i := 0 TO last - 1 DO rest.Add(body.Get(i)) END; body := rest
			END;
			IF HasCpIn(body) THEN pr.body := c.Seq(body) ELSE pr.body := body END;
			err := c.err; line := c.errLine; col := c.errCol;
			RETURN
		END;
		out := A.NewList();
		k := 0;
		WHILE (k < body.len) & (body.Get(k) IS A.Assert) DO out.Add(body.Get(k)); INC(k) END;
		c.ret := c.Local("cpRet", NamedT("BOOLEAN", pr.line, pr.col), pr.line, pr.col); c.n := 0;
		IF pr.returnType # NIL THEN
			c.res := c.Local("cpRes", pr.returnType, pr.line, pr.col); c.n := 0
		END;
		out.Add(SetFlag(c.ret, FALSE, pr.line, pr.col));
		rest := A.NewList(); FOR i := k TO body.len - 1 DO rest.Add(body.Get(i)) END;
		out.AddAll(c.Seq(rest));
		IF pr.returnType # NIL THEN
			IF (last < 0) OR ~(body.Get(last) IS A.Return) THEN
				NEW(as); A.SetPos(as, pl, pc); as.cond := IdS(c.ret, pl, pc); as.trap := NIL; as.tag := NIL;
				out.Add(as)
			END;
			NEW(r); A.SetPos(r, pl, pc); r.value := IdS(c.res, pl, pc); out.Add(r)
		END;
		pr.body := out;
		err := c.err; line := c.errLine; col := c.errCol
	END LowerProc;

	PROCEDURE LowerBody* (vars, body: A.List; OUT res: A.List; OUT err: Str; OUT line, col: INTEGER);
	(** Тело модуля: LOOP/EXIT/WITH; RETURN остаётся как есть. *)
		VAR c: Ctx;
	BEGIN
		c := NewCtx(vars);
		IF HasCpIn(body) THEN res := c.Seq(body) ELSE res := body END;
		err := c.err; line := c.errLine; col := c.errCol
	END LowerBody;

	(* --- методы: статическая привязка по имени ---------------------------- *)

	PROCEDURE FindType (l: A.List; IN name: ARRAY OF CHAR): A.TypeExpr;
		VAR i: INTEGER; td: A.TypeDecl;
	BEGIN
		IF l = NIL THEN RETURN NIL END;
		FOR i := 0 TO l.len - 1 DO
			td := l.Get(i)(A.TypeDecl); IF td.name^ = name THEN RETURN td.type END
		END;
		RETURN NIL
	END FindType;

	PROCEDURE (ms: Methods) TypeDef (IN name: ARRAY OF CHAR): A.TypeExpr, NEW;
	(* объявление типа name в видимой области (своя процедура, объемлющие, модуль); импортный (M.T) — NIL *)
		VAR sc: Scope; t: A.TypeExpr;
	BEGIN
		sc := ms.scope;
		WHILE sc # NIL DO t := FindType(sc.pd.types, name); IF t # NIL THEN RETURN t END; sc := sc.up END;
		RETURN FindType(ms.m.types, name)
	END TypeDef;

	PROCEDURE (ms: Methods) RecName (t: A.TypeExpr; depth: INTEGER): Str, NEW;
	(* имя записи (или указателя на безымянную запись), к которой приводится тип t; иначе NIL *)
		VAR d: A.TypeExpr; n: Str;
	BEGIN
		IF (t = NIL) OR (depth > 16) THEN RETURN NIL END;
		IF t IS A.PointerType THEN t := t(A.PointerType).target END;
		IF ~(t IS A.NamedType) THEN RETURN NIL END;
		n := t(A.NamedType).name; d := ms.TypeDef(n^);
		IF d = NIL THEN RETURN NIL END;
		IF d IS A.RecordType THEN RETURN n END;
		IF (d IS A.PointerType) & (d(A.PointerType).target IS A.RecordType) THEN RETURN n END;
		RETURN ms.RecName(d, depth + 1)
	END RecName;

	PROCEDURE (ms: Methods) RecordOf (n: Str): A.RecordType, NEW;
		VAR d: A.TypeExpr;
	BEGIN
		d := ms.TypeDef(n^);
		IF (d # NIL) & (d IS A.PointerType) THEN d := d(A.PointerType).target END;
		IF (d # NIL) & (d IS A.RecordType) THEN RETURN d(A.RecordType) END;
		RETURN NIL
	END RecordOf;

	PROCEDURE (ms: Methods) Expand (t: A.TypeExpr; depth: INTEGER): A.TypeExpr, NEW;
	(* имя типа — его определение (для индекса и указателя) *)
		VAR d: A.TypeExpr;
	BEGIN
		WHILE (t # NIL) & (t IS A.NamedType) & (depth < 16) DO
			d := ms.TypeDef(t(A.NamedType).name^); IF d = NIL THEN RETURN t END; t := d; INC(depth)
		END;
		RETURN t
	END Expand;

	PROCEDURE (ms: Methods) VarType (IN name: ARRAY OF CHAR): A.TypeExpr, NEW;
		VAR sc: Scope; i: INTEGER; prm: A.Param; vd: A.VarDecl;
	BEGIN
		sc := ms.scope;
		WHILE sc # NIL DO
			FOR i := 0 TO sc.pd.params.len - 1 DO
				prm := sc.pd.params.Get(i)(A.Param); IF prm.name^ = name THEN RETURN prm.type END
			END;
			IF sc.pd.vars # NIL THEN
				FOR i := 0 TO sc.pd.vars.len - 1 DO
					vd := sc.pd.vars.Get(i)(A.VarDecl); IF vd.name^ = name THEN RETURN vd.type END
				END
			END;
			sc := sc.up
		END;
		FOR i := 0 TO ms.m.vars.len - 1 DO
			vd := ms.m.vars.Get(i)(A.VarDecl); IF vd.name^ = name THEN RETURN vd.type END
		END;
		RETURN NIL
	END VarType;

	PROCEDURE (ms: Methods) FieldType (rn: Str; IN f: ARRAY OF CHAR): A.TypeExpr, NEW;
	(* поле f записи rn или её предков этого модуля *)
		VAR r: A.RecordType; i, k: INTEGER; fd: A.FieldDecl;
	BEGIN
		k := 0;
		WHILE (rn # NIL) & (k < 32) DO
			r := ms.RecordOf(rn); IF r = NIL THEN RETURN NIL END;
			FOR i := 0 TO r.fields.len - 1 DO
				fd := r.fields.Get(i)(A.FieldDecl); IF fd.name^ = f THEN RETURN fd.type END
			END;
			IF r.base = NIL THEN RETURN NIL END;
			rn := ms.RecName(NameT(r.base), 0); INC(k)
		END;
		RETURN NIL
	END FieldType;

	PROCEDURE (ms: Methods) TypeOf (e: A.Expr; depth: INTEGER): A.TypeExpr, NEW;
	(* статический тип обозначения (выражение типа), если его можно узнать синтаксически; иначе NIL *)
		VAR t: A.TypeExpr; nt: A.NamedType;
	BEGIN
		IF depth > 32 THEN RETURN NIL END;
		WITH e: A.Ident DO RETURN ms.VarType(e.name^)
		| e: A.Field DO
			IF (e.base IS A.Ident) & (ms.aliases.Index(e.base(A.Ident).name^) >= 0) THEN RETURN NIL END;
			RETURN ms.FieldType(ms.RecName(ms.TypeOf(e.base, depth + 1), 0), e.name^)
		| e: A.Deref DO RETURN ms.TypeOf(e.base, depth + 1)
		| e: A.TypeGuard DO NEW(nt); nt.name := e.typeName; RETURN nt
		| e: A.Index DO
			t := ms.Expand(ms.TypeOf(e.base, depth + 1), 0);
			IF (t # NIL) & (t IS A.PointerType) THEN t := ms.Expand(t(A.PointerType).target, 0) END;
			IF (t # NIL) & (t IS A.ArrayType) THEN
				IF t(A.ArrayType).lengths.len > 1 THEN RETURN NIL END;	(* a[i] многомерного: не разбираем *)
				RETURN t(A.ArrayType).elem
			END;
			RETURN NIL
		ELSE RETURN NIL
		END
	END TypeOf;

	PROCEDURE^ (ms: Methods) SpecFrom (rn, mname: Str; fromBase: BOOLEAN): Str, NEW;
	PROCEDURE^ FindProc (m: A.Module; IN name: ARRAY OF CHAR): A.ProcDecl;

	PROCEDURE SpecName (t, m: Str): Str;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.AddStr(t); b.Char("_"); b.AddStr(m); b.Add("_Contract"); RETURN b.Done()
	END SpecName;

	PROCEDURE (ms: Methods) Target (callee: A.Expr; OUT base: A.Expr): Str, NEW;
	(* x.M — привязка по статическому типу получателя (ADR 0012 п. 36): S — запись этого модуля, к которой
		приводится тип x; от S вверх по базам этого модуля — первый тип T, где объявлен M; если M там "new"
		(NEW, не EXTENSIBLE/ABSTRACT/EMPTY) или "final" (переопределение без EXTENSIBLE), его никто ниже T не
		переопределяет — вызов x.M любого динамического типа — T_M. Тип x неизвестен (импортный, выражение)
		или M открыт — NIL (вызов не привязывается). x.M^ — вызов метода базы: от базы S первый T с M, его тело
		T_M (статически, любой вид привязки); база импортная — NIL (ObvSema.ResolveImportedMethods). *)
		VAR k, n: INTEGER; f: A.Field; b: ObvStr.Builder; rn: Str; r: A.RecordType; x: LONGINT; super: BOOLEAN;
	BEGIN
		base := NIL; super := FALSE;
		IF (callee IS A.Deref) & (callee(A.Deref).base IS A.Field) THEN callee := callee(A.Deref).base; super := TRUE END;
		IF ~(callee IS A.Field) THEN RETURN NIL END;
		f := callee(A.Field);
		IF (f.base IS A.Ident) & ((ms.aliases.Index(f.base(A.Ident).name^) >= 0) OR (f.base(A.Ident).name^ = "SYSTEM")) THEN RETURN NIL END;
		rn := ms.RecName(ms.TypeOf(f.base, 0), 0);
		IF super & (rn # NIL) THEN
			r := ms.RecordOf(rn); IF (r = NIL) OR (r.base = NIL) THEN RETURN NIL END;
			rn := ms.RecName(NameT(r.base), 0)
		END;
		n := 0;
		WHILE (rn # NIL) & (n < 32) DO
			b := ObvStr.NewBuilder(); b.AddStr(rn); b.Char("."); b.AddStr(f.name);
			IF ms.byKey.GetInt(b.Done()^, x) THEN k := SHORT(x) ELSE k := -1 END;
			IF k >= 0 THEN
				IF super THEN
					b := ObvStr.NewBuilder(); b.AddStr(ms.types.Get(k)); b.Char("_"); b.AddStr(f.name);
					IF FindProc(ms.m, b.Done()^) = NIL THEN RETURN NIL END;	(* ABSTRACT/EMPTY: тела нет *)
					base := f.base; RETURN b.Done()
				END;
				IF ms.kinds.Get(k)^ = "open" THEN	(* динамическая привязка: вызов по спецификации T_M_Contract, если есть *)
					b := ObvStr.NewBuilder(); b.AddStr(ms.SpecFrom(rn, f.name, FALSE));
					IF (b.len = 0) & ms.havoc.Has(SpecName(ms.types.Get(k), f.name)^) THEN	(* спецификации нет: неизвестный вызов *)
						b.AddStr(SpecName(ms.types.Get(k), f.name))
					END;
					IF b.len = 0 THEN RETURN NIL END;
					base := f.base; RETURN b.Done()
				END;
				b := ObvStr.NewBuilder(); b.AddStr(ms.types.Get(k)); b.Char("_"); b.AddStr(f.name);
				base := f.base;
				RETURN b.Done()
			END;
			r := ms.RecordOf(rn); IF (r = NIL) OR (r.base = NIL) THEN RETURN NIL END;
			rn := ms.RecName(NameT(r.base), 0);	(* база импортная (M.T) — NIL *)
			INC(n)
		END;
		RETURN NIL
	END Target;


	PROCEDURE (ms: Methods) SpecFrom (rn, mname: Str; fromBase: BOOLEAN): Str, NEW;
	(* ближайшая спецификация T_M_Contract метода mname: от записи rn (fromBase — от её базы) вверх по базам этого модуля *)
		VAR n, k: INTEGER; b: ObvStr.Builder; x: LONGINT; r: A.RecordType; sn: Str;
	BEGIN
		n := 0;
		IF fromBase & (rn # NIL) THEN
			r := ms.RecordOf(rn); IF (r = NIL) OR (r.base = NIL) THEN RETURN NIL END;
			rn := ms.RecName(NameT(r.base), 0)
		END;
		WHILE (rn # NIL) & (n < 32) DO
			b := ObvStr.NewBuilder(); b.AddStr(rn); b.Char("."); b.AddStr(mname);
			IF ms.byKey.GetInt(b.Done()^, x) THEN
				k := SHORT(x); sn := SpecName(ms.types.Get(k), mname);
				IF ms.specs.Has(sn^) THEN RETURN sn END
			END;
			r := ms.RecordOf(rn); IF (r = NIL) OR (r.base = NIL) THEN RETURN NIL END;
			rn := ms.RecName(NameT(r.base), 0);
			INC(n)
		END;
		RETURN NIL
	END SpecFrom;

	PROCEDURE^ (ms: Methods) List (l: A.List), NEW;

	PROCEDURE (ms: Methods) Args (base: A.Expr; args: A.List): A.List, NEW;
		VAR r: A.List;
	BEGIN
		r := A.NewList(); r.Add(base); r.AddAll(args);
		RETURN r
	END Args;

	PROCEDURE (ms: Methods) E (e: A.Expr): A.Expr, NEW;
		VAR i: INTEGER; se: A.SetElem; t: Str; base: A.Expr;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Field DO e.base := ms.E(e.base)
		| e: A.Index DO e.base := ms.E(e.base); e.index := ms.E(e.index)
		| e: A.Deref DO e.base := ms.E(e.base)
		| e: A.TypeGuard DO e.base := ms.E(e.base)
		| e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO e.args.Set(i, ms.E(e.args.Get(i)(A.Expr))) END;
			t := ms.Target(e.callee, base);
			IF t # NIL THEN e.callee := IdS(t, e.callee.line, e.callee.col); e.args := ms.Args(ms.E(base), e.args)
			ELSE e.callee := ms.E(e.callee)
			END
		| e: A.BinOp DO e.left := ms.E(e.left); e.right := ms.E(e.right)
		| e: A.UnOp DO e.operand := ms.E(e.operand)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); se.first := ms.E(se.first); se.last := ms.E(se.last)
			END
		ELSE
		END;
		RETURN e
	END E;

	PROCEDURE (ms: Methods) S (s: A.Stmt), NEW;
		VAR i: INTEGER; br: A.IfBranch; t: Str; base: A.Expr;
	BEGIN
		WITH s: A.Assign DO s.target := ms.E(s.target); s.value := ms.E(s.value)
		| s: A.CallStmt DO
			FOR i := 0 TO s.args.len - 1 DO s.args.Set(i, ms.E(s.args.Get(i)(A.Expr))) END;
			t := ms.Target(s.callee, base);
			IF t # NIL THEN s.callee := IdS(t, s.callee.line, s.callee.col); s.args := ms.Args(ms.E(base), s.args)
			ELSE s.callee := ms.E(s.callee)
			END
		| s: A.Assert DO s.cond := ms.E(s.cond)
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(i)(A.IfBranch); br.cond := ms.E(br.cond); ms.List(br.body)
			END;
			ms.List(s.elseBody)
		| s: A.Case DO
			s.expr := ms.E(s.expr);
			FOR i := 0 TO s.branches.len - 1 DO ms.List(s.branches.Get(i)(A.CaseBranch).body) END;
			ms.List(s.elseBody)
		| s: A.While DO s.cond := ms.E(s.cond); ms.List(s.body)
		| s: A.Repeat DO s.cond := ms.E(s.cond); ms.List(s.body)
		| s: A.For DO s.start := ms.E(s.start); s.end := ms.E(s.end); ms.List(s.body)
		| s: A.Return DO s.value := ms.E(s.value)
		ELSE
		END
	END S;

	PROCEDURE (ms: Methods) List (l: A.List), NEW;
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO ms.S(l.Get(i)(A.Stmt)) END
	END List;

	PROCEDURE (ms: Methods) Proc (pd: A.ProcDecl), NEW;
		VAR i: INTEGER; sc: Scope;
	BEGIN
		NEW(sc); sc.pd := pd; sc.up := ms.scope; ms.scope := sc;
		ms.List(pd.body);
		FOR i := 0 TO pd.nested.len - 1 DO ms.Proc(pd.nested.Get(i)(A.ProcDecl)) END;
		ms.scope := sc.up
	END Proc;

	PROCEDURE NewMethods (m: A.Module; names, types, kinds: A.Names): Methods;
		VAR ms: Methods; i: INTEGER; rn: Str; b: ObvStr.Builder; pd: A.ProcDecl;
	BEGIN
		NEW(ms); ms.names := names; ms.types := types; ms.kinds := kinds; ms.aliases := m.importAliases; ms.m := m; ms.scope := NIL;
		IF ms.aliases = NIL THEN ms.aliases := A.NewNames() END;
		ms.byKey := ObvMap.New(); ms.specs := ObvMap.New(); ms.havoc := ObvMap.New();
		FOR i := 0 TO names.len - 1 DO
			rn := ms.RecName(NameT(types.Get(i)), 0);
			IF rn # NIL THEN
				b := ObvStr.NewBuilder(); b.AddStr(rn); b.Char("."); b.AddStr(names.Get(i)); ms.byKey.PutInt(b.Done()^, i)
			END
		END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF pd.dynSpec & pd.havocSpec THEN ms.havoc.Put(pd.name^, pd) ELSIF pd.dynSpec THEN ms.specs.Put(pd.name^, pd) END
		END;
		RETURN ms
	END NewMethods;

	PROCEDURE FindProc (m: A.Module; IN name: ARRAY OF CHAR): A.ProcDecl;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO m.procs.len - 1 DO IF m.procs.Get(i)(A.ProcDecl).name^ = name THEN RETURN m.procs.Get(i)(A.ProcDecl) END END;
		RETURN NIL
	END FindProc;

	PROCEDURE IsClause (an: A.Annotation): BOOLEAN;
		VAR s: Str;
	BEGIN
		s := an.content;
		RETURN (ObvStr.Len(s^) > 9) & (ObvStr.Sub(s^, 0, 9)^ = "requires:") OR (ObvStr.Len(s^) > 8) & (ObvStr.Sub(s^, 0, 8)^ = "ensures:")
	END IsClause;

	PROCEDURE RecvNotNil (pd: A.ProcDecl);
	(* приёмник-указатель спецификации не NIL (как ASSERT(r # NIL, 20) в начале тела метода, ObvO7Parse) — первое предложение *)
		VAR prm: A.Param; l: A.List; b: ObvStr.Builder;
	BEGIN
		IF pd.params.len = 0 THEN RETURN END;
		prm := pd.params.Get(0)(A.Param); IF prm.byVar THEN RETURN END;
		b := ObvStr.NewBuilder(); b.Add("requires: "); b.AddStr(prm.name); b.Add(" # NIL");
		l := A.NewList(); l.Add(A.NewAnnotation(b.Done(), pd.line, pd.col)); l.AddAll(pd.annotations); pd.annotations := l
	END RecvNotNil;

	PROCEDURE LinkContracts* (m: A.Module; names, types, kinds: A.Names; absHeads: A.List; OUT msg: Str; OUT line, col: INTEGER);
	(** Контракты динамически связанных методов (docs/discussion/formal-module.md, раздел 11). Спецификация метода T.M —
		процедура T_M_Contract (dynSpec): из Formal.Contract (ObvFormal) или копия requires/ensures самого открытого
		(EMPTY/EXTENSIBLE) метода T_M, если явной нет. Вызов x.M с открытой привязкой — вызов спецификации ближайшего
		предка (ResolveMethods). Каждое переопределение U_M получает refines — ближайшую спецификацию выше U (или
		явную U_M_Contract): ObvVc доказывает поведенческую подтипизацию. Открытый метод без контракта (ни явного, ни в
		теле EMPTY/EXTENSIBLE, ABSTRACT — заголовок из absHeads) получает спецификацию без предложений (havocSpec, только
		приёмник # NIL): вызов x.M без спецификации у предков — неизвестный вызов (вся рамка, инвариант модуля до и
		после, как у dynSpec), а не пропуск процедуры; для refines она не считается. *)
		VAR ms: Methods; i, k: INTEGER; pd, cp: A.ProcDecl; tm, sn, rn, t: Str; b: ObvStr.Builder; l: A.List; found: BOOLEAN;
	BEGIN
		msg := NIL; line := 0; col := 0;
		ms := NewMethods(m, names, types, kinds);
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF pd.dynSpec THEN
				t := ObvStr.Sub(pd.name^, 0, ObvStr.Len(pd.name^) - 9); found := FALSE;
				FOR k := 0 TO names.len - 1 DO
					b := ObvStr.NewBuilder(); b.AddStr(types.Get(k)); b.Char("_"); b.AddStr(names.Get(k));
					IF (b.Done()^ = t^) & (kinds.Get(k)^ = "open") THEN found := TRUE END
				END;
				IF ~found THEN
					b := ObvStr.NewBuilder(); b.Add("Formal.Contract: "); b.AddStr(t);
					b.Add(" is neither a procedure type nor an ABSTRACT/EMPTY/EXTENSIBLE method T_M of this module");
					msg := b.Done(); line := pd.line; col := pd.col; RETURN
				END;
				RecvNotNil(pd)
			END
		END;
		FOR k := 0 TO names.len - 1 DO	(* открытый метод с контрактом в теле и без явной спецификации *)
			IF kinds.Get(k)^ = "open" THEN
				sn := SpecName(types.Get(k), names.Get(k));
				b := ObvStr.NewBuilder(); b.AddStr(types.Get(k)); b.Char("_"); b.AddStr(names.Get(k)); tm := b.Done();
				pd := FindProc(m, tm^);
				IF ~ms.specs.Has(sn^) & (pd # NIL) THEN
					l := A.NewList();
					FOR i := 0 TO pd.annotations.len - 1 DO
						IF IsClause(pd.annotations.Get(i)(A.Annotation)) THEN l.Add(pd.annotations.Get(i)) END
					END;
					IF l.len > 0 THEN
						NEW(cp); A.SetPos(cp, pd.line, pd.col); cp.name := sn; cp.params := pd.params; cp.returnType := pd.returnType;
						cp.consts := A.NewList(); cp.types := A.NewList(); cp.vars := A.NewList(); cp.body := A.NewList();
						cp.nested := A.NewList(); cp.annotations := l; cp.dynSpec := TRUE; cp.autoSpec := TRUE;
						RecvNotNil(cp); m.procs.Add(cp); ms.specs.Put(sn^, cp)
					END
				END
			END
		END;
		FOR k := 0 TO names.len - 1 DO	(* открытый метод без контракта: спецификация без предложений *)
			IF kinds.Get(k)^ = "open" THEN
				sn := SpecName(types.Get(k), names.Get(k));
				b := ObvStr.NewBuilder(); b.AddStr(types.Get(k)); b.Char("_"); b.AddStr(names.Get(k)); tm := b.Done();
				pd := FindProc(m, tm^);
				IF (pd = NIL) & (absHeads # NIL) THEN
					FOR i := 0 TO absHeads.len - 1 DO IF absHeads.Get(i)(A.ProcDecl).name^ = tm^ THEN pd := absHeads.Get(i)(A.ProcDecl) END END
				END;
				IF ~ms.specs.Has(sn^) & ~ms.havoc.Has(sn^) & (pd # NIL) THEN
					NEW(cp); A.SetPos(cp, pd.line, pd.col); cp.name := sn; cp.params := pd.params; cp.returnType := pd.returnType;
					cp.consts := A.NewList(); cp.types := A.NewList(); cp.vars := A.NewList(); cp.body := A.NewList();
					cp.nested := A.NewList(); cp.annotations := A.NewList(); cp.dynSpec := TRUE; cp.autoSpec := TRUE; cp.havocSpec := TRUE;
					RecvNotNil(cp); m.procs.Add(cp); ms.havoc.Put(sn^, cp)
				END
			END
		END;
		FOR k := 0 TO names.len - 1 DO	(* переопределения *)
			b := ObvStr.NewBuilder(); b.AddStr(types.Get(k)); b.Char("_"); b.AddStr(names.Get(k)); tm := b.Done();
			pd := FindProc(m, tm^);
			IF (pd # NIL) & ~pd.dynSpec THEN
				pd.method := names.Get(k);
				sn := SpecName(types.Get(k), names.Get(k));
				IF ms.specs.Has(sn^) & ~ms.specs.Get(sn^)(A.ProcDecl).autoSpec THEN pd.refines := sn
				ELSE
					rn := ms.RecName(NameT(types.Get(k)), 0);
					IF rn # NIL THEN pd.refines := ms.SpecFrom(rn, names.Get(k), TRUE) END
				END;
				(* рамки: все спецификации M от T вверх (вызов по любой из них может попасть в это тело) *)
				pd.frameSpecs := A.NewNames(); rn := ms.RecName(NameT(types.Get(k)), 0); i := 0;
				WHILE (rn # NIL) & (i < 32) DO
					sn := ms.SpecFrom(rn, names.Get(k), i > 0);
					IF sn # NIL THEN pd.frameSpecs.Add(sn); rn := ms.RecName(NameT(ObvStr.Sub(sn^, 0, ObvStr.Len(sn^) - ObvStr.Len(names.Get(k)^) - 10)), 0)
					ELSE rn := NIL
					END;
					INC(i)
				END
			END
		END
	END LinkContracts;

	PROCEDURE ResolveMethods* (m: A.Module; names, types, kinds: A.Names);
	(** Вызовы x.M(...) — T_M(x, ...), если привязка точна (ADR 0012 п. 36, см. Target): статический тип x — запись
		этого модуля, ближайший её предок (или она сама) с методом M объявляет его "new" или "final". Остальные
		вызовы методов не меняются (в режиме безопасности — хавок, в контрактном — процедура пропускается). *)
		VAR ms: Methods; i: INTEGER;
	BEGIN
		IF names.len = 0 THEN RETURN END;
		ms := NewMethods(m, names, types, kinds);
		FOR i := 0 TO m.procs.len - 1 DO ms.Proc(m.procs.Get(i)(A.ProcDecl)) END;
		ms.List(m.body)
	END ResolveMethods;

	(* --- встроенные функции COM (ADR 0012 п. 47) ------------------------------------ *)

	PROCEDURE ComQ (alias: Str; IN name: ARRAY OF CHAR; line, col: INTEGER): A.Ident;
	(* alias.name — одна лексема, как у ObvO7Parse.Qualident *)
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.AddStr(alias); b.Char("."); b.Add(name);
		RETURN IdS(b.Done(), line, col)
	END ComQ;

	PROCEDURE IsComCall (e: A.Expr; alias: Str; IN name: ARRAY OF CHAR): BOOLEAN;
		VAR c: A.Expr;
	BEGIN
		IF e = NIL THEN RETURN FALSE
		ELSIF e IS A.CallExpr THEN c := e(A.CallExpr).callee
		ELSIF e IS A.TypeGuard THEN c := e(A.TypeGuard).base	(* COM.ID(T) разобран как охрана типа *)
		ELSE RETURN FALSE
		END;
		RETURN (c IS A.Ident) & (c(A.Ident).name^ = ComQ(alias, name, 0, 0).name^)
	END IsComCall;

	PROCEDURE ComCall (alias: Str; IN name: ARRAY OF CHAR; args: A.List; line, col: INTEGER): A.CallExpr;
		VAR c: A.CallExpr;
	BEGIN
		NEW(c); c.callee := ComQ(alias, name, line, col); c.args := args; A.SetPos(c, line, col);
		RETURN c
	END ComCall;

	PROCEDURE^ ComList (l: A.List; alias: Str);

	PROCEDURE ComE (e: A.Expr; alias: Str): A.Expr;
	(* VALID(x) -> COM.cpValid() (неизвестный BOOLEAN: x — VAR-параметр [nil], без побочных эффектов);
		a = COM.ID(T), a # COM.ID(T) -> COM.cpSameId(a) / ~COM.cpSameId(a) (неизвестный BOOLEAN);
		прочий COM.ID(T) -> переменная COM.cpAnyId (неизвестный GUID); COM.QUERY — процедура заглушки. *)
		VAR i: INTEGER; se: A.SetElem; l: A.List; other: A.Expr; c: A.CallExpr;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Field DO e.base := ComE(e.base, alias)
		| e: A.Index DO e.base := ComE(e.base, alias); e.index := ComE(e.index, alias)
		| e: A.Deref DO e.base := ComE(e.base, alias)
		| e: A.TypeGuard DO
			IF IsComCall(e, alias, "ID") THEN RETURN ComQ(alias, "cpAnyId", e.line, e.col) END;
			e.base := ComE(e.base, alias)
		| e: A.CallExpr DO
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "VALID") & (e.args.len = 1) THEN
				RETURN ComCall(alias, "cpValid", A.NewList(), e.line, e.col)
			ELSIF IsComCall(e, alias, "ID") THEN
				RETURN ComQ(alias, "cpAnyId", e.line, e.col)
			END;
			FOR i := 0 TO e.args.len - 1 DO e.args.Set(i, ComE(e.args.Get(i)(A.Expr), alias)) END;
			e.callee := ComE(e.callee, alias)
		| e: A.BinOp DO
			IF ((e.op^ = "=") OR (e.op^ = "#")) & (IsComCall(e.left, alias, "ID") OR IsComCall(e.right, alias, "ID")) THEN
				IF IsComCall(e.left, alias, "ID") THEN other := e.right ELSE other := e.left END;
				IF IsComCall(other, alias, "ID") THEN other := ComQ(alias, "cpAnyId", e.line, e.col)
				ELSE other := ComE(other, alias)
				END;
				l := A.NewList(); l.Add(other);
				c := ComCall(alias, "cpSameId", l, e.line, e.col);
				IF e.op^ = "#" THEN RETURN Not(c) END;
				RETURN c
			END;
			e.left := ComE(e.left, alias); e.right := ComE(e.right, alias)
		| e: A.UnOp DO e.operand := ComE(e.operand, alias)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); se.first := ComE(se.first, alias); se.last := ComE(se.last, alias)
			END
		ELSE
		END;
		RETURN e
	END ComE;

	PROCEDURE ComS (s: A.Stmt; alias: Str);
		VAR i: INTEGER; br: A.IfBranch;
	BEGIN
		WITH s: A.Assign DO s.target := ComE(s.target, alias); s.value := ComE(s.value, alias)
		| s: A.CallStmt DO
			FOR i := 0 TO s.args.len - 1 DO s.args.Set(i, ComE(s.args.Get(i)(A.Expr), alias)) END
		| s: A.Assert DO s.cond := ComE(s.cond, alias)
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(i)(A.IfBranch); br.cond := ComE(br.cond, alias); ComList(br.body, alias)
			END;
			ComList(s.elseBody, alias)
		| s: A.Case DO
			s.expr := ComE(s.expr, alias);
			FOR i := 0 TO s.branches.len - 1 DO ComList(s.branches.Get(i)(A.CaseBranch).body, alias) END;
			ComList(s.elseBody, alias)
		| s: A.While DO s.cond := ComE(s.cond, alias); ComList(s.body, alias)
		| s: A.Repeat DO s.cond := ComE(s.cond, alias); ComList(s.body, alias)
		| s: A.For DO s.start := ComE(s.start, alias); s.end := ComE(s.end, alias); ComList(s.body, alias)
		| s: A.Return DO s.value := ComE(s.value, alias)
		ELSE
		END
	END ComS;

	PROCEDURE ComList (l: A.List; alias: Str);
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO ComS(l.Get(i)(A.Stmt), alias) END
	END ComList;

	PROCEDURE ComProc (pd: A.ProcDecl; alias: Str);
		VAR i: INTEGER;
	BEGIN
		ComList(pd.body, alias);
		FOR i := 0 TO pd.nested.len - 1 DO ComProc(pd.nested.Get(i)(A.ProcDecl), alias) END
	END ComProc;

	PROCEDURE LowerCom* (m: A.Module);
	(** Встроенные функции COM компилятора BlackBox (VALID, COM.ID) — в вызовы/переменные заглушки COM
		с неизвестным значением (tests/cp_real/stubs/COM.def); только если модуль импортирует COM. *)
		VAR i: INTEGER; alias: Str;
	BEGIN
		IF m.importReals = NIL THEN RETURN END;
		i := m.importReals.Index("COM"); IF i < 0 THEN RETURN END;
		alias := m.importAliases.Get(i);
		FOR i := 0 TO m.procs.len - 1 DO ComProc(m.procs.Get(i)(A.ProcDecl), alias) END;
		ComList(m.body, alias)
	END LowerCom;

	(* --- функции-предикаты с параметрами-записями в ASSERT: подстановка тела ------- *)

	PROCEDURE CopyE (e: A.Expr; params: A.Names; args: A.List): A.Expr;
	(* копия e, параметр params[i] -> args[i] *)
		VAR i: INTEGER; id: A.Ident; f: A.Field; ix: A.Index; d: A.Deref; g: A.TypeGuard; ce: A.CallExpr;
			bo: A.BinOp; uo: A.UnOp; sl: A.SetLit; se, se2: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Ident DO
			i := params.Index(e.name^);
			IF i >= 0 THEN RETURN args.Get(i)(A.Expr) END;
			IF e IS A.TypeRef THEN RETURN A.NewTypeRef(e.name, e(A.TypeRef).type, e.line, e.col) END;
			id := A.NewIdent(e.name, e.line, e.col); RETURN id
		| e: A.Field DO NEW(f); f^ := e^; f.base := CopyE(e.base, params, args); RETURN f
		| e: A.Index DO NEW(ix); ix^ := e^; ix.base := CopyE(e.base, params, args); ix.index := CopyE(e.index, params, args); RETURN ix
		| e: A.Deref DO NEW(d); d^ := e^; d.base := CopyE(e.base, params, args); RETURN d
		| e: A.TypeGuard DO NEW(g); g^ := e^; g.base := CopyE(e.base, params, args); RETURN g
		| e: A.CallExpr DO
			NEW(ce); ce^ := e^; ce.callee := CopyE(e.callee, params, args); ce.args := A.NewList();
			FOR i := 0 TO e.args.len - 1 DO ce.args.Add(CopyE(e.args.Get(i)(A.Expr), params, args)) END;
			RETURN ce
		| e: A.BinOp DO NEW(bo); bo^ := e^; bo.left := CopyE(e.left, params, args); bo.right := CopyE(e.right, params, args); RETURN bo
		| e: A.UnOp DO NEW(uo); uo^ := e^; uo.operand := CopyE(e.operand, params, args); RETURN uo
		| e: A.SetLit DO
			NEW(sl); sl^ := e^; sl.elements := A.NewList();
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); NEW(se2);
				se2.first := CopyE(se.first, params, args); se2.last := CopyE(se.last, params, args);
				sl.elements.Add(se2)
			END;
			RETURN sl
		ELSE RETURN e
		END
	END CopyE;

	PROCEDURE IsRecordName (m: A.Module; t: A.TypeExpr): BOOLEAN;
		VAR i: INTEGER; td: A.TypeDecl;
	BEGIN
		IF ~(t IS A.NamedType) THEN RETURN FALSE END;
		FOR i := 0 TO m.types.len - 1 DO
			td := m.types.Get(i)(A.TypeDecl);
			IF (td.name^ = t(A.NamedType).name^) & (td.type IS A.RecordType) THEN RETURN TRUE END
		END;
		RETURN FALSE
	END IsRecordName;

	PROCEDURE PredicateOf (m: A.Module; pd: A.ProcDecl): BOOLEAN;
	(* FUNCTION P(...): BOOLEAN; BEGIN RETURN e END без локальных и VAR/OUT, хотя бы один параметр — запись модуля *)
		VAR i: INTEGER; rec: BOOLEAN; prm: A.Param;
	BEGIN
		IF (pd.returnType = NIL) OR ~(pd.returnType IS A.NamedType) OR (pd.returnType(A.NamedType).name^ # "BOOLEAN")
			OR (pd.body.len # 1) OR ~(pd.body.Get(0) IS A.Return) OR (pd.vars.len # 0) OR (pd.nested.len # 0) THEN
			RETURN FALSE
		END;
		rec := FALSE;
		FOR i := 0 TO pd.params.len - 1 DO
			prm := pd.params.Get(i)(A.Param);
			IF prm.byVar THEN RETURN FALSE END;
			IF IsRecordName(m, prm.type) THEN rec := TRUE END
		END;
		RETURN rec
	END PredicateOf;

	PROCEDURE^ ExpandE (m: A.Module; e: A.Expr; depth: INTEGER): A.Expr;

	PROCEDURE ExpandCall (m: A.Module; e: A.CallExpr; depth: INTEGER): A.Expr;
		VAR i: INTEGER; pd: A.ProcDecl; params: A.Names;
	BEGIN
		IF (depth > 8) OR ~(e.callee IS A.Ident) THEN RETURN e END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF (pd.name^ = e.callee(A.Ident).name^) & (pd.params.len = e.args.len) & PredicateOf(m, pd) THEN
				params := A.NewNames();
				FOR i := 0 TO pd.params.len - 1 DO params.Add(pd.params.Get(i)(A.Param).name) END;
				RETURN ExpandE(m, CopyE(pd.body.Get(0)(A.Return).value, params, e.args), depth + 1)
			END
		END;
		RETURN e
	END ExpandCall;

	PROCEDURE ExpandE (m: A.Module; e: A.Expr; depth: INTEGER): A.Expr;
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO e.args.Set(i, ExpandE(m, e.args.Get(i)(A.Expr), depth)) END;
			RETURN ExpandCall(m, e, depth)
		| e: A.BinOp DO e.left := ExpandE(m, e.left, depth); e.right := ExpandE(m, e.right, depth)
		| e: A.UnOp DO e.operand := ExpandE(m, e.operand, depth)
		ELSE
		END;
		RETURN e
	END ExpandE;

	PROCEDURE ExpandList (m: A.Module; l: A.List);
		VAR i: INTEGER; x: ANYPTR;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			x := l.Get(i);
			IF (x IS A.Assert) & (x(A.Assert).trap # NIL) THEN x(A.Assert).cond := ExpandE(m, x(A.Assert).cond, 0) END
		END
	END ExpandList;

	PROCEDURE ExpandPredicates* (m: A.Module);
	(** ASSERT(P(x), n) с кодом, P — предикат с параметром-записью (helper-ы спецификаций берут только
		скаляры и массивы): вызов заменяется телом P (ADR 0012). Только ASSERT верхнего уровня тела. *)
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO m.procs.len - 1 DO ExpandList(m, m.procs.Get(i)(A.ProcDecl).body) END
	END ExpandPredicates;

	(* --- --safety: коды трапов из выражения в поле code --------------------- *)

	PROCEDURE^ StripList (l: A.List);

	PROCEDURE StripS (s: A.Stmt);
		VAR i: INTEGER;
	BEGIN
		WITH s: A.Assert DO
			IF (s.trap # NIL) & (s.trap IS A.IntLit) & (s.trap(A.IntLit).value > 0) & (s.trap(A.IntLit).value < 10000) THEN
				s.code := SHORT(s.trap(A.IntLit).value)
			END;
			s.trap := NIL
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO StripList(s.branches.Get(i)(A.IfBranch).body) END;
			StripList(s.elseBody)
		| s: A.Case DO
			FOR i := 0 TO s.branches.len - 1 DO StripList(s.branches.Get(i)(A.CaseBranch).body) END;
			StripList(s.elseBody)
		| s: A.While DO StripList(s.body)
		| s: A.Repeat DO StripList(s.body)
		| s: A.For DO StripList(s.body)
		ELSE
		END
	END StripS;

	PROCEDURE StripList (l: A.List);
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO StripS(l.Get(i)(A.Stmt)) END
	END StripList;

	PROCEDURE StripProc (pd: A.ProcDecl);
		VAR i: INTEGER;
	BEGIN
		StripList(pd.body);
		FOR i := 0 TO pd.nested.len - 1 DO StripProc(pd.nested.Get(i)(A.ProcDecl)) END
	END StripProc;

	PROCEDURE StripCodes* (m: A.Module);
	(** --safety на CP: ASSERT(c, n) — код в Assert.code, trap = NIL; роли по кодам не проверяются
		(каждый ASSERT — проверка, ведущее предусловие процедуры — допущение, ObvVc) *)
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO m.procs.len - 1 DO StripProc(m.procs.Get(i)(A.ProcDecl)) END;
		StripList(m.body)
	END StripCodes;

	(* --- o7: CASE по типам (TASK.md 7, открытая задача 20) ---------------- *)

	PROCEDURE VarType (sc: Scope; m: A.Module; IN name: ARRAY OF CHAR): A.TypeExpr;
	(* объявленный тип переменной/параметра name в видимой области; NIL — не найдено *)
		VAR i: INTEGER; x: ANYPTR;
	BEGIN
		WHILE sc # NIL DO
			FOR i := 0 TO sc.pd.params.len - 1 DO
				x := sc.pd.params.Get(i);
				IF (x IS A.Param) & (x(A.Param).name^ = name) THEN RETURN x(A.Param).type END
			END;
			IF sc.pd.vars # NIL THEN
				FOR i := 0 TO sc.pd.vars.len - 1 DO
					x := sc.pd.vars.Get(i);
					IF (x IS A.VarDecl) & (x(A.VarDecl).name^ = name) THEN RETURN x(A.VarDecl).type END
				END
			END;
			sc := sc.up
		END;
		IF m.vars # NIL THEN
			FOR i := 0 TO m.vars.len - 1 DO
				x := m.vars.Get(i);
				IF (x IS A.VarDecl) & (x(A.VarDecl).name^ = name) THEN RETURN x(A.VarDecl).type END
			END
		END;
		RETURN NIL
	END VarType;

	PROCEDURE LocalType (sc: Scope; m: A.Module; IN name: ARRAY OF CHAR): A.TypeExpr;
		VAR t: A.TypeExpr;
	BEGIN
		WHILE sc # NIL DO t := FindType(sc.pd.types, name); IF t # NIL THEN RETURN t END; sc := sc.up END;
		RETURN FindType(m.types, name)
	END LocalType;

	PROCEDURE Builtin (IN n: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (n = "INTEGER") OR (n = "CHAR") OR (n = "BYTE") OR (n = "BOOLEAN") OR (n = "SET") OR (n = "REAL")
			OR (n = "LONGINT") OR (n = "SHORTINT") OR (n = "LONGREAL") OR (n = "SHORTCHAR")
	END Builtin;

	PROCEDURE HasDot (IN n: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (n[i] # 0X) & (n[i] # ".") DO INC(i) END;
		RETURN n[i] = "."
	END HasDot;

	PROCEDURE IsTypeCase (s: A.Case; sc: Scope; m: A.Module): BOOLEAN;
	(* CASE v OF T1: ... | T2: ... END: v — имя переменной, каждая метка — одно имя без диапазона; хотя бы одна метка —
		тип своего модуля, или метки импортные (M.T), а v объявлена не встроенным типом (указатель/запись) *)
		VAR i, j: INTEGER; br: A.CaseBranch; lab: A.CaseLabel; any, qual: BOOLEAN; vt: A.TypeExpr; t: A.TypeExpr;
	BEGIN
		IF ~(s.expr IS A.Ident) OR (s.branches.len = 0) THEN RETURN FALSE END;
		any := FALSE; qual := FALSE;
		FOR i := 0 TO s.branches.len - 1 DO
			br := s.branches.Get(i)(A.CaseBranch);
			FOR j := 0 TO br.labels.len - 1 DO
				lab := br.labels.Get(j)(A.CaseLabel);
				IF (lab.end # NIL) OR ~(lab.start IS A.Ident) THEN RETURN FALSE END;
				IF br.labels.len # 1 THEN RETURN FALSE END;
				t := LocalType(sc, m, lab.start(A.Ident).name^);
				IF t # NIL THEN any := TRUE
				ELSIF HasDot(lab.start(A.Ident).name^) THEN qual := TRUE
				END
			END
		END;
		IF any THEN RETURN TRUE END;
		IF qual THEN
			vt := VarType(sc, m, s.expr(A.Ident).name^);
			RETURN (vt # NIL) & ~((vt IS A.NamedType) & Builtin(vt(A.NamedType).name^))
		END;
		RETURN FALSE
	END IsTypeCase;

	PROCEDURE TcList (l: A.List; sc: Scope; m: A.Module);
		VAR i, j: INTEGER; s: A.Stmt; br: A.IfBranch; w: A.With; wb: A.WithBranch; cb: A.CaseBranch;
			c: Ctx; out: A.List; v: A.Ident;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i)(A.Stmt);
			WITH s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO br := s.branches.Get(j)(A.IfBranch); TcList(br.body, sc, m) END;
				TcList(s.elseBody, sc, m)
			| s: A.While DO TcList(s.body, sc, m)
			| s: A.Repeat DO TcList(s.body, sc, m)
			| s: A.For DO TcList(s.body, sc, m)
			| s: A.Case DO
				FOR j := 0 TO s.branches.len - 1 DO TcList(s.branches.Get(j)(A.CaseBranch).body, sc, m) END;
				TcList(s.elseBody, sc, m);
				IF IsTypeCase(s, sc, m) THEN
					v := s.expr(A.Ident);
					NEW(w); A.SetPos(w, s.line, s.col); w.branches := A.NewList(); w.hasElse := FALSE; w.elseBody := A.NewList();
					FOR j := 0 TO s.branches.len - 1 DO
						cb := s.branches.Get(j)(A.CaseBranch);
						NEW(wb); wb.var := A.NewIdent(v.name, v.line, v.col);
						wb.typeName := cb.labels.Get(0)(A.CaseLabel).start(A.Ident).name; wb.body := cb.body;
						w.branches.Add(wb)
					END;
					c := NewCtx(A.NewList()); out := A.NewList(); c.Stmt(w, out);
					l.Set(i, out.Get(0))
				END
			ELSE
			END
		END
	END TcList;

	PROCEDURE TcProc (pd: A.ProcDecl; up: Scope; m: A.Module);
		VAR sc: Scope; i: INTEGER;
	BEGIN
		NEW(sc); sc.pd := pd; sc.up := up;
		TcList(pd.body, sc, m);
		IF pd.nested # NIL THEN
			FOR i := 0 TO pd.nested.len - 1 DO TcProc(pd.nested.Get(i)(A.ProcDecl), sc, m) END
		END
	END TcProc;

	PROCEDURE LowerTypeCase* (m: A.Module);
	(** Oberon-07: CASE v OF T1: S1 | T2: S2 END по типам — как WITH в CP: IF v IS T1 THEN S1[v := v(T1)] ELSIF ...
		ELSE ASSERT(FALSE) END (ни одна метка не подошла — трап). Метка — одно имя типа на ветвь. *)
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO m.procs.len - 1 DO TcProc(m.procs.Get(i)(A.ProcDecl), NIL, m) END;
		TcList(m.body, NIL, m)
	END LowerTypeCase;

END ObvCpLower.
