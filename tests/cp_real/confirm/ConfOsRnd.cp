MODULE ConfOsRnd;
(** Драйвер подтверждения: CryptoOsRandom.Fill (active_bb Crypto/Mod/OsRandom.cp:32) отсекает неверные
	аргументы проверкой (ofs < 0) OR (len < 0) OR (ofs + len > LEN(buf)). При ofs = 4, len = MAX(INTEGER)
	сумма ofs + len переполняет INTEGER (отрицательна), проверка проходит, и делегат (CryptoOsRandom__Lin)
	вызывает read(fd, ADR(buf[4]), MAX(INTEGER)) — запись из /dev/urandom далеко за 8-байтовый буфер.
	Ok: len = 4 — TRUE, соседнее поле цело. Hook: шпион-делегат показывает, что до делегата дошёл len = MAX(INTEGER)
	при LEN(buf) = 8. Wrap: настоящий делегат Linux — порча памяти (трап по доступу к памяти/падение). *)

	IMPORT Console, Strings, R := CryptoOsRandom, CryptoOsRandom__Lin;

	TYPE
		Rec = RECORD x, guard: ARRAY 8 OF SHORTCHAR END;
		Spy = POINTER TO RECORD (R.Hook) ofs, len: INTEGER END;

	VAR rec: POINTER TO Rec;

	PROCEDURE (s: Spy) Fill (VAR buf: ARRAY OF SHORTCHAR; ofs, len: INTEGER): BOOLEAN;
	BEGIN
		s.ofs := ofs; s.len := len; RETURN FALSE
	END Fill;

	PROCEDURE Int (s: ARRAY OF CHAR; x: INTEGER);
		VAR str: ARRAY 24 OF CHAR;
	BEGIN
		Strings.IntToString(x, str); Console.WriteStr(s); Console.WriteStr(str)
	END Int;

	PROCEDURE Run (len: INTEGER);
		VAR i, bad: INTEGER; ok: BOOLEAN;
	BEGIN
		NEW(rec); FOR i := 0 TO 7 DO rec.guard[i] := "G" END;
		ok := R.Fill(rec.x, 4, len);
		bad := 0; FOR i := 0 TO 7 DO IF rec.guard[i] # "G" THEN INC(bad) END END;
		IF ok THEN Console.WriteStr("Fill TRUE") ELSE Console.WriteStr("Fill FALSE") END;
		Int(", guard bytes changed: ", bad); Console.WriteLn
	END Run;

	PROCEDURE Ok*;
	BEGIN
		Run(4)
	END Ok;

	PROCEDURE Hook*;
		VAR s: Spy; ok: BOOLEAN; b: ARRAY 8 OF SHORTCHAR;
	BEGIN
		NEW(s); s.len := -1; R.Set(s);
		ok := R.Fill(b, 4, MAX(INTEGER));
		Int("hook reached: ofs=", s.ofs); Int(" len=", s.len); Int(" LEN(buf)=", LEN(b)); Console.WriteLn
	END Hook;

	PROCEDURE Wrap*;
	BEGIN
		Run(MAX(INTEGER))
	END Wrap;

END ConfOsRnd.
