MODULE ConfTCP;
(** Драйвер подтверждения находки CommTCP__Lin (docs/findings/active_bb.md, находка 8) в мире BlackBox (.work/bb).
	scripts/cp_confirm.sh компилирует active_bb Comm/Mod/TCP__Lin.cp под именем ConfTCPLin (правка — только имя
	модуля в первой и последней строке). Соединение — 127.0.0.1: слушатель ConfTCPLin.NewListener и поток
	ConfTCPLin.NewStream (оба неблокирующие). Stream.ReadBytes: ASSERT(beg >= 0, 20); ASSERT(len > 0, 21);
	ASSERT(LEN(x) >= beg + len, 22); recv(sock, ADR(x) + beg, len). *)

	IMPORT Console, Strings, CommStreams, T := ConfTCPLin;

	CONST port = "47391"; n = 64;

	TYPE
		Buf = RECORD x: ARRAY 16 OF BYTE; guard: ARRAY 64 OF BYTE END;	(* guard — сразу за x *)

	PROCEDURE Pair (OUT a, b: CommStreams.Stream): BOOLEAN;
		VAR l: CommStreams.Listener; res, i: INTEGER;
	BEGIN
		a := NIL; b := NIL;
		T.NewListener(port, l, res);
		IF l = NIL THEN Console.WriteStr("cannot listen"); Console.WriteLn; RETURN FALSE END;
		T.NewStream("", "127.0.0.1:" + port, a, res);
		IF a = NIL THEN Console.WriteStr("cannot connect"); Console.WriteLn; RETURN FALSE END;
		i := 0; WHILE (b = NIL) & (i < 100000000) DO l.Accept(b); INC(i) END;
		IF b = NIL THEN Console.WriteStr("no accept"); Console.WriteLn END;
		RETURN b # NIL
	END Pair;

	PROCEDURE Send (a: CommStreams.Stream);
	(* n байт 0FFH от a *)
		VAR d: ARRAY n OF BYTE; i, w, k: INTEGER;
	BEGIN
		FOR i := 0 TO n - 1 DO d[i] := -1 END;
		w := 0; k := 0;
		WHILE (w < n) & (k < 100000000) DO a.WriteBytes(d, w, n - w, i); INC(w, i); INC(k) END
	END Send;

	PROCEDURE Show (IN label: ARRAY OF CHAR; read: INTEGER; VAR buf: Buf);
		VAR i, bad: INTEGER; str: ARRAY 16 OF CHAR;
	BEGIN
		bad := 0; FOR i := 0 TO LEN(buf.guard) - 1 DO IF buf.guard[i] # 0 THEN INC(bad) END END;
		Console.WriteStr(label); Console.WriteStr("read = "); Strings.IntToString(read, str); Console.WriteStr(str);
		Console.WriteStr(", guard bytes overwritten = "); Strings.IntToString(bad, str); Console.WriteStr(str); Console.WriteLn
	END Show;

	(** контроль: beg + len > LEN(x) — трап 22, как задумано *)
	PROCEDURE ReadOk*;
		VAR a, b: CommStreams.Stream; buf: Buf; read: INTEGER;
	BEGIN
		IF Pair(a, b) THEN Send(a); b.ReadBytes(buf.x, 1, 16, read); Show("ReadBytes(x, 1, 16): ", read, buf) END
	END ReadOk;

	(** beg = 1, len = MAX(INTEGER): beg + len переносится в MIN(INTEGER), ASSERT(LEN(x) >= beg + len, 22) проходит;
		recv(sock, ADR(x) + 1, MAX(INTEGER)) пишет пришедшие 64 байта с x[1]: 49 из них — за 16-байтовым x, в guard *)
	PROCEDURE ReadWrap*;
		VAR a, b: CommStreams.Stream; buf: Buf; read, k: INTEGER;
	BEGIN
		IF Pair(a, b) THEN
			FOR k := 0 TO LEN(buf.guard) - 1 DO buf.guard[k] := 0 END;	(* локальная запись не обнулена *)
			Send(a); read := 0; k := 0;
			WHILE (read = 0) & (k < 100000000) DO b.ReadBytes(buf.x, 1, MAX(INTEGER), read); INC(k) END;
			Show("ReadBytes(x, 1, MAX(INTEGER)): no trap, ", read, buf)
		END
	END ReadWrap;

END ConfTCP.
