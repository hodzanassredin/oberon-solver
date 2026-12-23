MODULE ConfStreams;
(** Драйвер подтверждения находки 9 (docs/findings/active_bb.md): CryptoAosStreams.Writer.Bytes (active_bb
	Crypto/Mod/AosStreams.cp:158–192) проверяет len >= 0 и место в своём буфере (ASSERT(SELF.tail + n <= LEN(SELF.buf))),
	но не ofs + len <= LEN(x): SYSTEM.MOVE(SYSTEM.ADR(x[ofs]), …, n) читает n байт после x[ofs] — за концом x.
	Индекс проверяется только у x[ofs]. Over: x — 8 байт поля записи, len = 16: Sender получает 8 байт соседнего
	поля secret. Ok: len = 8 — только x. scripts/cp_confirm.sh компилирует CryptoAosStreams и импорты из active_bb. *)

	IMPORT Console, Strings, S := CryptoAosStreams;

	TYPE
		Rec = RECORD x, secret: ARRAY 8 OF SHORTCHAR END;
		Sink = POINTER TO RECORD (S.Sender) got: ARRAY 64 OF SHORTCHAR; n: INTEGER END;

	PROCEDURE (s: Sink) Send (IN buf: ARRAY OF SHORTCHAR; ofs, len: INTEGER; propagate: BOOLEAN; VAR res: INTEGER);
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO len - 1 DO IF s.n < LEN(s.got) THEN s.got[s.n] := buf[ofs + i]; INC(s.n) END END;
		res := S.Ok
	END Send;

	PROCEDURE Run (len: INTEGER);
		VAR r: Rec; w: S.Writer; sink: Sink; i: INTEGER; str: ARRAY 16 OF CHAR;
	BEGIN
		FOR i := 0 TO 7 DO r.x[i] := SHORT(CHR(ORD("a") + i)); r.secret[i] := SHORT(CHR(ORD("S"))) END;
		NEW(sink); sink.n := 0;
		S.OpenWriter(w, sink);
		w.Bytes(r.x, 0, len); w.Update;
		Strings.IntToString(sink.n, str); Console.WriteStr("sent "); Console.WriteStr(str); Console.WriteStr(" bytes: ");
		FOR i := 0 TO sink.n - 1 DO str[0] := sink.got[i]; str[1] := 0X; Console.WriteStr(str) END;
		Console.WriteLn
	END Run;

	(** Контроль: len = LEN(x) = 8 — отправлено «abcdefgh». *)
	PROCEDURE Ok*;
	BEGIN
		Run(8)
	END Ok;

	(** len = 16 > LEN(x): трапа нет, отправлено «abcdefghSSSSSSSS» — 8 байт соседнего поля (чтение за концом x). *)
	PROCEDURE Over*;
	BEGIN
		Run(16)
	END Over;

END ConfStreams.
