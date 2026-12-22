MODULE ConfV24;
(** Драйвер подтверждения находки CommV24__Lin (docs/findings/active_bb.md, находка 5) в мире BlackBox (.work/bb).
	scripts/cp_confirm.sh компилирует tests/cp_real/CommV24__Lin.cp под именем ConfV24Lin (правка — только имя
	модуля в первой и последней строке): тело ставит свой крючок CommV24.SetHook. Соединение — ведущий псевдотерминал
	/dev/ptmx (termios на нём работает), неблокирующий: write не ждёт читателя. *)

	IMPORT Console, CommV24, ConfV24Lin;

	PROCEDURE Open (OUT c: CommV24.Connection): BOOLEAN;
	BEGIN
		CommV24.Open("/dev/ptmx", 9600, {ConfV24Lin.nonblocking}, c);
		IF c = NIL THEN Console.WriteStr("cannot open /dev/ptmx"); Console.WriteLn END;
		RETURN c # NIL
	END Open;

	PROCEDURE Done (IN label: ARRAY OF CHAR);
	BEGIN
		Console.WriteStr(label);
		IF CommV24.isLastSendDone THEN Console.WriteStr("no trap, isLastSendDone = TRUE")
		ELSE Console.WriteStr("no trap, isLastSendDone = FALSE")
		END;
		Console.WriteLn
	END Done;

	(** контроль: beg + len > LEN(x) — трап 22, как задумано *)
	PROCEDURE SendOk*;
		VAR c: CommV24.Connection; x: ARRAY 16 OF BYTE;
	BEGIN
		IF Open(c) THEN CommV24.SendBytes(c, x, 1, 16); Done("SendBytes(x, 1, 16): ") END
	END SendOk;

	(** beg = 1, len = MAX(INTEGER): beg + len переносится в MIN(INTEGER), ASSERT(LEN(x) >= beg + len, 22) проходит;
		write(fd, ADR(x) + 1, 2^31 - 1) читает кучу за массивом из 16 байт *)
	PROCEDURE SendWrap*;
		VAR c: CommV24.Connection; x: ARRAY 16 OF BYTE;
	BEGIN
		IF Open(c) THEN CommV24.SendBytes(c, x, 1, MAX(INTEGER)); Done("SendBytes(x, 1, MAX(INTEGER)): ") END
	END SendWrap;

	(** beg = -16: проверки beg >= 0 нет; write отправляет 16 байт перед массивом x *)
	PROCEDURE SendNeg*;
		VAR c: CommV24.Connection; x: ARRAY 16 OF BYTE;
	BEGIN
		IF Open(c) THEN CommV24.SendBytes(c, x, -16, 16); Done("SendBytes(x, -16, 16): ") END
	END SendNeg;

END ConfV24.
