MODULE ObvProveCli;
(** Команда prove (proof_cli.py, M7):
		ObvProveCli.Run OUT ERR PACKET [--cache F] [--timeout-ms N] [--max-attempts N] [--max-proof-nodes N]
			[--agent-cmd-file F] [--agent-timeout-ms N] [--proof-out F] [--show-proof] [--json]
			[--lean [--lean-cache F] [--lean-timeout-ms N] [--lean-tactics-file F] [--lean-agent-cmd-file F] [--lean-out F]]
	читает пакет PACKET, запускает ObvEngine и пишет stdout CLI Python в OUT,
	stderr — в ERR (ошибка «PACKET: error: ...», предупреждения кэша —
	«warning: ...»). Команда внешнего агента передаётся файлом (в ней пробелы).
	Статус ObvRun: 0 — доказано, 1 — нет, 2 — ошибка.

	--lean (TASK.md 10.1, открытая задача 10): если Z3 и ядро не доказали пакет, он переводится в
	теорему Lean 4 (ObvFolLean) и проверяется ядром Lean (ObvLean.ProveSource: тактики из файла,
	кэш --lean-cache — тот же формат, что у лемм verify, агент --lean-agent-cmd-file, встроенные
	тактики). Доказано Lean — метод "lean", в JSON "prover": "lean" и "lean_tactics"; не доказано —
	причина в сообщении («; lean: ...»). --lean-out — текст теоремы (до «:= by»). Без lean на машине —
	предупреждение, вердикт Z3/ядра. *)

	IMPORT DevCommanders, TextModels, ObvBuf, ObvStr, ObvJsonIo, ObvRun, ObvSmt, J := ObvJson, F := ObvFol,
		P := ObvProof, PJ := ObvProofJson, Pk := ObvPacket, Ag := ObvAgent, E := ObvEngine, A := ObvAst,
		ObvLean, FL := ObvFolLean;

	PROCEDURE GetPar (OUT s: ARRAY OF CHAR);
		VAR p: DevCommanders.Par; rd: TextModels.Reader; n: INTEGER;
	BEGIN
		s := ""; p := DevCommanders.par;
		IF p # NIL THEN
			DevCommanders.par := NIL;
			rd := p.text.NewReader(NIL); rd.SetPos(p.beg); n := 0; rd.Read;
			WHILE (~rd.eot) & (rd.Pos() <= p.end) & (n < LEN(s) - 1) DO s[n] := rd.char; INC(n); rd.Read END;
			s[n] := 0X
		END
	END GetPar;

	PROCEDURE Token (IN s: ARRAY OF CHAR; VAR i: INTEGER; OUT t: ARRAY OF CHAR);
		VAR n: INTEGER;
	BEGIN
		WHILE (s[i] = " ") OR (s[i] = 9X) DO INC(i) END;
		n := 0;
		WHILE (s[i] > " ") & (n < LEN(t) - 1) DO t[n] := s[i]; INC(n); INC(i) END;
		t[n] := 0X
	END Token;

	PROCEDURE IntTok (IN s: ARRAY OF CHAR; VAR i: INTEGER; OUT x: INTEGER): BOOLEAN;
		VAR t: ARRAY 32 OF CHAR; k: INTEGER; neg: BOOLEAN;
	BEGIN
		Token(s, i, t); x := 0; k := 0; neg := FALSE;
		IF t[0] = "-" THEN neg := TRUE; k := 1 END;
		IF t[k] = 0X THEN RETURN FALSE END;
		WHILE t[k] # 0X DO
			IF (t[k] < "0") OR (t[k] > "9") THEN RETURN FALSE END;
			x := x * 10 + ORD(t[k]) - ORD("0"); INC(k)
		END;
		IF neg THEN x := -x END;
		RETURN TRUE
	END IntTok;

	PROCEDURE Write (IN path: ARRAY OF CHAR; s: ObvStr.Builder): BOOLEAN;
		VAR b: ObvBuf.Buffer;
	BEGIN
		b := ObvBuf.New(); s.Encode(b);
		RETURN ObvJsonIo.WriteFile(path, b.data^, b.len)
	END Write;

	PROCEDURE Stem (IN path: ARRAY OF CHAR): ObvStr.Str;
	(* Path(p).stem *)
		VAR i, b, e: INTEGER;
	BEGIN
		b := 0; i := 0;
		WHILE path[i] # 0X DO IF path[i] = "/" THEN b := i + 1 END; INC(i) END;
		e := i; i := e - 1;
		WHILE (i > b) & (path[i] # ".") DO DEC(i) END;
		IF (i > b) & (path[i] = ".") THEN e := i END;
		RETURN ObvStr.Sub(path, b, e - b)
	END Stem;

	PROCEDURE Run*;
		VAR par: ARRAY 8192 OF CHAR; outPath, errPath, pkt, tok, cachePath, proofOut, agentFile, z3: ARRAY 2048 OF CHAR;
			i, timeoutMs, maxAttempts, maxNodes, agentTimeout, st: INTEGER; showProof, asJson: BOOLEAN;
			out, err: ObvStr.Builder; raw: ObvBuf.Buffer; v: J.Value; msg: ObvStr.Str; packet: Pk.Packet;
			cache: E.Cache; engine: E.Engine; solver: ObvSmt.Solver; o: E.Outcome; agent: Ag.Agent; data, cls: J.Obj;
			cmd: ObvStr.Str; nameV: J.Value; pb: ObvBuf.Buffer;
			useLean, leanOk: BOOLEAN; leanCache, leanTactics, leanAgentFile, leanOut: ARRAY 2048 OF CHAR; leanTimeout: INTEGER;
			status, method, message, leanUsed, leanMsg, leanSrc, leanScript, leanCmd, leanCachePath: ObvStr.Str; lb: ObvStr.Builder;
	BEGIN
		GetPar(par); i := 0; Token(par, i, outPath); Token(par, i, errPath); Token(par, i, pkt);
		IF (outPath = "") OR (errPath = "") OR (pkt = "") THEN ObvRun.SetStatus(2); RETURN END;
		cachePath := ""; proofOut := ""; agentFile := ""; timeoutMs := 10000; maxAttempts := 2; maxNodes := 5000;
		agentTimeout := 60000; showProof := FALSE; asJson := FALSE;
		useLean := FALSE; leanCache := ""; leanTactics := ""; leanAgentFile := ""; leanOut := ""; leanTimeout := 120000;
		Token(par, i, tok);
		WHILE tok # "" DO
			IF tok = "--cache" THEN Token(par, i, cachePath)
			ELSIF tok = "--proof-out" THEN Token(par, i, proofOut)
			ELSIF tok = "--agent-cmd-file" THEN Token(par, i, agentFile)
			ELSIF tok = "--timeout-ms" THEN IF ~IntTok(par, i, timeoutMs) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--max-attempts" THEN IF ~IntTok(par, i, maxAttempts) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--max-proof-nodes" THEN IF ~IntTok(par, i, maxNodes) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--agent-timeout-ms" THEN IF ~IntTok(par, i, agentTimeout) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--show-proof" THEN showProof := TRUE
			ELSIF tok = "--json" THEN asJson := TRUE
			ELSIF tok = "--lean" THEN useLean := TRUE
			ELSIF tok = "--lean-cache" THEN Token(par, i, leanCache)
			ELSIF tok = "--lean-tactics-file" THEN Token(par, i, leanTactics)
			ELSIF tok = "--lean-agent-cmd-file" THEN Token(par, i, leanAgentFile)
			ELSIF tok = "--lean-out" THEN Token(par, i, leanOut)
			ELSIF tok = "--lean-timeout-ms" THEN IF ~IntTok(par, i, leanTimeout) OR (leanTimeout <= 0) THEN ObvRun.SetStatus(2); RETURN END
			ELSE ObvRun.SetStatus(2); RETURN
			END;
			Token(par, i, tok)
		END;
		out := ObvStr.NewBuilder(); err := ObvStr.NewBuilder(); F.Clear; E.warnings := A.NewNames();
		msg := NIL; o := NIL; solver := NIL;
		raw := ObvBuf.New();
		IF ~ObvJsonIo.ReadFile(pkt, raw) THEN
			msg := F.Cat("[Errno 2] No such file or directory: '", pkt, "'", "")
		ELSE
			J.ParseBytes(raw, v, msg);
			IF v # NIL THEN
				msg := NIL;
				packet := Pk.FromJson(v);
				IF packet # NIL THEN IF packet.Validate() = NIL THEN packet := NIL END END;
				IF (packet # NIL) & (cachePath # "") THEN cache := E.NewCache(ObvStr.New(cachePath)) ELSE cache := NIL END;
				agent := NIL;
				IF F.Ok() & (agentFile # "") THEN
					raw := ObvBuf.New();
					IF ObvJsonIo.ReadFile(agentFile, raw) THEN cmd := ObvStr.Decode(raw, TRUE) ELSE cmd := ObvStr.New("") END;
					IF agentTimeout <= 0 THEN F.RaiseS(F.valueError, "--agent-timeout-ms must be positive")
					ELSE agent := Ag.NewExternal(cmd^, agentTimeout)
					END
				END;
				IF F.Ok() THEN
					ObvRun.Z3Path(z3); solver := ObvSmt.NewSolver(z3, timeoutMs);
					engine := E.NewEngine(solver, z3);
					engine.cache := cache; engine.agent := agent; engine.timeoutMs := timeoutMs;
					engine.maxAttempts := maxAttempts; engine.maxNodes := maxNodes; engine.agentTimeoutMs := agentTimeout;
					o := engine.Prove(packet);
					solver.Close
				END;
				IF ~F.Ok() THEN msg := F.errMsg; o := NIL END
			END
		END;
		leanOk := FALSE; leanUsed := NIL; leanMsg := NIL;
		IF (msg = NIL) & (o # NIL) THEN status := o.status; method := o.method; message := o.message END;
		IF useLean & (msg = NIL) & (o # NIL) THEN
			(* перевод — всегда (--lean-out), проверка Lean — только недоказанного *)
			leanSrc := FL.Translate(packet, "obv_packet", leanMsg);
			IF leanSrc = NIL THEN
				lb := ObvStr.NewBuilder(); lb.Add("packet cannot be stated in Lean: "); lb.AddStr(leanMsg); leanMsg := lb.Done()
			ELSIF leanOut # "" THEN
				lb := ObvStr.NewBuilder(); lb.AddStr(leanSrc); IF Write(leanOut, lb) THEN END
			END;
			ObvLean.InitPath;
			IF o.status^ = "proved" THEN leanMsg := NIL
			ELSIF leanSrc = NIL THEN	(* причина отказа перевода — в сообщении *)
			ELSIF ~ObvLean.Available() THEN E.warnings.Add(ObvStr.New("lean is not available: --lean ignored")); leanMsg := NIL
			ELSE
				leanScript := NIL; leanCmd := NIL; leanCachePath := NIL;
				IF leanTactics # "" THEN
					raw := ObvBuf.New();
					IF ObvJsonIo.ReadFile(leanTactics, raw) THEN leanScript := ObvStr.Decode(raw, TRUE) END
				END;
				IF leanAgentFile # "" THEN
					raw := ObvBuf.New();
					IF ObvJsonIo.ReadFile(leanAgentFile, raw) THEN leanCmd := ObvStr.Decode(raw, TRUE) END
				END;
				IF leanCache # "" THEN leanCachePath := ObvStr.New(leanCache) END;
				leanOk := ObvLean.ProveSource(leanSrc, "obv_packet", leanScript, leanCmd, leanCachePath, leanTimeout,
					agentTimeout, leanUsed, leanMsg)
			END;
			IF leanOk & (leanMsg^ = "lean clause") THEN leanMsg := ObvStr.New("tactics file") END;
			IF leanOk THEN
				status := ObvStr.New("proved"); method := ObvStr.New("lean");
				lb := ObvStr.NewBuilder(); lb.Add("proved by the Lean 4 kernel (tactics: "); lb.AddStr(leanMsg);
				lb.Add("); Z3 and the proof kernel did not prove the packet"); message := lb.Done()
			ELSIF leanMsg # NIL THEN
				lb := ObvStr.NewBuilder(); lb.AddStr(o.message); lb.Add("; lean: ");
				i := 0; WHILE (leanMsg[i] # 0X) & (leanMsg[i] # 0AX) & (i < 200) DO lb.Char(leanMsg[i]); INC(i) END;
				IF leanMsg[i] # 0X THEN lb.Add(" ...") END;
				message := lb.Done()
			END
		END;
		FOR i := 0 TO E.warnings.len - 1 DO err.Add("warning: "); err.AddStr(E.warnings.Get(i)); err.Char(0AX) END;
		IF msg # NIL THEN
			err.Add(pkt); err.Add(": error: "); err.AddStr(msg); err.Char(0AX);
			IF Write(errPath, err) & Write(outPath, out) THEN END;
			ObvRun.SetStatus(2); RETURN
		END;
		IF (proofOut # "") & (o.proof # NIL) THEN
			pb := ObvBuf.New(); J.DumpsBytes(PJ.ProofToJson(o.proof), J.indent2, FALSE, pb); pb.AddChar(0AX);
			IF ObvJsonIo.WriteFile(proofOut, pb.data^, pb.len) THEN END
		END;
		IF asJson THEN
			data := J.NewObj();
			data.Put("status", J.NewStr(status)); data.Put("method", J.NewStr(method));
			data.Put("attempts", J.NewInt(o.attempts)); data.Put("cached", J.NewBool(o.cached));
			data.Put("message", J.NewStr(message));
			IF o.classification # NIL THEN
				cls := J.NewObj(); cls.Put("method", J.NewStr(o.classification.method));
				cls.Put("reason", J.NewStr(o.classification.reason)); data.Put("classification", cls)
			ELSE data.Put("classification", J.NewNull())
			END;
			data.Put("smt_checks", J.NewInt(o.smtChecks));
			IF o.proof # NIL THEN data.Put("proof_nodes", J.NewInt(P.Count(o.proof))) ELSE data.Put("proof_nodes", J.NewInt(0)) END;
			IF showProof & (o.proof # NIL) THEN data.Put("proof", PJ.ProofToJson(o.proof)) END;
			IF leanOk THEN data.Put("prover", J.NewString("lean")); data.Put("lean_tactics", J.NewStr(leanUsed))
			ELSIF leanMsg # NIL THEN data.Put("lean", J.NewStr(leanMsg))
			END;
			out.AddStr(J.Dumps(data, J.indent2, FALSE)); out.Char(0AX)
		ELSE
			nameV := packet.metadata.Get("name");
			out.Add("Packet: ");
			IF nameV # NIL THEN out.AddStr(PJ.PyStr(nameV)) ELSE out.AddStr(Stem(pkt)) END; out.Char(0AX);
			IF o.classification # NIL THEN
				out.Add("Classification: "); out.AddStr(o.classification.method); out.Add(" (");
				out.AddStr(o.classification.reason); out.Char(")"); out.Char(0AX)
			END;
			out.Add("Result: "); IF status^ = "proved" THEN out.Add("PROVED") ELSE out.Add("UNPROVEN") END; out.Add(" by "); out.AddStr(method); out.Char(0AX);
			out.Add("Attempts: "); out.Int(o.attempts); out.Char(0AX);
			out.Add("Oracle SMT checks: "); out.Int(o.smtChecks); out.Char(0AX);
			IF o.proof # NIL THEN out.Add("Proof nodes: "); out.Int(P.Count(o.proof)); out.Char(0AX) END;
			IF message^ # "" THEN out.Add("Message: "); out.AddStr(message); out.Char(0AX) END;
			IF leanOk THEN out.Add("Lean tactics: "); out.AddStr(leanUsed); out.Char(0AX) END;
			IF showProof & (o.proof # NIL) THEN out.AddStr(J.Dumps(PJ.ProofToJson(o.proof), J.indent2, FALSE)); out.Char(0AX) END
		END;
		IF status^ = "proved" THEN st := 0 ELSE st := 1 END;
		IF ~Write(outPath, out) OR ~Write(errPath, err) THEN st := 2 END;
		ObvRun.SetStatus(st)
	END Run;

END ObvProveCli.
