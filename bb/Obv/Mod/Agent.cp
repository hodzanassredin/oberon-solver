MODULE ObvAgent;
(** Агентская сторона передачи цели (proof_agent.py, M7). Агент не доверен:
	он только предлагает доказательные термы, их проверяют сертификатор и ядро.
	HeuristicAgent — детерминированный встроенный агент (введение кванторов и
	импликаций, расщепление конъюнкций, конкретизация кванторных гипотез
	термами, SMT на листе, натуральная индукция). ExternalAgent — внешний
	процесс (sh -c КОМАНДА в своей группе процессов): на stdin получает JSON
	{"packet": ..., "feedback": ...}, на stdout печатает терм JSON (или пусто —
	отказ); по сроку убивается вся группа (killpg SIGKILL). Ошибки — через
	состояние ObvFol (runtimeError как RuntimeError Python). *)

	IMPORT ObvStr, ObvMap, ObvBuf, ObvProc, ObvLibc, S := SYSTEM, J := ObvJson, F := ObvFol, P := ObvProof,
		PJ := ObvProofJson, Pk := ObvPacket, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;

		Agent* = POINTER TO ABSTRACT RECORD END;

		Heuristic* = POINTER TO RECORD (Agent)
			termCap-, maxInstances-: INTEGER;
			attempt: INTEGER
		END;

		External* = POINTER TO RECORD (Agent)
			command-: Str;
			timeoutMs-: INTEGER;
			limitMs*: INTEGER	(** > 0 — срок движка (agent_timeout_s, _propose): при limitMs <= timeoutMs
				истечение даёт «agent timed out after Xs», как очередь с таймаутом в Python *)
		END;

		Names = POINTER TO RECORD	(* NameGenerator *)
			used: Map;
			next: Map
		END;

		Step = POINTER TO RECORD name: Str; fp: P.Term END;

		Leaf = POINTER TO RECORD	(* состояние _prove_leaf *)
			terms: Map;	(* сорт -> A.List термов *)
			steps: A.List;	(* of Step *)
			ground: A.Names;
			budget: INTEGER;
			names: Names
		END;

	VAR
		tmpSeq: INTEGER;

	PROCEDURE (a: Agent) Propose* (packet: Pk.Packet; feedback: Str): P.Term, NEW, ABSTRACT;
	(** propose(packet, feedback): терм или NIL (отказ); ошибка — в состоянии ObvFol *)

	PROCEDURE (a: Agent) IsBuiltin* (): BOOLEAN, NEW, EXTENSIBLE;
	BEGIN
		RETURN FALSE
	END IsBuiltin;

	(* --- NameGenerator ----------------------------------------------------- *)

	PROCEDURE NewNames (used: Map): Names;
		VAR n: Names;
	BEGIN
		NEW(n); n.used := F.CopyMap(used); n.next := ObvMap.New(); RETURN n
	END NewNames;

	PROCEDURE (n: Names) Fresh (IN base0: ARRAY OF CHAR): Str, NEW;
		VAR base, cand: Str; k: LONGINT; s: ObvStr.Builder;
	BEGIN
		IF base0 = "" THEN base := ObvStr.New("x") ELSE base := ObvStr.New(base0) END;
		IF ~n.next.GetInt(base^, k) THEN k := 0 END;
		LOOP
			s := ObvStr.NewBuilder(); s.AddStr(base); s.Char("_"); s.Int(k); cand := s.Done(); INC(k);
			IF ~n.used.Has(cand^) THEN n.used.Put(cand^, NIL); n.next.PutInt(base^, k); RETURN cand END
		END
	END Fresh;

	PROCEDURE AllVarNames (e: F.Expr; out: Map);
		VAR i: INTEGER;
	BEGIN
		WITH e: F.Var DO out.Put(e.name^, NIL)
		| e: F.App DO FOR i := 0 TO F.N(e.args) - 1 DO AllVarNames(e.args[i], out) END
		| e: F.Quant DO out.Put(e.var.name^, NIL); AllVarNames(e.body, out)
		ELSE
		END
	END AllVarNames;

	(* --- HeuristicAgent ------------------------------------------------------ *)

	PROCEDURE NewHeuristic* (): Heuristic;
		VAR h: Heuristic;
	BEGIN
		NEW(h); h.termCap := 20; h.maxInstances := 800; h.attempt := 0; RETURN h
	END NewHeuristic;

	PROCEDURE (h: Heuristic) IsBuiltin* (): BOOLEAN;
	BEGIN
		RETURN TRUE
	END IsBuiltin;

	PROCEDURE IsNonneg (e: F.Expr; IN v: ARRAY OF CHAR): BOOLEAN;
	(* _is_nonneg_domain *)
		VAR a, b: F.Expr;
	BEGIN
		IF ~(e IS F.App) OR (F.N(e(F.App).args) # 2) THEN RETURN FALSE END;
		a := e(F.App).args[0]; b := e(F.App).args[1];
		IF e(F.App).name^ = ">=" THEN
			RETURN (a IS F.Var) & (a(F.Var).name^ = v) & (b IS F.IntConst) & (b(F.IntConst).value = 0)
		ELSIF e(F.App).name^ = "<=" THEN
			RETURN (a IS F.IntConst) & (a(F.IntConst).value = 0) & (b IS F.Var) & (b(F.Var).name^ = v)
		END;
		RETURN FALSE
	END IsNonneg;

	PROCEDURE IsInductionGoal (goal: F.Expr): BOOLEAN;
		VAR q: F.Quant;
	BEGIN
		IF ~F.IsForall(goal) OR (goal(F.Quant).var.sort^ # "Int") THEN RETURN FALSE END;
		q := goal(F.Quant);
		IF ~F.IsApp(q.body, "=>", 2) THEN RETURN FALSE END;
		RETURN IsNonneg(q.body(F.App).args[0], q.var.name^)
	END IsInductionGoal;

	PROCEDURE AddTerm (buckets: Map; e: F.Expr);
	(* buckets.setdefault(sort, {})[formula_key(e)] = e *)
		VAR b: ANYPTR; m: Map;
	BEGIN
		b := buckets.Get(e.sort^);
		IF b = NIL THEN m := ObvMap.New(); buckets.Put(e.sort^, m) ELSE m := b(Map) END;
		m.Put(F.FormulaKey(e)^, e)
	END AddTerm;

	PROCEDURE AddAll (buckets: Map; e: F.Expr);
		VAR i: INTEGER;
	BEGIN
		IF e IS F.Quant THEN RETURN END;
		IF F.IsSort(e.sort) THEN AddTerm(buckets, e) END;
		IF e IS F.App THEN FOR i := 0 TO F.N(e(F.App).args) - 1 DO AddAll(buckets, e(F.App).args[i]) END END
	END AddAll;

	PROCEDURE Before (a, b: F.Expr): BOOLEAN;
	(* (count_nodes(a), expr_str(a)) < (count_nodes(b), expr_str(b)) *)
		VAR na, nb: INTEGER;
	BEGIN
		na := F.CountNodes(a); nb := F.CountNodes(b);
		IF na # nb THEN RETURN na < nb END;
		RETURN F.ExprStr(a)^ < F.ExprStr(b)^
	END Before;

	PROCEDURE CollectTerms (goal: F.Expr; context: Map; cap: INTEGER): Map;
	(* _collect_terms: сорт -> A.List *)
		VAR buckets, fv, m, result: Map; formulas: A.List; i, j, n, p: INTEGER; k, sk: ObvMap.Key; v: ANYPTR; x: LONGINT;
			e: F.Expr; items: A.List; t: ANYPTR;
	BEGIN
		buckets := ObvMap.New();
		formulas := A.NewList(); formulas.Add(goal);
		FOR j := 0 TO context.Slots() - 1 DO IF context.At(j, k, v, x) THEN formulas.Add(v) END END;
		FOR i := 0 TO formulas.len - 1 DO
			e := formulas.Get(i)(F.Expr);
			IF ~F.ContainsQuantifier(e) THEN AddAll(buckets, e) END;
			fv := F.FreeVars(e); IF fv = NIL THEN RETURN NIL END;
			FOR j := 0 TO fv.Slots() - 1 DO
				IF fv.At(j, k, v, x) & F.IsSort(v(F.Box).s) THEN AddTerm(buckets, F.NewVar(ObvStr.New(k^), v(F.Box).s)) END
			END
		END;
		AddTerm(buckets, F.NewInt(0)); AddTerm(buckets, F.NewInt(1));
		result := ObvMap.New();
		FOR j := 0 TO buckets.Slots() - 1 DO
			IF buckets.At(j, sk, v, x) THEN
				m := v(Map); items := A.NewList();
				FOR i := 0 TO m.Slots() - 1 DO IF m.At(i, k, t, x) THEN items.Add(t) END END;
				(* устойчивая сортировка вставками *)
				FOR i := 1 TO items.len - 1 DO
					t := items.Get(i); p := i;
					WHILE (p > 0) & Before(t(F.Expr), items.Get(p - 1)(F.Expr)) DO items.Set(p, items.Get(p - 1)); DEC(p) END;
					items.Set(p, t)
				END;
				n := MIN(cap, items.len);
				WHILE items.len > n DO t := items.Pop() END;
				result.Put(sk^, items)
			END
		END;
		RETURN result
	END CollectTerms;

	PROCEDURE (l: Leaf) Rec (IN source: ARRAY OF CHAR; formula: F.Expr), NEW;
		VAR v: ANYPTR; terms: A.List; i: INTEGER; term, nf: F.Expr; name: Str; st: Step;
	BEGIN
		IF ~F.IsForall(formula) THEN RETURN END;
		v := l.terms.Get(formula(F.Quant).var.sort^);
		IF v = NIL THEN RETURN END;
		terms := v(A.List);
		FOR i := 0 TO terms.len - 1 DO
			IF l.budget <= 0 THEN RETURN END;
			DEC(l.budget);
			term := terms.Get(i)(F.Expr);
			nf := F.ForallInstantiate(formula, term);
			IF nf = NIL THEN
				IF F.errKind = F.valueError THEN F.Clear END
			ELSE
				name := l.names.Fresh(F.Cat("inst_", source, "", "")^);
				NEW(st); st.name := name; st.fp := P.NewForallElim(ObvStr.New(source), term); l.steps.Add(st);
				IF F.IsForall(nf) THEN l.Rec(name^, nf)
				ELSIF ~F.ContainsQuantifier(nf) THEN l.ground.Add(name)
				END
			END;
			IF ~F.Ok() THEN RETURN END
		END
	END Rec;

	PROCEDURE (h: Heuristic) ProveLeaf (goal: F.Expr; context, variables: Map; names: Names; cap: INTEGER): P.Term, NEW;
		VAR l: Leaf; j, i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; using: A.Names; proof: P.Term; st: Step;
	BEGIN
		NEW(l); l.terms := CollectTerms(goal, context, cap); IF l.terms = NIL THEN RETURN NIL END;
		l.steps := A.NewList(); l.ground := A.NewNames(); l.budget := h.maxInstances; l.names := names;
		FOR j := 0 TO context.Slots() - 1 DO
			IF context.At(j, k, v, x) & F.IsForall(v(F.Expr)) THEN l.Rec(k^, v(F.Expr)); IF ~F.Ok() THEN RETURN NIL END END
		END;
		using := A.NewNames();
		FOR j := 0 TO context.Slots() - 1 DO
			IF context.At(j, k, v, x) & ~F.ContainsQuantifier(v(F.Expr)) THEN using.Add(ObvStr.New(k^)) END
		END;
		FOR i := 0 TO l.ground.len - 1 DO using.Add(l.ground.Get(i)) END;
		proof := P.NewSmt(using);
		FOR i := l.steps.len - 1 TO 0 BY -1 DO
			st := l.steps.Get(i)(Step); proof := P.NewHave(st.name, st.fp, proof)
		END;
		RETURN proof
	END ProveLeaf;

	PROCEDURE (h: Heuristic) Prove (goal: F.Expr; context, variables: Map; names: Names; cap: INTEGER): P.Term, NEW;
		VAR q: F.Quant; fresh, hn, cn: Str; ng: F.Expr; v2, c2: Map; body, inner: P.Term; g, ant: F.App;
			conj: A.Names; conjF: A.List; i: INTEGER;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		IF F.IsForall(goal) THEN
			q := goal(F.Quant);
			fresh := names.Fresh(F.Cat(q.var.name^, "_c", "", "")^);
			ng := F.Subst(q.body, F.Single(q.var.name^, F.NewVar(fresh, q.var.sort))); IF ng = NIL THEN RETURN NIL END;
			v2 := F.CopyMap(variables); F.PutS(v2, fresh^, q.var.sort);
			body := h.Prove(ng, context, v2, names, cap); IF body = NIL THEN RETURN NIL END;
			RETURN P.NewForallIntro(fresh, body)
		END;
		IF F.IsApp(goal, "=>", 2) THEN
			g := goal(F.App);
			hn := names.Fresh("h");
			c2 := F.CopyMap(context); c2.Put(hn^, g.args[0]);
			conj := A.NewNames(); conjF := A.NewList();
			IF F.IsApp(g.args[0], "and", -1) & (F.N(g.args[0](F.App).args) > 0) THEN
				ant := g.args[0](F.App);
				FOR i := 0 TO F.N(ant.args) - 1 DO
					cn := names.Fresh("h_conj"); c2.Put(cn^, ant.args[i]); conj.Add(cn); conjF.Add(ant.args[i])
				END
			END;
			inner := h.Prove(g.args[1], c2, variables, names, cap); IF inner = NIL THEN RETURN NIL END;
			body := inner;
			FOR i := conj.len - 1 TO 0 BY -1 DO body := P.NewHave(conj.Get(i), P.NewSmtClaim(conjF.Get(i)(F.Expr), NIL), body) END;
			RETURN P.NewImpliesIntro(hn, body)
		END;
		RETURN h.ProveLeaf(goal, context, variables, names, cap)
	END Prove;

	PROCEDURE (h: Heuristic) ProveInduction (goal: F.Expr; context, variables: Map; names: Names; cap: INTEGER): P.Term, NEW;
		VAR q: F.Quant; domain, phi, baseGoal, ihF, domF, stepGoal: F.Expr; fresh, ih: Str; base, step: P.Term; kv: F.Var;
			cs, vs: Map;
	BEGIN
		IF ~IsInductionGoal(goal) THEN RETURN NIL END;
		q := goal(F.Quant); domain := q.body(F.App).args[0]; phi := q.body(F.App).args[1];
		fresh := names.Fresh("ind_k");
		LOOP ih := names.Fresh("ih"); IF ~context.Has(F.Cat(ih^, "_domain", "", "")^) THEN EXIT END END;
		baseGoal := F.Subst(phi, F.Single(q.var.name^, F.NewInt(0))); IF baseGoal = NIL THEN RETURN NIL END;
		base := h.Prove(baseGoal, context, variables, names, cap); IF base = NIL THEN RETURN NIL END;
		kv := F.NewVar(fresh, F.intS);
		ihF := F.Subst(phi, F.Single(q.var.name^, kv)); IF ihF = NIL THEN RETURN NIL END;
		domF := F.Subst(domain, F.Single(q.var.name^, kv)); IF domF = NIL THEN RETURN NIL END;
		stepGoal := F.Subst(phi, F.Single(q.var.name^, F.App2("+", kv, F.NewInt(1), F.intS))); IF stepGoal = NIL THEN RETURN NIL END;
		cs := F.CopyMap(context); cs.Put(ih^, ihF); cs.Put(F.Cat(ih^, "_domain", "", "")^, domF);
		vs := F.CopyMap(variables); F.PutS(vs, fresh^, F.intS);
		step := h.Prove(stepGoal, cs, vs, names, cap); IF step = NIL THEN RETURN NIL END;
		RETURN P.NewInduction(fresh, ih, base, step)
	END ProveInduction;

	PROCEDURE (h: Heuristic) Propose* (packet: Pk.Packet; feedback: Str): P.Term;
		VAR defs, named, context, used, fv: Map; goal, e: F.Expr; j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
			names: Names; r: P.Term; formulas: A.List; i: INTEGER;
	BEGIN
		IF feedback = NIL THEN h.attempt := 0 END;
		INC(h.attempt);
		defs := F.ValidateDefinitions(packet.defs); IF defs = NIL THEN RETURN NIL END;
		named := packet.AllNamedFormulas(); IF named = NIL THEN RETURN NIL END;
		context := ObvMap.New();
		FOR j := 0 TO named.Slots() - 1 DO
			IF named.At(j, k, v, x) THEN e := F.Unfold(v(F.Expr), defs); IF e = NIL THEN RETURN NIL END; context.Put(k^, e) END
		END;
		goal := F.Unfold(packet.goal, defs); IF goal = NIL THEN RETURN NIL END;
		used := ObvMap.New(); F.AddKeys(packet.variables, used); F.AddKeys(context, used); F.AddKeys(defs, used);
		formulas := A.NewList(); formulas.Add(goal);
		FOR j := 0 TO context.Slots() - 1 DO IF context.At(j, k, v, x) THEN formulas.Add(v) END END;
		FOR i := 0 TO formulas.len - 1 DO
			fv := F.FreeVars(formulas.Get(i)(F.Expr)); IF fv = NIL THEN RETURN NIL END;
			F.AddKeys(fv, used); AllVarNames(formulas.Get(i)(F.Expr), used)
		END;
		names := NewNames(used);
		IF h.attempt = 1 THEN
			r := h.Prove(goal, context, packet.variables, names, h.termCap);
			IF (r = NIL) & F.Ok() & IsInductionGoal(goal) THEN r := h.ProveInduction(goal, context, packet.variables, names, h.termCap) END;
			RETURN r
		END;
		IF (h.attempt = 2) & IsInductionGoal(goal) THEN
			RETURN h.ProveInduction(goal, context, packet.variables, names, MAX(h.termCap, 40))
		END;
		RETURN h.Prove(goal, context, packet.variables, names, MAX(h.termCap, 40))
	END Propose;

	(* --- ExternalAgent ------------------------------------------------------ *)

	PROCEDURE NewExternal* (IN command: ARRAY OF CHAR; timeoutMs: INTEGER): External;
		VAR e: External;
	BEGIN
		NEW(e); e.command := ObvStr.New(command); e.timeoutMs := timeoutMs; e.limitMs := 0; RETURN e
	END NewExternal;

	PROCEDURE Seconds* (s: ObvStr.Builder; ms: INTEGER);
	(** float(ms / 1000) как str() Python: 60000 -> 60.0, 300 -> 0.3 *)
		VAR frac: INTEGER;
	BEGIN
		s.Int(ms DIV 1000); s.Char(".");
		frac := ms MOD 1000;
		IF frac = 0 THEN s.Char("0")
		ELSE
			s.Char(CHR(ORD("0") + frac DIV 100)); frac := frac MOD 100;
			IF frac # 0 THEN s.Char(CHR(ORD("0") + frac DIV 10)); frac := frac MOD 10; IF frac # 0 THEN s.Char(CHR(ORD("0") + frac)) END END
		END
	END Seconds;

	PROCEDURE SecondsG* (s: ObvStr.Builder; ms: INTEGER);
	(** f"{ms / 1000:g}": 300 -> 0.3, 60000 -> 60 *)
		VAR frac: INTEGER;
	BEGIN
		s.Int(ms DIV 1000); frac := ms MOD 1000;
		IF frac # 0 THEN
			s.Char("."); s.Char(CHR(ORD("0") + frac DIV 100)); frac := frac MOD 100;
			IF frac # 0 THEN s.Char(CHR(ORD("0") + frac DIV 10)); frac := frac MOD 10; IF frac # 0 THEN s.Char(CHR(ORD("0") + frac)) END END
		END
	END SecondsG;

	PROCEDURE ReadStderr (IN path: ARRAY OF CHAR): Str;
		VAR f: ObvProc.Process; b: ObvBuf.Buffer; a: POINTER TO ARRAY OF SHORTCHAR; r: INTEGER;
	BEGIN
		(* через cat: файл записан дочерним процессом вне Files BlackBox *)
		f := ObvProc.New("cat"); f.AddArg(path);
		b := ObvBuf.New();
		IF f.Start() THEN r := f.ReadUntil("", 5000, b); f.Close(1000) END;
		NEW(a, LEN(path$) * 3 + 1); a^ := SHORT(path$);
		r := ObvLibc.unlink(S.ADR(a[0]));
		RETURN J.Decode(b)
	END ReadStderr;

	PROCEDURE Strip (t: Str): Str;
		VAR i, j: INTEGER;
	BEGIN
		i := 0; WHILE ObvStr.IsSpace(t[i]) DO INC(i) END;
		j := ObvStr.Len(t^); WHILE (j > i) & ObvStr.IsSpace(t[j - 1]) DO DEC(j) END;
		RETURN ObvStr.Sub(t^, i, j - i)
	END Strip;

	PROCEDURE (e: External) Propose* (packet: Pk.Packet; feedback: Str): P.Term;
		VAR payload, o: J.Obj; data: ObvBuf.Buffer; p: ObvProc.Process; out: ObvBuf.Buffer; r, code: INTEGER;
			errPath: ARRAY 256 OF CHAR; s: ObvStr.Builder; text, err: Str; v, pv: J.Value; eff: INTEGER; engineHit: BOOLEAN;
	BEGIN
		eff := e.timeoutMs; engineHit := FALSE;
		IF (e.limitMs > 0) & (e.limitMs <= e.timeoutMs) THEN eff := e.limitMs; engineHit := TRUE END;
		payload := J.NewObj(); payload.Put("packet", packet.ToJson());
		IF feedback = NIL THEN payload.Put("feedback", J.NewNull()) ELSE payload.Put("feedback", J.NewStr(feedback)) END;
		data := ObvBuf.New(); J.DumpsBytes(payload, J.spaced, FALSE, data);
		INC(tmpSeq);
		s := ObvStr.NewBuilder(); s.Add("/tmp/obv-agent-"); s.Int(ObvLibc.getpid()); s.Char("-"); s.Int(tmpSeq); s.Add(".err");
		errPath := s.Done()$;
		p := ObvProc.New("/bin/sh"); p.AddArg("-c"); p.AddArg(e.command^); p.newSession := TRUE; p.SetStderrFile(errPath);
		IF ~p.Start() THEN F.Raise(F.runtimeError, ObvStr.New("external agent could not be started")); RETURN NIL END;
		out := ObvBuf.New();
		IF data.len > 0 THEN r := p.Communicate(data.data^, data.len, eff, out)
		ELSE r := p.Communicate("", 0, eff, out)
		END;
		IF r # ObvProc.ok THEN
			p.Kill; err := ReadStderr(errPath);
			s := ObvStr.NewBuilder();
			IF (r = ObvProc.timeout) & engineHit THEN
				s.Add("agent timed out after "); SecondsG(s, e.limitMs); s.Char("s")
			ELSIF r = ObvProc.timeout THEN
				s.Add("external agent timed out: Command '"); s.AddStr(e.command); s.Add("' timed out after "); Seconds(s, e.timeoutMs);
				s.Add(" seconds")
			ELSE s.Add("external agent failed: read error")
			END;
			F.Raise(F.runtimeError, s.Done()); RETURN NIL
		END;
		err := ReadStderr(errPath);
		code := p.exitCode; IF code > 128 THEN code := 128 - code END;
		p.Kill;
		IF code # 0 THEN
			s := ObvStr.NewBuilder(); s.Add("external agent failed with exit code "); s.Int(code); s.Add(": "); s.AddStr(Strip(err));
			F.Raise(F.runtimeError, s.Done()); RETURN NIL
		END;
		text := Strip(J.Decode(out));
		IF text^ = "" THEN RETURN NIL END;
		J.Parse(text^, v, err);
		IF v = NIL THEN F.Raise(F.valueError, err); RETURN NIL END;
		o := J.AsObj(v);
		IF (o # NIL) & o.Has("proof") & ~o.Has("node") THEN pv := o.Get("proof") ELSE pv := v END;
		RETURN PJ.ProofFromJson(pv)
	END Propose;

BEGIN
	tmpSeq := 0
END ObvAgent.
