MODULE ObvCli;
(** Команды консоли (cli.py; фронтенд M2 и семантика M3).
		ObvCli.Print IN OUT
		ObvCli.Check IN OUT [--stubs DIR]... [--annotations PATH]... [--pure]
	разбирает файл IN (UTF-8) и пишет в файл OUT текст ObvPrinter или
	строку ошибки «L:C: error: msg» / «error: msg» (как CLI Python без имени
	файла); статус ObvRun: 0 — напечатано, 1 — ошибка разбора или печати,
	2 — не прочитан файл или неверные параметры. Check пишет в OUT
	каноническую печать ObvSemDump (как oberon_verifier/semdump.py) или
	первую ошибку разбора/семантики; статусы те же. Пути — без пробелов,
	разделитель параметров — пробел; bin/obv print передаёт абсолютные пути. *)

	IMPORT DevCommanders, TextModels, ObvBuf, ObvStr, ObvErrors, ObvAst, ObvJsonIo, ObvO7Parse, ObvPrinter, ObvRun,
		ObvTypes, ObvStubs, ObvSema, ObvSemDump, ObvPure;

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

END ObvCli.
