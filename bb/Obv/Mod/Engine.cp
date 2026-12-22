MODULE ObvEngine;
(** Цикл доказательства и кэш лемм (proof_engine.py, M7): точный кэш
	доказательств (переудостоверяется оракулом и перепроверяется ядром),
	замкнутые леммы кэша (с версиями tool/kernel/z3; устаревшие или
	безверсионные перепроверяются перед использованием, неисправимые — с
	громким предупреждением), прямой SMT для бескванторных целей и цикл агента
	propose -> certify/check -> отзыв -> propose. Файл кэша пишется
	json.dumps(ensure_ascii=False, indent=2, sort_keys=True), байт в байт как
	LemmaCache._save. Предупреждения warnings.warn копятся в warnings. *)

	IMPORT ObvStr, ObvMap, ObvBuf, ObvProc, ObvSmt, ObvJsonIo, ObvLibc, S := SYSTEM, J := ObvJson, F := ObvFol,
		P := ObvProof, PJ := ObvProofJson, K := ObvKernel, O := ObvOracle, Pk := ObvPacket, Ag := ObvAgent,
		ObvSha256, A := ObvAst;

	CONST
		toolVersion* = "0.3.0"; kernelVersion* = "1";
		z3Python* = "not installed";	(** у CP нет пакета z3-solver Python *)
		cacheFormat = 2;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;

		Cache* = POINTER TO RECORD	(** LemmaCache *)
			path-: Str;	(** NIL — только в памяти *)
			versions: J.Obj;	(* NIL — None *)
			data-: J.Obj
		END;

		Entry = POINTER TO RECORD	(* closed_lemma_entries *)
			key, name: Str;
			formula: F.Expr;
			proof, versions, packet: J.Obj	(* NIL — None *)
		END;

		Outcome* = POINTER TO RECORD	(** ProofOutcome *)
			status-, method-: Str;	(** "proved" | "unproven"; "smt" | "agent+kernel" | "cache" | "cached_lemma" *)
			attempts-: INTEGER;
			proof-: P.Term;
			kernelResult-: K.Result;
			classification-: Pk.Classification;
			message-: Str;
			cached-: BOOLEAN;
			smtChecks-: INTEGER;
			smtLog-: A.Names;
			oracleLemmas-: Map;
			structural-: P.Term
		END;

		Engine* = POINTER TO RECORD	(** ProofEngine *)
			cache*: Cache;
			agent*: Ag.Agent;	(** NIL — HeuristicAgent на каждый вызов *)
			timeoutMs*, maxAttempts*, maxNodes*: INTEGER;
			agentTimeoutMs*: INTEGER;	(** 0 — без срока *)
			solver: ObvSmt.Solver;
			z3path: Str;
			versions: J.Obj
		END;

		Check = POINTER TO RECORD	(* результат _check_candidate *)
			result: K.Result;
			cert: O.Certification;
			error: Str
		END;

	VAR
		warnings*: A.Names;	(** тексты warnings.warn (RuntimeWarning) по порядку *)
		z3Cache: ObvMap.Map;

	PROCEDURE Warn (msg: Str);
	BEGIN
		warnings.Add(msg)
	END Warn;

	(* --- кэш --------------------------------------------------------------- *)

	PROCEDURE NewCache* (path: Str): Cache;
	(** LemmaCache(path): читает существующий файл; NIL — ошибка (ObvFol: ValueError с текстом) *)
		VAR c: Cache; b: ObvBuf.Buffer; v, rv: J.Value; err: Str; raw, d: J.Obj;
	BEGIN
		NEW(c); c.path := path; c.versions := NIL;
		c.data := J.NewObj(); c.data.Put("version", J.NewInt(cacheFormat)); c.data.Put("versions", J.NewNull());
		c.data.Put("proofs", J.NewObj()); c.data.Put("closed_lemmas", J.NewObj());
		IF path # NIL THEN
			b := ObvBuf.New();
			IF ObvJsonIo.ReadFile(path^, b) THEN
				J.ParseBytes(b, v, err);
				IF v = NIL THEN F.Raise(F.valueError, err); RETURN NIL END;
				raw := J.AsObj(v);
				IF raw = NIL THEN F.Raise(F.valueError, F.Cat("invalid cache file ", path^, "", "")); RETURN NIL END;
				rv := raw.Get("versions");
				IF J.AsObj(rv) # NIL THEN c.versions := J.AsObj(rv).Copy() END;
				IF c.versions # NIL THEN c.data.Put("versions", c.versions.Copy()) END;
				d := J.AsObj(raw.Get("proofs")); IF d # NIL THEN c.data.Put("proofs", d.Copy()) END;
				d := J.AsObj(raw.Get("closed_lemmas")); IF d # NIL THEN c.data.Put("closed_lemmas", d.Copy()) END
			END
		END;
		RETURN c
	END NewCache;

	PROCEDURE (c: Cache) Text* (): ObvBuf.Buffer, NEW;
	(** json.dumps(self.data, ensure_ascii=False, indent=2, sort_keys=True) в UTF-8 *)
		VAR b: ObvBuf.Buffer;
	BEGIN
		b := ObvBuf.New(); J.DumpsBytes(c.data, J.indent2, TRUE, b); RETURN b
	END Text;

	PROCEDURE Ascii (IN s: ARRAY OF CHAR): POINTER TO ARRAY OF SHORTCHAR;
		VAR b: ObvBuf.Buffer; a: POINTER TO ARRAY OF SHORTCHAR; i: INTEGER;
	BEGIN
		b := ObvBuf.New(); b.AddString(s);
		NEW(a, b.len + 1); FOR i := 0 TO b.len - 1 DO a[i] := b.data[i] END; a[b.len] := 0X;
		RETURN a
	END Ascii;

	PROCEDURE (c: Cache) Save, NEW;
	(* _save: запись во временный файл и замена (rename) *)
		VAR b: ObvBuf.Buffer; tmp: Str; ok: BOOLEAN; r: INTEGER; a1, a2: POINTER TO ARRAY OF SHORTCHAR;
	BEGIN
		IF c.path = NIL THEN RETURN END;
		b := c.Text();
		tmp := F.Cat(c.path^, ".tmp", "", "");
		IF b.len = 0 THEN b.AddChar(0X); b.Truncate(0) END;
		ok := ObvJsonIo.WriteFile(tmp^, b.data^, b.len);
		IF ok THEN
			a1 := Ascii(tmp^); a2 := Ascii(c.path^);
			r := ObvLibc.rename(S.ADR(a1[0]), S.ADR(a2[0]))
		END
	END Save;

	PROCEDURE (c: Cache) Proofs (): J.Obj, NEW;
	BEGIN
		RETURN J.AsObj(c.data.Get("proofs"))
	END Proofs;

	PROCEDURE (c: Cache) Lemmas (): J.Obj, NEW;
	BEGIN
		RETURN J.AsObj(c.data.Get("closed_lemmas"))
	END Lemmas;

	PROCEDURE (c: Cache) LookupProof* (IN key: ARRAY OF CHAR): J.Obj, NEW;
		VAR e: J.Obj;
	BEGIN
		e := J.AsObj(c.Proofs().Get(key)); IF e = NIL THEN RETURN NIL END;
		RETURN J.AsObj(e.Get("proof"))
	END LookupProof;

	PROCEDURE VersionsValue (v: J.Obj): J.Value;
	BEGIN
		IF v = NIL THEN RETURN J.NewNull() END;
		RETURN v.Copy()
	END VersionsValue;

	PROCEDURE (c: Cache) SetVersions* (v: J.Obj), NEW;
	BEGIN
		c.versions := v.Copy(); c.data.Put("versions", v.Copy())
	END SetVersions;

	PROCEDURE (c: Cache) StoreProof* (IN key: ARRAY OF CHAR; proof: J.Obj), NEW;
		VAR e: J.Obj;
	BEGIN
		e := J.NewObj(); e.Put("proof", proof); e.Put("versions", VersionsValue(c.versions));
		c.Proofs().Put(key, e); c.Save
	END StoreProof;

	PROCEDURE (c: Cache) Entries (): A.List, NEW;
	(* closed_lemma_entries: с предупреждениями CACHE_ENTRY_UNRECOVERABLE *)
		VAR l: A.List; d, o: J.Obj; i: INTEGER; key, label: Str; name: J.Value; fdata: J.Value; f: F.Expr; e: Entry;
			s: ObvStr.Builder;
	BEGIN
		l := A.NewList(); d := c.Lemmas();
		FOR i := 0 TO d.Len() - 1 DO
			key := d.Key(i); o := J.AsObj(d.Val(i));
			IF o # NIL THEN name := o.Get("name") ELSE name := NIL END;
			IF (name # NIL) & (name IS J.String) THEN label := name(J.String).s
			ELSE s := ObvStr.NewBuilder(); s.Repr(key^); label := s.Done()
			END;
			IF o = NIL THEN
				Warn(F.Cat("lemma cache: CACHE_ENTRY_UNRECOVERABLE: cached lemma ", label^, " ignored: entry is not an object", ""))
			ELSE
				fdata := o.Get("formula");
				IF ~((name # NIL) & (name IS J.String)) OR (J.AsObj(fdata) = NIL) THEN
					Warn(F.Cat("lemma cache: CACHE_ENTRY_UNRECOVERABLE: cached lemma ", label^, " ignored: missing name or formula", ""))
				ELSE
					f := PJ.ExprFromJson(fdata);
					IF f = NIL THEN
						s := ObvStr.NewBuilder(); s.Add("lemma cache: CACHE_ENTRY_UNRECOVERABLE: cached lemma "); s.AddStr(label);
						s.Add(" ignored: formula cannot be decoded: "); s.AddStr(F.errMsg); F.Clear; Warn(s.Done())
					ELSE
						NEW(e); e.key := key; e.name := label; e.formula := f;
						e.proof := J.AsObj(o.Get("proof")); e.versions := J.AsObj(o.Get("versions")); e.packet := J.AsObj(o.Get("packet"));
						IF e.versions # NIL THEN e.versions := e.versions.Copy() END;
						l.Add(e)
					END
				END
			END
		END;
		RETURN l
	END Entries;

	PROCEDURE (c: Cache) ClosedLemmaCount* (): INTEGER, NEW;
	(** len(closed_lemmas()) *)
		VAR l: A.List;
	BEGIN
		l := c.Entries(); RETURN l.len
	END ClosedLemmaCount;

	PROCEDURE (c: Cache) AddClosedLemma (name: Str; formula: F.Expr; proof, packet, versions: J.Obj), NEW;
		VAR e: J.Obj; chosen: J.Obj;
	BEGIN
		IF versions # NIL THEN chosen := versions ELSE chosen := c.versions END;
		e := J.NewObj(); e.Put("name", J.NewStr(name)); e.Put("formula", PJ.ExprToJson(formula)); e.Put("proof", proof);
		e.Put("versions", VersionsValue(chosen));
		IF packet = NIL THEN e.Put("packet", J.NewNull()) ELSE e.Put("packet", packet) END;
		c.Lemmas().Put(F.FormulaKey(formula)^, e); c.Save
	END AddClosedLemma;

	PROCEDURE (c: Cache) MarkCurrent (IN key: ARRAY OF CHAR; versions: J.Obj), NEW;
		VAR e: J.Obj;
	BEGIN
		e := J.AsObj(c.Lemmas().Get(key));
		IF e # NIL THEN e.Put("versions", versions.Copy()); c.Save END
	END MarkCurrent;

	(* --- версии ------------------------------------------------------------ *)

	PROCEDURE Z3Version* (IN path: ARRAY OF CHAR): Str;
	(** z3_version: первая строка `z3 --version`; "unavailable" — z3 не запускается *)
		VAR p: ObvProc.Process; b: ObvBuf.Buffer; r, i, j: INTEGER; t: Str; v: ANYPTR;
	BEGIN
		v := z3Cache.Get(path);
		IF v # NIL THEN RETURN v(F.Box).s END;
		p := ObvProc.New(path); p.AddArg("--version"); b := ObvBuf.New();
		IF ~p.Start() THEN RETURN ObvStr.New("unavailable") END;
		r := p.ReadUntil("", 10000, b); p.Close(1000);
		IF (b.len = 0) & (p.exitCode = 127) THEN RETURN ObvStr.New("unavailable") END;
		t := J.Decode(b);
		i := 0; WHILE ObvStr.IsSpace(t[i]) DO INC(i) END;
		j := i; WHILE (t[j] # 0X) & ~ObvStr.IsLineBreak(t[j]) DO INC(j) END;
		WHILE (j > i) & ObvStr.IsSpace(t[j - 1]) DO DEC(j) END;
		IF j = i THEN t := ObvStr.New("unknown") ELSE t := ObvStr.Sub(t^, i, j - i) END;
		F.PutS(z3Cache, path, t);
		RETURN t
	END Z3Version;

	(* --- движок -------------------------------------------------------------- *)

	PROCEDURE NewEngine* (solver: ObvSmt.Solver; IN z3path: ARRAY OF CHAR): Engine;
	(** ProofEngine(): timeout 10000, max_attempts 2, max_proof_nodes 5000, agent_timeout 60 с *)
		VAR e: Engine;
	BEGIN
		NEW(e); e.cache := NIL; e.agent := NIL; e.timeoutMs := 10000; e.maxAttempts := 2; e.maxNodes := 5000;
		e.agentTimeoutMs := 60000; e.solver := solver; e.z3path := ObvStr.New(z3path); e.versions := NIL;
		RETURN e
	END NewEngine;

	PROCEDURE (e: Engine) CacheVersions* (): J.Obj, NEW;
		VAR o: J.Obj;
	BEGIN
		IF e.versions = NIL THEN
			o := J.NewObj(); o.Put("tool", J.NewString(toolVersion)); o.Put("kernel", J.NewString(kernelVersion));
			o.Put("z3_binary", J.NewStr(Z3Version(e.z3path^))); o.Put("z3_python", J.NewString(z3Python));
			e.versions := o
		END;
		RETURN e.versions
	END CacheVersions;

	PROCEDURE (e: Engine) CheckCandidate (proof: P.Term; packet: Pk.Packet; context: Map; kernel: K.Kernel): Check, NEW;
	(* _check_candidate *)
		VAR r: Check; nodes: INTEGER; s: ObvStr.Builder; oracle: O.Oracle; cert: O.Certifier; c: O.Certification;
			final: Map; j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		NEW(r); r.result := NIL; r.cert := NIL; r.error := ObvStr.New("");
		nodes := P.Count(proof);
		IF nodes > e.maxNodes THEN
			s := ObvStr.NewBuilder(); s.Add("proof has "); s.Int(nodes); s.Add(" nodes, exceeding the limit "); s.Int(e.maxNodes);
			r.error := s.Done(); RETURN r
		END;
		oracle := O.NewOracle(e.solver, e.timeoutMs);
		cert := O.NewCertifier(packet.defs, oracle);
		IF cert # NIL THEN c := cert.Certify(proof, packet.variables, context, packet.goal) ELSE c := NIL END;
		IF c = NIL THEN r.error := F.errMsg; F.Clear; RETURN r END;
		final := F.CopyMap(context);
		FOR j := 0 TO c.lemmas.Slots() - 1 DO IF c.lemmas.At(j, k, v, x) THEN final.Put(k^, v) END END;
		r.cert := c;
		r.result := kernel.Check(c.proof, packet.variables, final, packet.goal);
		IF ~r.result.ok THEN
			IF (r.result.error # NIL) & (r.result.error^ # "") THEN r.error := r.result.error
			ELSE r.error := ObvStr.New("kernel rejected the proof term")
			END
		END;
		RETURN r
	END CheckCandidate;

	PROCEDURE Good (c: Check): BOOLEAN;
	BEGIN
		RETURN (c.result # NIL) & (c.cert # NIL) & c.result.ok
	END Good;

	PROCEDURE FreeVarsPacket (formula: F.Expr): Pk.Packet;
	(* HandoffPacket(goal=formula, variables=free_vars(formula)) *)
		VAR p: Pk.Packet; fv: Map;
	BEGIN
		fv := F.FreeVars(formula); IF fv = NIL THEN RETURN NIL END;
		p := Pk.New(formula); p.variables := fv;
		RETURN p
	END FreeVarsPacket;

	PROCEDURE (e: Engine) Revalidate (en: Entry; trusted: Map; OUT reason: Str): BOOLEAN, NEW;
	(* _revalidate_closed_lemma *)
		VAR packet: Pk.Packet; defs, context: Map; proof: P.Term; j, suffix: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
			safe: Str; s: ObvStr.Builder; kernel: K.Kernel; c: Check;
	BEGIN
		reason := NIL;
		IF en.packet # NIL THEN
			packet := Pk.FromJson(en.packet);
			IF packet = NIL THEN reason := F.Cat("stored packet cannot be decoded: ", F.errMsg^, "", ""); F.Clear; RETURN FALSE END
		ELSE
			packet := FreeVarsPacket(en.formula);
			IF packet = NIL THEN reason := F.Cat("formula variables cannot be determined: ", F.errMsg^, "", ""); F.Clear; RETURN FALSE END
		END;
		defs := packet.Validate();
		IF defs = NIL THEN reason := F.Cat("stored packet is invalid: ", F.errMsg^, "", ""); F.Clear; RETURN FALSE END;
		IF ~packet.IsClosed() THEN
			IF ~F.Ok() THEN F.Clear END;
			reason := ObvStr.New("cached entry does not describe a closed lemma"); RETURN FALSE
		END;
		IF en.proof = NIL THEN reason := ObvStr.New("stored proof is missing or not an object"); RETURN FALSE END;
		proof := PJ.ProofFromJson(en.proof);
		IF proof = NIL THEN reason := F.Cat("stored proof cannot be decoded: ", F.errMsg^, "", ""); F.Clear; RETURN FALSE END;
		context := packet.AllNamedFormulas();
		FOR j := 0 TO trusted.Slots() - 1 DO
			IF trusted.At(j, k, v, x) THEN
				safe := ObvStr.New(k^); suffix := 1;
				WHILE context.Has(safe^) DO
					s := ObvStr.NewBuilder(); s.Add(k^); s.Char("_"); s.Int(suffix); safe := s.Done(); INC(suffix)
				END;
				context.Put(safe^, v)
			END
		END;
		kernel := K.NewKernel(packet.defs, e.maxNodes);
		IF kernel = NIL THEN reason := F.errMsg; F.Clear; RETURN FALSE END;
		c := e.CheckCandidate(proof, packet, context, kernel);
		IF ~Good(c) THEN
			IF c.error^ # "" THEN reason := c.error ELSE reason := ObvStr.New("proof did not pass certification/kernel check") END;
			RETURN FALSE
		END;
		RETURN TRUE
	END Revalidate;

	PROCEDURE NewOutcome (IN status, method: ARRAY OF CHAR; attempts: INTEGER; cls: Pk.Classification): Outcome;
		VAR o: Outcome;
	BEGIN
		NEW(o); o.status := ObvStr.New(status); o.method := ObvStr.New(method); o.attempts := attempts;
		o.classification := cls; o.message := ObvStr.New(""); o.cached := FALSE; o.smtChecks := 0;
		o.smtLog := A.NewNames(); o.oracleLemmas := ObvMap.New();
		RETURN o
	END NewOutcome;

	PROCEDURE Fill (o: Outcome; c: Check);
	BEGIN
		o.kernelResult := c.result;
		IF c.cert # NIL THEN
			o.smtChecks := c.cert.smtChecks; o.smtLog := c.cert.smtLog; o.oracleLemmas := F.CopyMap(c.cert.lemmas);
			o.structural := c.cert.proof
		END
	END Fill;

	PROCEDURE SameVersions (a, b: J.Obj): BOOLEAN;
	(* entry["versions"] == cache_versions *)
		VAR i: INTEGER; x, y: J.Value;
	BEGIN
		IF (a = NIL) OR (b = NIL) THEN RETURN a = b END;
		IF a.Len() # b.Len() THEN RETURN FALSE END;
		FOR i := 0 TO a.Len() - 1 DO
			x := a.Val(i); y := b.Get(a.Key(i)^);
			IF (y = NIL) OR (J.Dumps(x, J.compact, TRUE)^ # J.Dumps(y, J.compact, TRUE)^) THEN RETURN FALSE END
		END;
		RETURN TRUE
	END SameVersions;

	PROCEDURE (e: Engine) Success (packet: Pk.Packet; defs: Map; key: Str; cacheVersions: J.Obj; proof: P.Term;
		IN method: ARRAY OF CHAR; attempts: INTEGER; c: Check; cls: Pk.Classification): Outcome, NEW;
		VAR o: Outcome; pd: J.Obj; g: F.Expr; short: Str; b: ObvBuf.Buffer;
	BEGIN
		IF e.cache # NIL THEN
			pd := PJ.ProofToJson(proof);
			e.cache.StoreProof(key^, pd);
			IF packet.IsClosed() THEN
				g := F.Unfold(packet.goal, defs);
				short := ObvSha256.OfString(F.FormulaKey(g)^);
				e.cache.AddClosedLemma(F.Cat("cached_", ObvStr.Sub(short^, 0, 12)^, "", ""), g, pd, packet.ToJson(), cacheVersions)
			END;
			F.Clear
		END;
		o := NewOutcome("proved", method, attempts, cls); o.proof := proof; Fill(o, c);
		RETURN o
	END Success;

	PROCEDURE (e: Engine) Propose (agent: Ag.Agent; packet: Pk.Packet; feedback: Str): P.Term, NEW;
	(* _propose: срок внешнего агента — меньший из его собственного и agent_timeout_s. Встроенный
		агент в CP не прерывается (нет потоков): его работа ограничена бюджетами (ADR 0010) *)
	BEGIN
		IF agent IS Ag.External THEN agent(Ag.External).limitMs := e.agentTimeoutMs END;
		RETURN agent.Propose(packet, feedback)
	END Propose;

	PROCEDURE (e: Engine) Prove* (packet: Pk.Packet): Outcome, NEW;
	(** ProofEngine.prove; NIL — внутренний сбой (ObvFol: текст для «proof engine crashed») *)
		VAR defs, original, agentContext, existing, trusted, failures, cachedExtra, m: Map; cls: Pk.Classification;
			key, safe, reason, goalKey: Str; kernel: K.Kernel; cacheVersions: J.Obj; entries, trustedL, pending, next: A.List;
			i, j, suffix, attempts: INTEGER; en: Entry; progressed: BOOLEAN; s: ObvStr.Builder; trustedKeys: Map;
			k: ObvMap.Key; v: ANYPTR; x: LONGINT; cp: J.Obj; proof, candidate: P.Term; c: Check; o: Outcome;
			g: F.Expr; using: A.Names; agent: Ag.Agent; agentPacket: Pk.Packet; feedback: Str; last: Check;
	BEGIN
		defs := packet.Validate(); IF defs = NIL THEN RETURN NIL END;
		original := packet.AllNamedFormulas(); IF original = NIL THEN RETURN NIL END;
		cls := Pk.Classify(packet); IF cls = NIL THEN RETURN NIL END;
		key := packet.Key();
		kernel := K.NewKernel(packet.defs, e.maxNodes); IF kernel = NIL THEN RETURN NIL END;
		cachedExtra := ObvMap.New(); agentContext := F.CopyMap(original);
		existing := ObvMap.New();
		FOR j := 0 TO original.Slots() - 1 DO IF original.At(j, k, v, x) THEN existing.Put(F.FormulaKey(v(F.Expr))^, NIL) END END;
		cacheVersions := NIL;
		IF e.cache # NIL THEN
			cacheVersions := e.CacheVersions();
			e.cache.SetVersions(cacheVersions);
			entries := e.cache.Entries();
			trustedL := A.NewList(); pending := A.NewList();
			FOR i := 0 TO entries.len - 1 DO
				en := entries.Get(i)(Entry);
				IF SameVersions(en.versions, cacheVersions) THEN trustedL.Add(en) ELSE pending.Add(en) END
			END;
			trusted := ObvMap.New();
			FOR i := 0 TO trustedL.len - 1 DO en := trustedL.Get(i)(Entry); trusted.Put(en.name^, en.formula) END;
			failures := ObvMap.New();
			WHILE pending.len > 0 DO
				progressed := FALSE; next := A.NewList();
				FOR i := 0 TO pending.len - 1 DO
					en := pending.Get(i)(Entry);
					IF e.Revalidate(en, trusted, reason) THEN
						e.cache.MarkCurrent(en.key^, cacheVersions);
						trusted.Put(en.name^, en.formula); trustedL.Add(en); progressed := TRUE;
						IF failures.Delete(en.key^) THEN END
					ELSE
						next.Add(en); F.PutS(failures, en.key^, reason)
					END
				END;
				IF ~progressed THEN
					(* pending остаётся прежним *)
				ELSE pending := next
				END;
				IF ~progressed THEN
					FOR i := 0 TO pending.len - 1 DO
						en := pending.Get(i)(Entry);
						reason := F.GetS(failures, en.key^);
						IF reason = NIL THEN reason := ObvStr.New("stored proof could not be revalidated") END;
						s := ObvStr.NewBuilder(); s.Add("lemma cache: ");
						IF en.versions = NIL THEN s.Add("LEGACY_UNRECOVERABLE") ELSE s.Add("STALE_LEMMA_UNRECOVERABLE") END;
						s.Add(": closed lemma "); s.Repr(en.name^); s.Add(" ignored: "); s.AddStr(reason);
						Warn(s.Done())
					END;
					pending := A.NewList()
				END
			END;
			trustedKeys := ObvMap.New();
			FOR i := 0 TO trustedL.len - 1 DO trustedKeys.Put(trustedL.Get(i)(Entry).key^, NIL) END;
			FOR i := 0 TO entries.len - 1 DO
				en := entries.Get(i)(Entry);
				IF trustedKeys.Has(en.key^) & ~existing.Has(F.FormulaKey(en.formula)^) THEN
					safe := en.name; suffix := 1;
					WHILE agentContext.Has(safe^) DO
						s := ObvStr.NewBuilder(); s.AddStr(en.name); s.Char("_"); s.Int(suffix); safe := s.Done(); INC(suffix)
					END;
					agentContext.Put(safe^, en.formula); cachedExtra.Put(safe^, en.formula)
				END
			END
		END;

		(* 1. точный кэш *)
		IF e.cache # NIL THEN
			cp := e.cache.LookupProof(key^);
			IF cp # NIL THEN
				proof := PJ.ProofFromJson(cp);
				IF proof = NIL THEN F.Clear END;
				IF proof # NIL THEN
					c := e.CheckCandidate(proof, packet, agentContext, kernel);
					IF Good(c) THEN
						o := NewOutcome("proved", "cache", 0, cls); o.proof := proof; o.cached := TRUE;
						o.message := ObvStr.New("exact proof reused from cache, re-certified by the oracle and re-checked by the kernel");
						Fill(o, c); RETURN o
					END
				END
			END
		END;

		(* 2. цель — замкнутая лемма кэша *)
		g := F.Unfold(packet.goal, defs); IF g = NIL THEN RETURN NIL END;
		goalKey := F.FormulaKey(g);
		FOR j := 0 TO cachedExtra.Slots() - 1 DO
			IF cachedExtra.At(j, k, v, x) & (F.FormulaKey(v(F.Expr))^ = goalKey^) THEN
				using := A.NewNames(); using.Add(ObvStr.New(k^));
				proof := P.NewSmt(using);
				c := e.CheckCandidate(proof, packet, agentContext, kernel);
				IF Good(c) THEN
					o := NewOutcome("proved", "cached_lemma", 0, cls); o.proof := proof; o.cached := TRUE;
					o.message := F.Cat("goal is a cached closed lemma (", k^, ")", ""); Fill(o, c); RETURN o
				END
			END
		END;

		(* 3. бескванторные цели — прямой SMT *)
		IF cls.method^ = "smt" THEN
			using := A.NewNames();
			FOR j := 0 TO original.Slots() - 1 DO IF original.At(j, k, v, x) THEN using.Add(ObvStr.New(k^)) END END;
			proof := P.NewSmt(using);
			c := e.CheckCandidate(proof, packet, original, kernel);
			IF Good(c) THEN RETURN e.Success(packet, defs, key, cacheVersions, proof, "smt", 1, c, cls) END;
			IF cachedExtra.Count() > 0 THEN
				using := A.NewNames();
				FOR j := 0 TO agentContext.Slots() - 1 DO IF agentContext.At(j, k, v, x) THEN using.Add(ObvStr.New(k^)) END END;
				proof := P.NewSmt(using);
				c := e.CheckCandidate(proof, packet, agentContext, kernel);
				IF Good(c) THEN RETURN e.Success(packet, defs, key, cacheVersions, proof, "smt", 1, c, cls) END
			END
		END;

		(* 4. цикл агента *)
		agent := e.agent; IF agent = NIL THEN agent := Ag.NewHeuristic() END;
		agentPacket := packet.Copy();
		m := F.CopyMap(packet.lemmas);
		FOR j := 0 TO cachedExtra.Slots() - 1 DO IF cachedExtra.At(j, k, v, x) THEN m.Put(k^, v) END END;
		agentPacket.lemmas := m;
		feedback := NIL; attempts := 0; last := NIL;
		FOR i := 1 TO e.maxAttempts DO
			IF (feedback # NIL) OR (i = 1) THEN
				INC(attempts);
				candidate := e.Propose(agent, agentPacket, feedback);
				IF ~F.Ok() THEN
					o := NewOutcome("unproven", "agent+kernel", attempts, cls);
					o.message := F.Cat("agent attempted, no proof: agent failed: ", F.errMsg^, "", ""); F.Clear;
					RETURN o
				END;
				IF candidate = NIL THEN feedback := NIL; i := e.maxAttempts
				ELSE
					c := e.CheckCandidate(candidate, packet, agentContext, kernel);
					last := c;
					IF Good(c) THEN RETURN e.Success(packet, defs, key, cacheVersions, candidate, "agent+kernel", attempts, c, cls) END;
					IF c.error^ # "" THEN feedback := c.error ELSE feedback := ObvStr.New("kernel rejected the proof term") END
				END
			END
		END;
		o := NewOutcome("unproven", "agent+kernel", attempts, cls);
		IF feedback # NIL THEN o.message := F.Cat("agent attempted, no proof: ", feedback^, "", "")
		ELSE o.message := ObvStr.New("agent attempted, no proof: agent could not propose a proof")
		END;
		IF last # NIL THEN Fill(o, last) END;
		RETURN o
	END Prove;

BEGIN
	warnings := A.NewNames(); z3Cache := ObvMap.New()
END ObvEngine.
