MODULE ConfFiles;
(** Драйвер подтверждения находки LinFiles (docs/findings/active_bb.md, находка 6) в мире BlackBox (.work/bb):
	Reader.ReadBytes проверяет ASSERT(beg + len <= LEN(x), 23) — сумма переносится, и SYSTEM.MOVE пишет за x.
	Мир .work/bb — тот же LinFiles (BlackBox 2.0, Lin/Mod64/Files.cp); x — поле записи, за ним — сторож. *)

	IMPORT Console, Strings, Files;

	TYPE Rec = RECORD x: ARRAY 16 OF BYTE; guard: ARRAY 64 OF BYTE END;

	PROCEDURE Int (IN label: ARRAY OF CHAR; n: INTEGER);
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		Strings.IntToString(n, s); Console.WriteStr(label); Console.WriteStr(s); Console.WriteLn
	END Int;

	PROCEDURE Reader (): Files.Reader;
		VAR loc: Files.Locator; f: Files.File; w: Files.Writer; i, res: INTEGER;
	BEGIN
		loc := Files.dir.This("Conf");
		f := Files.dir.New(loc, Files.dontAsk); w := f.NewWriter(NIL);
		FOR i := 0 TO 99 DO w.WriteByte(7) END;
		f.Register("ConfFilesTmp", "", Files.dontAsk, res);
		f := Files.dir.Old(loc, "ConfFilesTmp", Files.shared);
		RETURN f.NewReader(NIL)
	END Reader;

	PROCEDURE Guard (IN r: Rec): INTEGER;
		VAR i, n: INTEGER;
	BEGIN
		n := 0; FOR i := 0 TO LEN(r.guard) - 1 DO IF r.guard[i] # 0 THEN INC(n) END END;
		RETURN n
	END Guard;

	(** контроль: beg + len = 17 > LEN(x) — трап 23 *)
	PROCEDURE ReadOk*;
		VAR r: Rec; rd: Files.Reader;
	BEGIN
		rd := Reader(); rd.ReadBytes(r.x, 1, 16); Int("guard bytes overwritten: ", Guard(r))
	END ReadOk;

	(** beg = 1, len = MAX(INTEGER): ASSERT 23 проходит (перенос), MOVE копирует весь буфер файла (100 байт) с x[1] *)
	PROCEDURE ReadWrap*;
		VAR r: Rec; rd: Files.Reader;
	BEGIN
		rd := Reader(); rd.ReadBytes(r.x, 1, MAX(INTEGER)); Int("guard bytes overwritten: ", Guard(r))
	END ReadWrap;

END ConfFiles.
