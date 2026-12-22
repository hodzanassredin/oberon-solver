MODULE ObvKernel;
(** Структурное ядро доказательств (proof_kernel.py, M7) — доверенная база
	(TCB.md, «ядро CP»). Проверяет только доказательные термы; SMT и z3 не
	импортирует и не вызывает. Факты SMT входят в контекст как именованные
	леммы (их добавляет сертификатор ObvOracle); ядро проверяет, что терм
	применяет лемму ровно в разрешённой ею форме:

		forall x1 ... xk. (H1 & ... & Hn) -> G

	Правила целей: Hyp, OracleLemma, ForallIntro, ImpliesIntro, Have, Induction
	(натуральная индукция для forall n: Int. (n >= 0) -> P(n)); формульные:
	ForallElim, OracleClaim, HypRef. Тексты ошибок — как str(exc) Python.
	Ошибки передаются через состояние ObvFol (ObvFol.Raise/Ok/Clear). *)

	IMPORT ObvStr, ObvMap, F := ObvFol, P := ObvProof, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;

		Context* = POINTER TO RECORD	(** KernelContext *)
			variables-: Map;	(** имя -> сорт (ObvFol.Box) *)
			formulas-: Map;	(** имя -> ObvFol.Expr, порядок вставки *)
			defs-: Map	(** имя -> ObvFol.Definition *)
		END;

		Result* = POINTER TO RECORD	(** KernelResult *)
			ok-: BOOLEAN;
			error-: Str
		END;

		Kernel* = POINTER TO RECORD	(** ProofKernel *)
			defs-: Map;
			maxNodes-: INTEGER
		END;

	PROCEDURE KErr (msg: Str);
	BEGIN
		F.Raise(F.kernelError, msg)
	END KErr;

	PROCEDURE KErrS (IN msg: ARRAY OF CHAR);
	BEGIN
		F.RaiseS(F.kernelError, msg)
	END KErrS;

	PROCEDURE (c: Context) Clone* (): Context, NEW;
		VAR r: Context;
	BEGIN
		NEW(r); r.variables := F.CopyMap(c.variables); r.formulas := F.CopyMap(c.formulas); r.defs := c.defs;
		RETURN r
	END Clone;

	PROCEDURE (c: Context) Formula* (IN name: ARRAY OF CHAR): F.Expr, NEW;
		VAR v: ANYPTR;
	BEGIN
		v := c.formulas.Get(name);
		IF v = NIL THEN RETURN NIL END;
		RETURN v(F.Expr)
	END Formula;

	PROCEDURE OracleAntecedent* (formulas: A.List): F.Expr;
	(** oracle_antecedent *)
	BEGIN
		IF formulas.len = 0 THEN RETURN F.NewBool(TRUE) END;
		IF formulas.len = 1 THEN RETURN formulas.Get(0)(F.Expr) END;
		RETURN F.NewApp(ObvStr.New("and"), F.ArgsOf(formulas), F.boolS)
	END OracleAntecedent;

	PROCEDURE BuildInitialContext* (variables, assumptions, defs: Map): Context;
	(** build_initial_context; NIL при ошибке *)
		VAR c: Context; j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; s: ObvStr.Builder; e: F.Expr;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		FOR j := 0 TO variables.Slots() - 1 DO
			IF variables.At(j, k, v, x) THEN
				IF k^ = "" THEN KErrS("empty variable name"); RETURN NIL END;
				IF ~F.IsSort(v(F.Box).s) THEN
					s := ObvStr.NewBuilder(); s.Add("variable "); s.Repr(k^); s.Add(" has unknown sort "); s.Repr(v(F.Box).s^);
					KErr(s.Done()); RETURN NIL
				END
			END
		END;
		NEW(c); c.variables := F.CopyMap(variables); c.formulas := ObvMap.New(); c.defs := defs;
		FOR j := 0 TO assumptions.Slots() - 1 DO
			IF assumptions.At(j, k, v, x) THEN
				IF k^ = "" THEN KErrS("empty hypothesis name"); RETURN NIL END;
				IF c.formulas.Has(k^) THEN KErr(F.Msg("duplicate hypothesis ", k^, "")); RETURN NIL END;
				e := F.Unfold(v(F.Expr), defs); IF e = NIL THEN RETURN NIL END;
				IF ~F.TypecheckFormula(e, c.variables, NIL) THEN RETURN NIL END;
				c.formulas.Put(k^, e)
			END
		END;
		RETURN c
	END BuildInitialContext;

	PROCEDURE RequireFreshConstant* (name: Str; c: Context; goal: F.Expr): BOOLEAN;
	(** require_fresh_constant *)
		VAR j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; fv: Map;
	BEGIN
		IF ~F.Ok() THEN RETURN FALSE END;
		IF name^ = "" THEN KErrS("empty fresh constant name"); RETURN FALSE END;
		IF c.variables.Has(name^) THEN KErr(F.Msg("constant ", name^, " is already declared")); RETURN FALSE END;
		FOR j := 0 TO c.formulas.Slots() - 1 DO
			IF c.formulas.At(j, k, v, x) THEN
				fv := F.FreeVars(v(F.Expr)); IF fv = NIL THEN RETURN FALSE END;
				IF fv.Has(name^) THEN KErr(F.Msg("constant ", name^, " occurs free in the context")); RETURN FALSE END
			END
		END;
		fv := F.FreeVars(goal); IF fv = NIL THEN RETURN FALSE END;
		IF fv.Has(name^) THEN KErr(F.Msg("constant ", name^, " occurs free in the goal")); RETURN FALSE END;
		RETURN TRUE
	END RequireFreshConstant;

	PROCEDURE ApplyOracle* (name: Str; terms: F.Exprs; hyps: A.Names; c: Context): F.Expr;
	(** apply_oracle: следствие леммы после подстановки; NIL при ошибке *)
		VAR formula, t, ant, expected: F.Expr; i: INTEGER; srt: Str; s: ObvStr.Builder; l: A.List; q: F.Quant;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		formula := c.Formula(name^);
		IF formula = NIL THEN KErr(F.Msg("unknown oracle lemma ", name^, "")); RETURN NIL END;
		FOR i := 0 TO F.N(terms) - 1 DO
			IF ~F.IsForall(formula) THEN KErrS("oracle lemma has fewer universal quantifiers than supplied terms"); RETURN NIL END;
			q := formula(F.Quant);
			t := F.Unfold(terms[i], c.defs); IF t = NIL THEN RETURN NIL END;
			srt := F.TypecheckExpr(t, c.variables, NIL); IF srt = NIL THEN RETURN NIL END;
			IF srt^ # q.var.sort^ THEN
				s := ObvStr.NewBuilder(); s.Add("oracle lemma term has sort "); s.AddStr(srt); s.Add(", expected "); s.AddStr(q.var.sort);
				KErr(s.Done()); RETURN NIL
			END;
			formula := F.ForallInstantiate(formula, t); IF formula = NIL THEN RETURN NIL END;
			IF ~F.TypecheckFormula(formula, c.variables, NIL) THEN RETURN NIL END
		END;
		IF ~F.IsApp(formula, "=>", 2) THEN
			KErrS("oracle lemma must be a closed universal implication after instantiation"); RETURN NIL
		END;
		ant := formula(F.App).args[0];
		l := A.NewList();
		FOR i := 0 TO hyps.len - 1 DO
			IF ~c.formulas.Has(hyps.Get(i)^) THEN KErr(F.Msg("unknown hypothesis ", hyps.Get(i)^, " in oracle lemma use")); RETURN NIL END
		END;
		FOR i := 0 TO hyps.len - 1 DO l.Add(c.Formula(hyps.Get(i)^)) END;
		expected := OracleAntecedent(l);
		IF ~F.SameFormula(ant, expected) THEN KErrS("oracle lemma antecedent does not match the named hypotheses"); RETURN NIL END;
		RETURN formula(F.App).args[1]
	END ApplyOracle;

	PROCEDURE DeriveFormula* (fp: P.Term; c: Context): F.Expr;
	(** derive_formula *)
		VAR src, t, r: F.Expr; srt: Str; s: ObvStr.Builder; q: F.Quant;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		IF fp IS P.HypRef THEN
			src := c.Formula(fp(P.HypRef).name^);
			IF src = NIL THEN KErr(F.Msg("unknown hypothesis ", fp(P.HypRef).name^, "")); RETURN NIL END;
			RETURN src
		ELSIF fp IS P.ForallElim THEN
			src := c.Formula(fp(P.ForallElim).hyp^);
			IF src = NIL THEN KErr(F.Msg("unknown hypothesis ", fp(P.ForallElim).hyp^, "")); RETURN NIL END;
			IF ~F.IsForall(src) THEN KErr(F.Msg("hypothesis ", fp(P.ForallElim).hyp^, " is not universally quantified")); RETURN NIL END;
			q := src(F.Quant);
			t := F.Unfold(fp(P.ForallElim).term, c.defs); IF t = NIL THEN RETURN NIL END;
			srt := F.TypecheckExpr(t, c.variables, NIL); IF srt = NIL THEN RETURN NIL END;
			IF srt^ # q.var.sort^ THEN
				s := ObvStr.NewBuilder(); s.Add("ForallElim: term has sort "); s.AddStr(srt); s.Add(", expected "); s.AddStr(q.var.sort);
				KErr(s.Done()); RETURN NIL
			END;
			r := F.ForallInstantiate(src, t); IF r = NIL THEN RETURN NIL END;
			IF ~F.TypecheckFormula(r, c.variables, NIL) THEN RETURN NIL END;
			RETURN r
		ELSIF fp IS P.OracleClaim THEN
			RETURN ApplyOracle(fp(P.OracleClaim).name, fp(P.OracleClaim).terms, fp(P.OracleClaim).hyps, c)
		END;
		s := ObvStr.NewBuilder(); s.Add("expected a formula proof (OracleClaim/ForallElim/HypRef); got "); s.AddStr(P.ClassName(fp));
		KErr(s.Done()); RETURN NIL
	END DeriveFormula;

	PROCEDURE IsNonnegDomain* (e: F.Expr; IN var: ARRAY OF CHAR): BOOLEAN;
	(** is_nonneg_domain: 0 <= n или n >= 0 *)
		VAR a, b: F.Expr;
	BEGIN
		IF ~(e IS F.App) OR (F.N(e(F.App).args) # 2) THEN RETURN FALSE END;
		a := e(F.App).args[0]; b := e(F.App).args[1];
		IF e(F.App).name^ = "<=" THEN
			RETURN (a IS F.IntConst) & (a(F.IntConst).value = 0) & (b IS F.Var) & (b(F.Var).name^ = var)
		ELSIF e(F.App).name^ = ">=" THEN
			RETURN (a IS F.Var) & (a(F.Var).name^ = var) & (b IS F.IntConst) & (b(F.IntConst).value = 0)
		END;
		RETURN FALSE
	END IsNonnegDomain;

	PROCEDURE NewKernel* (defs: A.List; maxNodes: INTEGER): Kernel;
	(** ProofKernel(definitions, max_proof_nodes); NIL — определения неверны (ValueError) *)
		VAR k: Kernel; m: Map;
	BEGIN
		m := F.ValidateDefinitions(defs); IF m = NIL THEN RETURN NIL END;
		NEW(k); k.defs := m; k.maxNodes := maxNodes;
		RETURN k
	END NewKernel;

	PROCEDURE^ (k: Kernel) CheckProof (p: P.Term; c: Context; goal: F.Expr), NEW;

	PROCEDURE (k: Kernel) CheckInduction (p: P.Induction; c: Context; goal: F.Expr), NEW;
		VAR q: F.Quant; body, domain, phi, baseGoal, ih, dom, stepGoal: F.Expr; dn: Str; kv: F.Var; cs: Context;
	BEGIN
		IF ~F.IsForall(goal) THEN KErrS("Induction requires a forall goal"); RETURN END;
		q := goal(F.Quant);
		IF q.var.sort^ # "Int" THEN KErrS("Induction is only supported for INTEGER variables"); RETURN END;
		body := q.body;
		IF ~F.IsApp(body, "=>", 2) THEN KErrS("Induction requires a goal of the form forall n:INT. (n >= 0) -> P(n)"); RETURN END;
		domain := body(F.App).args[0]; phi := body(F.App).args[1];
		IF ~IsNonnegDomain(domain, q.var.name^) THEN KErrS("Induction requires the antecedent to be n >= 0 (or 0 <= n)"); RETURN END;
		baseGoal := F.Subst(phi, F.Single(q.var.name^, F.NewInt(0))); IF baseGoal = NIL THEN RETURN END;
		IF ~F.TypecheckFormula(baseGoal, c.variables, NIL) THEN RETURN END;
		k.CheckProof(p.base, c, baseGoal); IF ~F.Ok() THEN RETURN END;
		IF ~RequireFreshConstant(p.fresh, c, goal) THEN RETURN END;
		IF p.ihName^ = "" THEN KErrS("Induction needs a non-empty induction-hypothesis name"); RETURN END;
		dn := F.Cat(p.ihName^, "_domain", "", "");
		IF c.formulas.Has(p.ihName^) OR c.formulas.Has(dn^) THEN
			KErr(F.Msg("induction hypothesis name ", p.ihName^, " is already in use")); RETURN
		END;
		kv := F.NewVar(p.fresh, F.intS);
		cs := c.Clone(); F.PutS(cs.variables, p.fresh^, F.intS);
		ih := F.Subst(phi, F.Single(q.var.name^, kv)); IF ih = NIL THEN RETURN END;
		dom := F.Subst(domain, F.Single(q.var.name^, kv)); IF dom = NIL THEN RETURN END;
		stepGoal := F.Subst(phi, F.Single(q.var.name^, F.App2("+", kv, F.NewInt(1), F.intS))); IF stepGoal = NIL THEN RETURN END;
		IF ~F.TypecheckFormula(ih, cs.variables, NIL) THEN RETURN END;
		IF ~F.TypecheckFormula(dom, cs.variables, NIL) THEN RETURN END;
		IF ~F.TypecheckFormula(stepGoal, cs.variables, NIL) THEN RETURN END;
		cs.formulas.Put(p.ihName^, ih); cs.formulas.Put(dn^, dom);
		k.CheckProof(p.step, cs, stepGoal)
	END CheckInduction;

	PROCEDURE (k: Kernel) CheckProof (p: P.Term; c: Context; goal: F.Expr), NEW;
		VAR f, cons, newGoal: F.Expr; c2: Context; q: F.Quant; s: ObvStr.Builder; g: F.App;
	BEGIN
		IF ~F.Ok() THEN RETURN END;
		IF p IS P.Hyp THEN
			f := c.Formula(p(P.Hyp).name^);
			IF f = NIL THEN KErr(F.Msg("unknown hypothesis ", p(P.Hyp).name^, "")); RETURN END;
			IF ~F.SameFormula(f, goal) THEN KErr(F.Msg("hypothesis ", p(P.Hyp).name^, " does not match the goal")) END
		ELSIF p IS P.OracleLemma THEN
			cons := ApplyOracle(p(P.OracleLemma).name, p(P.OracleLemma).terms, p(P.OracleLemma).hyps, c);
			IF cons = NIL THEN RETURN END;
			IF ~F.SameFormula(cons, goal) THEN KErrS("oracle lemma consequent does not match the goal") END
		ELSIF p IS P.ForallIntro THEN
			IF ~F.IsForall(goal) THEN KErrS("ForallIntro requires a forall goal"); RETURN END;
			q := goal(F.Quant);
			IF ~RequireFreshConstant(p(P.ForallIntro).name, c, goal) THEN RETURN END;
			c2 := c.Clone(); F.PutS(c2.variables, p(P.ForallIntro).name^, q.var.sort);
			newGoal := F.Subst(q.body, F.Single(q.var.name^, F.NewVar(p(P.ForallIntro).name, q.var.sort)));
			IF newGoal = NIL THEN RETURN END;
			IF ~F.TypecheckFormula(newGoal, c2.variables, NIL) THEN RETURN END;
			k.CheckProof(p(P.ForallIntro).body, c2, newGoal)
		ELSIF p IS P.ImpliesIntro THEN
			IF ~F.IsApp(goal, "=>", 2) THEN KErrS("ImpliesIntro requires an implication goal"); RETURN END;
			g := goal(F.App);
			IF p(P.ImpliesIntro).name^ = "" THEN KErrS("empty hypothesis name"); RETURN END;
			IF c.formulas.Has(p(P.ImpliesIntro).name^) THEN KErr(F.Msg("hypothesis ", p(P.ImpliesIntro).name^, " already exists")); RETURN END;
			c2 := c.Clone(); c2.formulas.Put(p(P.ImpliesIntro).name^, g.args[0]);
			k.CheckProof(p(P.ImpliesIntro).body, c2, g.args[1])
		ELSIF p IS P.Have THEN
			IF p(P.Have).name^ = "" THEN KErrS("empty derived-hypothesis name"); RETURN END;
			IF c.formulas.Has(p(P.Have).name^) THEN KErr(F.Msg("hypothesis ", p(P.Have).name^, " already exists")); RETURN END;
			f := DeriveFormula(p(P.Have).fp, c); IF f = NIL THEN RETURN END;
			c2 := c.Clone(); c2.formulas.Put(p(P.Have).name^, f);
			k.CheckProof(p(P.Have).body, c2, goal)
		ELSIF p IS P.Induction THEN
			k.CheckInduction(p(P.Induction), c, goal)
		ELSE
			s := ObvStr.NewBuilder();
			s.Add("expected a structural goal proof (Hyp/OracleLemma/ForallIntro/ImpliesIntro/Have/Induction); got ");
			s.AddStr(P.ClassName(p)); KErr(s.Done())
		END
	END CheckProof;

	PROCEDURE (k: Kernel) Check* (p: P.Term; variables, assumptions: Map; goal: F.Expr): Result, NEW;
	(** ProofKernel.check: ошибка ядра — Result(ok=FALSE, error=str(exc)); состояние ObvFol очищается *)
		VAR r: Result; c: Context; g: F.Expr; n: INTEGER; s: ObvStr.Builder;
	BEGIN
		ASSERT(F.Ok(), 20);
		c := BuildInitialContext(variables, assumptions, k.defs);
		IF c # NIL THEN
			g := F.Unfold(goal, k.defs);
			IF (g # NIL) & F.TypecheckFormula(g, c.variables, NIL) THEN
				n := P.KernelCount(p);
				IF n > k.maxNodes THEN
					s := ObvStr.NewBuilder(); s.Add("proof has "); s.Int(n); s.Add(" nodes, exceeding the limit "); s.Int(k.maxNodes);
					KErr(s.Done())
				ELSE k.CheckProof(p, c, g)
				END
			END
		END;
		NEW(r);
		IF F.Ok() THEN r.ok := TRUE; r.error := NIL
		ELSE r.ok := FALSE; r.error := F.errMsg; F.Clear
		END;
		RETURN r
	END Check;

END ObvKernel.
