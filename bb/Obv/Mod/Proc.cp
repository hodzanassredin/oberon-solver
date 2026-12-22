MODULE ObvProc;
(** Дочерний процесс с каналами stdin/stdout (z3 -in, cvc5, агент).
	Сеанс постоянный: Send пишет запрос, ReadUntil читает ответ до строки-
	маркера (например, вывод (echo "@@obv")) с таймаутом на poll(2).
	По таймауту процесс можно убить (Kill) — SIGKILL и waitpid.
	stderr дочернего процесса не перехватывается. Только Linux (ADR 0001). *)

	IMPORT S := SYSTEM, C := ObvLibc, Services, ObvBuf;

	CONST
		ok* = 0; timeout* = 1; eof* = 2; error* = 3;
		maxArgs = 32;
		chunk = 4096;

	TYPE
		Arg = POINTER TO ARRAY OF SHORTCHAR;
		Process* = POINTER TO RECORD
			pid-: INTEGER;
			running-: BOOLEAN;
			exitCode-: INTEGER;	(* код выхода; 128 + n при гибели от сигнала n; -1 неизвестен *)
			toChild, fromChild: INTEGER;
			argv: ARRAY maxArgs OF Arg;
			argc: INTEGER;
			pending: ObvBuf.Buffer;	(* прочитанное после маркера *)
			newSession*: BOOLEAN;	(** setsid в дочернем: Kill убивает всю группу (start_new_session) *)
			stderrPath: Arg	(* # NIL: stderr дочернего — в этот файл *)
		END;

	VAR
		sigpipeIgnored: BOOLEAN;

	PROCEDURE Utf8 (IN s: ARRAY OF CHAR): Arg;
		VAR b: ObvBuf.Buffer; a: Arg;
	BEGIN
		b := ObvBuf.New(); b.AddString(s);
		NEW(a, b.len + 1); S.MOVE(S.ADR(b.data[0]), S.ADR(a[0]), b.len + 1);
		RETURN a
	END Utf8;

	PROCEDURE New* (IN exe: ARRAY OF CHAR): Process;
		VAR p: Process;
	BEGIN
		ASSERT(exe # "", 20);
		NEW(p); p.pid := 0; p.running := FALSE; p.exitCode := -1;
		p.toChild := -1; p.fromChild := -1;
		p.argv[0] := Utf8(exe); p.argc := 1; p.pending := ObvBuf.New();
		p.newSession := FALSE; p.stderrPath := NIL;
		RETURN p
	END New;

	PROCEDURE (p: Process) AddArg* (IN a: ARRAY OF CHAR), NEW;
	BEGIN
		ASSERT(~p.running & (p.pid = 0), 20); ASSERT(p.argc < maxArgs - 1, 21);
		p.argv[p.argc] := Utf8(a); INC(p.argc)
	END AddArg;

	PROCEDURE (p: Process) SetStderrFile* (IN path: ARRAY OF CHAR), NEW;
	(** stderr дочернего процесса — в файл path (усекается) *)
	BEGIN
		ASSERT(~p.running & (p.pid = 0), 20);
		p.stderrPath := Utf8(path)
	END SetStderrFile;

	PROCEDURE (p: Process) Start* (): BOOLEAN, NEW;
	(** fork + execvp. TRUE — процесс создан; если exec не удался, дочерний
		выходит с кодом 127 и первое чтение даёт eof. *)
		VAR inp, out: ARRAY 2 OF INTEGER; av: ARRAY maxArgs OF S.ADDRESS; i, res, pid: INTEGER; old: S.ADDRESS;
	BEGIN
		ASSERT(~p.running & (p.pid = 0), 20);
		IF ~sigpipeIgnored THEN
			(* запись в умерший z3 должна давать ошибку, а не ронять BlackBox *)
			old := C.signal(C.SIGPIPE, C.SIGIGN); sigpipeIgnored := TRUE
		END;
		FOR i := 0 TO p.argc - 1 DO av[i] := S.ADR(p.argv[i][0]) END;
		av[p.argc] := 0;
		IF C.pipe(S.ADR(inp)) # 0 THEN RETURN FALSE END;
		IF C.pipe(S.ADR(out)) # 0 THEN res := C.close(inp[0]); res := C.close(inp[1]); RETURN FALSE END;
		pid := C.fork();
		IF pid = 0 THEN
			IF p.newSession THEN res := C.setsid() END;
			IF p.stderrPath # NIL THEN
				res := C.open(S.ADR(p.stderrPath[0]), C.OWRONLY + C.OCREAT + C.OTRUNC, 384);
				IF res >= 0 THEN res := C.dup2(res, 2) END
			END;
			res := C.dup2(inp[0], 0); res := C.dup2(out[1], 1);
			res := C.close(inp[0]); res := C.close(inp[1]); res := C.close(out[0]); res := C.close(out[1]);
			res := C.execvp(av[0], S.ADR(av)); C._exit(127)
		END;
		res := C.close(inp[0]); res := C.close(out[1]);
		IF pid < 0 THEN res := C.close(inp[1]); res := C.close(out[0]); RETURN FALSE END;
		(* концы родителя не наследуются следующими дочерними процессами *)
		res := C.fcntl(inp[1], C.FSETFD, C.FDCLOEXEC); res := C.fcntl(out[0], C.FSETFD, C.FDCLOEXEC);
		p.pid := pid; p.running := TRUE; p.toChild := inp[1]; p.fromChild := out[0];
		RETURN TRUE
	END Start;

	PROCEDURE (p: Process) SendBytes* (IN s: ARRAY OF SHORTCHAR; n: INTEGER): BOOLEAN, NEW;
		VAR done: INTEGER; w: LONGINT;
	BEGIN
		ASSERT((n >= 0) & (n <= LEN(s)), 20);
		IF p.toChild < 0 THEN RETURN FALSE END;
		done := 0;
		WHILE done < n DO
			w := C.write(p.toChild, S.ADR(s[done]), n - done);
			IF w <= 0 THEN RETURN FALSE END;
			INC(done, SHORT(w))
		END;
		RETURN TRUE
	END SendBytes;

	PROCEDURE (p: Process) Send* (b: ObvBuf.Buffer): BOOLEAN, NEW;
	BEGIN
		RETURN p.SendBytes(b.data^, b.len)
	END Send;

	PROCEDURE (p: Process) SendString* (IN s: ARRAY OF CHAR): BOOLEAN, NEW;
		VAR a: Arg;
	BEGIN
		a := Utf8(s); RETURN p.SendBytes(a^, LEN(a^) - 1)
	END SendString;

	PROCEDURE (p: Process) CloseInput*, NEW;
		VAR res: INTEGER;
	BEGIN
		IF p.toChild >= 0 THEN res := C.close(p.toChild); p.toChild := -1 END
	END CloseInput;

	PROCEDURE (p: Process) ReadUntil* (IN sentinel: ARRAY OF SHORTCHAR; timeoutMs: INTEGER;
			out: ObvBuf.Buffer): INTEGER, NEW;
	(** Дописывает в out вывод процесса до конца маркера включительно.
		ok — маркер найден; timeout — время вышло (процесс жив, можно Kill);
		eof — процесс закрыл вывод раньше маркера; error — сбой poll/read.
		При timeout/eof в out остаётся всё прочитанное. Пустой маркер — до eof. *)
		VAR buf: ARRAY chunk OF SHORTCHAR; pfd: C.PollFd; deadline, now: LONGINT;
			n: LONGINT; r, pos, scan, start, slen: INTEGER;
	BEGIN
		ASSERT(out # NIL, 20); ASSERT(timeoutMs >= 0, 21);
		slen := 0; WHILE (slen < LEN(sentinel)) & (sentinel[slen] # 0X) DO INC(slen) END;
		start := out.len;
		out.AddBuf(p.pending); p.pending.Clear;
		deadline := Services.Ticks() + timeoutMs;
		scan := start;
		LOOP
			IF slen > 0 THEN
				pos := out.Find(sentinel, scan);
				IF pos >= 0 THEN
					(* остаток после маркера — следующему чтению *)
					p.pending.AddBytes(out.data^, pos + slen, out.len - pos - slen);
					out.Truncate(pos + slen);
					RETURN ok
				END;
				scan := MAX(start, out.len - slen + 1)
			END;
			IF p.fromChild < 0 THEN RETURN eof END;
			now := Services.Ticks();
			IF now >= deadline THEN RETURN timeout END;
			pfd.fd := p.fromChild; pfd.events := C.POLLIN; pfd.revents := 0;
			r := C.poll(S.ADR(pfd), 1, SHORT(MIN(deadline - now, 1000)));
			IF r > 0 THEN
				n := C.read(p.fromChild, S.ADR(buf[0]), chunk);
				IF n > 0 THEN out.AddBytes(buf, 0, SHORT(n))
				ELSIF n = 0 THEN r := C.close(p.fromChild); p.fromChild := -1
				ELSE RETURN error
				END
			ELSIF r < 0 THEN
				(* EINTR и подобное: повторяем до срока *)
			END
		END
	END ReadUntil;

	PROCEDURE (p: Process) Reap (st: INTEGER), NEW;
	BEGIN
		p.running := FALSE;
		IF st MOD 128 = 0 THEN p.exitCode := st DIV 256 MOD 256 ELSE p.exitCode := 128 + st MOD 128 END
	END Reap;

	PROCEDURE (p: Process) Wait* (timeoutMs: INTEGER): BOOLEAN, NEW;
	(** Ждёт завершения до timeoutMs мс. TRUE — процесс завершён (exitCode). *)
		VAR st, r: INTEGER; deadline: LONGINT; pfd: C.PollFd;
	BEGIN
		IF ~p.running THEN RETURN TRUE END;
		deadline := Services.Ticks() + timeoutMs;
		LOOP
			st := 0; r := C.waitpid(p.pid, S.ADR(st), C.WNOHANG);
			IF r = p.pid THEN p.Reap(st); RETURN TRUE
			ELSIF r < 0 THEN p.running := FALSE; RETURN TRUE
			END;
			IF Services.Ticks() >= deadline THEN RETURN FALSE END;
			r := C.poll(S.ADR(pfd), 0, 5)
		END
	END Wait;

	PROCEDURE (p: Process) Kill*, NEW;
	(** SIGKILL, waitpid, закрыть каналы. Повторный вызов безвреден. *)
		VAR st, r: INTEGER;
	BEGIN
		p.CloseInput;
		IF p.running THEN
			IF p.newSession THEN r := C.kill(-p.pid, C.SIGKILL) END;
			r := C.kill(p.pid, C.SIGKILL);
			st := 0; r := C.waitpid(p.pid, S.ADR(st), 0);
			IF r = p.pid THEN p.Reap(st) ELSE p.running := FALSE END
		END;
		IF p.fromChild >= 0 THEN r := C.close(p.fromChild); p.fromChild := -1 END
	END Kill;

	PROCEDURE (p: Process) Communicate* (IN input: ARRAY OF SHORTCHAR; n, timeoutMs: INTEGER; out: ObvBuf.Buffer): INTEGER, NEW;
	(** Popen.communicate(input, timeout): записать n байт input и закрыть stdin, читать stdout
		до конца и дождаться выхода. ok — процесс завершён (exitCode); timeout — срок вышел
		(процесс жив, вызывающий делает Kill); error — сбой poll/read. *)
		VAR buf: ARRAY chunk OF SHORTCHAR; pfd: ARRAY 2 OF C.PollFd; deadline, now: LONGINT; w, rd: LONGINT;
			done, r, k, wait: INTEGER;
	BEGIN
		ASSERT(out # NIL, 20); ASSERT((n >= 0) & (n <= LEN(input)), 21);
		deadline := Services.Ticks() + timeoutMs; done := 0;
		IF p.toChild >= 0 THEN r := C.fcntl(p.toChild, C.FSETFL, C.ONONBLOCK) END;
		IF n = 0 THEN p.CloseInput END;
		WHILE (p.toChild >= 0) OR (p.fromChild >= 0) DO
			now := Services.Ticks();
			IF now >= deadline THEN RETURN timeout END;
			k := 0;
			IF p.toChild >= 0 THEN pfd[k].fd := p.toChild; pfd[k].events := C.POLLOUT; pfd[k].revents := 0; INC(k) END;
			IF p.fromChild >= 0 THEN pfd[k].fd := p.fromChild; pfd[k].events := C.POLLIN; pfd[k].revents := 0; INC(k) END;
			r := C.poll(S.ADR(pfd[0]), k, SHORT(MIN(deadline - now, 1000)));
			IF r > 0 THEN
				k := 0;
				IF p.toChild >= 0 THEN
					IF pfd[0].revents # 0 THEN
						w := C.write(p.toChild, S.ADR(input[done]), n - done);
						IF w > 0 THEN INC(done, SHORT(w)) ELSE p.CloseInput END;
						IF done >= n THEN p.CloseInput END
					END;
					k := 1
				END;
				IF (p.fromChild >= 0) & (k < 2) & (pfd[k].revents # 0) THEN
					rd := C.read(p.fromChild, S.ADR(buf[0]), chunk);
					IF rd > 0 THEN out.AddBytes(buf, 0, SHORT(rd))
					ELSIF rd = 0 THEN r := C.close(p.fromChild); p.fromChild := -1
					ELSE RETURN error
					END
				END
			END
		END;
		now := Services.Ticks();
		wait := SHORT(MAX(0, deadline - now));
		IF ~p.Wait(wait) THEN RETURN timeout END;
		RETURN ok
	END Communicate;

	PROCEDURE (p: Process) Close* (timeoutMs: INTEGER), NEW;
	(** Закрыть stdin, дать процессу timeoutMs мс на выход, затем Kill. *)
	BEGIN
		p.CloseInput;
		IF ~p.Wait(timeoutMs) THEN p.Kill END;
		p.Kill
	END Close;

END ObvProc.
