MODULE ObvCertify;
(** Независимая перепроверка доказанных обязательств cvc5 и доказательствами
	Alethe (certify.py, M7). Запрос каждого обязательства, доказанного z3,
	уходит в cvc5 с выдачей доказательства в формате Alethe; доказательство
	проверяет CP (ObvAlethe, TASK.md 14.2: доказательство уровня dsl-rewrite) и/или carcara
	(--certify-checker=cp|carcara; по умолчанию CP, при установленном carcara — оба с таблицей
	согласия). Вердикт верификатора не меняется. Статусы: checked,
	holey, unchecked, rejected, unconfirmed, kernel (доказано движком
	доказательств — свой сертификат, не перезапускается). Пути к cvc5 и carcara
	и каталог файлов задаёт bin/obv (поиск как find_cvc5/find_carcara). *)

	IMPORT SYSTEM, ObvLibc, ObvStr, ObvBuf, ObvProc, ObvJsonIo, ObvAlethe, J := ObvJson, S := ObvSmt, A := ObvAst;

	CONST
		checked* = 0; holey* = 1; unchecked* = 2; rejected* = 3; unconfirmed* = 4; kernel* = 5;
		cpOnly* = 0; carcaraOnly* = 1; both* = 2;	(** чем проверяются доказательства Alethe *)
		maxProof = 16000000;	(* символов доказательства cvc5 *)

	TYPE
		Str = ObvStr.Str;

		Certifier* = POINTER TO RECORD
			cvc5, carcara, dir: Str;	(* carcara = NIL — не установлен *)
			rare: Str;	(* файл правил RARE cvc5 для carcara (TASK.md 10.6), NIL — нет *)
			timeoutMs: INTEGER;
			seq: INTEGER;
			counts-: ARRAY 6 OF INTEGER;
			mode-: INTEGER;
			agree-: ARRAY 6, 6 OF INTEGER;	(** режим both: [статус CP, статус carcara] *)
			detail-: Str	(** пояснение последнего сертификата *)
		END;

	PROCEDURE New* (IN cvc5, carcara, dir: ARRAY OF CHAR; timeoutMs: INTEGER): Certifier;
	(** carcara = "" — не найден *)
		VAR c: Certifier; i: INTEGER;
	BEGIN
		NEW(c); c.cvc5 := ObvStr.New(cvc5); c.dir := ObvStr.New(dir); c.timeoutMs := timeoutMs; c.seq := 0;
		IF carcara = "" THEN c.carcara := NIL ELSE c.carcara := ObvStr.New(carcara) END;
		c.rare := NIL;
		FOR i := 0 TO 5 DO c.counts[i] := 0 END;
		FOR i := 0 TO 35 DO c.agree[i DIV 6, i MOD 6] := 0 END;
		IF c.carcara = NIL THEN c.mode := cpOnly ELSE c.mode := both END;
		RETURN c
	END New;

	PROCEDURE (c: Certifier) SetRare* (IN path: ARRAY OF CHAR), NEW;
	(** файл правил RARE (declare-rare-rule), из правил переписывания cvc5: второй прогон cvc5 с
		--proof-granularity=dsl-rewrite, шаги rare_rewrite проверяет carcara (10.6) *)
	BEGIN
		IF path = "" THEN c.rare := NIL ELSE c.rare := ObvStr.New(path) END
	END SetRare;

	PROCEDURE (c: Certifier) SetMode* (mode: INTEGER), NEW;
	(** cpOnly, carcaraOnly (нужен carcara), both (нужен carcara) *)
	BEGIN
		c.mode := mode
	END SetMode;

	PROCEDURE (c: Certifier) HasCarcara* (): BOOLEAN, NEW;
	BEGIN
		RETURN c.carcara # NIL
	END HasCarcara;

	PROCEDURE Portable* (script: Str): Str;
	(** portable_query: без (set-option :produce-models / :timeout *)
		VAR s: ObvStr.Builder; i, j: INTEGER; line: Str;
	BEGIN
		s := ObvStr.NewBuilder(); i := 0;
		WHILE script[i] # 0X DO
			j := i; WHILE (script[j] # 0X) & (script[j] # 0AX) DO INC(j) END;
			line := ObvStr.Sub(script^, i, j - i);
			IF ~((ObvStr.Len(line^) >= 27) & (ObvStr.Sub(line^, 0, 27)^ = "(set-option :produce-models"))
				& ~((ObvStr.Len(line^) >= 21) & (ObvStr.Sub(line^, 0, 21)^ = "(set-option :timeout")) THEN
				s.AddStr(line); s.Char(0AX)
			END;
			IF script[j] = 0AX THEN i := j + 1 ELSE i := j END
		END;
		RETURN s.Done()
	END Portable;

	PROCEDURE WriteText (IN path: ARRAY OF CHAR; t: Str): BOOLEAN;
		VAR b: ObvBuf.Buffer;
	BEGIN
		b := ObvBuf.New(); J.Encode(t^, b);
		IF b.len = 0 THEN RETURN ObvJsonIo.WriteFile(path, " ", 0) END;
		RETURN ObvJsonIo.WriteFile(path, b.data^, b.len)
	END WriteText;

	PROCEDURE Unlink (IN path: ARRAY OF CHAR);
		VAR b: ObvBuf.Buffer; r: INTEGER;
	BEGIN
		b := ObvBuf.New(); b.AddString(path); b.AddChar(0X);
		r := ObvLibc.unlink(SYSTEM.ADR(b.data[0]))
	END Unlink;

	PROCEDURE Run (p: ObvProc.Process; IN errPath: ARRAY OF CHAR; timeoutMs: INTEGER; OUT out, err: Str; OUT code: INTEGER): BOOLEAN;
	(* subprocess.run(capture_output=True, timeout): FALSE — TimeoutExpired *)
		VAR b, eb: ObvBuf.Buffer; r: INTEGER;
	BEGIN
		out := ObvStr.New(""); err := ObvStr.New(""); code := -1;
		p.SetStderrFile(errPath);
		IF ~p.Start() THEN err := ObvStr.New("cannot start"); RETURN TRUE END;
		b := ObvBuf.New(); r := p.Communicate("", 0, timeoutMs, b);
		IF r # ObvProc.ok THEN p.Kill; RETURN FALSE END;
		code := p.exitCode; p.Kill;
		out := J.Decode(b);
		eb := ObvBuf.New(); IF ObvJsonIo.ReadFile(errPath, eb) THEN err := J.Decode(eb) END;
		Unlink(errPath);
		RETURN TRUE
	END Run;

	PROCEDURE Lines (t: Str): A.Names;
	(* str.splitlines() *)
		VAR l: A.Names; i, j: INTEGER;
	BEGIN
		l := A.NewNames(); i := 0;
		WHILE t[i] # 0X DO
			j := i; WHILE (t[j] # 0X) & (t[j] # 0AX) & (t[j] # 0DX) DO INC(j) END;
			l.Add(ObvStr.Sub(t^, i, j - i));
			IF (t[j] = 0DX) & (t[j + 1] = 0AX) THEN i := j + 2 ELSIF t[j] # 0X THEN i := j + 1 ELSE i := j END
		END;
		RETURN l
	END Lines;

	PROCEDURE Strip (t: Str): Str;
		VAR i, j: INTEGER;
	BEGIN
		i := 0; WHILE ObvStr.IsSpace(t[i]) DO INC(i) END;
		j := ObvStr.Len(t^); WHILE (j > i) & ObvStr.IsSpace(t[j - 1]) DO DEC(j) END;
		RETURN ObvStr.Sub(t^, i, j - i)
	END Strip;

	PROCEDURE Has (IN t, sub: ARRAY OF CHAR): BOOLEAN;
		VAR i, k: INTEGER;
	BEGIN
		i := 0;
		WHILE t[i] # 0X DO
			k := 0; WHILE (sub[k] # 0X) & (t[i + k] = sub[k]) DO INC(k) END;
			IF sub[k] = 0X THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END Has;

	PROCEDURE Index (IN t, sub: ARRAY OF CHAR): INTEGER;
		VAR i, k: INTEGER;
	BEGIN
		i := 0;
		WHILE t[i] # 0X DO
			k := 0; WHILE (sub[k] # 0X) & (t[i + k] = sub[k]) DO INC(k) END;
			IF sub[k] = 0X THEN RETURN i END;
			INC(i)
		END;
		RETURN -1
	END Index;

	PROCEDURE Translate* (proof: Str): Str;
	(** 10.6: шаги cvc5 со встроенными правилами переписывания, которых нет в файле RARE, — под имена правил
		carcara, проверяющих тот же вывод (заключение шага не меняется, carcara проверяет его своим правилом):
		rare_rewrite "evaluate" -> evaluate, rare_rewrite "arith-poly-norm" -> poly_simp,
		hole "ARITH_POLY_NORM_REL" (с посылкой) -> poly_simp_rel. Остальное — как есть *)
		VAR out: ObvStr.Builder; lines: A.Names; i, k, h: INTEGER; l: Str;
	BEGIN
		lines := Lines(proof); out := ObvStr.NewBuilder();
		FOR i := 0 TO lines.len - 1 DO
			l := lines.Get(i);
			k := Index(l^, ' :rule rare_rewrite :args ("evaluate"))');
			IF k >= 0 THEN l := ObvStr.New(ObvStr.Sub(l^, 0, k)^ + " :rule evaluate)") END;
			k := Index(l^, ' :rule rare_rewrite :args ("arith-poly-norm"))');
			IF k >= 0 THEN l := ObvStr.New(ObvStr.Sub(l^, 0, k)^ + " :rule poly_simp)") END;
			h := Index(l^, " :rule hole"); k := Index(l^, ' :args ("ARITH_POLY_NORM_REL" ');
			IF (h >= 0) & (k > h) THEN
				l := ObvStr.New(ObvStr.Sub(l^, 0, h)^ + " :rule poly_simp_rel" + ObvStr.Sub(l^, h + 11, k - h - 11)^ + ")")
			END;
			out.AddStr(l); out.Char(0AX)
		END;
		RETURN out.Done()
	END Translate;

	PROCEDURE (c: Certifier) Carcara (IN proof, problem: ARRAY OF CHAR; extra: BOOLEAN): Str, NEW;
	(* _carcara: "valid" / "holey" / "invalid (...)" или NIL — не проверено *)
		VAR p: ObvProc.Process; out, err, last: Str; code: INTEGER; lines: A.Names; s: ObvStr.Builder;
	BEGIN
		p := ObvProc.New(c.carcara^); p.AddArg("check");
		IF c.rare # NIL THEN p.AddArg("--rare-file"); p.AddArg(c.rare^) END;
		IF extra THEN p.AddArg("--allow-int-real-subtyping"); p.AddArg("--expand-let-bindings") END;
		p.AddArg(proof); p.AddArg(problem);
		IF ~Run(p, ObvStr.New(c.dir^ + "/carcara.err")^, c.timeoutMs + 60000, out, err, code) THEN RETURN NIL END;
		lines := Lines(Strip(out));
		IF lines.len > 0 THEN last := Strip(lines.Get(lines.len - 1)) ELSE last := ObvStr.New("") END;
		IF (code = 0) & ((last^ = "valid") OR (last^ = "holey")) THEN RETURN last END;
		IF code = 0 THEN RETURN NIL END;
		err := Strip(err);
		IF Has(err^, "with rule rare_rewrite") THEN RETURN NIL END;
		IF ~Has(err^, "checking failed") THEN RETURN NIL END;
		s := ObvStr.NewBuilder(); s.Add("invalid (");
		IF err^ # "" THEN last := Lines(err).Get(0); IF ObvStr.Len(last^) > 120 THEN last := ObvStr.Sub(last^, 0, 120) END; s.AddStr(last)
		ELSE s.Add("exit "); s.Int(code)
		END;
		s.Char(")");
		RETURN s.Done()
	END Carcara;

	PROCEDURE (c: Certifier) CheckCP (problem, proof: Str): INTEGER, NEW;
	(* проверка на CP (ObvAlethe); статистика правил — в cp-rules.tsv каталога сертификатов *)
		VAR st: INTEGER; stats: Str;
	BEGIN
		st := ObvAlethe.CheckText(problem^, proof^);
		stats := ObvAlethe.Stats(); IF WriteText(ObvStr.New(c.dir^ + "/cp-rules.tsv")^, stats) THEN END;
		IF ObvAlethe.detail # NIL THEN c.detail := ObvAlethe.detail ELSE c.detail := ObvStr.New("CP") END;
		IF st = ObvAlethe.checked THEN RETURN checked
		ELSIF st = ObvAlethe.holey THEN RETURN holey
		ELSIF st = ObvAlethe.rejected THEN c.detail := ObvStr.New("CP: rejected: " + c.detail^); RETURN rejected
		END;
		c.detail := ObvStr.New("CP could not read the proof: " + c.detail^);
		RETURN unchecked
	END CheckCP;

	PROCEDURE (c: Certifier) Query2 (script: Str; dsl, cp: BOOLEAN): INTEGER, NEW;
	(* один прогон cvc5 + carcara; dsl — --proof-granularity=dsl-rewrite и Translate (10.6) *)
		VAR base, problem, proofPath, out, err, first, verdict: Str; s: ObvStr.Builder; p: ObvProc.Process; code, i: INTEGER;
			lines: A.Names; pb: ObvStr.Builder;
	BEGIN
		INC(c.seq);
		s := ObvStr.NewBuilder(); s.AddStr(c.dir); s.Add("/q");
		i := 10000; WHILE (i > 1) & (c.seq < i) DO s.Char("0"); i := i DIV 10 END; s.Int(c.seq);
		base := s.Done();
		problem := ObvStr.New(base^ + ".smt2"); proofPath := ObvStr.New(base^ + ".alethe");
		IF ~WriteText(problem^, Portable(script)) THEN c.detail := ObvStr.New("cannot write problem"); RETURN unconfirmed END;
		p := ObvProc.New(c.cvc5^);
		p.AddArg("--dump-proofs"); p.AddArg("--proof-format-mode=alethe"); p.AddArg("--simplification=none");
		p.AddArg("--dag-thresh=0");
		IF dsl THEN p.AddArg("--proof-granularity=dsl-rewrite") END;
		s := ObvStr.NewBuilder(); s.Add("--tlimit="); s.Int(MAX(1000, c.timeoutMs)); p.AddArg(s.Done()^);
		p.AddArg(problem^);
		IF ~Run(p, ObvStr.New(base^ + ".err")^, c.timeoutMs + 20000, out, err, code) THEN
			c.detail := ObvStr.New("cvc5 timeout"); RETURN unconfirmed
		END;
		lines := Lines(out);
		IF (lines.len = 0) OR (Strip(lines.Get(0))^ # "unsat") THEN
			IF lines.len > 0 THEN first := Strip(lines.Get(0))
			ELSE
				lines := Lines(Strip(err));
				IF lines.len > 0 THEN first := lines.Get(0) ELSE first := ObvStr.New("no answer") END
			END;
			IF ObvStr.Len(first^) > 120 THEN first := ObvStr.Sub(first^, 0, 120) END;
			c.detail := ObvStr.New("cvc5: " + first^); RETURN unconfirmed
		END;
		IF ObvStr.Len(out^) > maxProof THEN	(* не переводится и не проверяется: дорого (Translate, carcara, CP) *)
			s := ObvStr.NewBuilder(); s.Add("proof too large ("); s.Int(ObvStr.Len(out^) DIV 1000000); s.Add(" MB), not checked");
			c.detail := s.Done(); RETURN unchecked
		END;
		pb := ObvStr.NewBuilder();
		FOR i := 1 TO lines.len - 1 DO IF i > 1 THEN pb.Char(0AX) END; pb.AddStr(lines.Get(i)) END;
		pb.Char(0AX);
		IF cp THEN proofPath := ObvStr.New(base^ + ".cp.alethe") ELSIF dsl THEN proofPath := ObvStr.New(base^ + ".dsl.alethe") END;
		first := Translate(pb.Done());
		IF ~WriteText(proofPath^, first) THEN c.detail := ObvStr.New("cannot write proof") END;
		IF cp THEN RETURN c.CheckCP(Portable(script), first) END;
		IF c.carcara = NIL THEN c.detail := ObvStr.New("carcara not installed"); RETURN unchecked END;
		verdict := c.Carcara(proofPath^, problem^, FALSE);
		IF verdict = NIL THEN verdict := c.Carcara(proofPath^, problem^, TRUE) END;
		IF verdict = NIL THEN
			c.detail := ObvStr.New("carcara could not check the proof (parse error or RARE rewrite steps)"); RETURN unchecked
		END;
		IF verdict^ = "valid" THEN c.detail := ObvStr.New("carcara: valid"); RETURN checked END;
		IF verdict^ = "holey" THEN c.detail := ObvStr.New("carcara: valid with holes"); RETURN holey END;
		c.detail := ObvStr.New("carcara: " + verdict^); RETURN rejected
	END Query2;

	PROCEDURE (c: Certifier) Query1 (script: Str; dsl: BOOLEAN): INTEGER, NEW;
	BEGIN
		RETURN c.Query2(script, dsl, FALSE)
	END Query1;

	PROCEDURE (c: Certifier) Query* (script: Str): INTEGER, NEW;
	(** certify_query: статус сертификата запроса z3. С файлом RARE (10.6) запрос, не получивший «valid»
		обычным путём, перепроверяется с доказательством уровня dsl-rewrite (без дыр TRUST_THEORY_REWRITE,
		переписывания — шаги RARE); берётся лучший статус: checked, holey, unchecked *)
		VAR st, st2: INTEGER; d: Str;
	BEGIN
		st := c.Query1(script, FALSE);
		IF (c.rare # NIL) & (c.carcara # NIL) & ((st = holey) OR (st = unchecked)) THEN
			d := c.detail; DEC(c.seq);
			st2 := c.Query1(script, TRUE);
			IF (st2 = checked) OR (st2 = holey) & (st = unchecked) THEN
				st := st2; c.detail := ObvStr.New(c.detail^ + " (dsl-rewrite, RARE)")
			ELSE c.detail := d
			END
		END;
		RETURN st
	END Query;

	PROCEDURE (c: Certifier) Run1 (script: Str; cp: BOOLEAN): INTEGER, NEW;
	BEGIN
		IF cp THEN RETURN c.Query2(script, TRUE, TRUE) END;
		RETURN c.Query(script)
	END Run1;

	PROCEDURE (c: Certifier) Status (b: S.SmtBuilder; asm: A.Names; goal: Str; bitvec, cp: BOOLEAN): INTEGER, NEW;
	(* статус одного проверщика; cvc5 не подтвердил — повтор с однократной развёрткой *)
		VAR st, second: INTEGER; unfold: Str;
	BEGIN
		st := c.Run1(b.Query(asm, goal, 0), cp);
		IF (st = unconfirmed) & ~bitvec THEN
			unfold := b.UnfoldOnceQuery(asm, goal, 0);
			IF unfold # NIL THEN
				second := c.Run1(unfold, cp);
				IF second # unconfirmed THEN st := second END
			END
		END;
		RETURN st
	END Status;

	PROCEDURE (c: Certifier) Obligation* (b: S.SmtBuilder; asm: A.Names; goal: Str; reason: Str; bitvec: BOOLEAN): INTEGER, NEW;
	(** certify_result для доказанного обязательства: статус добавлен в counts. Режим both: статус — CP,
		статус carcara идёт в таблицу согласия *)
		VAR st, st2: INTEGER; d: Str;
	BEGIN
		IF (reason # NIL) & (ObvStr.Len(reason^) >= 12) & (ObvStr.Sub(reason^, 0, 12)^ = "proof engine") THEN
			st := kernel; c.detail := reason
		ELSIF c.mode = carcaraOnly THEN st := c.Status(b, asm, goal, bitvec, FALSE)
		ELSE
			st := c.Status(b, asm, goal, bitvec, TRUE);
			IF c.mode = both THEN
				d := c.detail; st2 := c.Status(b, asm, goal, bitvec, FALSE); INC(c.agree[st, st2]); c.detail := d
			END
		END;
		INC(c.counts[st]);
		RETURN st
	END Obligation;

	PROCEDURE (c: Certifier) NoQuery*, NEW;
	(** доказанное обязательство без запроса SMT (отчёт без builder): unconfirmed *)
	BEGIN
		c.detail := ObvStr.New("no SMT query recorded"); INC(c.counts[unconfirmed])
	END NoQuery;

	PROCEDURE (c: Certifier) Summary* (): Str, NEW;
	(** CertifyStats.summary *)
		VAR s: ObvStr.Builder; i, total: INTEGER;
	BEGIN
		total := 0; FOR i := 0 TO 5 DO INC(total, c.counts[i]) END;
		s := ObvStr.NewBuilder();
		s.Add("certify: "); s.Int(total); s.Add(" proved obligation(s); doubly confirmed (Z3 + cvc5): ");
		s.Int(c.counts[checked] + c.counts[holey] + c.counts[unchecked]);
		IF c.mode = carcaraOnly THEN
			s.Add(" [Alethe proof checked by carcara: "); s.Int(c.counts[checked]); s.Add(" valid, ");
			s.Int(c.counts[holey]); s.Add(" valid with trusted holes; cvc5-confirmed, unchecked: "); s.Int(c.counts[unchecked]);
			s.Add("]; carcara rejected: ")
		ELSE
			s.Add(" [Alethe proof checked in CP: "); s.Int(c.counts[checked]); s.Add(" valid, ");
			s.Int(c.counts[holey]); s.Add(" valid with unchecked steps; cvc5-confirmed, unchecked: "); s.Int(c.counts[unchecked]);
			s.Add("]; CP rejected: ")
		END;
		s.Int(c.counts[rejected]); s.Add("; not confirmed by cvc5: "); s.Int(c.counts[unconfirmed]);
		s.Add("; kernel-checked (not re-run): "); s.Int(c.counts[kernel]);
		RETURN s.Done()
	END Summary;

	PROCEDURE Name (st: INTEGER): Str;
	BEGIN
		CASE st OF
		| checked: RETURN ObvStr.New("checked") | holey: RETURN ObvStr.New("holey") | unchecked: RETURN ObvStr.New("unchecked")
		| rejected: RETURN ObvStr.New("rejected") | unconfirmed: RETURN ObvStr.New("unconfirmed") | kernel: RETURN ObvStr.New("kernel")
		END
	END Name;

	PROCEDURE (c: Certifier) Agreement* (): Str, NEW;
	(** режим both: «CP/carcara: checked/checked N, ...; agree A of T» — непустые клетки таблицы; NIL в других режимах *)
		VAR s: ObvStr.Builder; i, j, same, total: INTEGER; first: BOOLEAN;
	BEGIN
		IF c.mode # both THEN RETURN NIL END;
		s := ObvStr.NewBuilder(); s.Add("CP/carcara:"); first := TRUE; same := 0; total := 0;
		FOR i := 0 TO 5 DO
			FOR j := 0 TO 5 DO
				IF c.agree[i, j] > 0 THEN
					IF ~first THEN s.Char(",") END; first := FALSE;
					s.Char(" "); s.AddStr(Name(i)); s.Char("/"); s.AddStr(Name(j)); s.Char(" "); s.Int(c.agree[i, j]);
					INC(total, c.agree[i, j]); IF i = j THEN INC(same, c.agree[i, j]) END
				END
			END
		END;
		IF first THEN s.Add(" none") END;
		s.Add("; same status: "); s.Int(same); s.Add(" of "); s.Int(total);
		RETURN s.Done()
	END Agreement;

END ObvCertify.
