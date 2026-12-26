MODULE RaftRole;
(* Пилот TASK.md 16.1/16.3/16.4 на RaftCore (копия, active_bb не меняется): роли узла, локальный инвариант и уточнение
	модели кластера (Raft/ModActive/Core.cp 803a368e: SetTerm, BecomeFollower, BecomeLeader, Campaign, StartPreVote, Tick,
	HandleVote, ветвь voteResp из Step, HandleAppend, MaybeCommit, Truncate, Advance). Изменено для верификатора: журнал —
	только last/commit/applied/stable и сроки записей termOf (массив), письма — параметры, без отправки (Send/Broadcast),
	без PreVote-ответов, снимков и смены состава; Majority — заданное число maj (1 <= maj); мутации убраны; голос узла по
	срокам vh[0..3] (история голосов для абстракции vf модели: пишется рядом с vote); Truncate обнуляет сроки отброшенных
	записей (у модели записи за last — нуль).
	Formal: машина Role (роли — константы ядра, переходы по диссертации Ongaro), поле Node.role проверяется по рёбрам у
	каждой записи (F.StateField, 16.1); F.In — где роль ограничивает вход (BecomeLeader только кандидатом). Инвариант узла
	Inv: лидер и кандидат голосовали за себя, лидер знает себя лидером, applied <= commit <= last, vh[term] = vote и
	vh[t] = none при t > term — requires/ensures входов (Tick, Step-обработчики, Advance). Требование HandleAppend (письмо
	лидера срока узла не расходится с журналом узла до commit) — посылка из SystemInv модели (Formal.RefinesPremise).
	Уточнение модели кластера машинно (16.4, state-machines.md 6.4 и 7): Formal.RefinesModule("RaftCluster") против
	заглушки модели — все экспортные операции узла и тело модуля (init: cl[0..2] — начальные узлы). Абстракция — вид
	кластера cl[0..2] (тело модуля строит его, операции получают свой узел nd = cl[nd.id]) в массивы модели (N = 3,
	termOf[0..2]: L = 2, vh[0..3]: MT = 3; роль preCandidate — follower модели: role MOD 3); история модели кроме vf —
	Formal.AbsHidden. Шаги: Tick — Timeout или PreVote (или на месте), HandleVote — Vote, StepHigher — Observe,
	VoteResp — WinNoop (победа и пустая запись), HandleAppend — Replicate, ReplicateMatch (хвост узла длиннее и
	совпадает), StepDown, Advance — на месте. Formal.RefinesIf каждой операции — письмо несёт текущее состояние
	отправителя (атомарность письма) и границы модели (сроки до 3, журнал до 2, maj = большинство из трёх >= 2).
	Для доказательства добавлены только спецификации (рамки по объектам cl у вызываемых процедур, инварианты циклов). *)

	IMPORT F := Formal;

	CONST
		follower = 0; candidate = 1; leader = 2; preCandidate = 3;
		none = -1; maxLog = 1000;

	TYPE
		Node* = POINTER TO RECORD
			id, term, vote, role, leader: INTEGER;
			last, commit, applied, stable: INTEGER;
			termOf: ARRAY maxLog OF INTEGER;	(* срок записи i *)
			vh: ARRAY 4 OF INTEGER;	(* голос в сроке t = 0..3 (история для абстракции vf модели) *)
			votes, maj: INTEGER;	(* голосов за себя; большинство *)
			elapsed, timeout: INTEGER;
			preVote: BOOLEAN
		END;

	VAR
		cl: ARRAY 3 OF Node;	(* вид кластера для абстракции (16.4): узлы 0..2 модели RaftCluster; строит тело модуля *)

	PROCEDURE SetTerm (nd: Node; term: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(nd # NIL); F.Ensures((nd.term = term) & (nd.vote = none));
			F.Ensures(((cl[0] = nd) OR (cl[0].term = F.OldInt(cl[0].term)))
				& ((cl[1] = nd) OR (cl[1].term = F.OldInt(cl[1].term)))
				& ((cl[2] = nd) OR (cl[2].term = F.OldInt(cl[2].term)))) END;
		nd.term := term; nd.vote := none
	END SetTerm;

	PROCEDURE BecomeFollower (nd: Node; term, lead: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(nd # NIL);
			F.Ensures((nd.role = follower) & (nd.term = term) & ((term = F.OldInt(nd.term)) & (nd.vote = F.OldInt(nd.vote)) OR (nd.vote = none)));
			F.Ensures(((cl[0] = nd) OR (cl[0].term = F.OldInt(cl[0].term)) & (cl[0].role = F.OldInt(cl[0].role)))
				& ((cl[1] = nd) OR (cl[1].term = F.OldInt(cl[1].term)) & (cl[1].role = F.OldInt(cl[1].role)))
				& ((cl[2] = nd) OR (cl[2].term = F.OldInt(cl[2].term)) & (cl[2].role = F.OldInt(cl[2].role)))) END;
		IF term # nd.term THEN SetTerm(nd, term) END;
		nd.role := follower; nd.leader := lead; nd.elapsed := 0
	END BecomeFollower;

	PROCEDURE BecomeLeader (nd: Node);
		VAR j: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1)); F.In(nd.role, "candidate");
			F.Ensures((nd.role = leader) & (nd.leader = nd.id) & (nd.last = F.OldInt(nd.last) + 1)
				& (nd.commit = F.OldInt(nd.commit)) & (nd.applied = F.OldInt(nd.applied)) & (nd.vote = F.OldInt(nd.vote))
				& (nd.termOf[nd.last] = nd.term) & F.AllInt(j, F.Implies(j # nd.last, nd.termOf[j] = F.OldInt(nd.termOf[j]))));
			F.Ensures(((cl[0] = nd) OR (cl[0].role = F.OldInt(cl[0].role)) & (cl[0].last = F.OldInt(cl[0].last)) & (cl[0].termOf[0] = F.OldInt(cl[0].termOf[0])) & (cl[0].termOf[1] = F.OldInt(cl[0].termOf[1])) & (cl[0].termOf[2] = F.OldInt(cl[0].termOf[2])))
				& ((cl[1] = nd) OR (cl[1].role = F.OldInt(cl[1].role)) & (cl[1].last = F.OldInt(cl[1].last)) & (cl[1].termOf[0] = F.OldInt(cl[1].termOf[0])) & (cl[1].termOf[1] = F.OldInt(cl[1].termOf[1])) & (cl[1].termOf[2] = F.OldInt(cl[1].termOf[2])))
				& ((cl[2] = nd) OR (cl[2].role = F.OldInt(cl[2].role)) & (cl[2].last = F.OldInt(cl[2].last)) & (cl[2].termOf[0] = F.OldInt(cl[2].termOf[0])) & (cl[2].termOf[1] = F.OldInt(cl[2].termOf[1])) & (cl[2].termOf[2] = F.OldInt(cl[2].termOf[2])))) END;
		nd.role := leader; nd.leader := nd.id; nd.elapsed := 0;
		INC(nd.last); nd.termOf[nd.last] := nd.term	(* пустая запись своего срока *)
	END BecomeLeader;

	PROCEDURE Campaign (nd: Node);
		VAR j: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1) & (nd.maj >= 1) & (nd.term < 1000000000));
			F.In(nd.role, "follower candidate preCandidate");
			F.Ensures((nd.vote = nd.id) & ((nd.role = candidate) OR (nd.role = leader) & (nd.leader = nd.id)) & (nd.last >= F.OldInt(nd.last))
				& (nd.commit = F.OldInt(nd.commit)) & (nd.applied = F.OldInt(nd.applied)) & (nd.term = F.OldInt(nd.term) + 1)
				& ((nd.term < 0) OR (nd.term > 3) OR (nd.vh[nd.term] = nd.id)) & F.AllInt(j, F.Implies(j # nd.term, nd.vh[j] = F.OldInt(nd.vh[j])))
				& ((nd.maj = 1) OR (nd.role = candidate) & (nd.last = F.OldInt(nd.last)) & F.AllInt(j, nd.termOf[j] = F.OldInt(nd.termOf[j]))));
			F.Ensures(((cl[0] = nd) OR (cl[0].term = F.OldInt(cl[0].term)) & (cl[0].role = F.OldInt(cl[0].role)) & (cl[0].last = F.OldInt(cl[0].last)) & (cl[0].termOf[0] = F.OldInt(cl[0].termOf[0])) & (cl[0].termOf[1] = F.OldInt(cl[0].termOf[1])) & (cl[0].termOf[2] = F.OldInt(cl[0].termOf[2])) & (cl[0].vh[0] = F.OldInt(cl[0].vh[0])) & (cl[0].vh[1] = F.OldInt(cl[0].vh[1])) & (cl[0].vh[2] = F.OldInt(cl[0].vh[2])) & (cl[0].vh[3] = F.OldInt(cl[0].vh[3])))
				& ((cl[1] = nd) OR (cl[1].term = F.OldInt(cl[1].term)) & (cl[1].role = F.OldInt(cl[1].role)) & (cl[1].last = F.OldInt(cl[1].last)) & (cl[1].termOf[0] = F.OldInt(cl[1].termOf[0])) & (cl[1].termOf[1] = F.OldInt(cl[1].termOf[1])) & (cl[1].termOf[2] = F.OldInt(cl[1].termOf[2])) & (cl[1].vh[0] = F.OldInt(cl[1].vh[0])) & (cl[1].vh[1] = F.OldInt(cl[1].vh[1])) & (cl[1].vh[2] = F.OldInt(cl[1].vh[2])) & (cl[1].vh[3] = F.OldInt(cl[1].vh[3])))
				& ((cl[2] = nd) OR (cl[2].term = F.OldInt(cl[2].term)) & (cl[2].role = F.OldInt(cl[2].role)) & (cl[2].last = F.OldInt(cl[2].last)) & (cl[2].termOf[0] = F.OldInt(cl[2].termOf[0])) & (cl[2].termOf[1] = F.OldInt(cl[2].termOf[1])) & (cl[2].termOf[2] = F.OldInt(cl[2].termOf[2])) & (cl[2].vh[0] = F.OldInt(cl[2].vh[0])) & (cl[2].vh[1] = F.OldInt(cl[2].vh[1])) & (cl[2].vh[2] = F.OldInt(cl[2].vh[2])) & (cl[2].vh[3] = F.OldInt(cl[2].vh[3])))) END;
		SetTerm(nd, nd.term + 1); nd.vote := nd.id;
		IF (nd.term >= 0) & (nd.term < 4) THEN nd.vh[nd.term] := nd.id END;
		nd.role := candidate; nd.leader := none; nd.elapsed := 0;
		nd.votes := 1;
		IF nd.maj = 1 THEN BecomeLeader(nd) END
	END Campaign;

	PROCEDURE StartPreVote (nd: Node);
		VAR j: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1) & (nd.maj >= 1) & (nd.term < 1000000000));
			F.In(nd.role, "follower candidate preCandidate");
			F.Ensures(((nd.role = preCandidate) & (nd.maj # 1) & (nd.term = F.OldInt(nd.term)) & (nd.vote = F.OldInt(nd.vote))
					& F.AllInt(j, nd.vh[j] = F.OldInt(nd.vh[j])) & F.AllInt(j, nd.termOf[j] = F.OldInt(nd.termOf[j])) & (nd.last = F.OldInt(nd.last))
				OR (nd.maj = 1) & (nd.vote = nd.id) & ((nd.role = candidate) OR (nd.role = leader) & (nd.leader = nd.id)) & (nd.term = F.OldInt(nd.term) + 1)
					& ((nd.term < 0) OR (nd.term > 3) OR (nd.vh[nd.term] = nd.id)) & F.AllInt(j, F.Implies(j # nd.term, nd.vh[j] = F.OldInt(nd.vh[j]))))
				& (nd.last >= F.OldInt(nd.last)) & (nd.commit = F.OldInt(nd.commit)) & (nd.applied = F.OldInt(nd.applied)));
			F.Ensures(((cl[0] = nd) OR (cl[0].term = F.OldInt(cl[0].term)) & (cl[0].role = F.OldInt(cl[0].role)) & (cl[0].last = F.OldInt(cl[0].last)) & (cl[0].termOf[0] = F.OldInt(cl[0].termOf[0])) & (cl[0].termOf[1] = F.OldInt(cl[0].termOf[1])) & (cl[0].termOf[2] = F.OldInt(cl[0].termOf[2])) & (cl[0].vh[0] = F.OldInt(cl[0].vh[0])) & (cl[0].vh[1] = F.OldInt(cl[0].vh[1])) & (cl[0].vh[2] = F.OldInt(cl[0].vh[2])) & (cl[0].vh[3] = F.OldInt(cl[0].vh[3])))
				& ((cl[1] = nd) OR (cl[1].term = F.OldInt(cl[1].term)) & (cl[1].role = F.OldInt(cl[1].role)) & (cl[1].last = F.OldInt(cl[1].last)) & (cl[1].termOf[0] = F.OldInt(cl[1].termOf[0])) & (cl[1].termOf[1] = F.OldInt(cl[1].termOf[1])) & (cl[1].termOf[2] = F.OldInt(cl[1].termOf[2])) & (cl[1].vh[0] = F.OldInt(cl[1].vh[0])) & (cl[1].vh[1] = F.OldInt(cl[1].vh[1])) & (cl[1].vh[2] = F.OldInt(cl[1].vh[2])) & (cl[1].vh[3] = F.OldInt(cl[1].vh[3])))
				& ((cl[2] = nd) OR (cl[2].term = F.OldInt(cl[2].term)) & (cl[2].role = F.OldInt(cl[2].role)) & (cl[2].last = F.OldInt(cl[2].last)) & (cl[2].termOf[0] = F.OldInt(cl[2].termOf[0])) & (cl[2].termOf[1] = F.OldInt(cl[2].termOf[1])) & (cl[2].termOf[2] = F.OldInt(cl[2].termOf[2])) & (cl[2].vh[0] = F.OldInt(cl[2].vh[0])) & (cl[2].vh[1] = F.OldInt(cl[2].vh[1])) & (cl[2].vh[2] = F.OldInt(cl[2].vh[2])) & (cl[2].vh[3] = F.OldInt(cl[2].vh[3])))) END;
		nd.role := preCandidate; nd.leader := none; nd.elapsed := 0;
		IF nd.maj = 1 THEN Campaign(nd) END
	END StartPreVote;

	PROCEDURE Tick* (nd: Node);
		VAR t: INTEGER;
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1) & (nd.maj >= 1) & (nd.term < 1000000000) & (nd.elapsed < 1000000000));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			(* уточнение RaftCluster (16.4): узел nd = cl[nd.id], большинство из трёх, срок в границах модели *)
			F.RefinesIf((nd # NIL) & (0 <= nd.id) & (nd.id < 3) & (cl[0] # NIL) & (cl[1] # NIL) & (cl[2] # NIL)
				& (cl[0] # cl[1]) & (cl[0] # cl[2]) & (cl[1] # cl[2]) & (cl[nd.id] = nd) & (nd.maj >= 2) & (nd.term < 3));
			F.RefinesStep("Timeout", nd.id); F.RefinesStep("PreVote", nd.id)
		END;
		INC(nd.elapsed);
		IF nd.role = leader THEN
			IF nd.elapsed >= 1 THEN nd.elapsed := 0 END
		ELSIF nd.elapsed >= nd.timeout THEN
			IF nd.preVote THEN StartPreVote(nd) ELSE Campaign(nd) END
		END
	END Tick;

	PROCEDURE HandleVote* (nd: Node; term, from, index, logTerm: INTEGER);
	(* m.term > nd.term уже обработан Step (BecomeFollower); голос — по свежести журнала и одному голосу в сроке *)
		VAR upToDate, canVote: BOOLEAN; lt, t: INTEGER;
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog) & (from # nd.id));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			(* уточнение RaftCluster (16.4): запрос голоса — текущее состояние кандидата from (срок, last и срок последней записи) *)
			F.RefinesIf((nd # NIL) & (0 <= nd.id) & (nd.id < 3) & (cl[0] # NIL) & (cl[1] # NIL) & (cl[2] # NIL)
				& (cl[0] # cl[1]) & (cl[0] # cl[2]) & (cl[1] # cl[2]) & (cl[nd.id] = nd) & (0 <= from) & (from < 3) & (from # nd.id) & (cl[from].role = candidate) & (cl[from].term = term)
				& (index = cl[from].last) & (0 <= index) & (index <= 2) & (logTerm = cl[from].termOf[index]));
			F.RefinesStep("Vote", nd.id, from)
		END;
		lt := nd.termOf[nd.last];
		upToDate := (logTerm > lt) OR (logTerm = lt) & (index >= nd.last);
		canVote := (nd.vote = none) OR (nd.vote = from);
		IF (term = nd.term) & upToDate & canVote THEN
			nd.vote := from; nd.elapsed := 0;
			IF (nd.term >= 0) & (nd.term < 4) THEN nd.vh[nd.term] := from END
		END
	END HandleVote;

	PROCEDURE StepHigher* (nd: Node; term, from: INTEGER; append: BOOLEAN);
	(* Step: письмо большего срока — узел становится последователем *)
		VAR t: INTEGER;
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (term > nd.term));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires((0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last) & (0 <= nd.term)
				& F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			(* уточнение RaftCluster (16.4): срок письма в границах модели *)
			F.RefinesIf((nd # NIL) & (0 <= nd.id) & (nd.id < 3) & (cl[0] # NIL) & (cl[1] # NIL) & (cl[2] # NIL)
				& (cl[0] # cl[1]) & (cl[0] # cl[2]) & (cl[1] # cl[2]) & (cl[nd.id] = nd) & (term <= 3));
			F.RefinesStep("Observe", nd.id, term)
		END;
		IF append THEN BecomeFollower(nd, term, from) ELSE BecomeFollower(nd, term, none) END
	END StepHigher;

	PROCEDURE VoteResp* (nd: Node; term, from: INTEGER; ok: BOOLEAN);
	(* ветвь voteResp из Step: ответ узла from *)
		VAR t: INTEGER;
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1) & (nd.votes < 1000000000));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			(* уточнение RaftCluster (16.4): положительный ответ срока кандидата — from голосовал за nd в этом сроке; журнал
				кандидата в границах модели (пустая запись лидера — до L = 2) *)
			F.RefinesIf((nd # NIL) & (0 <= nd.id) & (nd.id < 3) & (cl[0] # NIL) & (cl[1] # NIL) & (cl[2] # NIL)
				& (cl[0] # cl[1]) & (cl[0] # cl[2]) & (cl[1] # cl[2]) & (cl[nd.id] = nd) & (0 <= from) & (from < 3) & (from # nd.id)
				& ((nd.role # candidate) OR (term # nd.term) OR ~ok OR (0 <= term) & (term < 4) & (cl[from].vh[term] = nd.id) & (nd.last < 2)));
			F.RefinesStep("WinNoop", nd.id, from)
		END;
		IF (nd.role = candidate) & (term = nd.term) & ok THEN
			INC(nd.votes);
			IF nd.votes >= nd.maj THEN BecomeLeader(nd) END
		END
	END VoteResp;

	PROCEDURE Truncate (nd: Node; last: INTEGER);
	(* отбросить записи после last (сроки отброшенных — нуль) *)
		VAR j, q: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((nd # NIL) & (last >= 0) & (nd.last < maxLog)); F.Modifies("nd^.last, nd^.stable, nd^.termOf"); F.Ensures(nd.last = last);
			F.Ensures(F.AllInt(q, F.Implies((last < q) & (q <= F.OldInt(nd.last)), nd.termOf[q] = 0))
				& F.AllInt(q, F.Implies((q <= last) OR (q > F.OldInt(nd.last)), nd.termOf[q] = F.OldInt(nd.termOf[q]))));
			(* рамка по объектам для вида кластера (рамка modifies — по полю): у других узлов cl last и termOf не меняются *)
			F.Ensures(((cl[0] = nd) OR (cl[0].last = F.OldInt(cl[0].last)) & (cl[0].termOf[0] = F.OldInt(cl[0].termOf[0])) & (cl[0].termOf[1] = F.OldInt(cl[0].termOf[1])) & (cl[0].termOf[2] = F.OldInt(cl[0].termOf[2])))
				& ((cl[1] = nd) OR (cl[1].last = F.OldInt(cl[1].last)) & (cl[1].termOf[0] = F.OldInt(cl[1].termOf[0])) & (cl[1].termOf[1] = F.OldInt(cl[1].termOf[1])) & (cl[1].termOf[2] = F.OldInt(cl[1].termOf[2])))
				& ((cl[2] = nd) OR (cl[2].last = F.OldInt(cl[2].last)) & (cl[2].termOf[0] = F.OldInt(cl[2].termOf[0])) & (cl[2].termOf[1] = F.OldInt(cl[2].termOf[1])) & (cl[2].termOf[2] = F.OldInt(cl[2].termOf[2])))) END;
		j := last + 1;
		WHILE j <= nd.last DO
			IF F.check THEN F.Invariant((j >= last + 1) & ((j <= nd.last + 1) OR (j = last + 1)) & (nd.last = F.OldInt(nd.last))
				& F.AllInt(q, F.Implies((last < q) & (q < j), nd.termOf[q] = 0))
				& F.AllInt(q, F.Implies((q <= last) OR (q >= j), nd.termOf[q] = F.OldInt(nd.termOf[q])))
				& ((cl[0] = nd) OR (cl[0].termOf[0] = F.OldInt(cl[0].termOf[0])) & (cl[0].termOf[1] = F.OldInt(cl[0].termOf[1])) & (cl[0].termOf[2] = F.OldInt(cl[0].termOf[2])))
				& ((cl[1] = nd) OR (cl[1].termOf[0] = F.OldInt(cl[1].termOf[0])) & (cl[1].termOf[1] = F.OldInt(cl[1].termOf[1])) & (cl[1].termOf[2] = F.OldInt(cl[1].termOf[2])))
				& ((cl[2] = nd) OR (cl[2].termOf[0] = F.OldInt(cl[2].termOf[0])) & (cl[2].termOf[1] = F.OldInt(cl[2].termOf[1])) & (cl[2].termOf[2] = F.OldInt(cl[2].termOf[2]))));
				F.Decreases(nd.last + 1 - j) END;
			nd.termOf[j] := 0; INC(j)
		END;
		nd.last := last;
		IF nd.stable > last THEN nd.stable := last END
	END Truncate;

	PROCEDURE HandleAppend* (nd: Node; term, from, prev, pterm, n, eterm, mcommit: INTEGER);
	(* одно письмо AppendEntries срока term с n записями срока eterm после prev (без снимков); m.term > nd.term — StepHigher *)
		VAR k, i, lastNew, last0, j, t: INTEGER;
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (prev >= 0) & (n >= 0) & (prev + n < maxLog) & (nd.last < maxLog));
			(* свойство кластера: письмо лидера текущего срока не расходится с журналом узла до его commit — записи письма с
				индексом <= commit совпадают; посылка из SystemInv модели (RefinesPremise ниже) *)
			F.Requires((term # nd.term) OR F.AllInt(j, F.Implies((prev < j) & (j <= prev + n) & (j <= nd.commit) & (j <= nd.last), nd.termOf[j] = eterm)));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			(* уточнение RaftCluster (16.4): письмо — то, что шлёт лидер from узлу nd = cl[nd.id] в шаге модели (срок, prev/pterm,
				весь хвост журнала лидера одного срока eterm, commit лидера); хвост узла может быть длиннее (ReplicateMatch
				или Replicate с отбрасыванием) *)
			F.RefinesIf((nd # NIL) & (0 <= nd.id) & (nd.id < 3) & (cl[0] # NIL) & (cl[1] # NIL) & (cl[2] # NIL)
				& (cl[0] # cl[1]) & (cl[0] # cl[2]) & (cl[1] # cl[2]) & (cl[nd.id] = nd) & (0 <= from) & (from < 3) & (from # nd.id)
				& (cl[from].role = leader) & (term = cl[from].term) & (0 <= prev) & (prev <= cl[from].last) & (n = cl[from].last - prev)
				& (pterm = cl[from].termOf[prev]) & (mcommit = cl[from].commit)
				& F.AllInt(j, F.Implies((prev < j) & (j <= prev + n), cl[from].termOf[j] = eterm)));
			F.RefinesStep("Replicate", from, nd.id); F.RefinesStep("ReplicateMatch", from, nd.id); F.RefinesStep("StepDown", from, nd.id);
			F.RefinesPremise((term # nd.term) OR F.AllInt(j, F.Implies((prev < j) & (j <= prev + n) & (j <= nd.commit) & (j <= nd.last), nd.termOf[j] = eterm)))
		END;
		IF term = nd.term THEN
			IF nd.role # follower THEN nd.role := follower END;
			nd.leader := from; nd.elapsed := 0;
			IF (prev <= nd.last) & (nd.termOf[prev] = pterm) THEN
				k := 0; last0 := nd.last;
				WHILE k < n DO
					IF F.check THEN F.Invariant((k >= 0) & (k <= n) & (nd.last >= prev + k) & ((nd.last <= last0) OR (nd.last <= prev + k))
						& (nd.applied <= nd.commit) & (0 <= nd.applied) & (nd.role = follower) & (nd.commit <= nd.last)
						& F.AllInt(j, F.Implies((prev + k < j) & (j <= prev + n) & (j <= nd.commit) & (j <= nd.last), nd.termOf[j] = eterm)));
						(* для уточнения: last — prev + k или прежний, записи prev+1..prev+k — eterm, до prev не тронуты; за prev + k —
							прежние (если last сменился — за прежним last) или обнулены за last; при прежнем last за prev + k — журнал не тронут *)
						F.Invariant(((nd.last = prev + k) OR (nd.last = last0) & (last0 >= prev + k))
							& F.AllInt(j, F.Implies((prev < j) & (j <= prev + k), nd.termOf[j] = eterm))
							& F.AllInt(j, F.Implies(j <= prev, nd.termOf[j] = F.OldInt(nd.termOf[j])))
							& F.AllInt(j, F.Implies(j > prev + k, (nd.termOf[j] = F.OldInt(nd.termOf[j])) & ((nd.last = last0) OR (j > last0))
								OR (j > nd.last) & (nd.termOf[j] = 0)))
							& ((nd.last # last0) OR (last0 <= prev + k) OR F.AllInt(j, nd.termOf[j] = F.OldInt(nd.termOf[j])))
							& (nd.term = F.OldInt(nd.term)) & (nd.commit = F.OldInt(nd.commit)) & (nd.vote = F.OldInt(nd.vote))
							& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none))
							& ((cl[0] = nd) OR (cl[0].last = F.OldInt(cl[0].last)) & (cl[0].termOf[0] = F.OldInt(cl[0].termOf[0])) & (cl[0].termOf[1] = F.OldInt(cl[0].termOf[1])) & (cl[0].termOf[2] = F.OldInt(cl[0].termOf[2])))
							& ((cl[1] = nd) OR (cl[1].last = F.OldInt(cl[1].last)) & (cl[1].termOf[0] = F.OldInt(cl[1].termOf[0])) & (cl[1].termOf[1] = F.OldInt(cl[1].termOf[1])) & (cl[1].termOf[2] = F.OldInt(cl[1].termOf[2])))
							& ((cl[2] = nd) OR (cl[2].last = F.OldInt(cl[2].last)) & (cl[2].termOf[0] = F.OldInt(cl[2].termOf[0])) & (cl[2].termOf[1] = F.OldInt(cl[2].termOf[1])) & (cl[2].termOf[2] = F.OldInt(cl[2].termOf[2]))));
						F.Decreases(n - k) END;
					i := prev + 1 + k;
					IF i <= nd.last THEN
						IF nd.termOf[i] # eterm THEN Truncate(nd, i - 1); INC(nd.last); nd.termOf[i] := eterm END
					ELSE INC(nd.last); nd.termOf[i] := eterm
					END;
					INC(k)
				END;
				lastNew := prev + n;
				IF mcommit < lastNew THEN i := mcommit ELSE i := lastNew END;
				IF i > nd.commit THEN nd.commit := i END
			END
		END
	END HandleAppend;

	PROCEDURE Advance* (nd: Node; applyHi: INTEGER);
	(* владелец применил записи до applyHi (Ready.applyHi <= commit) *)
		VAR t: INTEGER;
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (applyHi <= nd.commit));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last)
				& (0 <= nd.term) & ((nd.term > 3) OR (nd.vh[nd.term] = nd.vote)) & F.AllInt(t, F.Implies((nd.term < t) & (t < 4), nd.vh[t] = none)))
		END;
		IF applyHi > nd.applied THEN nd.applied := applyHi END
	END Advance;

BEGIN
	IF F.check THEN
		F.States("Role", "follower candidate leader preCandidate");
		F.Transition("Role", "-> follower; follower -> preCandidate | candidate; preCandidate -> preCandidate | candidate | follower; candidate -> candidate | preCandidate | leader | follower; leader -> follower");
		F.StateField("Role", "Node.role");
		(* уточнение модели кластера (16.4): каждая экспортная операция — шаг RaftCluster (или на месте), тело модуля — init;
			абстракция — узлы cl[0..2] в массивы модели (N = 3, журнал 0..L = 2: termOf[0..2], голоса по срокам 0..MT = 3: vh);
			история модели кроме голосов — скрытые переменные *)
		F.RefinesModule("RaftCluster");
		F.AbsVar("term[0]", cl[0].term); F.AbsVar("term[1]", cl[1].term); F.AbsVar("term[2]", cl[2].term);
		F.AbsVar("role[0]", cl[0].role MOD 3); F.AbsVar("role[1]", cl[1].role MOD 3); F.AbsVar("role[2]", cl[2].role MOD 3);
		F.AbsVar("last[0]", cl[0].last); F.AbsVar("last[1]", cl[1].last); F.AbsVar("last[2]", cl[2].last);
		F.AbsVar("commit[0]", cl[0].commit); F.AbsVar("commit[1]", cl[1].commit); F.AbsVar("commit[2]", cl[2].commit);
		F.AbsVar("lg[0]", cl[0].termOf[0]); F.AbsVar("lg[1]", cl[0].termOf[1]); F.AbsVar("lg[2]", cl[0].termOf[2]);
		F.AbsVar("lg[3]", cl[1].termOf[0]); F.AbsVar("lg[4]", cl[1].termOf[1]); F.AbsVar("lg[5]", cl[1].termOf[2]);
		F.AbsVar("lg[6]", cl[2].termOf[0]); F.AbsVar("lg[7]", cl[2].termOf[1]); F.AbsVar("lg[8]", cl[2].termOf[2]);
		F.AbsVar("vf[0]", cl[0].vh[0]); F.AbsVar("vf[1]", cl[0].vh[1]); F.AbsVar("vf[2]", cl[0].vh[2]); F.AbsVar("vf[3]", cl[0].vh[3]);
		F.AbsVar("vf[4]", cl[1].vh[0]); F.AbsVar("vf[5]", cl[1].vh[1]); F.AbsVar("vf[6]", cl[1].vh[2]); F.AbsVar("vf[7]", cl[1].vh[3]);
		F.AbsVar("vf[8]", cl[2].vh[0]); F.AbsVar("vf[9]", cl[2].vh[1]); F.AbsVar("vf[10]", cl[2].vh[2]); F.AbsVar("vf[11]", cl[2].vh[3]);
		F.AbsHidden("cw ld tlast cm ack tlog")
	END;
	(* вид кластера: три начальных узла (init модели: срок 0, последователи, пустые журналы, голосов нет) *)
	NEW(cl[0]); NEW(cl[1]); NEW(cl[2]);
	cl[0].id := 0; cl[0].term := 0; cl[0].vote := none; cl[0].role := follower; cl[0].leader := none;
	cl[0].last := 0; cl[0].commit := 0; cl[0].applied := 0; cl[0].stable := 0; cl[0].termOf[0] := 0; cl[0].termOf[1] := 0; cl[0].termOf[2] := 0;
	cl[0].vh[0] := none; cl[0].vh[1] := none; cl[0].vh[2] := none; cl[0].vh[3] := none;
	cl[0].votes := 0; cl[0].maj := 2; cl[0].elapsed := 0; cl[0].timeout := 10; cl[0].preVote := FALSE;
	cl[1].id := 1; cl[1].term := 0; cl[1].vote := none; cl[1].role := follower; cl[1].leader := none;
	cl[1].last := 0; cl[1].commit := 0; cl[1].applied := 0; cl[1].stable := 0; cl[1].termOf[0] := 0; cl[1].termOf[1] := 0; cl[1].termOf[2] := 0;
	cl[1].vh[0] := none; cl[1].vh[1] := none; cl[1].vh[2] := none; cl[1].vh[3] := none;
	cl[1].votes := 0; cl[1].maj := 2; cl[1].elapsed := 0; cl[1].timeout := 10; cl[1].preVote := FALSE;
	cl[2].id := 2; cl[2].term := 0; cl[2].vote := none; cl[2].role := follower; cl[2].leader := none;
	cl[2].last := 0; cl[2].commit := 0; cl[2].applied := 0; cl[2].stable := 0; cl[2].termOf[0] := 0; cl[2].termOf[1] := 0; cl[2].termOf[2] := 0;
	cl[2].vh[0] := none; cl[2].vh[1] := none; cl[2].vh[2] := none; cl[2].vh[3] := none;
	cl[2].votes := 0; cl[2].maj := 2; cl[2].elapsed := 0; cl[2].timeout := 10; cl[2].preVote := FALSE
END RaftRole.
