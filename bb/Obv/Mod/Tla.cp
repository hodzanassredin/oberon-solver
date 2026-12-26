MODULE ObvTla;
(** bin/obv extract-tla (TASK.md 16.3, docs/discussion/state-machines.md, 3): модель TLA+ модуля с Formal.SystemState для
	TLC — поиск ошибок и контрпримеров к индукции на малой модели. Источник один: переменные Formal.SystemState —
	VARIABLES, тело модуля (без политики) — Init, экспортные процедуры Formal.Step — действия (охрана — Requires и охраны
	вызванных процедур, действие — символьное выполнение тела ObvFormal.StepRel), Formal.SystemInv — Inv. Состояние
	ограничено (CONSTRAINT Small: |v| <= Bound), иначе счётчики делают пространство бесконечным. *)

	IMPORT DevCommanders, TextModels, ObvStr, ObvBuf, ObvJsonIo, ObvRun, ObvErrors, A := ObvAst, F := ObvFormal, ObvO7Parse;

	CONST bound = 3;

	TYPE Str = ObvStr.Str;

	VAR why: Str;	(* первая причина отказа *)

	PROCEDURE Fail (IN msg: ARRAY OF CHAR);
	BEGIN
		IF why = NIL THEN why := ObvStr.New(msg) END
	END Fail;

	PROCEDURE Expr (e: A.Expr; b: ObvStr.Builder);
	(* выражение спецификации в синтаксисе TLA+ (целые и логические) *)
		VAR op, n: Str; c: A.CallExpr;
	BEGIN
		IF e = NIL THEN b.Add("TRUE"); RETURN END;
		WITH e: A.IntLit DO IF e.value < 0 THEN b.Char("("); b.Int(e.value); b.Char(")") ELSE b.Int(e.value) END
		| e: A.BoolLit DO IF e.value THEN b.Add("TRUE") ELSE b.Add("FALSE") END
		| e: A.Ident DO b.AddStr(e.name)
		| e: A.Index DO Expr(e.base, b); b.Char("["); Expr(e.index, b); b.Char("]")
		| e: A.BinOp DO
			op := e.op; b.Char("("); Expr(e.left, b);
			IF op^ = "&" THEN b.Add(" /\ ") ELSIF op^ = "OR" THEN b.Add(" \/ ") ELSIF op^ = "DIV" THEN b.Add(" \div ")
			ELSIF op^ = "MOD" THEN b.Add(" % ") ELSIF (op^ = "=") OR (op^ = "#") OR (op^ = "<") OR (op^ = "<=") OR (op^ = ">")
				OR (op^ = ">=") OR (op^ = "+") OR (op^ = "-") OR (op^ = "*") THEN b.Char(" "); b.AddStr(op); b.Char(" ")
			ELSE Fail("an operator TLA+ export does not support (only integers and booleans)"); b.Add(" ? ")
			END;
			Expr(e.right, b); b.Char(")")
		| e: A.UnOp DO
			IF e.op^ = "~" THEN b.Add("~("); Expr(e.operand, b); b.Char(")")
			ELSIF e.op^ = "-" THEN b.Add("(-"); Expr(e.operand, b); b.Char(")")
			ELSIF e.op^ = "+" THEN Expr(e.operand, b)
			ELSE Fail("a unary operator TLA+ export does not support")
			END
		| e: A.CallExpr DO
			c := e; n := NIL; IF c.callee IS A.Ident THEN n := c.callee(A.Ident).name END;
			IF (n # NIL) & (n^ = "$EXCEPT") & (c.args.len = 3) THEN	(* a[i] := v (F.tlaArrays) *)
				b.Char("["); Expr(c.args.Get(0)(A.Expr), b); b.Add(" EXCEPT !["); Expr(c.args.Get(1)(A.Expr), b); b.Add("] = ");
				Expr(c.args.Get(2)(A.Expr), b); b.Char("]")
			ELSIF (n # NIL) & (n^ = "$ARR") & (c.args.len = 1) THEN b.Add("[k \in 0.."); Expr(c.args.Get(0)(A.Expr), b); b.Add(" - 1 |-> 0]")
			ELSIF (n # NIL) & (n^ = "ITE") & (c.args.len = 3) THEN
				b.Add("(IF "); Expr(c.args.Get(0)(A.Expr), b); b.Add(" THEN "); Expr(c.args.Get(1)(A.Expr), b);
				b.Add(" ELSE "); Expr(c.args.Get(2)(A.Expr), b); b.Char(")")
			ELSIF (n # NIL) & (n^ = "ODD") & (c.args.len = 1) THEN b.Char("("); Expr(c.args.Get(0)(A.Expr), b); b.Add(" % 2 = 1)")
			ELSIF (n # NIL) & (n^ = "ABS") & (c.args.len = 1) THEN
				b.Add("(IF "); Expr(c.args.Get(0)(A.Expr), b); b.Add(" < 0 THEN -"); Expr(c.args.Get(0)(A.Expr), b);
				b.Add(" ELSE "); Expr(c.args.Get(0)(A.Expr), b); b.Char(")")
			ELSE Fail("a call TLA+ export does not support (only ITE, ODD, ABS)")
			END
		ELSE Fail("an expression TLA+ export does not support (only integers and booleans over the system state)")
		END
	END Expr;

	PROCEDURE VarList (b: ObvStr.Builder; skip: A.Names);
		VAR k: INTEGER; first: BOOLEAN;
	BEGIN
		b.Add("<<"); first := TRUE;
		FOR k := 0 TO F.sysVars.len - 1 DO
			IF (skip = NIL) OR (skip.Index(F.sysVars.Get(k)^) < 0) THEN
				IF ~first THEN b.Add(", ") END; first := FALSE; b.AddStr(F.sysVars.Get(k))
			END
		END;
		b.Add(">>")
	END VarList;

	PROCEDURE^ Extract0 (m: A.Module; rel: Str; OUT tla, cfg: Str; OUT msg: Str): INTEGER;

	PROCEDURE Extract* (text: Str; cp: BOOLEAN; rel: Str; OUT tla, cfg: Str; OUT msg: Str): INTEGER;
	(** 0 — модель в tla/cfg; 2 — ошибка разбора; 3 — модуль не сводится к модели (msg) *)
		VAR m: A.Module; err: ObvErrors.Error; saved: BOOLEAN; b: ObvStr.Builder; k: INTEGER;
	BEGIN
		why := NIL; tla := NIL; cfg := NIL; msg := NIL;
		saved := ObvO7Parse.cpDialect; ObvO7Parse.cpDialect := cp;
		F.tlaArrays := TRUE; ObvO7Parse.ParseModule(text, m, err);
		ObvO7Parse.cpDialect := saved;
		IF err = NIL THEN k := Extract0(m, rel, tla, cfg, msg) ELSE k := 2 END;
		F.tlaArrays := FALSE;
		IF k # 2 THEN RETURN k END;
		b := ObvStr.NewBuilder(); b.Int(err.line); b.Char(":"); b.Int(err.col); b.Add(": error: "); b.AddStr(err.msg); msg := b.Done(); RETURN 2
	END Extract;

	PROCEDURE Extract0 (m: A.Module; rel: Str; OUT tla, cfg: Str; OUT msg: Str): INTEGER;
		VAR b, c: ObvStr.Builder; i, k, j: INTEGER; pd: A.ProcDecl;
			g: A.Expr; vals: A.List; changed: A.Names; acts: A.Names; w: Str; cb: ObvStr.Builder; lg: F.LiveGoal;
	BEGIN
		IF (F.sysVars = NIL) OR (F.sysVars.len = 0) THEN msg := ObvStr.New("no Formal.SystemState in the module policy (TASK.md 16.3)"); RETURN 3 END;
		b := ObvStr.NewBuilder();
		b.Add("---- MODULE "); b.AddStr(m.name); b.Add(" ----"); b.Char(0AX);
		b.Add("(* extracted by bin/obv extract-tla from "); b.AddStr(rel); b.Add(" (TASK.md 16.3): the system state, the steps and the system invariant of the module *)"); b.Char(0AX);
		b.Add("EXTENDS Integers"); b.Char(0AX); b.Char(0AX);
		b.Add("VARIABLES "); FOR k := 0 TO F.sysVars.len - 1 DO IF k > 0 THEN b.Add(", ") END; b.AddStr(F.sysVars.Get(k)) END; b.Char(0AX);
		b.Add("vars == "); VarList(b, NIL); b.Char(0AX);
		b.Add("Bound == "); b.Int(bound); b.Char(0AX); b.Char(0AX);
		(* Init *)
		IF ~F.InitRel(m, vals, w) THEN Fail(w^); vals := NIL END;
		b.Add("Init =="); b.Char(0AX);
		FOR k := 0 TO F.sysVars.len - 1 DO
			b.Add("  /\ "); b.AddStr(F.sysVars.Get(k));
			IF (vals # NIL) & (vals.Get(k) # NIL) THEN b.Add(" = "); Expr(F.FoldConsts(m, vals.Get(k)(A.Expr)), b)
			ELSIF F.ArrLen(m, F.sysVars.Get(k)^) > 0 THEN b.Add(" \in [0.."); b.Int(F.ArrLen(m, F.sysVars.Get(k)^) - 1); b.Add(" -> -Bound..Bound]")
			ELSE b.Add(" \in -Bound..Bound")
			END;
			b.Char(0AX)
		END;
		b.Char(0AX);
		(* шаги *)
		acts := A.NewNames();
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF pd.exported & (F.steps.Index(pd.name^) >= 0) THEN
				IF ~F.StepRel(m, pd, g, vals, w) THEN
					c := ObvStr.NewBuilder(); c.Add("step "); c.AddStr(pd.name); c.Add(": "); c.AddStr(w); Fail(c.Done()^)
				ELSE
					cb := ObvStr.NewBuilder(); b.AddStr(pd.name);
					IF pd.params.len = 0 THEN cb.AddStr(pd.name)
					ELSE	(* шаг с параметрами (F.tlaArrays): (\E p \in -Bound..Bound : P(p)) в Next *)
						b.Char("("); cb.Add("(\E ");
						FOR j := 0 TO pd.params.len - 1 DO IF j > 0 THEN b.Add(", "); cb.Add(", ") END; b.AddStr(pd.params.Get(j)(A.Param).name); cb.AddStr(pd.params.Get(j)(A.Param).name) END;
						b.Char(")"); cb.Add(" \in -Bound..Bound : "); cb.AddStr(pd.name); cb.Char("(");
						FOR j := 0 TO pd.params.len - 1 DO IF j > 0 THEN cb.Add(", ") END; cb.AddStr(pd.params.Get(j)(A.Param).name) END;
						cb.Add("))")
					END;
					acts.Add(cb.Done());
					b.Add(" =="); b.Char(0AX);
					IF g # NIL THEN b.Add("  /\ "); Expr(F.FoldConsts(m, g), b); b.Char(0AX) END;
					changed := A.NewNames();
					FOR k := 0 TO F.sysVars.len - 1 DO
						IF ~((vals.Get(k) IS A.Ident) & (vals.Get(k)(A.Ident).name^ = F.sysVars.Get(k)^)) THEN
							changed.Add(F.sysVars.Get(k));
							b.Add("  /\ "); b.AddStr(F.sysVars.Get(k)); b.Add("' = "); Expr(F.FoldConsts(m, vals.Get(k)(A.Expr)), b); b.Char(0AX)
						END
					END;
					IF changed.len < F.sysVars.len THEN b.Add("  /\ UNCHANGED "); VarList(b, changed); b.Char(0AX) END;
					b.Char(0AX)
				END
			END
		END;
		IF acts.len = 0 THEN Fail("no exported Formal.Step procedure") END;
		b.Add("Next =="); FOR k := 0 TO acts.len - 1 DO IF k > 0 THEN b.Add(" \/") END; b.Char(" "); b.AddStr(acts.Get(k)) END; b.Char(0AX);
		b.Add("Spec == Init /\ [][Next]_vars"); b.Char(0AX); b.Char(0AX);
		b.Add("Inv == "); IF F.sysInv # NIL THEN Expr(F.FoldConsts(m, F.sysInv), b) ELSE b.Add("TRUE") END; b.Char(0AX);
		IF F.lives.len > 0 THEN	(* 16.5: живость для TLC — WF множества справедливых шагов каждой цели, <>(goal) / (pre ~> goal) *)
			b.Add("Fairness == ");
			FOR i := 0 TO F.lives.len - 1 DO
				lg := F.lives.Get(i)(F.LiveGoal); IF i > 0 THEN b.Add(" /\ ") END; b.Add("WF_vars(");
				FOR k := 0 TO lg.fair.len - 1 DO
					IF k > 0 THEN b.Add(" \/ ") END;
					pd := NIL; FOR j := 0 TO m.procs.len - 1 DO IF m.procs.Get(j)(A.ProcDecl).name^ = lg.fair.Get(k)^ THEN pd := m.procs.Get(j)(A.ProcDecl) END END;
					IF (pd = NIL) OR (pd.params.len = 0) THEN b.AddStr(lg.fair.Get(k))
					ELSE	(* справедливость действия как целого: \E p : F(p) *)
						b.Add("(\E ");
						FOR j := 0 TO pd.params.len - 1 DO IF j > 0 THEN b.Add(", ") END; b.AddStr(pd.params.Get(j)(A.Param).name) END;
						b.Add(" \in -Bound..Bound : "); b.AddStr(pd.name); b.Char("(");
						FOR j := 0 TO pd.params.len - 1 DO IF j > 0 THEN b.Add(", ") END; b.AddStr(pd.params.Get(j)(A.Param).name) END;
						b.Add("))")
					END
				END;
				b.Char(")")
			END;
			b.Char(0AX);
			b.Add("LiveSpec == Spec /\ Fairness"); b.Char(0AX);
			FOR i := 0 TO F.lives.len - 1 DO
				lg := F.lives.Get(i)(F.LiveGoal);
				IF F.lives.len = 1 THEN b.Add("Live == ") ELSE b.Add("Live"); b.Int(i + 1); b.Add(" == ") END;
				IF lg.pre = NIL THEN b.Add("<>("); Expr(F.FoldConsts(m, lg.goal), b); b.Char(")")
				ELSE b.Char("("); Expr(F.FoldConsts(m, lg.pre), b); b.Add(" ~> "); Expr(F.FoldConsts(m, lg.goal), b); b.Char(")")
				END;
				b.Char(0AX)
			END;
			IF F.lives.len > 1 THEN
				b.Add("Live ==");
				FOR i := 0 TO F.lives.len - 1 DO IF i > 0 THEN b.Add(" /\") END; b.Add(" Live"); b.Int(i + 1) END;
				b.Char(0AX)
			END
		END;
		b.Add("Small ==");
		FOR k := 0 TO F.sysVars.len - 1 DO
			IF F.ArrLen(m, F.sysVars.Get(k)^) > 0 THEN b.Add(" /\ (\A k \in DOMAIN "); b.AddStr(F.sysVars.Get(k)); b.Add(" : "); b.AddStr(F.sysVars.Get(k)); b.Add("[k] \in -Bound..Bound)")
			ELSE b.Add(" /\ "); b.AddStr(F.sysVars.Get(k)); b.Add(" \in -Bound..Bound")
			END
		END;
		b.Char(0AX);
		b.Add("===="); b.Char(0AX);
		IF why # NIL THEN msg := why; RETURN 3 END;
		tla := b.Done();
		c := ObvStr.NewBuilder(); c.Add("INIT Init"); c.Char(0AX); c.Add("NEXT Next"); c.Char(0AX); c.Add("INVARIANT Inv"); c.Char(0AX);
		c.Add("CONSTRAINT Small"); c.Char(0AX);
		IF F.lives.len > 0 THEN
			c.Add("\* liveness (Formal.Eventually): replace INIT/NEXT by SPECIFICATION LiveSpec and add PROPERTY Live;"); c.Char(0AX);
			c.Add("\* drop CONSTRAINT Small for it (a constraint cuts behaviours, TLC does not check liveness soundly under it)"); c.Char(0AX)
		END;
		cfg := c.Done();
		RETURN 0
	END Extract0;

	PROCEDURE GetPar (): Str;
		VAR p: DevCommanders.Par; rd: TextModels.Reader; b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); p := DevCommanders.par;
		IF p # NIL THEN
			DevCommanders.par := NIL;
			rd := p.text.NewReader(NIL); rd.SetPos(p.beg); rd.Read;
			WHILE (~rd.eot) & (rd.Pos() <= p.end) DO b.Char(rd.char); rd.Read END
		END;
		RETURN b.Done()
	END GetPar;

	PROCEDURE Write (IN path: ARRAY OF CHAR; s: Str): BOOLEAN;
		VAR raw: ObvBuf.Buffer; b: ObvStr.Builder;
	BEGIN
		raw := ObvBuf.New(); b := ObvStr.NewBuilder(); IF s # NIL THEN b.AddStr(s) END; b.Encode(raw);
		RETURN ObvJsonIo.WriteFile(path, raw.data^, raw.len)
	END Write;

	PROCEDURE Run*;
	(** ObvTla.Run SRC TLA CFG RESULT REL [--dialect=cp] *)
		VAR par, text, tla, cfg, msg: Str; args: A.Names; i, j, n, status: INTEGER; raw: ObvBuf.Buffer; cp: BOOLEAN;
	BEGIN
		par := GetPar(); args := A.NewNames(); n := ObvStr.Len(par^); i := 0;
		WHILE i < n DO
			IF par[i] <= " " THEN INC(i)
			ELSE j := i; WHILE (j < n) & (par[j] > " ") DO INC(j) END; args.Add(ObvStr.Sub(par^, i, j - i)); i := j
			END
		END;
		IF args.len < 5 THEN ObvRun.SetStatus(2); RETURN END;
		cp := (args.len > 5) & (args.Get(5)^ = "--dialect=cp");
		raw := ObvBuf.New();
		IF ~ObvJsonIo.ReadFile(args.Get(0)^, raw) THEN ObvRun.SetStatus(2); RETURN END;
		text := ObvStr.Decode(raw, TRUE);
		status := Extract(text, cp, args.Get(4), tla, cfg, msg);
		IF status = 0 THEN
			IF ~Write(args.Get(1)^, tla) OR ~Write(args.Get(2)^, cfg) THEN ObvRun.SetStatus(2); RETURN END
		END;
		IF ~Write(args.Get(3)^, msg) THEN ObvRun.SetStatus(2); RETURN END;
		ObvRun.SetStatus(status)
	END Run;

END ObvTla.
