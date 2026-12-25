MODULE TsH2Session;
(* TsH2Streams с полями сессии в записи Session в куче, как в WebH2 (рамки кучи по полям, TASK.md 16.6): те же находки.
	Typestate потока HTTP/2 (RFC 9113, 5.1) на ядре WebH2 (TASK.md 20, ступень 1; docs/discussion/typestate.md).

	Ядро состояний потока, извлечённое из active_bb Web/ModActive/H2.cp (сервер; копия, active_bb не меняется).
	Сохранены дословно поля и ветви, от которых зависит состояние потока: Pipe.state (stOpen/stRemoteClosed),
	Pipe.dead, Pipe.ended, Pipe.phase, Pipe.cut/tunnel/stream; кольцо сброшенных потоков rs/rsNext; ветви
	SendRst, WasReset, Release, Drop, StreamError, Finish, EndOutput, Complete, Open, Trailers, BlockDone, OnData,
	шаг Write. Отброшено (не влияет на состояние): байты кадров и HPACK (Send пишет «кадр» без нагрузки),
	окна потока и соединения, приоритеты, буферы тела, виртуальное соединение (Run/Feed/Pump), список
	streams с Find/Unlist (вместо Find — параметр p обработчика с предусловием «NIL или живой поток с этим
	номером»: это инвариант WebH2 «в списке только живые», Release ставит dead и вынимает из списка вместе).
	Сессия одна, и её поля (lastId, nstreams, rs, rsNext, gone, dying) — переменные модуля: рамка кучи в
	верификаторе не делится по полям, и запись s.rs в SendRst стёрла бы знание о p.dead/p.state (typestate.md, 4).

	Состояние RFC — функция абстракции Rfc над настоящими полями (призрачных полей в Formal нет, и они не нужны):
		dead                                   -> closed
		state = stOpen,         конец ответа не послан -> open
		state = stOpen,         конец ответа послан    -> half-closed (local)
		state = stRemoteClosed, конец ответа не послан -> half-closed (remote)
		state = stRemoteClosed, конец ответа послан    -> closed
	«конец ответа послан» = ended (EndOutput) OR phase = pDone (последний DATA в Write).
	Состояние idle — потока ещё нет (номер больше lastId). *)

	IMPORT F := Formal;

	CONST
		tData = 0; tHeaders = 1; tRst = 3; tGoaway = 7;
		flEnd = 1; flEndHdr = 4;
		eNone* = 0; eProto* = 1; eInternal* = 2; eStreamClosed* = 5; eRefused* = 7;
		maxReset = 16; maxStreams = 100;
		stOpen = 0; stRemoteClosed = 1;
		pHead = 0; pLen = 1; pChunk = 2; pClose = 3; pDone = 4;
		(* состояния RFC 9113, 5.1 (сервер не шлёт PUSH_PROMISE: reserved не бывает) *)
		idle* = 0; open* = 1; hcLocal* = 2; hcRemote* = 3; closed* = 4;

	TYPE
		Pipe* = POINTER TO RECORD
			id: INTEGER;
			state: INTEGER;
			dead: BOOLEAN;
			ended: BOOLEAN;
			cut: BOOLEAN;
			tunnel, plain, stream: BOOLEAN;
			phase: INTEGER;
			left: INTEGER
		END;

		Session = POINTER TO RECORD	(* поля Session, как в WebH2 (рамки кучи по полям, TASK.md 16.6) *)
			lastId: INTEGER;
			nstreams: INTEGER;
			rs: ARRAY maxReset OF INTEGER;
			rsNext: INTEGER;
			gone, dying: BOOLEAN
		END;

	VAR ses: Session;	(* сессия одна; инвариант модуля ses # NIL *)

	(* --- спецификация: функция абстракции и переходы RFC ------------------------------------------- *)

	PROCEDURE Rfc* (dead: BOOLEAN; state: INTEGER; ended: BOOLEAN; phase: INTEGER): INTEGER;
	BEGIN
		IF F.check THEN F.Pure END;
		IF dead THEN RETURN closed
		ELSIF (state = stOpen) & ~ended & (phase # pDone) THEN RETURN open
		ELSIF state = stOpen THEN RETURN hcLocal
		ELSIF ~ended & (phase # pDone) THEN RETURN hcRemote
		ELSE RETURN closed
		END
	END Rfc;

	PROCEDURE Edge* (a, b: INTEGER): BOOLEAN;
		(* ребро диаграммы RFC 9113, 5.1 (или стоим на месте) *)
	BEGIN
		IF F.check THEN F.Pure END;
		IF a = b THEN RETURN TRUE
		ELSIF a = idle THEN RETURN (b = open) OR (b = hcRemote) OR (b = closed)
		ELSIF a = open THEN RETURN (b = hcLocal) OR (b = hcRemote) OR (b = closed)
		ELSIF (a = hcLocal) OR (a = hcRemote) THEN RETURN b = closed
		ELSE RETURN FALSE
		END
	END Edge;

	PROCEDURE CanSend* (r: INTEGER): BOOLEAN;
		(* HEADERS/DATA от нас: open, half-closed (remote) *)
	BEGIN
		IF F.check THEN F.Pure END;
		RETURN (r = open) OR (r = hcRemote)
	END CanSend;

	PROCEDURE CanRecv* (r: INTEGER): BOOLEAN;
		(* HEADERS/DATA от клиента: open, half-closed (local) *)
	BEGIN
		IF F.check THEN F.Pure END;
		RETURN (r = open) OR (r = hcLocal)
	END CanRecv;

	PROCEDURE InRs* (IN rs: ARRAY OF INTEGER; sid, i: INTEGER): BOOLEAN;
		(* sid есть в rs[i..] — поток недавно сброшен нами *)
	BEGIN
		IF F.check THEN F.Pure; F.Decreases(LEN(rs) - i) END;
		IF (i < 0) OR (i >= LEN(rs)) THEN RETURN FALSE
		ELSIF rs[i] = sid THEN RETURN TRUE
		ELSE RETURN InRs(rs, sid, i + 1)
		END
	END InRs;

	PROCEDURE WfP* (stream, tunnel: BOOLEAN; state: INTEGER; ended: BOOLEAN; phase: INTEGER): BOOLEAN;
		(* инвариант потока WebH2: конец ответа (EndOutput) — только после заголовков; у обычного запроса (не поток, не
		   туннель) ответ начинается только после END_STREAM запроса (Complete -> Run) *)
	BEGIN
		IF F.check THEN F.Pure END;
		RETURN (~ended OR (phase # pHead)) & (stream OR tunnel OR (state # stOpen) OR (phase = pHead))
	END WfP;

	PROCEDURE Wf* (rsNext: INTEGER): BOOLEAN;
	BEGIN
		IF F.check THEN F.Pure END;
		RETURN (0 <= rsNext) & (rsNext < maxReset)
	END Wf;

	(* --- вывод кадров -------------------------------------------------------------------------- *)

	PROCEDURE Send (typ, flags, sid: INTEGER);
		(* кадр в сокет (s.conn.PutRaw); байты отброшены *)
	BEGIN
	END Send;

	PROCEDURE SendHeaders (p: Pipe; endStream: BOOLEAN);
		(* HEADERS ответа (EmitHead1, QuickReply, SendBlock): только open / half-closed (remote) *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL));
			F.Requires(CanSend(Rfc(p.dead, p.state, p.ended, p.phase)))
		END;
		IF endStream THEN Send(tHeaders, flEndHdr + flEnd, p.id) ELSE Send(tHeaders, flEndHdr, p.id) END
	END SendHeaders;

	PROCEDURE SendData (p: Pipe; last: BOOLEAN);
		(* Pipe.SendData, а также пустой DATA с END_STREAM в EndOutput и Finish *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL));
			F.Requires(CanSend(Rfc(p.dead, p.state, p.ended, p.phase)))
		END;
		IF last THEN Send(tData, flEnd, p.id) ELSE Send(tData, 0, p.id) END
	END SendData;

	PROCEDURE SendRst (sid, code: INTEGER);
		(* RST_STREAM: на любом потоке, кроме idle (номер уже встречался) *)
	BEGIN
		IF F.check THEN
						F.Requires(Wf(ses.rsNext));
			F.Requires((0 < sid) & (sid <= ses.lastId));
			F.Ensures(Wf(ses.rsNext))
		END;
		Send(tRst, 0, sid);
		ses.rs[ses.rsNext] := sid; ses.rsNext := (ses.rsNext + 1) MOD maxReset
	END SendRst;

	PROCEDURE WasReset (sid: INTEGER): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF F.check THEN
						F.Ensures(F.ResultBool() = InRs(ses.rs, sid, 0))
		END;
		i := 0;
		WHILE (i < maxReset) & (ses.rs[i] # sid) DO	(* в оригинале FOR i := 0 TO maxReset - 1 с RETURN TRUE на совпадении *)
			IF F.check THEN
				F.Invariant((0 <= i) & (i <= maxReset) & (InRs(ses.rs, sid, 0) = InRs(ses.rs, sid, i)));
				F.Decreases(maxReset - i)
			END;
			INC(i)
		END;
		RETURN i < maxReset
	END WasReset;

	PROCEDURE ConnError (code: INTEGER);
		(* GOAWAY; потоки сбрасываются (Drop всех) — в ядре: соединение умирает *)
	BEGIN
				IF ses.dying THEN RETURN END;
		Send(tGoaway, 0, 0);
		ses.dying := TRUE
	END ConnError;

	PROCEDURE ClosedStreamError (sid: INTEGER);
		(* кадр клиента на закрытом потоке — ошибка STREAM_CLOSED (RFC 9113, 5.1 closed). Но если поток закрыт нашим
		   RST_STREAM, кадры, посланные клиентом до того, как он увидел сброс, нужно молча отбросить: «An endpoint MUST
		   ignore frames that it receives on closed streams after it has sent a RST_STREAM frame». *)
	BEGIN
		IF F.check THEN
						F.Requires(~InRs(ses.rs, sid, 0))
		END;
		ConnError(eStreamClosed)
	END ClosedStreamError;

	(* --- закрытие потока ------------------------------------------------------------------------ *)

	PROCEDURE Release (p: Pipe);
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL) & Wf(ses.rsNext));
			F.Requires((0 < p.id) & (p.id <= ses.lastId));
			F.Ensures(Wf(ses.rsNext));
			F.Ensures((p.id = F.OldInt(p.id)) & p.dead);
			F.Ensures(Rfc(p.dead, p.state, p.ended, p.phase) = closed)
		END;
		IF p.dead THEN RETURN END;
		p.dead := TRUE;
		IF (p.tunnel OR p.stream) & (p.state = stOpen) & ~p.cut & ~ses.dying THEN
			SendRst(p.id, eNone)
		END;
		DEC(ses.nstreams)
	END Release;

	PROCEDURE Drop (p: Pipe);
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL) & Wf(ses.rsNext));
			F.Requires((0 < p.id) & (p.id <= ses.lastId));
			F.Ensures(Wf(ses.rsNext));
			F.Ensures((p.id = F.OldInt(p.id)) & p.dead);
			F.Ensures(Rfc(p.dead, p.state, p.ended, p.phase) = closed)
		END;
		p.cut := TRUE;
		Release(p)
	END Drop;

	PROCEDURE StreamError (p: Pipe; sid, code: INTEGER);
		(* p — s.Find(sid) *)
	BEGIN
		IF F.check THEN
			F.Requires(Wf(ses.rsNext) & (0 < sid) & (sid <= ses.lastId));
			F.Requires(F.Implies(p # NIL, p.id = sid));
			F.Ensures(Wf(ses.rsNext));
			F.Ensures(F.Implies(p # NIL, Rfc(p.dead, p.state, p.ended, p.phase) = closed))
		END;
		SendRst(sid, code);
		IF p # NIL THEN Drop(p) END
	END StreamError;

	PROCEDURE Finish* (p: Pipe; code: INTEGER);
		(* виртуальное соединение закрылось: дослать конец потока или сбросить поток *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL) & Wf(ses.rsNext));
			F.Requires((0 < p.id) & (p.id <= ses.lastId));
			F.Ensures(Wf(ses.rsNext));
			F.Ensures((p.id = F.OldInt(p.id)) & p.dead);
			F.Ensures(Rfc(p.dead, p.state, p.ended, p.phase) = closed)
		END;
		IF p.dead THEN RETURN END;
		IF ~ses.dying THEN
			IF p.phase = pClose THEN IF ~p.ended THEN SendData(p, TRUE) END
			ELSIF p.phase # pDone THEN SendRst(p.id, code) END
		END;
		Release(p)
	END Finish;

	PROCEDURE EndOutput* (p: Pipe);
		(* туннель обычного CONNECT: своя сторона кончилась *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL));
			F.Ensures(Edge(F.OldInt(Rfc(p.dead, p.state, p.ended, p.phase)), Rfc(p.dead, p.state, p.ended, p.phase)))
		END;
		IF p.dead OR p.ended OR (p.phase # pClose) THEN RETURN END;
		SendData(p, TRUE);
		p.ended := TRUE
	END EndOutput;

	(* --- ответ: шаг Write ----------------------------------------------------------------------- *)

	PROCEDURE Write* (p: Pipe; len, k: INTEGER; headOk: BOOLEAN; next: INTEGER);
		(* Pipe.Write: len байт ответа; k — сколько пропустило окно (Allow); headOk — EmitHead разобрал заголовок; next —
		   фаза тела после заголовка (pLen/pChunk/pClose по Content-Length/chunked/без длины). Кусочный разбор
		   заголовка и chunked свёрнуты в один шаг. *)
		VAR written, n: INTEGER;
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL) & Wf(ses.rsNext));
			F.Requires((0 < p.id) & (p.id <= ses.lastId));
			F.Requires((0 <= k) & (k <= len));
			F.Requires((next = pLen) OR (next = pChunk) OR (next = pClose));
			F.Requires(F.Implies(~p.dead & ~p.ended, p.phase # pDone));
			F.Ensures(Wf(ses.rsNext))
		END;
		written := 0;
		IF p.dead OR p.ended THEN RETURN END;
		WHILE (written < len) & ~p.dead DO
			IF F.check THEN
				F.Invariant(Wf(ses.rsNext) & (0 <= written) & (written <= len));
				F.Invariant(F.Implies(~p.dead, ~p.ended & (p.phase # pDone)));
				F.Invariant((0 < p.id) & (p.id <= ses.lastId));
				F.Decreases(len - written)
			END;
			n := len - written; IF k < n THEN n := k END;	(* Allow: не больше окна и остатка *)
			CASE p.phase OF	(* RETURN из цикла заменён выходом written := len: см. typestate.md, 4 *)
				pHead:
					IF ~headOk THEN Finish(p, eInternal); written := len
					ELSE SendHeaders(p, FALSE); p.phase := next; INC(written)
					END
			| pLen, pClose:
					IF n = 0 THEN written := len
					ELSE
						IF p.phase = pLen THEN
							DEC(p.left, n);
							SendData(p, p.left = 0);
							IF p.left = 0 THEN p.phase := pDone; Release(p) END
						ELSE
							SendData(p, FALSE)
						END;
						INC(written, n)
					END
			| pChunk:
					IF n = 0 THEN written := len
					ELSE
						SendData(p, FALSE);	(* Chunked: кусок; нулевой кусок -> последний DATA и pDone *)
						IF n = len - written THEN SendData(p, TRUE); p.phase := pDone; Release(p) END;
						INC(written, n)
					END
			ELSE
				written := len
			END
		END
	END Write;

	(* --- запрос: блок заголовков и DATA клиента ---------------------------------------------------- *)

	PROCEDURE Complete (p: Pipe; bodyOk: BOOLEAN);
		(* получен END_STREAM запроса; bodyOk — длина тела сошлась с Content-Length *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL) & Wf(ses.rsNext));
			F.Requires((0 < p.id) & (p.id <= ses.lastId));
			F.Requires(CanRecv(Rfc(p.dead, p.state, p.ended, p.phase)));
			F.Ensures(Wf(ses.rsNext));
			F.Ensures(Edge(F.OldInt(Rfc(p.dead, p.state, p.ended, p.phase)), Rfc(p.dead, p.state, p.ended, p.phase)));
			F.Ensures(~CanRecv(Rfc(p.dead, p.state, p.ended, p.phase)))
		END;
		p.state := stRemoteClosed;
		IF ~bodyOk THEN StreamError(p, p.id, eProto); RETURN END
		(* s.Run(p): виртуальное соединение; ответ — через Write *)
	END Complete;

	PROCEDURE Accept (p: Pipe);
		(* DATA клиента принимается в поток (тело, туннель, потоковый запрос): только open / half-closed (local) *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL));
			F.Requires(CanRecv(Rfc(p.dead, p.state, p.ended, p.phase)))
		END
	END Accept;

	PROCEDURE QuickReply (p: Pipe; status: INTEGER);
		(* ответ без тела одним HEADERS с END_STREAM: 413, 431, 501. Это и есть ответ (RFC 9113, 8.1): заголовки
		   ответа ещё не уходили — phase = pHead *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL));
			F.Requires(~p.dead & (p.phase = pHead) & F.Implies(p.ended, p.phase # pHead))
		END;
		SendHeaders(p, TRUE)
	END QuickReply;

	PROCEDURE Open* (sid: INTEGER; endStream, synthOk, tunnel: BOOLEAN; status: INTEGER);
		(* новый поток по заголовкам; synthOk — Synth принял запрос, иначе status (0 — PROTOCOL_ERROR) *)
		VAR p: Pipe;
	BEGIN
		IF F.check THEN
			F.Requires(Wf(ses.rsNext) & (sid > ses.lastId) & (sid > 0));
			F.Ensures(Wf(ses.rsNext))
		END;
		ses.lastId := sid;
		IF ses.gone OR (ses.nstreams >= maxStreams) THEN SendRst(sid, eRefused); RETURN END;
		NEW(p); p.dead := FALSE; p.ended := FALSE; p.cut := FALSE; p.stream := FALSE;	(* NEW в BlackBox обнуляет запись *)
		p.id := sid; p.state := stOpen; p.phase := pHead; p.tunnel := tunnel;
		IF ~synthOk THEN
			IF status # 0 THEN QuickReply(p, status); SendRst(sid, eNone) ELSE SendRst(sid, eProto) END;
			RETURN
		END;
		IF p.tunnel & endStream THEN SendRst(sid, eProto); RETURN END;
		INC(ses.nstreams);
		IF endStream & ~p.tunnel THEN Complete(p, TRUE) END
	END Open;

	PROCEDURE Trailers (p: Pipe; fieldsOk, tooBig: BOOLEAN);
		(* заключительные поля запроса: fieldsOk — все допустимы (TrailerOk), tooBig — больше hdrList *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL) & Wf(ses.rsNext));
			F.Requires(F.Implies(p # NIL, WfP(p.stream, p.tunnel, p.state, p.ended, p.phase)));
			F.Requires((0 < p.id) & (p.id <= ses.lastId));
			F.Requires(CanRecv(Rfc(p.dead, p.state, p.ended, p.phase)));
			F.Ensures(Wf(ses.rsNext))
		END;
		IF ~fieldsOk THEN StreamError(p, p.id, eProto); RETURN END;
		IF tooBig THEN QuickReply(p, 431); SendRst(p.id, eNone); Drop(p); RETURN END;
		Complete(p, TRUE)
	END Trailers;

	PROCEDURE BlockDone* (p: Pipe; sid: INTEGER; endStream, decodeOk, fieldsOk, tooBig: BOOLEAN);
		(* блок заголовков собран; p — s.Find(sid) *)
	BEGIN
		IF F.check THEN
			F.Requires(Wf(ses.rsNext) & (sid > 0));
			F.Requires(F.Implies(p # NIL, WfP(p.stream, p.tunnel, p.state, p.ended, p.phase)));
			F.Requires(F.Implies(p # NIL, (p.id = sid) & ~p.dead & (sid <= ses.lastId)))
		END;
		IF ~decodeOk THEN ConnError(9); RETURN END;
		IF p # NIL THEN
			IF p.tunnel OR (p.state # stOpen) OR ~endStream THEN StreamError(p, sid, eProto)
			ELSE Trailers(p, fieldsOk, tooBig) END
		ELSIF sid <= ses.lastId THEN
			ClosedStreamError(sid)
		ELSE
			Open(sid, endStream, TRUE, FALSE, 0)
		END
	END BlockDone;

	PROCEDURE OnData* (p: Pipe; flags, sid, len: INTEGER; bodyOk, tooBig: BOOLEAN);
		(* кадр DATA; p — s.Find(sid); bodyOk — длина тела сошлась; tooBig — тело больше maxBody *)
	BEGIN
		IF F.check THEN
			F.Requires(Wf(ses.rsNext) & (sid >= 0));
			F.Requires(F.Implies(p # NIL, WfP(p.stream, p.tunnel, p.state, p.ended, p.phase)));
			F.Requires(F.Implies(p # NIL, (p.id = sid) & ~p.dead & (0 < sid) & (sid <= ses.lastId)))
		END;
		IF sid = 0 THEN ConnError(eProto); RETURN END;
		IF p = NIL THEN
			IF sid > ses.lastId THEN ConnError(eProto)
			ELSIF ~WasReset(sid) THEN SendRst(sid, eStreamClosed) END;
			RETURN
		END;
		IF p.state # stOpen THEN StreamError(p, sid, eStreamClosed); RETURN END;
		IF ~p.stream & ~p.tunnel & tooBig THEN
			QuickReply(p, 413); SendRst(sid, eNone); Drop(p); RETURN
		END;
		Accept(p);
		IF ODD(flags) THEN
			IF p.tunnel THEN p.state := stRemoteClosed ELSE Complete(p, bodyOk) END
		END
	END OnData;

	(* --- клиент: обработчик ответа поверх операций потока -------------------------------------------
	   (в том же модуле: Pure-функции над полями и контракты над полями/переменными модуля stubgen в заглушку
	   не переносит — typestate.md, 4) *)

	PROCEDURE ClientRespond* (p: Pipe);
		(* поток, в который можно писать (open или half-closed (remote)); ответ: HEADERS, DATA, конец потока *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL) & Wf(ses.rsNext) & (0 < p.id) & (p.id <= ses.lastId));
			F.Requires(CanSend(Rfc(p.dead, p.state, p.ended, p.phase)))
		END;
		SendHeaders(p, FALSE);
		SendData(p, FALSE);
		SendData(p, FALSE);
		Finish(p, eNone);	(* DATA с END_STREAM (или RST) и закрытие *)
		IF F.check THEN F.Ensures(Rfc(p.dead, p.state, p.ended, p.phase) = closed) END
	END ClientRespond;

	PROCEDURE ClientTunnel* (p: Pipe);
		(* туннель: своя сторона кончилась — END_STREAM, дальше не пишем *)
	BEGIN
		IF F.check THEN
			F.Requires((p # NIL) & CanSend(Rfc(p.dead, p.state, p.ended, p.phase)))
		END;
		SendData(p, FALSE);
		EndOutput(p)
	END ClientTunnel;

BEGIN
	IF F.check THEN F.ModuleInv(ses # NIL) END;
	NEW(ses)
END TsH2Session.
