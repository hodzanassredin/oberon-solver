MODULE ConfTLSPush;
(** Драйвер подтверждения находки 10 (docs/findings/active_bb.md): CryptoTLSPush.Session.Output (active_bb
	Crypto/Mod/TLSPush.cp:245) копирует n := MIN(Pending(), max) байт SYSTEM.MOVE в b[beg…] без проверки
	beg + n <= LEN(b) — индекс проверяется только у b[beg]. Так же ReadPlain (186, запись), Feed (151), Write (212),
	Plain (57) — чтение. Over: клиентская сессия (ClientHello уже в очереди вывода, сотни байтов), b — 16 байт поля
	записи, max = 64: трапа нет, n = 64, соседнее поле guard (заполненное 0FFX) перезаписано. Ok: max = LEN(b).
	scripts/cp_confirm.sh компилирует CryptoTLSPush и его 53 импорта Crypto из active_bb (в копии CryptoAosTCP
	ListenerHandle без CommStreams.Listener.Handle: мир BlackBox старее). *)

	IMPORT Console, Strings, TLS := CryptoTLS, P := CryptoTLSPush;

	TYPE Rec = RECORD b, guard: ARRAY 16 OF BYTE END;

	PROCEDURE Run (max: INTEGER);
		VAR s: P.Session; r: Rec; n, i, hit: INTEGER; str: ARRAY 16 OF CHAR;
	BEGIN
		s := P.NewClient(TLS.NewContext(), "example.org");
		FOR i := 0 TO 15 DO r.b[i] := 0; r.guard[i] := -1 END;
		Console.WriteStr("pending "); Strings.IntToString(s.Pending(), str); Console.WriteStr(str);
		s.Output(r.b, 0, max, n);
		hit := 0; FOR i := 0 TO 15 DO IF r.guard[i] # -1 THEN INC(hit) END END;
		Console.WriteStr(", n = "); Strings.IntToString(n, str); Console.WriteStr(str);
		Console.WriteStr(", guard bytes overwritten = "); Strings.IntToString(hit, str); Console.WriteStr(str); Console.WriteLn
	END Run;

	PROCEDURE Ok*;
	BEGIN
		Run(16)
	END Ok;

	PROCEDURE Over*;
	BEGIN
		Run(64)
	END Over;

END ConfTLSPush.
