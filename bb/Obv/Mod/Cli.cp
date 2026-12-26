MODULE ObvCli;
(** Команды консоли (cli.py; фронтенд M2 и семантика M3).
		ObvCli.Print IN OUT
		ObvCli.Check IN OUT [--stubs DIR]... [--annotations PATH]... [--pure]
		ObvCli.Verify IN OUT NAME [--check-overflow] [--pure] [--stubs DIR]... [--smt]
	разбирает файл IN (UTF-8) и пишет в файл OUT текст ObvPrinter или
	строку ошибки «L:C: error: msg» / «error: msg» (как CLI Python без имени
	файла); статус ObvRun: 0 — напечатано, 1 — ошибка разбора или печати,
	2 — не прочитан файл или неверные параметры. Check пишет в OUT
	каноническую печать ObvSemDump (как oberon_verifier/semdump.py) или
	первую ошибку разбора/семантики; статусы те же. Пути — без пробелов,
	разделитель параметров — пробел; bin/obv print передаёт абсолютные пути.
	Verify (M4, ObvVc): разбор, семантика, условия верификации и z3; в OUT —
	JSON вердиктов по обязательствам в формате tests/golden/*.json (поле
	file — NAME), статус — его exit (0, 1, 2); с --smt — каноническая печать
	запросов SMT-LIB (scripts/golden.py --smt) без решателя. --pure — перебор
	кандидатов decreases по вердиктам z3 (pure.verify_pure, ADR 0008), --stubs —
	каталоги заглушек импорта. Вне подмножества — статус 3 и строка
	«unsupported: причина». Пропущенные процедуры (CP: ошибка или неподдержанная
	конструкция в одной процедуре; --safety --keep-going: также бюджеты) — массив
	"skipped" JSON / строки SKIPPED текста и статус 4, если иначе был бы 0
	(--allow-skipped — 0); 1 и 2 старше 4. *)

	IMPORT DevCommanders, TextModels, ObvFormal, ObvMigrate, ObvBuf, ObvStr, ObvMap, ObvErrors, ObvAst, ObvJsonIo, ObvO7Parse, ObvPrinter, ObvRun,
		ObvTypes, ObvStubs, ObvSema, ObvSemDump, ObvPure, ObvSmt, ObvVc, ObvSafety, ObvFol, ObvPacket, ObvSmtFol, ObvEngine,
		ObvAgent, ObvCertify, ObvFarkas, ObvFarkasFind, ObvAlethe, ObvSemCore, ObvCpLower, ObvLean, ObvLemmaProve;

	CONST
		exitSkipped* = 4;	(* всё доказано, но процедуры пропущены (без --allow-skipped) *)
		rlimitPerMs = 2000;	(* единиц :rlimit z3 на мс срока запроса (ADR 0012 п. 53; z3 4.8.12 — около 1–2 млн в секунду) *)

	VAR
		srcPath: ObvStr.Str;	(* verify: путь исходника для запрета (*@ *) (TASK.md 17); NIL — --internal-format *)
		engine: ObvEngine.Engine;	(* движок доказательств verify (M7); NIL — --safety, --bitvec, --smt *)
		agentCmd: ObvStr.Str;	(* --agent-cmd (файлом от bin/obv), NIL — встроенный агент *)
		agentTimeoutMs: INTEGER;	(* --agent-timeout-ms *)
		bitvecFlag: ARRAY 32 OF CHAR;	(* --bitvec[=W] как задан (поле flags JSON), "" — нет *)
		bitvecWidth: INTEGER;	(* 0 — математические целые *)
		certLin: BOOLEAN;	(* --certify-lin: сертификаты Фаркаша, проверка на CP (TASK.md 14.1) *)
		linProved, linChecked: INTEGER;
		linMiss: ARRAY 256 OF CHAR;	(* --farkas-misses DIR: запросы без сертификата (отладка охвата 14.3) *)
		linMissN: INTEGER;
		trustRep: BOOLEAN;	(* --trust-report (TASK.md 14.5): чем доказано и чем проверено каждое обязательство, сводка *)
		trustCert: ObvCertify.Certifier;	(* --trust-report с cvc5 (--trust-cvc5): Alethe на CP; NIL — только Фаркаш *)
		tProved, tFarkas, tAlethe, tKernel, tZ3, tEngine, tLean: INTEGER;	(* итоги отчёта доверия *)
		certifier: ObvCertify.Certifier;	(* --certify (bin/obv передаёт --cvc5, --carcara, --certify-dir), NIL — нет *)
		showReasons: BOOLEAN;	(* --reasons: поле reason у обязательств (сверка с движком Python, M7) *)
		kernelCpOn: BOOLEAN;	(* 14.4: леммы сначала ядром CP (ObvLemmaKernel); --no-kernel-cp — выключить *)
		leanOn: BOOLEAN;	(* 10.1: леммы доказываются и Lean (нет --no-lean, lean найден) *)
		leanCache: ObvStr.Str;	(* --lean-cache FILE, NIL — без кэша *)
		leanTimeoutMs: INTEGER;	(* --lean-timeout-ms *)
		allowSkipped: BOOLEAN;	(* --allow-skipped: пропущенные процедуры не меняют код выхода 0 *)
		dumpIvl: BOOLEAN;	(* --dump-ivl (TASK.md 13.6): печать программ IVL процедур вместо проверки *)
		noWp: BOOLEAN;	(* --no-ivl-wp (TASK.md 13.6, этап 4): --safety без WP процедур *)

	PROCEDURE GetPar (OUT s: ARRAY OF CHAR);
		VAR p: DevCommanders.Par; rd: TextModels.Reader; n: INTEGER;
	BEGIN
		s := ""; p := DevCommanders.par;
		IF p # NIL THEN
			DevCommanders.par := NIL;
			rd := p.text.NewReader(NIL); rd.SetPos(p.beg); n := 0; rd.Read;
			WHILE (~rd.eot) & (rd.Pos() <= p.end) & (n < LEN(s) - 1) DO
				s[n] := rd.char; INC(n); rd.Read
			END;
			s[n] := 0X
		END
	END GetPar;

	PROCEDURE Token (IN s: ARRAY OF CHAR; VAR i: INTEGER; OUT t: ARRAY OF CHAR);
	(* следующее слово s начиная с i; разделители — пробел, таб, конец строки *)
		VAR n: INTEGER;
	BEGIN
		WHILE (s[i] = " ") OR (s[i] = 9X) DO INC(i) END;
		n := 0;
		WHILE (s[i] > " ") & (n < LEN(t) - 1) DO t[n] := s[i]; INC(n); INC(i) END;
		t[n] := 0X
	END Token;

	PROCEDURE PrintSource* (src: ObvStr.Str; out: ObvStr.Builder): INTEGER;
	(** Разобрать и напечатать src; в out — текст или строка ошибки с LF. 0 или 1. *)
		VAR m: ObvAst.Module; err: ObvErrors.Error; text: ObvStr.Builder;
	BEGIN
		ObvO7Parse.ParseModule(src, m, err);
		IF err = NIL THEN
			text := ObvStr.NewBuilder();
			ObvPrinter.ModuleToSource(m, text, err);
			IF err = NIL THEN out.AddStr(text.Done()); RETURN 0 END
		END;
		ObvErrors.Format(err, out); out.Char(0AX);
		RETURN 1
	END PrintSource;

	PROCEDURE PrintFile* (IN path: ARRAY OF CHAR; out: ObvStr.Builder): INTEGER;
	(** PrintSource для файла; 2 — файл не прочитан. *)
		VAR raw: ObvBuf.Buffer;
	BEGIN
		raw := ObvBuf.New();
		IF ~ObvJsonIo.ReadFile(path, raw) THEN
			out.Add("error: cannot read file"); out.Char(0AX);
			RETURN 2
		END;
		RETURN PrintSource(ObvStr.Decode(raw, TRUE), out)
	END PrintFile;

	PROCEDURE^ SetDialect (cp: BOOLEAN);

	PROCEDURE Print*;
		VAR par: ARRAY 4096 OF CHAR; in, outPath, tok: ARRAY 2048 OF CHAR; i, st: INTEGER;
			out: ObvStr.Builder; bytes: ObvBuf.Buffer;
	BEGIN
		GetPar(par); i := 0; Token(par, i, in); Token(par, i, outPath);
		IF (in = "") OR (outPath = "") THEN ObvRun.SetStatus(2); RETURN END;
		out := ObvStr.NewBuilder();
		Token(par, i, tok); SetDialect(tok = "--dialect=cp");	(* CP: печать после ObvCpLower *)
		st := PrintFile(in, out);
		SetDialect(FALSE);
		bytes := ObvBuf.New(); out.Encode(bytes);
		IF ~ObvJsonIo.WriteFile(outPath, bytes.data^, bytes.len) THEN st := 2 END;
		ObvRun.SetStatus(st)
	END Print;

	PROCEDURE ReadText (IN path: ARRAY OF CHAR; OUT text: ObvStr.Str): BOOLEAN;
		VAR raw: ObvBuf.Buffer;
	BEGIN
		raw := ObvBuf.New(); text := NIL;
		IF ~ObvJsonIo.ReadFile(path, raw) THEN RETURN FALSE END;
		text := ObvStr.Decode(raw, TRUE);
		RETURN TRUE
	END ReadText;

	PROCEDURE LoadLayer (IN path: ARRAY OF CHAR; m: ObvAst.Module; OUT err: ObvErrors.Error);
	(* load_annotation_layer: файл или каталог с <Module>.ann (нет файла — нет блоков) *)
		VAR text: ObvStr.Str; b: ObvStr.Builder; p: ObvStr.Str; blocks, extra, carried: ObvAst.List;
	BEGIN
		err := NIL;
		IF ~ObvJsonIo.IsDir(path) THEN
			p := ObvStr.New(path);
			IF ~ReadText(path, text) THEN
				err := ObvErrors.NewS(ObvErrors.verifier, "cannot read annotation layer", 0, 0); RETURN
			END
		ELSE
			b := ObvStr.NewBuilder(); b.Add(path); IF (b.len > 0) & (path[b.len - 1] # "/") THEN b.Char("/") END;
			b.AddStr(m.name); b.Add(".ann"); p := b.Done();
			IF ~ReadText(p^, text) THEN RETURN END
		END;
		ObvO7Parse.AnnotationLayer(text, p^, blocks, err);
		IF err = NIL THEN ObvO7Parse.LayerPolicy(m, blocks, p^, extra, carried, err) END;	(* видимые клиентам конъюнкты инварианта (раздел 19) *)
		IF err = NIL THEN m.annotations.AddAll(blocks); m.annotations.AddAll(extra) END
	END LoadLayer;

	PROCEDURE SetDialect (cp: BOOLEAN);
	(* --dialect cp (M8, ADR 0011): разбор ASSERT(c, n) и IN/OUT, роли по кодам трапов (ObvRolesCP) поверх --pure *)
	BEGIN
		ObvO7Parse.cpDialect := cp; ObvPure.cpDialect := cp; ObvPrinter.cpDialect := cp; ObvSemCore.cpDialect := cp; ObvVc.cpDialect := cp; ObvSmt.liftInt2bv := cp;
		ObvTypes.SetWideChar(cp)
	END SetDialect;

	PROCEDURE Next (IN par: ARRAY OF CHAR; VAR i: INTEGER; IN want: ARRAY OF CHAR): BOOLEAN;
	(* следующий токен равен want (иначе позиция не сдвигается) *)
		VAR j: INTEGER; tok: ARRAY 64 OF CHAR;
	BEGIN
		j := i; Token(par, j, tok);
		IF tok = want THEN i := j; RETURN TRUE END;
		RETURN FALSE
	END Next;

	PROCEDURE CheckSource* (src: ObvStr.Str; stubs, layers: ObvAst.Names; pure: BOOLEAN; out: ObvStr.Builder): INTEGER;
	(** check_source: разбор (+ слои или соглашения --pure) и семантика; печать или строка ошибки. 0 или 1. *)
		VAR m: ObvAst.Module; err: ObvErrors.Error; i: INTEGER; info: ObvSema.ModuleInfo; pinfo: ObvSemDump.PureInfo;
			loader: ObvStubs.Loader;
	BEGIN
		ObvTypes.Reset(); pinfo := NIL; info := NIL;
		IF pure THEN
			ObvPure.AnalyzePure(src, stubs, info, pinfo, err)
		ELSE
			ObvO7Parse.ParseModule(src, m, err);
			i := 0;
			WHILE (err = NIL) & (i < layers.len) DO LoadLayer(layers.Get(i)^, m, err); INC(i) END;
			IF err = NIL THEN
				loader := ObvStubs.NewLoader(stubs);
				ObvSema.Analyze(m, ObvStr.New("<input>"), loader, info);
				err := ObvTypes.err
			END
		END;
		IF err = NIL THEN ObvSemDump.Dump(info, pinfo, out); RETURN 0 END;
		ObvErrors.Format(err, out); out.Char(0AX);
		RETURN 1
	END CheckSource;

	PROCEDURE Alethe*;
	(** TASK.md 14.2: проверка доказательств Alethe на CP. Параметры: файл-список (строки
		«запрос<TAB>доказательство») и файл результата: по строке «статус<TAB>пояснение<TAB>доказательство»,
		затем строки статистики правил с префиксом «rule<TAB>» *)
		VAR par: ARRAY 4096 OF CHAR; list, outPath: ARRAY 2048 OF CHAR; i, j, k, st: INTEGER; text, pb, qb: ObvStr.Str;
			out: ObvStr.Builder; bytes: ObvBuf.Buffer; line, prob, proof: ObvStr.Str; stats: ObvStr.Str;
	BEGIN
		GetPar(par); i := 0; Token(par, i, list); Token(par, i, outPath);
		IF (list = "") OR (outPath = "") OR ~ReadText(list, text) THEN ObvRun.SetStatus(2); RETURN END;
		out := ObvStr.NewBuilder(); ObvAlethe.ResetStats; i := 0;
		WHILE text[i] # 0X DO
			j := i; WHILE (text[j] # 0X) & (text[j] # 0AX) DO INC(j) END;
			line := ObvStr.Sub(text^, i, j - i);
			IF text[j] = 0AX THEN i := j + 1 ELSE i := j END;
			k := 0; WHILE (line[k] # 0X) & (line[k] # 09X) DO INC(k) END;
			IF line[k] = 09X THEN
				prob := ObvStr.Sub(line^, 0, k); proof := ObvStr.Sub(line^, k + 1, ObvStr.Len(line^) - k - 1);
				IF ReadText(prob^, qb) & ReadText(proof^, pb) THEN
					st := ObvAlethe.CheckText(qb^, pb^);
					IF st = ObvAlethe.checked THEN out.Add("checked") ELSIF st = ObvAlethe.holey THEN out.Add("holey")
					ELSIF st = ObvAlethe.rejected THEN out.Add("rejected") ELSE out.Add("unparsed")
					END;
					out.Char(09X); out.AddStr(ObvAlethe.detail)
				ELSE out.Add("unreadable"); out.Char(09X)
				END;
				out.Char(09X); out.AddStr(proof); out.Char(0AX)
			END
		END;
		stats := ObvAlethe.Stats(); i := 0;
		WHILE stats[i] # 0X DO
			out.Add("rule"); out.Char(09X);
			WHILE (stats[i] # 0X) & (stats[i] # 0AX) DO out.Char(stats[i]); INC(i) END;
			out.Char(0AX); IF stats[i] = 0AX THEN INC(i) END
		END;
		bytes := ObvBuf.New(); out.Encode(bytes);
		IF ~ObvJsonIo.WriteFile(outPath, bytes.data^, bytes.len) THEN ObvRun.SetStatus(2); RETURN END;
		ObvRun.SetStatus(0)
	END Alethe;

	PROCEDURE Check*;
		VAR par: ARRAY 8192 OF CHAR; in, outPath, tok: ARRAY 2048 OF CHAR; i, st: INTEGER; pure: BOOLEAN;
			out: ObvStr.Builder; bytes: ObvBuf.Buffer; stubs, layers: ObvAst.Names; src, srcErr: ObvStr.Str; internal: BOOLEAN;
	BEGIN
		GetPar(par); i := 0; Token(par, i, in); Token(par, i, outPath);
		IF (in = "") OR (outPath = "") THEN ObvRun.SetStatus(2); RETURN END;
		stubs := ObvAst.NewNames(); ObvFormal.stubDirs := stubs; layers := ObvAst.NewNames(); pure := FALSE; SetDialect(FALSE); internal := FALSE;
		Token(par, i, tok);
		WHILE tok # "" DO
			IF tok = "--pure" THEN pure := TRUE
			ELSIF (tok = "--dialect=cp") OR (tok = "--dialect") & Next(par, i, "cp") THEN pure := TRUE; SetDialect(TRUE)
			ELSIF (tok = "--dialect=o7") OR (tok = "--dialect") & Next(par, i, "o7") THEN SetDialect(FALSE)
			ELSIF tok = "--stubs" THEN Token(par, i, tok); stubs.Add(ObvStr.New(tok))
			ELSIF tok = "--annotations" THEN Token(par, i, tok); layers.Add(ObvStr.New(tok))
			ELSIF tok = "--internal-format" THEN internal := TRUE	(* входы тестов внутреннего формата (*@ *) (TASK.md 17) *)
			ELSE ObvRun.SetStatus(2); RETURN
			END;
			Token(par, i, tok)
		END;
		out := ObvStr.NewBuilder();
		IF ReadText(in, src) THEN
			srcErr := NIL; IF ~internal THEN srcErr := ObvMigrate.SourceError(src, in, ObvO7Parse.cpDialect) END;
			IF srcErr # NIL THEN out.AddStr(srcErr); out.Char(0AX); st := 2 ELSE st := CheckSource(src, stubs, layers, pure, out) END
		ELSE out.Add("error: cannot read file"); out.Char(0AX); st := 2
		END;
		SetDialect(FALSE);
		bytes := ObvBuf.New(); out.Encode(bytes);
		IF ~ObvJsonIo.WriteFile(outPath, bytes.data^, bytes.len) THEN st := 2 END;
		ObvRun.SetStatus(st)
	END Check;

	PROCEDURE JsonStr (b: ObvStr.Builder; s: ObvStr.Str);
		VAR i: INTEGER; ch: CHAR;
	BEGIN
		b.Char('"'); i := 0;
		WHILE s[i] # 0X DO
			ch := s[i];
			IF (ch = '"') OR (ch = "\") THEN b.Char("\"); b.Char(ch)
			ELSIF ch = 0AX THEN b.Add("\n")
			ELSIF ch < " " THEN b.Add("\u00"); b.Hex(ORD(ch), TRUE, 2)
			ELSE b.Char(ch)
			END;
			INC(i)
		END;
		b.Char('"')
	END JsonStr;

	PROCEDURE Quantified (IN t: ARRAY OF CHAR): BOOLEAN;
	(* _QUANTIFIER_RE: \((?:forall|exists)\b *)
		VAR i, k: INTEGER; ch: CHAR;
	BEGIN
		i := 0;
		WHILE t[i] # 0X DO
			IF t[i] = "(" THEN
				IF (t[i + 1] = "f") & (t[i + 2] = "o") & (t[i + 3] = "r") & (t[i + 4] = "a") & (t[i + 5] = "l") & (t[i + 6] = "l") THEN k := i + 7
				ELSIF (t[i + 1] = "e") & (t[i + 2] = "x") & (t[i + 3] = "i") & (t[i + 4] = "s") & (t[i + 5] = "t") & (t[i + 6] = "s") THEN k := i + 7
				ELSE k := -1
				END;
				IF k > 0 THEN
					ch := t[k];
					IF ~(((ch >= "a") & (ch <= "z")) OR ((ch >= "A") & (ch <= "Z")) OR ((ch >= "0") & (ch <= "9")) OR (ch = "_") OR (ch >= 80X)) THEN
						RETURN TRUE
					END
				END
			END;
			INC(i)
		END;
		RETURN FALSE
	END Quantified;

	PROCEDURE HasQuantifier (o: ObvVc.Obligation): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF Quantified(o.goal^) THEN RETURN TRUE END;
		FOR i := 0 TO o.asm.len - 1 DO IF Quantified(o.asm.Get(i)^) THEN RETURN TRUE END END;
		RETURN FALSE
	END HasQuantifier;

	PROCEDURE ErrorTypeName (kind: INTEGER): ObvStr.Str;
	BEGIN
		CASE kind OF
		| ObvFol.valueError: RETURN ObvStr.New("ValueError")
		| ObvFol.kernelError: RETURN ObvStr.New("KernelError")
		| ObvFol.oracleError: RETURN ObvStr.New("OracleError")
		| ObvFol.keyError: RETURN ObvStr.New("KeyError")
		| ObvFol.typeError: RETURN ObvStr.New("TypeError")
		| ObvFol.runtimeError: RETURN ObvStr.New("RuntimeError")
		| ObvFol.attributeError: RETURN ObvStr.New("AttributeError")
		| ObvFol.conversionError: RETURN ObvStr.New("FolConversionError")
		| ObvFol.timeoutError: RETURN ObvStr.New("TimeoutError")
		ELSE RETURN ObvStr.New("Exception")
		END
	END ErrorTypeName;

	PROCEDURE Direct (rep: ObvVc.Report; o: ObvVc.Obligation; solver: ObvSmt.Solver; OUT reason: ObvStr.Str): INTEGER;
	(* check_obligation: OBJINV_TIMEOUT_MS для «object invariant ...» *)
		VAR st: INTEGER;
	BEGIN
		IF (ObvStr.Len(o.label^) >= 16) & ObvStr.Eq(ObvStr.Sub(o.label^, 0, 16), "object invariant") THEN solver.timeoutMs := 4000 ELSE solver.timeoutMs := 10000 END;
		st := solver.Check(rep.builder, o.asm, o.goal); reason := solver.reason;
		IF (st = ObvSmt.unknown) & (reason = NIL) THEN reason := ObvStr.New("unknown") END;
		solver.timeoutMs := 10000;
		RETURN st
	END Direct;

	PROCEDURE Joined (direct, text: ObvStr.Str): ObvStr.Str;
	BEGIN
		IF (direct # NIL) & (direct^ # "") THEN RETURN ObvFol.Cat(direct^, "; ", text^, "") END;
		RETURN text
	END Joined;

	PROCEDURE Contains (IN t, sub: ARRAY OF CHAR): BOOLEAN;
		VAR i, k: INTEGER;
	BEGIN
		i := 0;
		WHILE t[i] # 0X DO
			k := 0; WHILE (sub[k] # 0X) & (t[i + k] = sub[k]) DO INC(k) END;
			IF sub[k] = 0X THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN sub = ""
	END Contains;

	PROCEDURE UnknownProof (direct: ObvStr.Str; out: ObvEngine.Outcome): ObvStr.Str;
	(* _unknown_proof_result *)
		VAR b: ObvStr.Builder; detail: ObvStr.Str;
	BEGIN
		detail := out.message; IF detail^ = "" THEN detail := ObvStr.New("no proof") END;
		b := ObvStr.NewBuilder(); b.Add("proof engine: ");
		IF out.attempts # 0 THEN
			IF Contains(detail^, "agent attempted, no proof") THEN b.AddStr(detail)
			ELSE b.Add("agent attempted, no proof: "); b.AddStr(detail)
			END
		ELSE b.Add("proof engine attempted, no proof: "); b.AddStr(detail)
		END;
		IF engine.agent = NIL THEN b.Add("; built-in heuristic agent; use --agent-cmd for an external agent") END;
		RETURN Joined(direct, b.Done())
	END UnknownProof;

	PROCEDURE RunEngine (p: ObvPacket.Packet; OUT err: ObvStr.Str): ObvEngine.Outcome;
	(* _run_proof_engine: сбой движка — текст «Тип: сообщение» *)
		VAR out: ObvEngine.Outcome;
	BEGIN
		err := NIL; ObvFol.Clear;
		out := engine.Prove(p);
		IF out = NIL THEN
			IF ObvFol.Ok() THEN err := ObvStr.New("Exception: proof engine failed")
			ELSE err := ObvFol.Cat(ErrorTypeName(ObvFol.errKind)^, ": ", ObvFol.errMsg^, "")
			END
		END;
		ObvFol.Clear;
		RETURN out
	END RunEngine;

	PROCEDURE SolveWithEngine (rep: ObvVc.Report; o: ObvVc.Obligation; solver: ObvSmt.Solver);
	(* _solve_obligation с движком доказательств (ADR 0010) *)
		VAR p: ObvPacket.Packet; berr, eerr, reason: ObvStr.Str; out: ObvEngine.Outcome; st: INTEGER; quant: BOOLEAN;
	BEGIN
		quant := HasQuantifier(o);
		IF quant THEN
			p := ObvSmtFol.PacketFor(o.asm, o.goal, ObvVc.ReportDecls(rep), rep.named, rep.specDefs, berr);
			IF p # NIL THEN
				out := RunEngine(p, eerr);
				IF (out # NIL) & (out.status^ = "proved") THEN
					o.SetResult(ObvSmt.proved, FALSE, ObvFol.Cat("proof engine: ", out.method^, "", "")); RETURN
				END;
				st := Direct(rep, o, solver, reason);
				IF st # ObvSmt.unknown THEN o.SetResult(st, FALSE, reason)
				ELSIF out # NIL THEN o.SetResult(ObvSmt.unknown, FALSE, UnknownProof(reason, out))
				ELSIF eerr # NIL THEN o.SetResult(ObvSmt.unknown, FALSE, Joined(reason, ObvFol.Cat("proof engine crashed: ", eerr^, "", "")))
				ELSE o.SetResult(st, FALSE, reason)
				END;
				RETURN
			END;
			st := Direct(rep, o, solver, reason);
			IF (st = ObvSmt.unknown) & (berr # NIL) THEN reason := Joined(reason, ObvFol.Cat("proof fallback unavailable: ", berr^, "", "")) END;
			o.SetResult(st, FALSE, reason); RETURN
		END;
		st := Direct(rep, o, solver, reason);
		IF st # ObvSmt.unknown THEN o.SetResult(st, FALSE, reason); RETURN END;
		(* бескванторный «unknown» z3 тоже предлагается движку *)
		p := ObvSmtFol.PacketFor(o.asm, o.goal, ObvVc.ReportDecls(rep), rep.named, rep.specDefs, berr);
		IF p = NIL THEN
			IF berr # NIL THEN reason := Joined(reason, ObvFol.Cat("proof fallback unavailable: ", berr^, "", "")) END;
			o.SetResult(st, FALSE, reason); RETURN
		END;
		out := RunEngine(p, eerr);
		IF (out # NIL) & (out.status^ = "proved") THEN
			o.SetResult(ObvSmt.proved, FALSE, ObvFol.Cat("proof engine (UNKNOWN fallback): ", out.method^, "", ""))
		ELSIF out # NIL THEN o.SetResult(ObvSmt.unknown, FALSE, UnknownProof(reason, out))
		ELSIF eerr # NIL THEN o.SetResult(ObvSmt.unknown, FALSE, Joined(reason, ObvFol.Cat("proof engine crashed: ", eerr^, "", "")))
		ELSE o.SetResult(st, FALSE, reason)
		END
	END SolveWithEngine;

	PROCEDURE SolveLemma (rep: ObvVc.Report; o: ObvVc.Obligation; solver: ObvSmt.Solver);
	(* 10.1/14.4: лемма — Z3 (контрпример — FAIL), затем ядро CP (ObvLemmaKernel, без доверия к Lean), иначе ядро Lean;
		с клаузой lean: ядро CP и Lean — до Z3 (индукция Z3 не по силам) *)
		VAR st: INTEGER; reason, used, msg, kmsg, kmethod: ObvStr.Str; leanFirst, ok: BOOLEAN;

		PROCEDURE KernelCp (): BOOLEAN;
		BEGIN
			IF ~kernelCpOn OR (kmsg # NIL) THEN RETURN FALSE END;
			IF ObvLemmaProve.Prove(rep.builder, o.goal, kmethod, kmsg) THEN
				o.SetResult(ObvSmt.proved, FALSE, ObvFol.Cat("kernel-cp: ", kmethod^, "", "")); o.SetProver(ObvStr.New("kernel-cp"));
				RETURN TRUE
			END;
			RETURN FALSE
		END KernelCp;

	BEGIN
		kmsg := NIL;
		leanFirst := leanOn & (rep.lemma.script # NIL);
		IF leanFirst THEN
			IF KernelCp() THEN RETURN END;
			ok := ObvLean.Prove(rep.builder, o.goal, rep.lemma.name^, rep.lemma.script, agentCmd, leanCache, leanTimeoutMs, agentTimeoutMs, used, msg);
			IF ok THEN o.SetResult(ObvSmt.proved, FALSE, ObvFol.Cat("lean: ", msg^, "", "")); o.SetProver(ObvStr.New("lean")); RETURN END
		END;
		st := Direct(rep, o, solver, reason);
		IF (st = ObvSmt.unknown) & KernelCp() THEN RETURN END;
		IF (st # ObvSmt.unknown) OR ~leanOn THEN
			IF (st = ObvSmt.unknown) & ~leanOn THEN reason := Joined(reason, ObvStr.New("lean is not available (needed for induction lemmas)")) END;
			IF (st = ObvSmt.unknown) & leanFirst THEN reason := Joined(reason, ObvFol.Cat("lean: ", msg^, "", "")) END;
			o.SetResult(st, FALSE, reason); RETURN
		END;
		IF ~leanFirst THEN
			ok := ObvLean.Prove(rep.builder, o.goal, rep.lemma.name^, NIL, agentCmd, leanCache, leanTimeoutMs, agentTimeoutMs, used, msg);
			IF ok THEN o.SetResult(ObvSmt.proved, FALSE, ObvFol.Cat("lean: ", msg^, "", "")); o.SetProver(ObvStr.New("lean")); RETURN END
		END;
		o.SetResult(ObvSmt.unknown, FALSE, Joined(reason, ObvFol.Cat("lean: ", msg^, "", "")))
	END SolveLemma;

	PROCEDURE NewEngine (solver: ObvSmt.Solver; IN z3: ARRAY OF CHAR);
	(* verify_module: ProofEngine(agent, timeout_ms решателя, agent_timeout_s) *)
	BEGIN
		IF bitvecWidth > 0 THEN engine := NIL; RETURN END;	(* proof pipeline disabled in --bitvec mode *)
		engine := ObvEngine.NewEngine(solver, z3); engine.timeoutMs := 10000;
		engine.agentTimeoutMs := agentTimeoutMs;
		IF agentCmd # NIL THEN engine.agent := ObvAgent.NewExternal(agentCmd^, agentTimeoutMs) END
	END NewEngine;

	PROCEDURE SolveReport (rep: ObvVc.Report; solver: ObvSmt.Solver);
	(* _solve_obligation по всем обязательствам отчёта; движок доказательств — если engine # NIL
		(не --safety и не --bitvec) и в построителе нет абстракций *)
		VAR j, k, st, est: INTEGER; o: ObvVc.Obligation; sel, exact, descs: ObvAst.Names; cand: BOOLEAN; reason, d: ObvStr.Str;
			b: ObvStr.Builder; start, q0, w0: LONGINT;
	BEGIN
		start := ObvVc.Now(); q0 := ObvSmt.queries; w0 := ObvVc.Work();
		IF ObvVc.ivlWp & ObvVc.SolveWp(rep, solver) THEN RETURN END;	(* TASK.md 13.6: --ivl-wp *)
		FOR j := 0 TO rep.obligations.len - 1 DO
			o := rep.obligations.Get(j)(ObvVc.Obligation); ObvSmt.SetQidContext(o.proc^, o.line);
			IF o.forced # NIL THEN o.SetStatus(ObvSmt.unknown)
			ELSIF ObvVc.QueryOver(q0) THEN	(* --query-budget: остаток процедуры — unknown (детерминированно) *)
				o.SetResult(ObvSmt.unknown, FALSE, ObvStr.New("query budget exhausted (--query-budget)"))
			ELSIF ObvVc.WorkOver(w0) THEN	(* --work-budget *)
				o.SetResult(ObvSmt.unknown, FALSE, ObvStr.New("work budget exhausted (--work-budget)"))
			ELSIF ObvVc.ModQueryOver(100) THEN	(* --module-query-budget / --module-work-budget: остаток модуля — unknown *)
				o.SetResult(ObvSmt.unknown, FALSE, ObvStr.New("module budget exhausted (--module-query-budget/--module-work-budget)"))
			ELSIF ObvVc.OverBudget(start) THEN	(* --budget/--deadline: остаток процедуры — unknown *)
				o.SetResult(ObvSmt.unknown, FALSE, ObvStr.New("time budget exhausted (--budget/--deadline)"))
			ELSIF rep.lemma # NIL THEN SolveLemma(rep, o, solver)
			ELSIF (engine # NIL) & (rep.builder.abstractions.len = 0) THEN SolveWithEngine(rep, o, solver)
			ELSE
				st := Direct(rep, o, solver, reason); cand := FALSE;
				IF (st = ObvSmt.failed) & (rep.builder.abstractions.len > 0) THEN
					(* _solve_with_abstractions: модель с выключенными абстракциями — настоящий контрпример *)
					sel := rep.builder.UsedAbstractions(o.asm, o.goal);
					IF sel.len > 0 THEN
						exact := ObvAst.NewNames();
						FOR k := 0 TO o.asm.len - 1 DO exact.Add(o.asm.Get(k)) END;
						FOR k := 0 TO sel.len - 1 DO exact.Add(ObvSmt.Not(sel.Get(k))) END;
						solver.timeoutMs := 10000;
						est := solver.Check(rep.builder, exact, o.goal);
						IF est # ObvSmt.failed THEN
							(* _solve_with_abstractions: кандидат, причина — описания абстракций *)
							st := ObvSmt.unknown; cand := TRUE;
							b := ObvStr.NewBuilder(); b.Add("counterexample found only through an over-approximation (");
							descs := ObvAst.NewNames();
							FOR k := 0 TO sel.len - 1 DO
								d := rep.builder.AbstractionDesc(sel.Get(k));
								IF descs.Index(d^) < 0 THEN descs.Add(d) END
							END;
							ObvSmt.SortNames(descs);
							FOR k := 0 TO descs.len - 1 DO IF k > 0 THEN b.Add("; ") END; b.AddStr(descs.Get(k)) END;
							b.Add("); it may be spurious");
							IF est = ObvSmt.unknown THEN
								b.Add("; exact re-check: ");
								IF solver.reason # NIL THEN b.AddStr(solver.reason) ELSE b.Add("unknown") END
							END;
							reason := b.Done()
						END
					END
				END;
				o.SetResult(st, cand, reason)
			END
		END;
		ObvSmt.SetQidContext("", 0)
	END SolveReport;

	PROCEDURE VariantStatus (reps: ObvAst.List; line, col: INTEGER): INTEGER;
	(* pure._variant_status: -1 — нет обязательств варианта в этой позиции *)
		VAR i, j, worst: INTEGER; seen: BOOLEAN; rep: ObvVc.Report; o: ObvVc.Obligation;
	BEGIN
		seen := FALSE; worst := ObvSmt.proved;
		FOR i := 0 TO reps.len - 1 DO
			rep := reps.Get(i)(ObvVc.Report);
			FOR j := 0 TO rep.obligations.len - 1 DO
				o := rep.obligations.Get(j)(ObvVc.Obligation);
				IF (o.line = line) & (o.col = col) & (ObvStr.Len(o.label^) >= 12) & ObvStr.Eq(ObvStr.Sub(o.label^, 0, 12), "loop variant") THEN
					seen := TRUE;
					IF o.status = ObvSmt.failed THEN RETURN ObvSmt.failed END;
					IF (o.status # ObvSmt.proved) & ~o.helperDep THEN worst := ObvSmt.unknown END
				END
			END
		END;
		IF seen THEN RETURN worst ELSE RETURN -1 END
	END VariantStatus;

	PROCEDURE NextChoice (choices: ObvMap.Map; idx: INTEGER; lp: ObvSemDump.Loop);
		VAR b: ObvStr.Builder; key: ObvStr.Str; ch: LONGINT;
	BEGIN
		b := ObvStr.NewBuilder(); b.Int(idx); key := b.Done();
		IF ~choices.GetInt(key^, ch) OR (ch < 0) THEN ch := 0 END;
		INC(ch);
		IF ch >= lp.candidates.len THEN ch := -1 END;
		choices.PutInt(key^, ch)
	END NextChoice;

	PROCEDURE VerifyPure (src: ObvStr.Str; stubs, layers: ObvAst.Names; overflow: BOOLEAN; solver: ObvSmt.Solver;
		OUT info: ObvSema.ModuleInfo; OUT res: ObvVc.Result; OUT reps: ObvAst.List; OUT err: ObvErrors.Error);
	(* pure.verify_pure: перебор кандидатов decreases по вердиктам z3; reps — итоговые отчёты
		(процедуры, не переделанные в раунде, сохраняют прежние вердикты) *)
		VAR choices, redo, top: ObvMap.Map; rounds, done, i, j, st, line: INTEGER; m: ObvAst.Module;
			pinfo: ObvSemDump.PureInfo; lp: ObvSemDump.Loop; bad, changed: BOOLEAN; failed, unknown, pick: ObvAst.List;
			rep, old: ObvVc.Report; fresh: ObvAst.List; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
			loopLine, loopCol: INTEGER;
	BEGIN
		info := NIL; res := NIL; reps := NIL;
		ObvPure.RejectAnnotations(src, err); IF err # NIL THEN RETURN END;
		choices := ObvMap.New(); redo := NIL; rounds := 12; done := 0;
		WHILE done <= rounds DO
			INC(done);
			ObvTypes.Reset();
			ObvO7Parse.ParseModule(src, m, err); IF err # NIL THEN RETURN END;
			FOR i := 0 TO layers.len - 1 DO IF err = NIL THEN LoadLayer(layers.Get(i)^, m, err) END END;	(* слой (раздел 19) *)
			IF err # NIL THEN RETURN END;
			ObvPure.Purify(m, choices, pinfo, err); IF err # NIL THEN RETURN END;
			ObvSema.Analyze(m, ObvStr.New("<input>"), ObvStubs.NewLoader(stubs), info);
			err := ObvTypes.err;
			IF err # NIL THEN
				IF err.kind # ObvErrors.semantic THEN RETURN END;
				line := err.line; bad := FALSE;
				FOR i := 0 TO pinfo.loops.len - 1 DO
					lp := pinfo.loops.Get(i)(ObvSemDump.Loop);
					IF (lp.chosen # NIL) & (lp.stmt.line = line) THEN bad := TRUE; NextChoice(choices, i, lp) END
				END;
				IF ~bad THEN RETURN END;
				err := NIL; INC(rounds); redo := NIL
			ELSE
				res := ObvVc.VerifyModule(info, overflow); err := res.err;
				IF (err # NIL) OR (res.unsupported # NIL) THEN RETURN END;
				fresh := ObvAst.NewList();
				FOR i := 0 TO res.reports.len - 1 DO
					rep := res.reports.Get(i)(ObvVc.Report);
					IF (reps = NIL) OR (redo = NIL) OR ~rep.moduleBody & redo.Has(rep.procName^) THEN
						SolveReport(rep, solver); fresh.Add(rep)
					ELSE
						old := reps.Get(i)(ObvVc.Report); fresh.Add(old)
					END
				END;
				IF (reps = NIL) OR (redo = NIL) THEN
					reps := fresh; ObvVc.ApplyHelperDependencies(info, res)
				ELSE reps := fresh
				END;
				failed := ObvAst.NewList(); unknown := ObvAst.NewList();
				FOR i := 0 TO pinfo.loops.len - 1 DO
					lp := pinfo.loops.Get(i)(ObvSemDump.Loop);
					IF lp.chosen # NIL THEN
						loopLine := lp.stmt.line; loopCol := lp.stmt.col;
						st := VariantStatus(reps, loopLine, loopCol);
						IF st = ObvSmt.failed THEN failed.Add(lp) ELSIF st = ObvSmt.unknown THEN unknown.Add(lp) END
					END
				END;
				IF failed.len > 0 THEN pick := failed ELSE pick := unknown END;
				changed := FALSE; redo := ObvMap.New();
				FOR i := 0 TO pinfo.loops.len - 1 DO
					lp := pinfo.loops.Get(i)(ObvSemDump.Loop);
					FOR j := 0 TO pick.len - 1 DO
						IF pick.Get(j) = lp THEN NextChoice(choices, i, lp); changed := TRUE; redo.Put(lp.proc^, NIL) END
					END
				END;
				top := ObvMap.New();
				FOR i := 0 TO m.procs.len - 1 DO top.Put(m.procs.Get(i)(ObvAst.ProcDecl).name^, NIL) END;
				i := 0;
				WHILE (redo # NIL) & (i < redo.Slots()) DO
					IF redo.At(i, k, v, x) & (pinfo.helpers.Has(k^) OR ~top.Has(k^)) THEN redo := NIL END;
					INC(i)
				END;
				FOR i := 0 TO pinfo.loops.len - 1 DO
					lp := pinfo.loops.Get(i)(ObvSemDump.Loop);
					IF lp.candidates.len > rounds THEN rounds := lp.candidates.len END
				END;
				IF ~changed THEN RETURN END
			END
		END
	END VerifyPure;

	PROCEDURE QidModule (IN name: ARRAY OF CHAR);
	(* TASK.md 13.7: модуль для имён :qid — имя файла без каталога и расширения *)
		VAR i, k, n: INTEGER;
	BEGIN
		ObvSmt.ResetQuantLines;
		i := 0; k := 0; WHILE name[i] # 0X DO IF name[i] = "/" THEN k := i + 1 END; INC(i) END;
		n := 0;
		WHILE (name[k] # 0X) & (name[k] # ".") & (n < LEN(ObvSmt.qidModule) - 1) DO ObvSmt.qidModule[n] := name[k]; INC(n); INC(k) END;
		ObvSmt.qidModule[n] := 0X
	END QidModule;

	PROCEDURE SkippedExit (exit, skipped: INTEGER): INTEGER;
	(* политика кода выхода: 1/2/3 сохраняются; 0 с пропусками — exitSkipped, если нет --allow-skipped *)
	BEGIN
		IF (exit = 0) & (skipped > 0) & ~allowSkipped THEN RETURN exitSkipped END;
		RETURN exit
	END SkippedExit;

	PROCEDURE Sub (s: ObvStr.Str; from, to: INTEGER): ObvStr.Str;
	(* s[from..to) *)
		VAR b: ObvStr.Builder; i: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); FOR i := from TO to - 1 DO b.Char(s[i]) END; RETURN b.Done()
	END Sub;

	PROCEDURE UniqueSkipped (skipped: ObvAst.Names): ObvAst.Names;
	(* одна строка на процедуру: варианты по типам («имя [rec: T, ...]: причина») и повторы сводятся к первой
		строке процедуры без части [...] — причина и (line N) первой *)
		VAR r, keys: ObvAst.Names; i, k, n, b: INTEGER; s, key: ObvStr.Str; bd: ObvStr.Builder;
	BEGIN
		r := ObvAst.NewNames(); keys := ObvAst.NewNames();
		FOR i := 0 TO skipped.len - 1 DO
			s := skipped.Get(i); n := LEN(s^$);
			k := 0; WHILE (k + 1 < n) & ~((s[k] = ":") & (s[k + 1] = " ")) DO INC(k) END;
			IF k + 1 >= n THEN k := n END;
			b := 0; WHILE (b + 1 < k) & ~((s[b] = " ") & (s[b + 1] = "[")) DO INC(b) END;
			IF b + 1 >= k THEN b := k END;
			key := Sub(s, 0, b);
			IF keys.Index(key^) < 0 THEN
				keys.Add(key);
				IF b < k THEN bd := ObvStr.NewBuilder(); bd.AddStr(key); bd.AddStr(Sub(s, k, n)); r.Add(bd.Done())
				ELSE r.Add(s)
				END
			END
		END;
		RETURN r
	END UniqueSkipped;

	PROCEDURE SkipWithLine (s: ObvStr.Str; info: ObvSema.ModuleInfo): ObvStr.Str;
	(* строка SKIPPED текста --safety: без (line N) в конце — строка объявления процедуры (как в JSON) *)
		VAR n, k: INTEGER; nm: ObvStr.Str; x: ANYPTR; b: ObvStr.Builder;
	BEGIN
		n := LEN(s^$);
		IF (n > 0) & (s[n - 1] = ")") THEN
			k := n - 2; WHILE (k >= 0) & (s[k] >= "0") & (s[k] <= "9") DO DEC(k) END;
			IF (k >= 5) & (s[k] = " ") & (s[k - 1] = "e") & (s[k - 5] = "(") THEN RETURN s END
		END;
		k := 0; WHILE (k + 1 < n) & ~((s[k] = ":") & (s[k + 1] = " ")) DO INC(k) END;
		IF k + 1 >= n THEN k := n END;
		nm := Sub(s, 0, k);
		IF (info # NIL) & info.procs.Has(nm^) THEN
			x := info.procs.Get(nm^);
			IF (x # NIL) & (x IS ObvSemCore.ProcInfo) & (x(ObvSemCore.ProcInfo).line > 0) THEN
				b := ObvStr.NewBuilder(); b.AddStr(s); b.Add(" (line "); b.Int(x(ObvSemCore.ProcInfo).line); b.Char(")");
				RETURN b.Done()
			END
		END;
		RETURN s
	END SkipWithLine;

	PROCEDURE SkippedJson (out: ObvStr.Builder; skipped: ObvAst.Names; info: ObvSema.ModuleInfo);
	(* «имя: причина [(line N)]» (ObvVc.Result.skipped) -> {proc, status, line, reason}; без (line N) — строка
		объявления процедуры (info.procs), иначе 0 *)
		VAR i, k, n, line, e, d: INTEGER; s, nm: ObvStr.Str; x: ANYPTR;
	BEGIN
		out.Add(' "skipped": ['); out.Char(0AX);
		FOR i := 0 TO skipped.len - 1 DO
			s := skipped.Get(i); n := LEN(s^$);
			k := 0; WHILE (k + 1 < n) & ~((s[k] = ":") & (s[k + 1] = " ")) DO INC(k) END;
			IF k + 1 >= n THEN k := n END;
			line := 0; e := n;
			IF (n > 8) & (s[n - 1] = ")") THEN
				d := n - 2; WHILE (d >= 0) & (s[d] >= "0") & (s[d] <= "9") DO DEC(d) END;
				IF (d >= 6) & (d < n - 2) & (s[d] = " ") & (s[d - 1] = "e") & (s[d - 2] = "n") & (s[d - 3] = "i")
					& (s[d - 4] = "l") & (s[d - 5] = "(") & (s[d - 6] = " ") THEN
					FOR e := d + 1 TO n - 2 DO line := line * 10 + ORD(s[e]) - ORD("0") END;
					e := d - 6
				ELSE e := n
				END
			END;
			nm := Sub(s, 0, k);
			IF (line = 0) & (info # NIL) & info.procs.Has(nm^) THEN
				x := info.procs.Get(nm^); IF (x # NIL) & (x IS ObvSemCore.ProcInfo) THEN line := x(ObvSemCore.ProcInfo).line END
			END;
			out.Add("  {"); out.Char(0AX);
			out.Add('   "proc": '); JsonStr(out, nm); out.Char(","); out.Char(0AX);
			out.Add('   "status": "skipped",'); out.Char(0AX);
			out.Add('   "line": '); out.Int(line); out.Char(","); out.Char(0AX);
			out.Add('   "reason": ');
			IF k + 2 < e THEN JsonStr(out, Sub(s, k + 2, e)) ELSE JsonStr(out, ObvStr.New("")) END;
			out.Char(0AX); out.Add("  }"); IF i < skipped.len - 1 THEN out.Char(",") END; out.Char(0AX)
		END;
		out.Add(" ],"); out.Char(0AX)
	END SkippedJson;

	PROCEDURE UnsupportedJson* (out: ObvStr.Builder; IN name: ARRAY OF CHAR; u: ObvStr.Str);
	(** код 3 (модуль вне подмножества, TASK.md 13.12): {"file", "exit": 3, "unsupported": {"reason", "line"}, "obligations": []};
		«причина (line N)» (ObvVc.Unsup) -> reason и line, без строки — line 0 *)
		VAR n, d, e, line: INTEGER;
	BEGIN
		n := LEN(u^$); line := 0; e := n;
		IF (n > 8) & (u[n - 1] = ")") THEN
			d := n - 2; WHILE (d >= 0) & (u[d] >= "0") & (u[d] <= "9") DO DEC(d) END;
			IF (d >= 6) & (d < n - 2) & (u[d] = " ") & (u[d - 1] = "e") & (u[d - 2] = "n") & (u[d - 3] = "i")
				& (u[d - 4] = "l") & (u[d - 5] = "(") & (u[d - 6] = " ") THEN
				FOR e := d + 1 TO n - 2 DO line := line * 10 + ORD(u[e]) - ORD("0") END;
				e := d - 6
			ELSE e := n
			END
		END;
		out.Add("{"); out.Char(0AX); out.Add(' "file": '); JsonStr(out, ObvStr.New(name)); out.Char(","); out.Char(0AX);
		out.Add(' "exit": 3,'); out.Char(0AX);
		out.Add(' "unsupported": {'); out.Char(0AX);
		out.Add('  "reason": '); JsonStr(out, Sub(u, 0, e)); out.Char(","); out.Char(0AX);
		out.Add('  "line": '); out.Int(line); out.Char(0AX);
		out.Add(' },'); out.Char(0AX);
		out.Add(' "obligations": []'); out.Char(0AX);
		out.Add("}"); out.Char(0AX)
	END UnsupportedJson;

	PROCEDURE LinChecked (rep: ObvVc.Report; o: ObvVc.Obligation): BOOLEAN;
	(* --certify-lin: доказанное обязательство с сертификатом Фаркаша, проверенным ObvFarkas *)
		VAR ok: BOOLEAN; q, path: ObvStr.Str; b: ObvStr.Builder; bytes: ObvBuf.Buffer;
	BEGIN
		IF ~certLin OR (o.status # ObvSmt.proved) OR (bitvecWidth > 0) THEN RETURN FALSE END;
		INC(linProved);
		IF rep.noBuilder OR (rep.builder = NIL) THEN RETURN FALSE END;
		q := rep.builder.Query(o.asm, o.goal, 0);
		ok := ObvFarkasFind.Certify(q);
		IF ok THEN INC(linChecked)
		ELSIF linMiss # "" THEN
			REPEAT
				INC(linMissN); b := ObvStr.NewBuilder(); b.Add(linMiss); b.Add("/m"); b.Int(linMissN); b.Add(".smt2"); path := b.Done();
				bytes := ObvBuf.New()
			UNTIL ~ObvJsonIo.ReadFile(path^, bytes);
			b := ObvStr.NewBuilder(); b.AddStr(q); bytes := ObvBuf.New(); b.Encode(bytes);
			IF ObvJsonIo.WriteFile(path^, bytes.data^, bytes.len) THEN END
		END;
		RETURN ok
	END LinChecked;

	PROCEDURE FarkasFiles*;
	(** отладка охвата (TASK.md 14.3): bin/obv run 'ObvCli.FarkasFiles F...' — для каждого запроса SMT-LIB
		«ok F» (сертификат найден и проверен ObvFarkas) или «miss F» в stderr *)
		VAR par: ARRAY 8192 OF CHAR; tok: ARRAY 2048 OF CHAR; i, n, ok: INTEGER; raw: ObvBuf.Buffer; b: ObvStr.Builder;
	BEGIN
		GetPar(par); i := 0; n := 0; ok := 0; Token(par, i, tok);
		WHILE tok # "" DO
			raw := ObvBuf.New(); b := ObvStr.NewBuilder(); ObvFarkas.ovfSeen := FALSE;
			IF ObvJsonIo.ReadFile(tok, raw) & ObvFarkasFind.Certify(ObvStr.Decode(raw, TRUE)) THEN b.Add("ok "); INC(ok)
			ELSIF ObvFarkas.ovfSeen THEN b.Add("miss-ovf ")
			ELSE b.Add("miss ")
			END;
			INC(n); b.Add(tok); ObvRun.Note(b.Done()^); Token(par, i, tok)
		END;
		b := ObvStr.NewBuilder(); b.Add("farkas: "); b.Int(ok); b.Add(" of "); b.Int(n); ObvRun.Note(b.Done()^)
	END FarkasFiles;

	PROCEDURE Prefix (s: ObvStr.Str; IN p: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF s = NIL THEN RETURN FALSE END;
		i := 0; WHILE (p[i] # 0X) & (i < LEN(s^)) & (s[i] = p[i]) DO INC(i) END;
		RETURN p[i] = 0X
	END Prefix;

	PROCEDURE Trust (rep: ObvVc.Report; o: ObvVc.Obligation; OUT pb, cb, why: ObvStr.Str);
	(* --trust-report: для доказанного обязательства — чем доказано (z3 / proof-engine / kernel-cp / lean), чем проверено
		независимо на CP (farkas-cp / alethe-cp / kernel-cp / none) и почему; сначала дешёвые проверки (Фаркаш), Alethe —
		только при cvc5; итоги в tProved... *)
		VAR st: INTEGER; d: ObvStr.Str;
	BEGIN
		pb := NIL; cb := NIL; why := NIL;
		IF o.status # ObvSmt.proved THEN RETURN END;
		INC(tProved);
		IF (o.prover # NIL) & (o.prover^ = "kernel-cp") THEN pb := ObvStr.New("kernel-cp")
		ELSIF (o.prover # NIL) & (o.prover^ = "lean") THEN pb := ObvStr.New("lean")
		ELSIF Prefix(o.reason, "proof engine") THEN pb := ObvStr.New("proof-engine")
		ELSE pb := ObvStr.New("z3")
		END;
		IF pb^ = "kernel-cp" THEN
			cb := pb; why := ObvStr.New("lemma proved by the CP kernel ObvLemmaKernel"); INC(tKernel); RETURN
		END;
		IF LinChecked(rep, o) THEN
			cb := ObvStr.New("farkas-cp"); why := ObvStr.New("Farkas certificate checked by ObvFarkas"); INC(tFarkas); RETURN
		END;
		IF rep.noBuilder OR (rep.builder = NIL) THEN d := ObvStr.New("no SMT query recorded")
		ELSIF bitvecWidth > 0 THEN d := ObvStr.New("bit-vector query: no Farkas certificate")
		ELSE d := ObvStr.New("no Farkas certificate (quantifiers, recursive definitions, nonlinear or bit-vector terms)")
		END;
		IF (trustCert # NIL) & ~rep.noBuilder & (rep.builder # NIL) THEN
			ObvSmt.SetBitvec(bitvecWidth);
			st := trustCert.Obligation(rep.builder, o.asm, o.goal, NIL, bitvecWidth > 0);
			IF st = ObvCertify.checked THEN
				cb := ObvStr.New("alethe-cp"); why := ObvStr.New("cvc5 proof checked by ObvAlethe"); INC(tAlethe); RETURN
			END;
			IF trustCert.detail # NIL THEN d := ObvStr.New(d^ + "; Alethe: " + trustCert.detail^) END
		ELSIF ~rep.noBuilder THEN d := ObvStr.New(d^ + "; Alethe not run (cvc5 not found or OBV_TRUST_ALETHE=0)")
		END;
		cb := ObvStr.New("none");
		IF pb^ = "lean" THEN why := ObvStr.New("trusted Lean kernel; " + d^); INC(tLean)
		ELSIF pb^ = "proof-engine" THEN why := ObvStr.New("proof engine: steps checked by ObvKernel, leaves trusted to z3; " + d^); INC(tEngine)
		ELSE why := ObvStr.New("trusted z3; " + d^); INC(tZ3)
		END
	END Trust;

	PROCEDURE TrustText (nTrusted: INTEGER): ObvStr.Str;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		b.Int(tProved); b.Add(" proved: "); b.Int(tFarkas + tAlethe + tKernel); b.Add(" checked in CP (farkas-cp ");
		b.Int(tFarkas); b.Add(", alethe-cp "); b.Int(tAlethe); b.Add(", kernel-cp "); b.Int(tKernel); b.Add("), ");
		b.Int(tZ3); b.Add(" trusted z3 only, "); b.Int(tEngine); b.Add(" trusted proof engine leaves (z3), ");
		b.Int(tLean); b.Add(" trusted Lean; "); b.Int(nTrusted); b.Add(" trusted assumption(s)");
		IF trustCert = NIL THEN b.Add(" [Alethe not run]") END;
		RETURN b.Done()
	END TrustText;

	PROCEDURE TrustJson (out: ObvStr.Builder; nTrusted: INTEGER);
	BEGIN
		out.Add(' "trust": {'); out.Char(0AX);
		out.Add('  "proved": '); out.Int(tProved); out.Char(","); out.Char(0AX);
		out.Add('  "checked_cp": '); out.Int(tFarkas + tAlethe + tKernel); out.Char(","); out.Char(0AX);
		out.Add('  "farkas_cp": '); out.Int(tFarkas); out.Char(","); out.Char(0AX);
		out.Add('  "alethe_cp": '); out.Int(tAlethe); out.Char(","); out.Char(0AX);
		out.Add('  "kernel_cp": '); out.Int(tKernel); out.Char(","); out.Char(0AX);
		out.Add('  "trusted_z3": '); out.Int(tZ3); out.Char(","); out.Char(0AX);
		out.Add('  "trusted_proof_engine": '); out.Int(tEngine); out.Char(","); out.Char(0AX);
		out.Add('  "trusted_lean": '); out.Int(tLean); out.Char(","); out.Char(0AX);
		out.Add('  "trusted_assumptions": '); out.Int(nTrusted); out.Char(","); out.Char(0AX);
		out.Add('  "alethe": '); IF trustCert # NIL THEN out.Add("true") ELSE out.Add("false") END; out.Char(0AX);
		out.Add(" }")
	END TrustJson;

	PROCEDURE LinSummary (): ObvStr.Str;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("farkas-cp: "); b.Int(linChecked); b.Add(" of "); b.Int(linProved);
		b.Add(" proved obligation(s) checked by a Farkas certificate in CP");
		RETURN b.Done()
	END LinSummary;

	PROCEDURE SafetySource* (src: ObvStr.Str; IN name: ARRAY OF CHAR; stubs, layers: ObvAst.Names; unroll: INTEGER;
		confirm, assumeTerm, keepGoing, showProved: BOOLEAN; out: ObvStr.Builder): INTEGER;
	(** verify --safety (cli.py): текстовый отчёт print_safety_report, SKIPPED и строка Total; код выхода 0/1,
		2 — ошибка («L:C: error: msg», как check) *)
		VAR m: ObvAst.Module; err: ObvErrors.Error; info: ObvSema.ModuleInfo; res: ObvVc.Result; i, k, p, f, u: INTEGER;
			solver: ObvSmt.Solver; z3: ARRAY 1024 OF CHAR; findings: ObvAst.List; sk: ObvAst.Names; pb, cb, why: ObvStr.Str; tb: ObvStr.Builder;
	BEGIN
		QidModule(name);
		ObvTypes.Reset(); ObvVc.Trace("start", name);
		ObvO7Parse.ParseModule(src, m, err); ObvVc.Trace("parsed", "");
		IF (err = NIL) & ObvO7Parse.cpDialect THEN ObvCpLower.StripCodes(m) END;
		i := 0;
		WHILE (err = NIL) & (i < layers.len) DO LoadLayer(layers.Get(i)^, m, err); INC(i) END;
		IF err = NIL THEN
			ObvSema.sourceSummary := ObvO7Parse.cpDialect;	(* (*@ ensures *) исходника CP проверяется (ADR 0012 п. 58) *)
			ObvSema.Analyze(m, ObvStr.New("<input>"), ObvStubs.NewLoader(stubs), info);
			ObvSema.sourceSummary := FALSE;
			err := ObvTypes.err
		END;
		ObvVc.Trace("sema", "");
		IF err # NIL THEN ObvErrors.Format(err, out); out.Char(0AX); RETURN 2 END;
		ObvRun.Z3Path(z3); solver := ObvSmt.NewSolver(z3, 10000); engine := NIL;
		res := ObvVc.VerifySafety(info, solver, unroll, assumeTerm, keepGoing); ObvVc.Trace("generated", "");
		IF res.unsupported # NIL THEN
			solver.Close; out.Add("unsupported: "); out.AddStr(res.unsupported); out.Char(0AX); RETURN 3
		END;
		IF res.err # NIL THEN solver.Close; ObvErrors.Format(res.err, out); out.Char(0AX); RETURN 2 END;
		FOR i := 0 TO res.reports.len - 1 DO
			ObvVc.Trace("solve", res.reports.Get(i)(ObvVc.Report).name^); SolveReport(res.reports.Get(i)(ObvVc.Report), solver)
		END;
		IF ObvVc.ivlWp THEN	(* --trace-work: запросы WP процедур / доказанные одним запросом (TASK.md 13.6, этап 4) *)
			tb := ObvStr.NewBuilder(); tb.Int(ObvVc.wpTried); tb.Add(" tried, "); tb.Int(ObvVc.wpProved); tb.Add(" proved");
			ObvVc.Trace("wp", tb.Done()^)
		END;
		ObvVc.Trace("solved", "");
		ObvVc.ApplyHelperDependencies(info, res);
		findings := ObvSafety.CollectFindings(res.reports);
		ObvSafety.Analyse(findings, info, solver, src, confirm); ObvVc.Trace("analysed", "");
		solver.Close;
		ObvSafety.Report(findings, info, name, showProved, out, p, f, u);
		IF certLin THEN
			FOR i := 0 TO res.reports.len - 1 DO
				FOR k := 0 TO res.reports.Get(i)(ObvVc.Report).obligations.len - 1 DO
					IF trustRep THEN
						Trust(res.reports.Get(i)(ObvVc.Report), res.reports.Get(i)(ObvVc.Report).obligations.Get(k)(ObvVc.Obligation), pb, cb, why)
					ELSIF LinChecked(res.reports.Get(i)(ObvVc.Report), res.reports.Get(i)(ObvVc.Report).obligations.Get(k)(ObvVc.Obligation)) THEN
					END
				END
			END
		END;
		sk := UniqueSkipped(res.skipped);
		FOR i := 0 TO sk.len - 1 DO out.Add("  SKIPPED "); out.AddStr(SkipWithLine(sk.Get(i), info)); out.Char(0AX) END;
		FOR i := 0 TO info.stubNotes.len - 1 DO
			out.Add("  note: "); out.AddStr(info.stubNotes.Get(i)(ObvTypes.Name).s); out.Char(0AX)
		END;
		IF sk.len > 0 THEN
			out.Add("  "); out.Int(sk.len); out.Add(" procedure(s) skipped (unsupported constructs)"); out.Char(0AX); out.Char(0AX)
		END;
		FOR i := 0 TO info.trusted.len - 1 DO	(* допущения на доверии (formal-module.md, раздел 18) *)
			out.Add("  TRUSTED "); out.AddStr(info.trusted.Get(i)); out.Char(0AX)
		END;
		IF certLin THEN out.Add("Certify-lin: "); out.AddStr(LinSummary()); out.Char(0AX) END;
		IF trustRep THEN out.Add("Trust: "); out.AddStr(TrustText(info.trusted.len)); out.Char(0AX) END;
		out.Add("Total: "); out.Int(p); out.Add(" proved, "); out.Int(f); out.Add(" failed, "); out.Int(u); out.Add(" unknown"); out.Char(0AX);
		IF (f > 0) OR (u > 0) THEN RETURN 1 END;
		RETURN SkippedExit(0, sk.len)
	END SafetySource;

	PROCEDURE LeanWp (res: ObvVc.Result; out: ObvStr.Builder): INTEGER;
	(* TASK.md 13.6, этап 4 (--lean-wp): по процедуре — теорема Lean «факты => WP программы IVL» (ObvLean.WpTheorem)
		и попытка доказательства встроенными тактиками (ObvLean.ProveWp; без Lean — только текст). Код 0 — все
		процедуры с проверками доказаны Lean, 1 — иначе *)
		VAR i, k, exit: INTEGER; rep: ObvVc.Report; facts: ObvAst.Names; wp, text, err, used, msg, name: ObvStr.Str; nb: ObvStr.Builder;
	BEGIN
		exit := 0;
		FOR i := 0 TO res.reports.len - 1 DO
			rep := res.reports.Get(i)(ObvVc.Report);
			wp := ObvVc.WpGoal(rep, 1, facts);
			out.Add("-- procedure "); out.AddStr(rep.name); out.Add(": ");
			IF wp = NIL THEN out.Add("no checks"); out.Char(0AX)
			ELSE
				nb := ObvStr.NewBuilder(); nb.Add("wp_");
				FOR k := 0 TO ObvStr.Len(rep.name^) - 1 DO
					IF rep.name[k] = "." THEN nb.Char("_") ELSE nb.Char(rep.name[k]) END
				END;
				name := nb.Done();
				text := ObvLean.WpTheorem(rep.builder, facts, wp, name^, err);
				IF text = NIL THEN out.Add("cannot be stated in Lean: "); out.AddStr(err); out.Char(0AX); exit := 1
				ELSIF ~leanOn THEN
					out.Add("not attempted: lean is not available"); out.Char(0AX); out.AddStr(text); out.Add("  sorry"); out.Char(0AX); exit := 1
				ELSIF ObvLean.ProveWp(text, name^, leanTimeoutMs, used, msg) THEN
					out.Add("proved by Lean ("); out.AddStr(msg); out.Char(")"); out.Char(0AX); out.AddStr(text); out.Add("  "); out.AddStr(used); out.Char(0AX)
				ELSE
					out.Add("not proved by Lean built-in tactics"); out.Char(0AX); out.AddStr(text); out.Add("  sorry"); out.Char(0AX); exit := 1;
					IF msg # NIL THEN k := ObvStr.Len(msg^); IF k > 300 THEN k := 300 END; ObvRun.Note(ObvStr.Sub(msg^, 0, k)^) END
				END
			END
		END;
		RETURN exit
	END LeanWp;

	PROCEDURE VerifySource* (src: ObvStr.Str; IN name: ARRAY OF CHAR; overflow, smt, pure: BOOLEAN; stubs, layers: ObvAst.Names;
		out: ObvStr.Builder): INTEGER;
	(** verify в JSON (или печать запросов при smt); результат — код выхода, 3 — вне подмножества.
		--pure: перебор кандидатов decreases идёт с z3 и при smt (печатаются запросы итогового раунда). *)
		VAR m: ObvAst.Module; err: ObvErrors.Error; info: ObvSema.ModuleInfo; res: ObvVc.Result; i, j, exit, n, k: INTEGER;
			rep: ObvVc.Report; o: ObvVc.Obligation; solver: ObvSmt.Solver; z3: ARRAY 1024 OF CHAR; status: ObvSmt.Str;
			reps: ObvAst.List; nb: ObvStr.Builder; sk: ObvAst.Names; pb, cb, why: ObvStr.Str;
	BEGIN
		QidModule(name);
		ObvTypes.Reset(); info := NIL; res := NIL; reps := NIL; solver := NIL;
		IF pure THEN
			ObvRun.Z3Path(z3); solver := ObvSmt.NewSolver(z3, 10000); NewEngine(solver, z3);
			VerifyPure(src, stubs, layers, overflow, solver, info, res, reps, err)
		ELSE
			err := NIL; IF srcPath # NIL THEN err := ObvMigrate.SourceErr(src, srcPath^, ObvO7Parse.cpDialect) END;
			IF err = NIL THEN ObvO7Parse.ParseModule(src, m, err) END;
			i := 0;
			WHILE (err = NIL) & (i < layers.len) DO LoadLayer(layers.Get(i)^, m, err); INC(i) END;
			IF err = NIL THEN
				ObvSema.Analyze(m, ObvStr.New("<input>"), ObvStubs.NewLoader(stubs), info);
				err := ObvTypes.err
			END;
			IF err = NIL THEN res := ObvVc.VerifyModule(info, overflow); err := res.err END
		END;
		IF err # NIL THEN
			nb := ObvStr.NewBuilder(); nb.Int(err.line); nb.Char(":"); nb.Int(err.col); nb.Add(": error: "); nb.AddStr(err.msg);
			ObvRun.Note(nb.Done()^)
		END;
		IF (err = NIL) & (res.unsupported # NIL) THEN
			IF solver # NIL THEN solver.Close END;
			IF smt OR dumpIvl THEN out.Add("unsupported: "); out.AddStr(res.unsupported); out.Char(0AX)
			ELSE UnsupportedJson(out, name, res.unsupported)
			END;
			RETURN 3
		END;
		IF dumpIvl & (err = NIL) THEN	(* TASK.md 13.6: программы IVL без решателя *)
			IF solver # NIL THEN solver.Close END;
			FOR i := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(i)(ObvVc.Report);
				out.Add("procedure "); out.AddStr(rep.name); out.Char(0AX);
				IF rep.ivl # NIL THEN rep.ivl.Dump(out, 1) END
			END;
			RETURN 0
		END;
		IF ObvVc.leanWp & (err = NIL) THEN	(* TASK.md 13.6, этап 4: --lean-wp — теоремы Lean вместо проверки *)
			IF solver # NIL THEN solver.Close END;
			RETURN LeanWp(res, out)
		END;
		IF smt & (err = NIL) THEN
			IF solver # NIL THEN solver.Close END;
			FOR i := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(i)(ObvVc.Report);
				FOR j := 0 TO rep.obligations.len - 1 DO
					o := rep.obligations.Get(j)(ObvVc.Obligation);
					out.Add(";; "); out.AddStr(o.proc); out.Char(" "); out.Int(o.line); out.Char(":"); out.Int(o.col);
					out.Char(" "); out.AddStr(o.label); out.Char(0AX);
					ObvSmt.SetQidContext(o.proc^, o.line); out.AddStr(ObvSmt.Qids(rep.builder.Query(o.asm, o.goal, 0)))
				END
			END;
			RETURN 0
		END;
		out.Add("{"); out.Char(0AX); out.Add(' "file": '); JsonStr(out, ObvStr.New(name)); out.Char(","); out.Char(0AX);
		IF overflow OR pure OR (bitvecWidth > 0) THEN
			out.Add(' "flags": ['); out.Char(0AX);
			IF bitvecWidth > 0 THEN out.Add('  "'); out.Add(bitvecFlag); out.Char('"'); IF overflow OR pure THEN out.Char(",") END; out.Char(0AX) END;
			IF pure & ObvPure.cpDialect THEN out.Add('  "--dialect=cp"'); IF overflow THEN out.Char(",") END; out.Char(0AX)
			ELSIF pure THEN out.Add('  "--pure"'); IF overflow THEN out.Char(",") END; out.Char(0AX)
			END;
			IF overflow THEN out.Add('  "--check-overflow"'); out.Char(0AX) END;
			out.Add(" ],")
		ELSE out.Add(' "flags": [],')
		END;
		out.Char(0AX);
		exit := 0; n := 0;
		IF err # NIL THEN exit := 2 END;
		out.Add(' "exit": ');
		(* вердикты считаются до печати exit *)
		IF err = NIL THEN
			IF reps = NIL THEN
				ObvRun.Z3Path(z3); solver := ObvSmt.NewSolver(z3, 10000); NewEngine(solver, z3);
				FOR i := 0 TO res.reports.len - 1 DO SolveReport(res.reports.Get(i)(ObvVc.Report), solver) END;
				ObvVc.ApplyHelperDependencies(info, res);
				reps := res.reports
			END;
			solver.Close;
			FOR i := 0 TO reps.len - 1 DO
				rep := reps.Get(i)(ObvVc.Report);
				FOR j := 0 TO rep.obligations.len - 1 DO
					INC(n);
					IF rep.obligations.Get(j)(ObvVc.Obligation).status # ObvSmt.proved THEN exit := 1 END
				END
			END
		ELSIF solver # NIL THEN solver.Close
		END;
		IF (err = NIL) & (res # NIL) THEN sk := UniqueSkipped(res.skipped); exit := SkippedExit(exit, sk.len) END;
		out.Int(exit); out.Char(","); out.Char(0AX);
		IF n = 0 THEN out.Add(' "obligations": [],')
		ELSE
			out.Add(' "obligations": ['); out.Char(0AX);
			FOR i := 0 TO reps.len - 1 DO
				rep := reps.Get(i)(ObvVc.Report);
				FOR j := 0 TO rep.obligations.len - 1 DO
					o := rep.obligations.Get(j)(ObvVc.Obligation);
					IF o.status = ObvSmt.proved THEN status := ObvStr.New("proved")
					ELSIF o.status = ObvSmt.failed THEN status := ObvStr.New("failed")
					ELSE status := ObvStr.New("unknown")
					END;
					out.Add("  {"); out.Char(0AX);
					out.Add('   "proc": ');
					IF rep.moduleBody THEN JsonStr(out, ObvStr.New("module body")) ELSE JsonStr(out, rep.name) END;
					out.Char(","); out.Char(0AX);
					out.Add('   "status": '); JsonStr(out, status); out.Char(","); out.Char(0AX);
					out.Add('   "line": '); out.Int(o.line); out.Char(","); out.Char(0AX);
					out.Add('   "col": '); out.Int(o.col); out.Char(","); out.Char(0AX);
					out.Add('   "label": '); JsonStr(out, o.label);
					IF o.prover # NIL THEN out.Char(","); out.Char(0AX); out.Add('   "prover": '); JsonStr(out, o.prover) END;
					IF trustRep THEN
						Trust(rep, o, pb, cb, why);
						IF pb # NIL THEN
							IF cb^ = "farkas-cp" THEN out.Char(","); out.Char(0AX); out.Add('   "check": "farkas-cp"') END;
							out.Char(","); out.Char(0AX); out.Add('   "proved_by": '); JsonStr(out, pb);
							out.Char(","); out.Char(0AX); out.Add('   "checked_by": '); JsonStr(out, cb);
							out.Char(","); out.Char(0AX); out.Add('   "trust_reason": '); JsonStr(out, why)
						END
					ELSIF LinChecked(rep, o) THEN out.Char(","); out.Char(0AX); out.Add('   "check": "farkas-cp"')
					END;
					IF showReasons THEN
						out.Char(","); out.Char(0AX); out.Add('   "reason": ');
						IF o.reason # NIL THEN JsonStr(out, o.reason) ELSE out.Add("null") END
					END;
					out.Char(0AX);
					out.Add("  }"); DEC(n); IF n > 0 THEN out.Char(",") END; out.Char(0AX)
				END
			END;
			out.Add(" ],")
		END;
		out.Char(0AX);
		IF (err = NIL) & (res # NIL) & (sk.len > 0) THEN SkippedJson(out, sk, info) END;
		IF (err = NIL) & (info # NIL) & (info.trusted # NIL) & (info.trusted.len > 0) THEN	(* допущения на доверии (раздел 18) *)
			out.Add(' "trusted": ['); out.Char(0AX);
			FOR i := 0 TO info.trusted.len - 1 DO
				out.Add("  "); JsonStr(out, info.trusted.Get(i)); IF i < info.trusted.len - 1 THEN out.Char(",") END; out.Char(0AX)
			END;
			out.Add(" ],"); out.Char(0AX)
		END;
		IF (err # NIL) & (err.line > 0) THEN
			out.Add(' "errors": ['); out.Char(0AX); out.Add("  {"); out.Char(0AX);
			out.Add('   "line": '); out.Int(err.line); out.Char(","); out.Char(0AX);
			out.Add('   "col": '); out.Int(err.col); out.Char(0AX); out.Add("  }"); out.Char(0AX); out.Add(" ]")
		ELSE out.Add(' "errors": []')
		END;
		IF certLin THEN
			out.Char(","); out.Char(0AX); out.Add(' "certify_lin": '); JsonStr(out, LinSummary())
		END;
		IF trustRep THEN
			out.Char(","); out.Char(0AX);
			IF (info # NIL) & (info.trusted # NIL) THEN TrustJson(out, info.trusted.len) ELSE TrustJson(out, 0) END
		END;
		IF certifier # NIL THEN
			IF err = NIL THEN
				FOR i := 0 TO reps.len - 1 DO
					rep := reps.Get(i)(ObvVc.Report);
					FOR j := 0 TO rep.obligations.len - 1 DO
						o := rep.obligations.Get(j)(ObvVc.Obligation);
						IF (o.status = ObvSmt.proved) & rep.noBuilder THEN certifier.NoQuery
						ELSIF o.status = ObvSmt.proved THEN
							ObvSmt.SetBitvec(bitvecWidth);
							k := certifier.Obligation(rep.builder, o.asm, o.goal, o.reason, bitvecWidth > 0)
						END
					END
				END
			END;
			out.Char(","); out.Char(0AX); out.Add(' "certify": '); JsonStr(out, certifier.Summary());
			IF certifier.Agreement() # NIL THEN	(* TASK.md 14.2: CP и carcara на одних обязательствах *)
				out.Char(","); out.Char(0AX); out.Add(' "certify_agreement": '); JsonStr(out, certifier.Agreement())
			END
		END;
		out.Char(0AX); out.Add("}"); out.Char(0AX);
		RETURN exit
	END VerifySource;

	PROCEDURE Nat (IN t: ARRAY OF CHAR; OUT x: INTEGER): BOOLEAN;
		VAR k: INTEGER;
	BEGIN
		x := 0; k := 0; IF t = "" THEN RETURN FALSE END;
		WHILE t[k] # 0X DO
			IF (t[k] < "0") OR (t[k] > "9") OR (x > 100000000) THEN RETURN FALSE END;
			x := x * 10 + ORD(t[k]) - ORD("0"); INC(k)
		END;
		RETURN TRUE
	END Nat;

	PROCEDURE Verify*;
		VAR par: ARRAY 8192 OF CHAR; in, outPath, name, tok: ARRAY 2048 OF CHAR; i, st, unroll, k: INTEGER; overflow, smt, pure: BOOLEAN;
			out: ObvStr.Builder; bytes: ObvBuf.Buffer; src: ObvStr.Str; stubs, layers: ObvAst.Names;
			safety, confirm, assumeTerm, keepGoing, showProved: BOOLEAN; raw: ObvBuf.Buffer; w: ARRAY 32 OF CHAR;
			budget, deadline, qbudget, mqbudget, wbudget, mwbudget: INTEGER; wall: BOOLEAN;
			certify, internal: BOOLEAN; srcErr: ObvStr.Str; tcvc5, cvc5, carcara, certDir, rare, checker: ARRAY 2048 OF CHAR; q0, w0, z0, m0, k0, l0: LONGINT; caps0, big0: INTEGER; k3: ARRAY 3 OF INTEGER;
	BEGIN
		GetPar(par); i := 0; Token(par, i, in); Token(par, i, outPath); Token(par, i, name);
		IF (in = "") OR (outPath = "") OR (name = "") THEN ObvRun.SetStatus(2); RETURN END;
		overflow := FALSE; smt := FALSE; pure := FALSE; stubs := ObvAst.NewNames(); ObvFormal.stubDirs := stubs; layers := ObvAst.NewNames();
		ObvSmt.unfoldDepth := 4;	(* TASK.md 13.8: --unfold-depth *)
		safety := FALSE; confirm := TRUE; assumeTerm := FALSE; keepGoing := FALSE; showProved := FALSE; unroll := 3;
		allowSkipped := FALSE; agentCmd := NIL; agentTimeoutMs := 60000; showReasons := FALSE; bitvecFlag := ""; bitvecWidth := 0;
		ObvLean.InitPath; leanOn := ObvLean.Available(); kernelCpOn := TRUE; leanCache := NIL; leanTimeoutMs := 120000;
		trustRep := FALSE; trustCert := NIL; tcvc5 := "";
		tProved := 0; tFarkas := 0; tAlethe := 0; tKernel := 0; tZ3 := 0; tEngine := 0; tLean := 0;
		certLin := FALSE; linProved := 0; linChecked := 0; linMiss := ""; linMissN := 0;
		certifier := NIL; certify := FALSE; cvc5 := ""; carcara := ""; checker := ""; certDir := ""; rare := ""; SetDialect(FALSE);
		internal := FALSE; budget := 0; deadline := 0; ObvVc.SetBudget(0, 0); qbudget := 0; mqbudget := 0; wbudget := 0; mwbudget := 0; wall := FALSE;
		Token(par, i, tok);
		WHILE tok # "" DO
			IF tok = "--safety" THEN safety := TRUE
			ELSIF tok = "--no-confirm" THEN confirm := FALSE
			ELSIF tok = "--assume-terminated-strings" THEN assumeTerm := TRUE
			ELSIF tok = "--keep-going" THEN keepGoing := TRUE
			ELSIF tok = "--allow-skipped" THEN allowSkipped := TRUE
			ELSIF tok = "--show-proved" THEN showProved := TRUE
			ELSIF tok = "--trace-work" THEN ObvVc.traceWork := TRUE	(* отладка: время и мера работы по фазам и процедурам *)
			ELSIF tok = "--unroll" THEN
				Token(par, i, tok); unroll := 0; k := 0;
				IF tok = "" THEN ObvRun.SetStatus(2); RETURN END;
				WHILE tok[k] # 0X DO
					IF (tok[k] < "0") OR (tok[k] > "9") THEN ObvRun.SetStatus(2); RETURN END;
					unroll := unroll * 10 + ORD(tok[k]) - ORD("0"); INC(k)
				END
			ELSIF tok = "--annotations" THEN Token(par, i, tok); IF tok = "" THEN ObvRun.SetStatus(2); RETURN END; layers.Add(ObvStr.New(tok))
			ELSIF tok = "--agent-cmd-file" THEN
				Token(par, i, tok); IF tok = "" THEN ObvRun.SetStatus(2); RETURN END;
				raw := ObvBuf.New(); IF ~ObvJsonIo.ReadFile(tok, raw) THEN ObvRun.SetStatus(2); RETURN END;
				agentCmd := ObvStr.Decode(raw, TRUE)
			ELSIF tok = "--agent-timeout-ms" THEN
				Token(par, i, tok); IF ~Nat(tok, k) OR (k <= 0) THEN ObvRun.SetStatus(2); RETURN END; agentTimeoutMs := k
			ELSIF tok = "--reasons" THEN showReasons := TRUE
			ELSIF tok = "--no-lean" THEN leanOn := FALSE
			ELSIF tok = "--no-kernel-cp" THEN kernelCpOn := FALSE
			ELSIF tok = "--lean-cache" THEN Token(par, i, tok); IF tok = "" THEN ObvRun.SetStatus(2); RETURN END; leanCache := ObvStr.New(tok)
			ELSIF tok = "--lean-timeout-ms" THEN Token(par, i, tok); IF ~Nat(tok, k) OR (k <= 0) THEN ObvRun.SetStatus(2); RETURN END; leanTimeoutMs := k
			ELSIF tok = "--budget" THEN Token(par, i, tok); IF ~Nat(tok, budget) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--deadline" THEN Token(par, i, tok); IF ~Nat(tok, deadline) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--query-budget" THEN Token(par, i, tok); IF ~Nat(tok, qbudget) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--module-query-budget" THEN Token(par, i, tok); IF ~Nat(tok, mqbudget) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--work-budget" THEN Token(par, i, tok); IF ~Nat(tok, wbudget) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--module-work-budget" THEN Token(par, i, tok); IF ~Nat(tok, mwbudget) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--dump-queries" THEN Token(par, i, tok); ObvSmt.queryDir := tok$
			ELSIF tok = "--qi-trace" THEN Token(par, i, tok); IF tok = "" THEN ObvRun.SetStatus(2); RETURN END; ObvSmt.qiTraceDir := tok$	(* TASK.md 13.7 *)
			ELSIF tok = "--unfold-depth" THEN Token(par, i, tok); IF ~Nat(tok, k) THEN ObvRun.SetStatus(2); RETURN END; ObvSmt.unfoldDepth := k	(* TASK.md 13.8 *)
			ELSIF tok = "--qi-match" THEN Token(par, i, tok); ObvSmt.qiMatch := tok$
			ELSIF tok = "--dump-hangs" THEN Token(par, i, tok); ObvSmt.hangDir := tok$	(* отладка: запросы со страховкой часов z3 *)
			ELSIF tok = "--wall-timeouts" THEN wall := TRUE	(* сроки z3 по часам, как до ADR 0012 п. 53 *)
			ELSIF tok = "--certify" THEN certify := TRUE
			ELSIF tok = "--certify-lin" THEN certLin := TRUE
			ELSIF tok = "--trust-report" THEN trustRep := TRUE; certLin := TRUE
			ELSIF tok = "--trust-cvc5" THEN Token(par, i, tcvc5)
			ELSIF tok = "--farkas-misses" THEN Token(par, i, tok); linMiss := tok$
			ELSIF tok = "--cvc5" THEN Token(par, i, cvc5)
			ELSIF tok = "--carcara" THEN Token(par, i, carcara)
			ELSIF tok = "--certify-checker" THEN Token(par, i, checker)	(* TASK.md 14.2: cp, carcara, both *)
			ELSIF tok = "--rare-file" THEN Token(par, i, rare)
			ELSIF tok = "--certify-dir" THEN Token(par, i, certDir)
			ELSIF tok = "--bitvec" THEN bitvecFlag := tok$; bitvecWidth := 32
			ELSIF (tok[0] = "-") & (tok[1] = "-") & (tok[2] = "b") & (tok[3] = "i") & (tok[4] = "t") & (tok[5] = "v") & (tok[6] = "e")
				& (tok[7] = "c") & (tok[8] = "=") THEN
				bitvecFlag := tok$; k := 0; WHILE (tok[9 + k] # 0X) & (k < 20) DO w[k] := tok[9 + k]; INC(k) END; w[k] := 0X;
				IF ~Nat(w, bitvecWidth) OR (bitvecWidth <= 0) OR (bitvecWidth > 62) THEN ObvRun.SetStatus(2); RETURN END
			ELSIF tok = "--check-overflow" THEN overflow := TRUE
			ELSIF tok = "--smt" THEN smt := TRUE
			ELSIF tok = "--dump-ivl" THEN dumpIvl := TRUE	(* TASK.md 13.6 *)
			ELSIF tok = "--no-ivl" THEN ObvVc.noIvl := TRUE	(* TASK.md 13.6: прежний путь допущений (сверка scripts/ivl_agree.sh) *)
			ELSIF tok = "--ivl-wp" THEN ObvVc.ivlWp := TRUE	(* TASK.md 13.6, этап 3: WP программы процедуры (scripts/ivl_wp.sh) *)
			ELSIF tok = "--lean-wp" THEN ObvVc.leanWp := TRUE	(* TASK.md 13.6, этап 4: WP процедур — теоремы Lean (LeanWp) *)
			ELSIF tok = "--no-ivl-wp" THEN noWp := TRUE	(* TASK.md 13.6, этап 4: --safety без WP процедур (сверка scripts/safety_wp.sh) *)
			ELSIF tok = "--pure" THEN pure := TRUE
			ELSIF tok = "--internal-format" THEN internal := TRUE	(* входы тестов внутреннего формата (*@ *) (TASK.md 17) *)
			ELSIF (tok = "--dialect=cp") OR (tok = "--dialect") & Next(par, i, "cp") THEN pure := TRUE; SetDialect(TRUE)
			ELSIF (tok = "--dialect=o7") OR (tok = "--dialect") & Next(par, i, "o7") THEN SetDialect(FALSE)
			ELSIF tok = "--stubs" THEN Token(par, i, tok); IF tok = "" THEN ObvRun.SetStatus(2); RETURN END; stubs.Add(ObvStr.New(tok))
			ELSE ObvRun.SetStatus(2); RETURN
			END;
			Token(par, i, tok)
		END;
		out := ObvStr.NewBuilder();
		IF safety & ObvO7Parse.cpDialect THEN pure := FALSE; confirm := FALSE END;	(* CP: OBNC не подтверждает, ADR 0012 *)
		IF safety & (pure OR (layers.len > 0) & pure) THEN ObvRun.SetStatus(2); RETURN END;
		IF certify THEN
			IF (cvc5 = "") OR (certDir = "") OR safety OR smt THEN ObvRun.SetStatus(2); RETURN END;
			certifier := ObvCertify.New(cvc5, carcara, certDir, 10000); certifier.SetRare(rare);
			IF checker = "cp" THEN certifier.SetMode(ObvCertify.cpOnly)
			ELSIF (checker = "carcara") OR (checker = "both") THEN
				IF carcara = "" THEN ObvRun.SetStatus(2); RETURN END;
				IF checker = "both" THEN certifier.SetMode(ObvCertify.both) ELSE certifier.SetMode(ObvCertify.carcaraOnly) END
			ELSIF checker # "" THEN ObvRun.SetStatus(2); RETURN
			END
		END;
		IF trustRep & (tcvc5 # "") & (certDir # "") & (certifier = NIL) THEN
			trustCert := ObvCertify.New(tcvc5, "", certDir, 10000); trustCert.SetMode(ObvCertify.cpOnly)
		END;
		IF (bitvecWidth > 0) & (safety OR overflow) THEN
			IF safety THEN out.Add("error: --safety models 32-bit INTEGER itself and cannot be combined with --bitvec")
			ELSE out.Add("error: --check-overflow works on mathematical integers; do not combine it with --bitvec")
			END;
			out.Char(0AX); st := 2
		ELSIF ReadText(in, src) & ~internal & safety & (ObvMigrate.SourceError(src, in, ObvO7Parse.cpDialect) # NIL) THEN
			(* (*@ *) в исходнике .obn/.cp — ошибка (TASK.md 17, этап 3); без --safety — ошибка разбора в VerifySource *)
			out.Add(name); out.Char(":"); out.AddStr(ObvMigrate.SourceError(src, in, ObvO7Parse.cpDialect)); out.Char(0AX); st := 2
		ELSIF ReadText(in, src) THEN
			IF internal THEN srcPath := NIL ELSE srcPath := ObvStr.New(in) END;
			ObvSmt.SetBitvec(bitvecWidth); ObvVc.SetBitvec(bitvecWidth > 0);
			IF ~smt & ~wall THEN ObvSmt.rlimitPerMs := rlimitPerMs END;	(* сроки z3 — счётчиком ресурсов (ADR 0012 п. 53) *)
			IF safety THEN
				ObvVc.SetBudget(budget, deadline); ObvVc.gQueryBudget := qbudget; ObvVc.SetModuleQueryBudget(mqbudget);
				ObvVc.SetWorkBudget(wbudget * 1000, mwbudget * 1000);
				q0 := ObvSmt.queries; caps0 := ObvSmt.wallCaps; big0 := ObvSmt.bigQueries; FOR k := 0 TO 2 DO k3[k] := ObvSmt.capKinds[k] END; w0 := ObvStr.work; z0 := ObvSmt.zwork; m0 := ObvMap.ops; l0 := ObvAst.ops; k0 := ObvVc.Work();
				ObvSmt.trackWork := (budget > 0) OR (deadline > 0) OR (qbudget > 0) OR (mqbudget > 0) OR (wbudget > 0) OR (mwbudget > 0);
				(* TASK.md 13.6, этап 4: --safety — сначала одно условие WP на процедуру (ObvVc.SolveWp), кроме бюджетов
					(счёт запросов и мера работы — как без WP), --certify-lin/--trust-report и --no-ivl-wp *)
				IF ~noWp & ~ObvSmt.trackWork & ~certLin & ~trustRep & ~ObvVc.noIvl THEN ObvVc.ivlWp := TRUE END;
				st := SafetySource(src, name, stubs, layers, unroll, confirm, assumeTerm, keepGoing, showProved, out);
				IF ObvSmt.trackWork THEN
					(* ADR 0012 п. 54: число запросов и срабатываний страховок по часам (0 — итог не зависит от загрузки) *)
					out.Add("Budget: "); out.Int(ObvSmt.queries - q0); out.Add(" queries, work ");
					out.Int((ObvStr.work - w0) DIV 1000000); out.Add(" Mchar + "); out.Int((ObvSmt.zwork - z0) DIV 1000000);
					out.Add(" Mrlimit + "); out.Int((ObvMap.ops - m0) DIV 1000000); out.Add(" Mmap + ");
					out.Int((ObvAst.ops - l0) DIV 1000000); out.Add(" Mlist = ");
					out.Int((ObvVc.Work() - k0) DIV 1000); out.Add(" s, "); IF ObvSmt.bigQueries > big0 THEN out.Int(ObvSmt.bigQueries - big0); out.Add(" queries too large, ") END;
					out.Int(ObvSmt.wallCaps - caps0); out.Add(" emergency caps");
					IF ObvSmt.wallCaps > caps0 THEN
						out.Add(" (z3 "); out.Int(ObvSmt.capKinds[ObvSmt.capZ3] - k3[0]); out.Add(", deadline ");
						out.Int(ObvSmt.capKinds[ObvSmt.capDeadline] - k3[1]); out.Add(", houdini ");
						out.Int(ObvSmt.capKinds[ObvSmt.capHoudini] - k3[2]); out.Char(")")
					END;
					out.Char(0AX)
				END;
				ObvVc.SetBudget(0, 0); ObvVc.gQueryBudget := 0; ObvVc.SetModuleQueryBudget(0); ObvVc.SetWorkBudget(0, 0); ObvSmt.trackWork := FALSE
			ELSE st := VerifySource(src, name, overflow, smt, pure, stubs, layers, out)
			END;
			ObvSmt.SetBitvec(0); ObvVc.SetBitvec(FALSE); SetDialect(FALSE); ObvSmt.rlimitPerMs := 0
		ELSE out.Add("error: cannot read file"); out.Char(0AX); st := 2
		END;
		dumpIvl := FALSE; ObvVc.noIvl := FALSE; ObvVc.ivlWp := FALSE; noWp := FALSE; ObvVc.leanWp := FALSE;
		bytes := ObvBuf.New(); out.Encode(bytes);
		IF ~ObvJsonIo.WriteFile(outPath, bytes.data^, bytes.len) THEN st := 2 END;
		ObvRun.SetStatus(st)
	END Verify;

END ObvCli.
