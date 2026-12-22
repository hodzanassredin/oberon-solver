MODULE ObvProof;
(** Доказательные термы (proof_kernel.py, proof_oracle.py: Smt/SmtClaim), M7.
	Только данные и подсчёт узлов; проверку делает ObvKernel (TCB), разбор и
	запись JSON — ObvProofJson. Структурные правила: Hyp, OracleLemma,
	ForallIntro, ImpliesIntro, Have, Induction; формульные: OracleClaim,
	ForallElim, HypRef; агентские листья: Smt, SmtClaim (ядро их не принимает). *)

	IMPORT ObvStr, F := ObvFol, A := ObvAst;

	TYPE
		Str = ObvStr.Str;

		Term* = POINTER TO ABSTRACT RECORD END;	(** доказательство цели или формулы *)
		Hyp* = POINTER TO RECORD (Term) name-: Str END;
		OracleLemma* = POINTER TO RECORD (Term) name-: Str; terms-: F.Exprs; hyps-: A.Names END;
		ForallIntro* = POINTER TO RECORD (Term) name-: Str; body-: Term END;
		ImpliesIntro* = POINTER TO RECORD (Term) name-: Str; body-: Term END;
		Have* = POINTER TO RECORD (Term) name-: Str; fp-: Term; body-: Term END;
		Induction* = POINTER TO RECORD (Term) fresh-, ihName-: Str; base-, step-: Term END;
		OracleClaim* = POINTER TO RECORD (Term) name-: Str; terms-: F.Exprs; hyps-: A.Names END;
		ForallElim* = POINTER TO RECORD (Term) hyp-: Str; term-: F.Expr END;
		HypRef* = POINTER TO RECORD (Term) name-: Str END;
		Smt* = POINTER TO RECORD (Term) using-: A.Names END;	(** using = NIL: все гипотезы *)
		SmtClaim* = POINTER TO RECORD (Term) formula-: F.Expr; using-: A.Names END;

	PROCEDURE NewHyp* (name: Str): Hyp;
		VAR p: Hyp;
	BEGIN
		NEW(p); p.name := name; RETURN p
	END NewHyp;

	PROCEDURE NewOracleLemma* (name: Str; terms: F.Exprs; hyps: A.Names): OracleLemma;
		VAR p: OracleLemma;
	BEGIN
		ASSERT(hyps # NIL, 21);
		NEW(p); p.name := name; p.terms := terms; p.hyps := hyps; RETURN p
	END NewOracleLemma;

	PROCEDURE NewForallIntro* (name: Str; body: Term): ForallIntro;
		VAR p: ForallIntro;
	BEGIN
		NEW(p); p.name := name; p.body := body; RETURN p
	END NewForallIntro;

	PROCEDURE NewImpliesIntro* (name: Str; body: Term): ImpliesIntro;
		VAR p: ImpliesIntro;
	BEGIN
		NEW(p); p.name := name; p.body := body; RETURN p
	END NewImpliesIntro;

	PROCEDURE NewHave* (name: Str; fp, body: Term): Have;
		VAR p: Have;
	BEGIN
		NEW(p); p.name := name; p.fp := fp; p.body := body; RETURN p
	END NewHave;

	PROCEDURE NewInduction* (fresh, ihName: Str; base, step: Term): Induction;
		VAR p: Induction;
	BEGIN
		NEW(p); p.fresh := fresh; p.ihName := ihName; p.base := base; p.step := step; RETURN p
	END NewInduction;

	PROCEDURE NewOracleClaim* (name: Str; terms: F.Exprs; hyps: A.Names): OracleClaim;
		VAR p: OracleClaim;
	BEGIN
		ASSERT(hyps # NIL, 21);
		NEW(p); p.name := name; p.terms := terms; p.hyps := hyps; RETURN p
	END NewOracleClaim;

	PROCEDURE NewForallElim* (hyp: Str; term: F.Expr): ForallElim;
		VAR p: ForallElim;
	BEGIN
		NEW(p); p.hyp := hyp; p.term := term; RETURN p
	END NewForallElim;

	PROCEDURE NewHypRef* (name: Str): HypRef;
		VAR p: HypRef;
	BEGIN
		NEW(p); p.name := name; RETURN p
	END NewHypRef;

	PROCEDURE NewSmt* (using: A.Names): Smt;
		VAR p: Smt;
	BEGIN
		NEW(p); p.using := using; RETURN p
	END NewSmt;

	PROCEDURE NewSmtClaim* (formula: F.Expr; using: A.Names): SmtClaim;
		VAR p: SmtClaim;
	BEGIN
		NEW(p); p.formula := formula; p.using := using; RETURN p
	END NewSmtClaim;

	PROCEDURE ClassName* (p: Term): Str;
	(** type(p).__name__ *)
	BEGIN
		IF p = NIL THEN RETURN ObvStr.New("NoneType") END;
		WITH p: Hyp DO RETURN ObvStr.New("Hyp")
		| p: OracleLemma DO RETURN ObvStr.New("OracleLemma")
		| p: ForallIntro DO RETURN ObvStr.New("ForallIntro")
		| p: ImpliesIntro DO RETURN ObvStr.New("ImpliesIntro")
		| p: Have DO RETURN ObvStr.New("Have")
		| p: Induction DO RETURN ObvStr.New("Induction")
		| p: OracleClaim DO RETURN ObvStr.New("OracleClaim")
		| p: ForallElim DO RETURN ObvStr.New("ForallElim")
		| p: HypRef DO RETURN ObvStr.New("HypRef")
		| p: Smt DO RETURN ObvStr.New("Smt")
		| p: SmtClaim DO RETURN ObvStr.New("SmtClaim")
		END
	END ClassName;

	PROCEDURE TermsNodes (t: F.Exprs): INTEGER;
		VAR i, n: INTEGER;
	BEGIN
		n := 0; FOR i := 0 TO F.N(t) - 1 DO INC(n, F.CountNodes(t[i])) END;
		RETURN n
	END TermsNodes;

	PROCEDURE KernelCount* (p: Term): INTEGER;
	(** proof_kernel.count_proof_nodes (Smt и SmtClaim — по 1 узлу) *)
	BEGIN
		WITH p: OracleLemma DO RETURN 1 + TermsNodes(p.terms)
		| p: OracleClaim DO RETURN 1 + TermsNodes(p.terms)
		| p: ForallElim DO RETURN 1 + F.CountNodes(p.term)
		| p: ForallIntro DO RETURN 1 + KernelCount(p.body)
		| p: ImpliesIntro DO RETURN 1 + KernelCount(p.body)
		| p: Have DO RETURN 1 + KernelCount(p.fp) + KernelCount(p.body)
		| p: Induction DO RETURN 1 + KernelCount(p.base) + KernelCount(p.step)
		ELSE RETURN 1
		END
	END KernelCount;

	PROCEDURE Count* (p: Term): INTEGER;
	(** proof_json.count_proof_nodes (SmtClaim считает узлы формулы) *)
	BEGIN
		WITH p: SmtClaim DO RETURN 1 + F.CountNodes(p.formula)
		| p: OracleLemma DO RETURN 1 + TermsNodes(p.terms)
		| p: OracleClaim DO RETURN 1 + TermsNodes(p.terms)
		| p: ForallElim DO RETURN 1 + F.CountNodes(p.term)
		| p: ForallIntro DO RETURN 1 + Count(p.body)
		| p: ImpliesIntro DO RETURN 1 + Count(p.body)
		| p: Have DO RETURN 1 + Count(p.fp) + Count(p.body)
		| p: Induction DO RETURN 1 + Count(p.base) + Count(p.step)
		ELSE RETURN 1
		END
	END Count;

END ObvProof.
