MODULE ObvCli;
(** Команды консоли (cli.py; фронтенд M2 и семантика M3).
		ObvCli.Print IN OUT
		ObvCli.Check IN OUT [--stubs DIR]... [--annotations PATH]... [--pure]
		ObvCli.Verify IN OUT NAME [--check-overflow] [--smt]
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
	запросов SMT-LIB (scripts/golden.py --smt) без решателя. Вне подмножества
	M4 — статус 3 и строка «unsupported: причина». *)

	IMPORT DevCommanders, TextModels, ObvBuf, ObvStr, ObvErrors, ObvAst, ObvJsonIo, ObvO7Parse, ObvPrinter, ObvRun,
		ObvTypes, ObvStubs, ObvSema, ObvSemDump, ObvPure, ObvSmt, ObvVc;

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

	PROCEDURE Print*;
		VAR par: ARRAY 4096 OF CHAR; in, outPath: ARRAY 2048 OF CHAR; i, st: INTEGER;
			out: ObvStr.Builder; bytes: ObvBuf.Buffer;
	BEGIN
		GetPar(par); i := 0; Token(par, i, in); Token(par, i, outPath);
		IF (in = "") OR (outPath = "") THEN ObvRun.SetStatus(2); RETURN END;
		out := ObvStr.NewBuilder();
		st := PrintFile(in, out);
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
		VAR text: ObvStr.Str; b: ObvStr.Builder; p: ObvStr.Str; blocks: ObvAst.List;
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
		IF err = NIL THEN m.annotations.AddAll(blocks) END
	END LoadLayer;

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

	PROCEDURE Check*;
		VAR par: ARRAY 8192 OF CHAR; in, outPath, tok: ARRAY 2048 OF CHAR; i, st: INTEGER; pure: BOOLEAN;
			out: ObvStr.Builder; bytes: ObvBuf.Buffer; stubs, layers: ObvAst.Names; src: ObvStr.Str;
	BEGIN
		GetPar(par); i := 0; Token(par, i, in); Token(par, i, outPath);
		IF (in = "") OR (outPath = "") THEN ObvRun.SetStatus(2); RETURN END;
		stubs := ObvAst.NewNames(); layers := ObvAst.NewNames(); pure := FALSE;
		Token(par, i, tok);
		WHILE tok # "" DO
			IF tok = "--pure" THEN pure := TRUE
			ELSIF tok = "--stubs" THEN Token(par, i, tok); stubs.Add(ObvStr.New(tok))
			ELSIF tok = "--annotations" THEN Token(par, i, tok); layers.Add(ObvStr.New(tok))
			ELSE ObvRun.SetStatus(2); RETURN
			END;
			Token(par, i, tok)
		END;
		out := ObvStr.NewBuilder();
		IF ReadText(in, src) THEN st := CheckSource(src, stubs, layers, pure, out)
		ELSE out.Add("error: cannot read file"); out.Char(0AX); st := 2
		END;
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

	PROCEDURE VerifySource* (src: ObvStr.Str; IN name: ARRAY OF CHAR; overflow, smt: BOOLEAN; out: ObvStr.Builder): INTEGER;
	(** verify в JSON (или печать запросов при smt); результат — код выхода, 3 — вне M4. *)
		VAR m: ObvAst.Module; err: ObvErrors.Error; info: ObvSema.ModuleInfo; res: ObvVc.Result; i, j, st, exit, n: INTEGER;
			rep: ObvVc.Report; o: ObvVc.Obligation; solver: ObvSmt.Solver; z3: ARRAY 1024 OF CHAR; status: ObvSmt.Str;
	BEGIN
		ObvTypes.Reset(); info := NIL; res := NIL;
		ObvO7Parse.ParseModule(src, m, err);
		IF err = NIL THEN
			ObvSema.Analyze(m, ObvStr.New("<input>"), ObvStubs.NewLoader(ObvAst.NewNames()), info);
			err := ObvTypes.err
		END;
		IF err = NIL THEN res := ObvVc.VerifyModule(info, overflow); err := res.err END;
		IF (err = NIL) & (res.unsupported # NIL) THEN
			out.Add("unsupported: "); out.AddStr(res.unsupported); out.Char(0AX); RETURN 3
		END;
		IF smt & (err = NIL) THEN
			FOR i := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(i)(ObvVc.Report);
				FOR j := 0 TO rep.obligations.len - 1 DO
					o := rep.obligations.Get(j)(ObvVc.Obligation);
					out.Add(";; "); out.AddStr(o.proc); out.Char(" "); out.Int(o.line); out.Char(":"); out.Int(o.col);
					out.Char(" "); out.AddStr(o.label); out.Char(0AX);
					out.AddStr(rep.builder.Query(o.asm, o.goal, 0))
				END
			END;
			RETURN 0
		END;
		out.Add("{"); out.Char(0AX); out.Add(' "file": '); JsonStr(out, ObvStr.New(name)); out.Char(","); out.Char(0AX);
		IF overflow THEN out.Add(' "flags": ['); out.Char(0AX); out.Add('  "--check-overflow"'); out.Char(0AX); out.Add(" ],")
		ELSE out.Add(' "flags": [],')
		END;
		out.Char(0AX);
		exit := 0; n := 0;
		IF err # NIL THEN exit := 2 END;
		solver := NIL;
		IF err = NIL THEN ObvRun.Z3Path(z3); solver := ObvSmt.NewSolver(z3, 10000) END;
		out.Add(' "exit": ');
		(* вердикты считаются до печати exit *)
		IF err = NIL THEN
			FOR i := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(i)(ObvVc.Report);
				FOR j := 0 TO rep.obligations.len - 1 DO
					o := rep.obligations.Get(j)(ObvVc.Obligation);
					(* check_obligation: OBJINV_TIMEOUT_MS для «object invariant ...» *)
					IF (ObvStr.Len(o.label^) >= 16) & ObvStr.Eq(ObvStr.Sub(o.label^, 0, 16), "object invariant") THEN solver.timeoutMs := 4000 ELSE solver.timeoutMs := 10000 END;
					st := solver.Check(rep.builder, o.asm, o.goal);
					o.SetStatus(st);
					INC(n)
				END
			END;
			solver.Close;
			ObvVc.ApplyHelperDependencies(info, res);
			FOR i := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(i)(ObvVc.Report);
				FOR j := 0 TO rep.obligations.len - 1 DO
					IF rep.obligations.Get(j)(ObvVc.Obligation).status # ObvSmt.proved THEN exit := 1 END
				END
			END
		END;
		out.Int(exit); out.Char(","); out.Char(0AX);
		IF n = 0 THEN out.Add(' "obligations": [],')
		ELSE
			out.Add(' "obligations": ['); out.Char(0AX);
			FOR i := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(i)(ObvVc.Report);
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
					out.Add('   "label": '); JsonStr(out, o.label); out.Char(0AX);
					out.Add("  }"); DEC(n); IF n > 0 THEN out.Char(",") END; out.Char(0AX)
				END
			END;
			out.Add(" ],")
		END;
		out.Char(0AX);
		IF (err # NIL) & (err.line > 0) THEN
			out.Add(' "errors": ['); out.Char(0AX); out.Add("  {"); out.Char(0AX);
			out.Add('   "line": '); out.Int(err.line); out.Char(","); out.Char(0AX);
			out.Add('   "col": '); out.Int(err.col); out.Char(0AX); out.Add("  }"); out.Char(0AX); out.Add(" ]")
		ELSE out.Add(' "errors": []')
		END;
		out.Char(0AX); out.Add("}"); out.Char(0AX);
		RETURN exit
	END VerifySource;

	PROCEDURE Verify*;
		VAR par: ARRAY 8192 OF CHAR; in, outPath, name, tok: ARRAY 2048 OF CHAR; i, st: INTEGER; overflow, smt: BOOLEAN;
			out: ObvStr.Builder; bytes: ObvBuf.Buffer; src: ObvStr.Str;
	BEGIN
		GetPar(par); i := 0; Token(par, i, in); Token(par, i, outPath); Token(par, i, name);
		IF (in = "") OR (outPath = "") OR (name = "") THEN ObvRun.SetStatus(2); RETURN END;
		overflow := FALSE; smt := FALSE;
		Token(par, i, tok);
		WHILE tok # "" DO
			IF tok = "--check-overflow" THEN overflow := TRUE
			ELSIF tok = "--smt" THEN smt := TRUE
			ELSE ObvRun.SetStatus(2); RETURN
			END;
			Token(par, i, tok)
		END;
		out := ObvStr.NewBuilder();
		IF ReadText(in, src) THEN st := VerifySource(src, name, overflow, smt, out)
		ELSE out.Add("error: cannot read file"); out.Char(0AX); st := 2
		END;
		bytes := ObvBuf.New(); out.Encode(bytes);
		IF ~ObvJsonIo.WriteFile(outPath, bytes.data^, bytes.len) THEN st := 2 END;
		ObvRun.SetStatus(st)
	END Verify;

END ObvCli.
