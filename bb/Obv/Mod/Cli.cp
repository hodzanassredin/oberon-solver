MODULE ObvCli;
(** Команды консоли (cli.py; пока только фронтенд, M2).
		ObvCli.Print IN OUT
	разбирает файл IN (UTF-8) и пишет в файл OUT текст ObvPrinter или
	строку ошибки «L:C: error: msg» / «error: msg» (как CLI Python без имени
	файла); статус ObvRun: 0 — напечатано, 1 — ошибка разбора или печати,
	2 — не прочитан файл или неверные параметры. Пути — без пробелов,
	разделитель параметров — пробел; bin/obv print передаёт абсолютные пути. *)

	IMPORT DevCommanders, TextModels, ObvBuf, ObvStr, ObvErrors, ObvAst, ObvJsonIo, ObvO7Parse, ObvPrinter, ObvRun;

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

END ObvCli.
