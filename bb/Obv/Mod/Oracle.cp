MODULE ObvOracle;
(** SMT-оракул и сертификатор (proof_oracle.py, M7). Отдельно от ядра: оракул
	запускает z3 на листе доказательства, сертификатор превращает ответ unsat
	в именованную замкнутую лемму вида forall xs. (H1 & ... & Hn) -> G и
	заменяет листья Smt/SmtClaim агента структурными OracleLemma/OracleClaim;
	затем ObvKernel проверяет переписанный терм. Сертификатор — в TCB (он
	добавляет только проверенные оракулом леммы). z3 — сеанс ObvSmt.Solver:
	(reset) и скрипт, как run_smt2 в отдельном процессе. *)

	IMPORT ObvStr, ObvMap, ObvSmt, F := ObvFol, P := ObvProof, K := ObvKernel, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Builder = ObvStr.Builder;
		Map = ObvMap.Map;

		Oracle* = POINTER TO RECORD	(** SmtOracle *)
			timeoutMs-: INTEGER;
			solver: ObvSmt.Solver;
			smtChecks-: INTEGER;
			smtLog-: A.Names
		END;

		Certification* = POINTER TO RECORD
			proof-: P.Term;	(** структурный терм *)
			lemmas-: Map;	(** имя -> F.Expr *)
			smtChecks-: INTEGER;
			smtLog-: A.Names
		END;

		Certifier* = POINTER TO RECORD	(** ProofCertifier *)
			defs: Map;
			oracle: Oracle;
			lemmas: Map;
			counter: INTEGER;
			used: Map
		END;

	PROCEDURE NewOracle* (solver: ObvSmt.Solver; timeoutMs: INTEGER): Oracle;
		VAR o: Oracle;
	BEGIN
		NEW(o); o.solver := solver; o.timeoutMs := timeoutMs; o.smtChecks := 0; o.smtLog := A.NewNames();
		RETURN o
	END NewOracle;

	PROCEDURE OErr (msg: Str);
	BEGIN
		F.Raise(F.oracleError, msg)
	END OErr;

	PROCEDURE Short (e: F.Expr): Str;
	(* _short(expr, 160) *)
		VAR t: Str;
	BEGIN
		t := F.ExprStr(e);
		IF ObvStr.Len(t^) > 160 THEN t := F.Cat(ObvStr.Sub(t^, 0, 157)^, "...", "", "") END;
		RETURN t
	END Short;

	PROCEDURE Collapse (t: Str): Str;
	(* " ".join(t.split()) *)
		VAR s: Builder; i: INTEGER; gap: BOOLEAN;
	BEGIN
		s := ObvStr.NewBuilder(); i := 0; gap := FALSE;
		WHILE t[i] # 0X DO
			IF ObvStr.IsSpace(t[i]) THEN gap := TRUE
			ELSE
				IF gap & (s.len > 0) THEN s.Char(" ") END;
				gap := FALSE; s.Char(t[i])
			END;
			INC(i)
		END;
		RETURN s.Done()
	END Collapse;

	PROCEDURE FirstLine (t: Str): Str;
	(* stdout.strip().splitlines()[0].strip() или "" *)
		VAR i, j: INTEGER;
	BEGIN
		i := 0; WHILE ObvStr.IsSpace(t[i]) DO INC(i) END;
		j := i; WHILE (t[j] # 0X) & ~ObvStr.IsLineBreak(t[j]) DO INC(j) END;
		WHILE (j > i) & ObvStr.IsSpace(t[j - 1]) DO DEC(j) END;
		RETURN ObvStr.Sub(t^, i, j - i)
	END FirstLine;

	PROCEDURE ReasonOf (t: Str): Str;
	(* re.search(r":reason-unknown\s+\"?([^\s)\"]+)\"?", t).group(1) или NIL *)
		VAR i, j, k: INTEGER; pat: ARRAY 20 OF CHAR;
	BEGIN
		pat := ":reason-unknown"; i := 0;
		WHILE t[i] # 0X DO
			k := 0; WHILE (pat[k] # 0X) & (t[i + k] = pat[k]) DO INC(k) END;
			IF pat[k] = 0X THEN
				j := i + k;
				IF ObvStr.IsSpace(t[j]) THEN
					WHILE ObvStr.IsSpace(t[j]) DO INC(j) END;
					IF t[j] = '"' THEN INC(j) END;
					k := j; WHILE (t[k] # 0X) & ~ObvStr.IsSpace(t[k]) & (t[k] # ")") & (t[k] # '"') DO INC(k) END;
					IF k > j THEN RETURN ObvStr.Sub(t^, j, k - j) END
				END
			END;
			INC(i)
		END;
		RETURN NIL
	END ReasonOf;

	PROCEDURE (o: Oracle) Run (script: Str): Str, NEW;
		VAR text: Str; st, saved: INTEGER;
	BEGIN
		saved := o.solver.timeoutMs; o.solver.timeoutMs := o.timeoutMs;
		st := o.solver.RunText(script, text);
		o.solver.timeoutMs := saved;
		RETURN text
	END Run;

	PROCEDURE (o: Oracle) RunSmt (formulas: A.List; goal: F.Expr; variables: Map; OUT status, model, reason: Str), NEW;
	(* SmtOracle._run_smt *)
		VAR free, fv, nameMap, used: Map; i, j, counter: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; vs, sort: Str;
			names: A.Names; base, cand, text, first, out: Str; s, lines: Builder; all: A.List; srt: Str;
	BEGIN
		status := NIL; model := NIL; reason := NIL;
		free := ObvMap.New();
		all := formulas.Copy(); all.Add(goal);
		FOR i := 0 TO all.len - 1 DO
			fv := F.FreeVars(all.Get(i)(F.Expr)); IF fv = NIL THEN RETURN END;
			FOR j := 0 TO fv.Slots() - 1 DO
				IF fv.At(j, k, v, x) THEN
					sort := v(F.Box).s; vs := F.GetS(variables, k^);
					IF vs = NIL THEN OErr(F.Msg("undeclared variable ", k^, "")); RETURN END;
					IF vs^ # sort^ THEN
						s := ObvStr.NewBuilder(); s.Add("variable "); s.Repr(k^); s.Add(" has sort "); s.AddStr(sort);
						s.Add(", context says "); s.AddStr(vs); OErr(s.Done()); RETURN
					END;
					IF (F.GetS(free, k^) # NIL) & (F.GetS(free, k^)^ # sort^) THEN OErr(F.Msg("conflicting sorts for variable ", k^, "")); RETURN END;
					F.PutS(free, k^, sort)
				END
			END
		END;
		names := A.NewNames();
		FOR j := 0 TO free.Slots() - 1 DO IF free.At(j, k, v, x) THEN names.Add(ObvStr.New(k^)) END END;
		ObvSmt.SortNames(names);
		used := ObvMap.New(); nameMap := ObvMap.New();
		FOR i := 0 TO names.len - 1 DO
			base := F.Sanitized("v_", names.Get(i)^); cand := base; counter := 1;
			WHILE used.Has(cand^) DO
				s := ObvStr.NewBuilder(); s.AddStr(base); s.Char("_"); s.Int(counter); cand := s.Done(); INC(counter)
			END;
			used.Put(cand^, NIL); F.PutS(nameMap, names.Get(i)^, cand)
		END;
		lines := ObvStr.NewBuilder();
		lines.Add("(set-logic ALL)"); lines.Char(0AX);
		lines.Add("(set-option :produce-models true)"); lines.Char(0AX);
		lines.Add("(set-option :timeout "); lines.Int(o.timeoutMs); lines.Char(")"); lines.Char(0AX);
		FOR i := 0 TO names.len - 1 DO
			srt := F.SmtSort(F.GetS(free, names.Get(i)^)); IF srt = NIL THEN RETURN END;
			lines.Add("(declare-const "); lines.AddStr(F.GetS(nameMap, names.Get(i)^)); lines.Char(" "); lines.AddStr(srt);
			lines.Char(")"); lines.Char(0AX)
		END;
		lines.Add("(declare-fun len ((Array Int Int)) Int)"); lines.Char(0AX);
		FOR i := 0 TO formulas.len - 1 DO
			text := F.SmtOfExpr(formulas.Get(i)(F.Expr), nameMap);
			IF text = NIL THEN
				IF F.errKind = F.valueError THEN
					s := ObvStr.NewBuilder(); s.Add("cannot encode formula for SMT: "); s.AddStr(F.errMsg); F.Clear; OErr(s.Done())
				END;
				RETURN
			END;
			IF text^ # "true" THEN lines.Add("(assert "); lines.AddStr(text); lines.Char(")"); lines.Char(0AX) END
		END;
		text := F.SmtOfExpr(goal, nameMap);
		IF text = NIL THEN
			IF F.errKind = F.valueError THEN
				s := ObvStr.NewBuilder(); s.Add("cannot encode goal for SMT: "); s.AddStr(F.errMsg); F.Clear; OErr(s.Done())
			END;
			RETURN
		END;
		lines.Add("(assert (not "); lines.AddStr(text); lines.Add("))"); lines.Char(0AX);
		lines.Add("(check-sat)"); lines.Char(0AX);
		text := lines.Done();
		out := o.Run(text); first := FirstLine(out);
		IF first^ = "unsat" THEN status := ObvStr.New("unsat"); model := ObvStr.New(""); reason := ObvStr.New(""); RETURN END;
		IF first^ = "sat" THEN
			out := o.Run(F.Cat(text^, "(get-model)", 0AX, ""));
			status := ObvStr.New("sat"); model := Collapse(out); reason := ObvStr.New(""); RETURN
		END;
		out := o.Run(F.Cat(text^, "(get-info :reason-unknown)", 0AX, ""));
		reason := ReasonOf(out);
		IF reason = NIL THEN
			IF first^ # "" THEN reason := first ELSE reason := ObvStr.New("unknown") END
		END;
		status := ObvStr.New("unknown"); model := ObvStr.New("")
	END RunSmt;

	PROCEDURE (o: Oracle) CheckFormulas* (formulas: A.List; goal: F.Expr; variables: Map), NEW;
	(** SmtOracle.check_formulas: OracleError, если z3 не ответил unsat *)
		VAR status, model, reason: Str; s: Builder;
	BEGIN
		IF ~F.Ok() THEN RETURN END;
		o.RunSmt(formulas, goal, variables, status, model, reason);
		IF status = NIL THEN RETURN END;
		INC(o.smtChecks);
		s := ObvStr.NewBuilder(); s.Add("SMT goal "); s.AddStr(Short(goal)); s.Add(": "); s.AddStr(status);
		IF reason^ # "" THEN s.Add(" ("); s.AddStr(reason); s.Char(")") END;
		o.smtLog.Add(s.Done());
		IF status^ = "unsat" THEN RETURN END;
		s := ObvStr.NewBuilder();
		IF status^ = "sat" THEN
			s.Add("SMT step failed: counterexample (sat)"); IF model^ # "" THEN s.Add(" model: "); s.AddStr(model) END
		ELSE
			s.Add("SMT step failed: unknown"); IF reason^ # "" THEN s.Add(": "); s.AddStr(reason) END
		END;
		OErr(s.Done())
	END CheckFormulas;

	(* --- сертификатор ----------------------------------------------------- *)

	PROCEDURE NewCertifier* (defs: A.List; oracle: Oracle): Certifier;
	(** ProofCertifier(definitions, oracle); NIL — неверные определения *)
		VAR c: Certifier; m: Map;
	BEGIN
		m := F.ValidateDefinitions(defs); IF m = NIL THEN RETURN NIL END;
		NEW(c); c.defs := m; c.oracle := oracle; c.lemmas := ObvMap.New(); c.counter := 0; c.used := ObvMap.New();
		RETURN c
	END NewCertifier;

	PROCEDURE SelectFormulas* (ctx: K.Context; using: A.Names; OUT names: A.Names; OUT formulas: A.List);
	(** select_formulas: using = NIL — весь контекст *)
		VAR j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		names := A.NewNames(); formulas := A.NewList();
		IF using = NIL THEN
			FOR j := 0 TO ctx.formulas.Slots() - 1 DO
				IF ctx.formulas.At(j, k, v, x) THEN names.Add(ObvStr.New(k^)); formulas.Add(v) END
			END
		ELSE
			FOR j := 0 TO using.len - 1 DO
				v := ctx.formulas.Get(using.Get(j)^);
				IF v = NIL THEN F.Raise(F.kernelError, F.Msg("unknown hypothesis ", using.Get(j)^, " in SMT step")); RETURN END;
				names.Add(using.Get(j)); formulas.Add(v)
			END
		END
	END SelectFormulas;

	PROCEDURE (c: Certifier) FreshLemmaName (ctx: K.Context): Str, NEW;
		VAR s: Builder; name: Str;
	BEGIN
		LOOP
			INC(c.counter);
			s := ObvStr.NewBuilder(); s.Add("oracle_lemma_"); s.Int(c.counter); name := s.Done();
			IF ~c.lemmas.Has(name^) & ~ctx.formulas.Has(name^) & ~ctx.variables.Has(name^) & ~c.used.Has(name^) THEN
				c.used.Put(name^, NIL); RETURN name
			END
		END
	END FreshLemmaName;

	PROCEDURE (c: Certifier) MakeLemma (ctx: K.Context; names: A.Names; formulas: A.List; goal: F.Expr;
		OUT lname: Str; OUT terms: F.Exprs), NEW;
		VAR free, fv: Map; all: A.List; i, j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; sort, vs: Str; s: Builder;
			sorted: A.Names; tl: A.List; lemma: F.Expr;
	BEGIN
		lname := NIL; terms := NIL;
		free := ObvMap.New(); all := formulas.Copy(); all.Add(goal);
		FOR i := 0 TO all.len - 1 DO
			fv := F.FreeVars(all.Get(i)(F.Expr)); IF fv = NIL THEN RETURN END;
			FOR j := 0 TO fv.Slots() - 1 DO
				IF fv.At(j, k, v, x) THEN
					sort := v(F.Box).s; vs := F.GetS(ctx.variables, k^);
					IF vs = NIL THEN F.Raise(F.kernelError, F.Msg("undeclared variable ", k^, "")); RETURN END;
					IF vs^ # sort^ THEN
						s := ObvStr.NewBuilder(); s.Add("variable "); s.Repr(k^); s.Add(" has sort "); s.AddStr(sort);
						s.Add(", context says "); s.AddStr(vs); F.Raise(F.kernelError, s.Done()); RETURN
					END;
					IF (F.GetS(free, k^) # NIL) & (F.GetS(free, k^)^ # sort^) THEN
						F.Raise(F.kernelError, F.Msg("conflicting sorts for variable ", k^, "")); RETURN
					END;
					F.PutS(free, k^, sort)
				END
			END
		END;
		sorted := A.NewNames();
		FOR j := 0 TO free.Slots() - 1 DO IF free.At(j, k, v, x) THEN sorted.Add(ObvStr.New(k^)) END END;
		ObvSmt.SortNames(sorted);
		tl := A.NewList();
		FOR i := 0 TO sorted.len - 1 DO tl.Add(F.NewVar(sorted.Get(i), F.GetS(free, sorted.Get(i)^))) END;
		lemma := F.Implies(K.OracleAntecedent(formulas), goal);
		FOR i := sorted.len - 1 TO 0 BY -1 DO lemma := F.Forall(F.NewVar(sorted.Get(i), F.GetS(free, sorted.Get(i)^)), lemma) END;
		IF ~F.TypecheckFormula(lemma, ctx.variables, NIL) THEN RETURN END;
		lname := c.FreshLemmaName(ctx);
		c.lemmas.Put(lname^, lemma);
		terms := F.ArgsOf(tl)
	END MakeLemma;

	PROCEDURE (c: Certifier) OracleLeaf (ctx: K.Context; goal: F.Expr; using: A.Names;
		OUT lname: Str; OUT terms: F.Exprs; OUT hyps: A.Names), NEW;
		VAR formulas: A.List;
	BEGIN
		lname := NIL; terms := NIL;
		SelectFormulas(ctx, using, hyps, formulas); IF ~F.Ok() THEN RETURN END;
		c.oracle.CheckFormulas(formulas, goal, ctx.variables); IF ~F.Ok() THEN RETURN END;
		c.MakeLemma(ctx, hyps, formulas, goal, lname, terms)
	END OracleLeaf;

	PROCEDURE^ (c: Certifier) Rewrite (p: P.Term; ctx: K.Context; goal: F.Expr): P.Term, NEW;

	PROCEDURE (c: Certifier) RewriteInduction (p: P.Induction; ctx: K.Context; goal: F.Expr): P.Term, NEW;
		VAR q: F.Quant; body, domain, phi, baseGoal, ih, dom, stepGoal: F.Expr; dn: Str; kv: F.Var; cs: K.Context;
			base, step: P.Term;
	BEGIN
		IF ~F.IsForall(goal) THEN F.RaiseS(F.kernelError, "Induction requires a forall goal"); RETURN NIL END;
		q := goal(F.Quant);
		IF q.var.sort^ # "Int" THEN F.RaiseS(F.kernelError, "Induction is only supported for INTEGER variables"); RETURN NIL END;
		body := q.body;
		IF ~F.IsApp(body, "=>", 2) THEN
			F.RaiseS(F.kernelError, "Induction requires a goal of the form forall n:INT. (n >= 0) -> P(n)"); RETURN NIL
		END;
		domain := body(F.App).args[0]; phi := body(F.App).args[1];
		IF ~K.IsNonnegDomain(domain, q.var.name^) THEN
			F.RaiseS(F.kernelError, "Induction requires the antecedent to be n >= 0 (or 0 <= n)"); RETURN NIL
		END;
		baseGoal := F.Subst(phi, F.Single(q.var.name^, F.NewInt(0))); IF baseGoal = NIL THEN RETURN NIL END;
		IF ~F.TypecheckFormula(baseGoal, ctx.variables, NIL) THEN RETURN NIL END;
		base := c.Rewrite(p.base, ctx, baseGoal); IF base = NIL THEN RETURN NIL END;
		IF ~K.RequireFreshConstant(p.fresh, ctx, goal) THEN RETURN NIL END;
		IF p.ihName^ = "" THEN F.RaiseS(F.kernelError, "Induction needs a non-empty induction-hypothesis name"); RETURN NIL END;
		dn := F.Cat(p.ihName^, "_domain", "", "");
		IF ctx.formulas.Has(p.ihName^) OR ctx.formulas.Has(dn^) THEN
			F.Raise(F.kernelError, F.Msg("induction hypothesis name ", p.ihName^, " is already in use")); RETURN NIL
		END;
		kv := F.NewVar(p.fresh, F.intS);
		cs := ctx.Clone(); F.PutS(cs.variables, p.fresh^, F.intS);
		ih := F.Subst(phi, F.Single(q.var.name^, kv)); IF ih = NIL THEN RETURN NIL END;
		dom := F.Subst(domain, F.Single(q.var.name^, kv)); IF dom = NIL THEN RETURN NIL END;
		stepGoal := F.Subst(phi, F.Single(q.var.name^, F.App2("+", kv, F.NewInt(1), F.intS))); IF stepGoal = NIL THEN RETURN NIL END;
		IF ~F.TypecheckFormula(ih, cs.variables, NIL) THEN RETURN NIL END;
		IF ~F.TypecheckFormula(dom, cs.variables, NIL) THEN RETURN NIL END;
		IF ~F.TypecheckFormula(stepGoal, cs.variables, NIL) THEN RETURN NIL END;
		cs.formulas.Put(p.ihName^, ih); cs.formulas.Put(dn^, dom);
		step := c.Rewrite(p.step, cs, stepGoal); IF step = NIL THEN RETURN NIL END;
		RETURN P.NewInduction(p.fresh, p.ihName, base, step)
	END RewriteInduction;

	PROCEDURE (c: Certifier) Rewrite (p: P.Term; ctx: K.Context; goal: F.Expr): P.Term, NEW;
		VAR lname: Str; terms: F.Exprs; hyps: A.Names; q: F.Quant; c2: K.Context; newGoal, claim, formula: F.Expr;
			body, fp, newFp: P.Term; g: F.App; s: Builder;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		IF p IS P.Smt THEN
			c.OracleLeaf(ctx, goal, p(P.Smt).using, lname, terms, hyps); IF lname = NIL THEN RETURN NIL END;
			RETURN P.NewOracleLemma(lname, terms, hyps)
		ELSIF p IS P.ForallIntro THEN
			IF ~F.IsForall(goal) THEN F.RaiseS(F.kernelError, "ForallIntro requires a forall goal"); RETURN NIL END;
			q := goal(F.Quant);
			IF ~K.RequireFreshConstant(p(P.ForallIntro).name, ctx, goal) THEN RETURN NIL END;
			c2 := ctx.Clone(); F.PutS(c2.variables, p(P.ForallIntro).name^, q.var.sort);
			newGoal := F.Subst(q.body, F.Single(q.var.name^, F.NewVar(p(P.ForallIntro).name, q.var.sort)));
			IF newGoal = NIL THEN RETURN NIL END;
			IF ~F.TypecheckFormula(newGoal, c2.variables, NIL) THEN RETURN NIL END;
			body := c.Rewrite(p(P.ForallIntro).body, c2, newGoal); IF body = NIL THEN RETURN NIL END;
			RETURN P.NewForallIntro(p(P.ForallIntro).name, body)
		ELSIF p IS P.ImpliesIntro THEN
			IF ~F.IsApp(goal, "=>", 2) THEN F.RaiseS(F.kernelError, "ImpliesIntro requires an implication goal"); RETURN NIL END;
			g := goal(F.App);
			IF p(P.ImpliesIntro).name^ = "" THEN F.RaiseS(F.kernelError, "empty hypothesis name"); RETURN NIL END;
			IF ctx.formulas.Has(p(P.ImpliesIntro).name^) THEN
				F.Raise(F.kernelError, F.Msg("hypothesis ", p(P.ImpliesIntro).name^, " already exists")); RETURN NIL
			END;
			c2 := ctx.Clone(); c2.formulas.Put(p(P.ImpliesIntro).name^, g.args[0]);
			body := c.Rewrite(p(P.ImpliesIntro).body, c2, g.args[1]); IF body = NIL THEN RETURN NIL END;
			RETURN P.NewImpliesIntro(p(P.ImpliesIntro).name, body)
		ELSIF p IS P.Have THEN
			IF p(P.Have).name^ = "" THEN F.RaiseS(F.kernelError, "empty derived-hypothesis name"); RETURN NIL END;
			IF ctx.formulas.Has(p(P.Have).name^) THEN F.Raise(F.kernelError, F.Msg("hypothesis ", p(P.Have).name^, " already exists")); RETURN NIL END;
			fp := p(P.Have).fp;
			IF fp IS P.SmtClaim THEN
				claim := F.Unfold(fp(P.SmtClaim).formula, c.defs); IF claim = NIL THEN RETURN NIL END;
				IF ~F.TypecheckFormula(claim, ctx.variables, NIL) THEN RETURN NIL END;
				c.OracleLeaf(ctx, claim, fp(P.SmtClaim).using, lname, terms, hyps); IF lname = NIL THEN RETURN NIL END;
				newFp := P.NewOracleClaim(lname, terms, hyps); formula := claim
			ELSIF (fp IS P.OracleClaim) OR (fp IS P.ForallElim) OR (fp IS P.HypRef) THEN
				newFp := fp; formula := K.DeriveFormula(fp, ctx); IF formula = NIL THEN RETURN NIL END
			ELSE
				s := ObvStr.NewBuilder(); s.Add("expected a formula proof (SmtClaim/ForallElim/HypRef); got "); s.AddStr(P.ClassName(fp));
				F.Raise(F.kernelError, s.Done()); RETURN NIL
			END;
			c2 := ctx.Clone(); c2.formulas.Put(p(P.Have).name^, formula);
			body := c.Rewrite(p(P.Have).body, c2, goal); IF body = NIL THEN RETURN NIL END;
			RETURN P.NewHave(p(P.Have).name, newFp, body)
		ELSIF p IS P.Induction THEN RETURN c.RewriteInduction(p(P.Induction), ctx, goal)
		ELSIF (p IS P.Hyp) OR (p IS P.OracleLemma) THEN RETURN p
		END;
		s := ObvStr.NewBuilder(); s.Add("expected an agent proof term (Smt/ForallIntro/ImpliesIntro/Have/Induction); got ");
		s.AddStr(P.ClassName(p)); F.Raise(F.kernelError, s.Done()); RETURN NIL
	END Rewrite;

	PROCEDURE (c: Certifier) Certify* (p: P.Term; variables, assumptions: Map; goal: F.Expr): Certification, NEW;
	(** ProofCertifier.certify; NIL — ошибка в состоянии ObvFol *)
		VAR ctx: K.Context; g: F.Expr; structural: P.Term; r: Certification; j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		c.lemmas := ObvMap.New(); c.counter := 0;
		ctx := K.BuildInitialContext(variables, assumptions, c.defs); IF ctx = NIL THEN RETURN NIL END;
		c.used := ObvMap.New();
		F.AddKeys(ctx.variables, c.used); F.AddKeys(ctx.formulas, c.used); F.AddKeys(c.defs, c.used);
		g := F.Unfold(goal, c.defs); IF g = NIL THEN RETURN NIL END;
		IF ~F.TypecheckFormula(g, ctx.variables, NIL) THEN RETURN NIL END;
		structural := c.Rewrite(p, ctx, g); IF structural = NIL THEN RETURN NIL END;
		NEW(r); r.proof := structural; r.lemmas := F.CopyMap(c.lemmas); r.smtChecks := c.oracle.smtChecks;
		r.smtLog := A.NewNames();
		FOR j := 0 TO c.oracle.smtLog.len - 1 DO r.smtLog.Add(c.oracle.smtLog.Get(j)) END;
		RETURN r
	END Certify;

END ObvOracle.
