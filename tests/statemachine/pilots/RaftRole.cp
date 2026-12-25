MODULE RaftRole;
(* Пилот TASK.md 16.1/16.3 на RaftCore (копия, active_bb не меняется): роли узла и локальный инвариант безопасности
	(Raft/ModActive/Core.cp 803a368e: SetTerm, BecomeFollower, BecomeLeader, Campaign, StartPreVote, Tick, HandleVote,
	ветвь voteResp из Step, HandleAppend, MaybeCommit, Truncate, Advance). Изменено для верификатора: журнал — только
	last/commit/applied/stable и сроки записей termOf (массив), письма — параметры, без отправки (Send/Broadcast),
	без PreVote-ответов, снимков и смены состава; Majority — заданное число maj (1 <= maj); мутации убраны.
	Formal: машина Role (роли — константы ядра, переходы по диссертации Ongaro), поле Node.role проверяется по рёбрам у
	каждой записи (F.StateField, 16.1); F.In — где роль ограничивает вход (BecomeLeader только кандидатом). Инвариант узла
	Inv: лидер и кандидат голосовали за себя, лидер знает себя лидером, applied <= commit <= last — requires/ensures
	входов (Tick, Step-обработчики, Advance). Локально commit <= last в HandleAppend не сохраняется (Truncate(i - 1) при
	конфликте записи i <= commit); это исключает свойство кластера: письмо лидера срока узла не расходится с журналом
	узла до commit — требование HandleAppend. Оно не допущение: шаг RaftCluster.Append — этот же код (StepHigher +
	HandleAppend) на массивах модели кластера — доказывает его из SystemInv (ASSERT перед кодом), уточняет Replicate
	(ASSERT после) и сохраняет SystemInv. Доверенным остаётся только перенос кода: узел здесь (Node в куче, maxLog,
	любое число узлов) и узел в RaftCluster (массивы, N = 3, L = 2) — текстовая копия, не F.RefinesModule
	(docs/discussion/state-machines.md, 7). С требованием доказано всё. *)

	IMPORT F := Formal;

	CONST
		follower = 0; candidate = 1; leader = 2; preCandidate = 3;
		none = -1; maxLog = 1000;

	TYPE
		Node* = POINTER TO RECORD
			id, term, vote, role, leader: INTEGER;
			last, commit, applied, stable: INTEGER;
			termOf: ARRAY maxLog OF INTEGER;	(* срок записи i *)
			votes, maj: INTEGER;	(* голосов за себя; большинство *)
			elapsed, timeout: INTEGER;
			preVote: BOOLEAN
		END;

	PROCEDURE SetTerm (nd: Node; term: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(nd # NIL); F.Ensures((nd.term = term) & (nd.vote = none)) END;
		nd.term := term; nd.vote := none
	END SetTerm;

	PROCEDURE BecomeFollower (nd: Node; term, lead: INTEGER);
	BEGIN
		IF F.check THEN F.Requires(nd # NIL); F.Ensures((nd.role = follower) & (nd.term = term)) END;
		IF term # nd.term THEN SetTerm(nd, term) END;
		nd.role := follower; nd.leader := lead; nd.elapsed := 0
	END BecomeFollower;

	PROCEDURE BecomeLeader (nd: Node);
	BEGIN
		IF F.check THEN F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1)); F.In(nd.role, "candidate");
			F.Ensures((nd.role = leader) & (nd.leader = nd.id) & (nd.last = F.OldInt(nd.last) + 1)
				& (nd.commit = F.OldInt(nd.commit)) & (nd.applied = F.OldInt(nd.applied)) & (nd.vote = F.OldInt(nd.vote))) END;
		nd.role := leader; nd.leader := nd.id; nd.elapsed := 0;
		INC(nd.last); nd.termOf[nd.last] := nd.term	(* пустая запись своего срока *)
	END BecomeLeader;

	PROCEDURE Campaign (nd: Node);
	BEGIN
		IF F.check THEN F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1) & (nd.maj >= 1) & (nd.term < 1000000000));
			F.In(nd.role, "follower candidate preCandidate");
			F.Ensures((nd.vote = nd.id) & ((nd.role = candidate) OR (nd.role = leader) & (nd.leader = nd.id)) & (nd.last >= F.OldInt(nd.last))
				& (nd.commit = F.OldInt(nd.commit)) & (nd.applied = F.OldInt(nd.applied))) END;
		SetTerm(nd, nd.term + 1); nd.vote := nd.id;
		nd.role := candidate; nd.leader := none; nd.elapsed := 0;
		nd.votes := 1;
		IF nd.maj = 1 THEN BecomeLeader(nd) END
	END Campaign;

	PROCEDURE StartPreVote (nd: Node);
	BEGIN
		IF F.check THEN F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1) & (nd.maj >= 1) & (nd.term < 1000000000));
			F.In(nd.role, "follower candidate preCandidate");
			F.Ensures(((nd.role = preCandidate) OR (nd.vote = nd.id) & ((nd.role = candidate) OR (nd.role = leader) & (nd.leader = nd.id)))
				& (nd.last >= F.OldInt(nd.last)) & (nd.commit = F.OldInt(nd.commit)) & (nd.applied = F.OldInt(nd.applied))) END;
		nd.role := preCandidate; nd.leader := none; nd.elapsed := 0;
		IF nd.maj = 1 THEN Campaign(nd) END
	END StartPreVote;

	PROCEDURE Tick* (nd: Node);
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1) & (nd.maj >= 1) & (nd.term < 1000000000) & (nd.elapsed < 1000000000));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last))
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
		VAR upToDate, canVote: BOOLEAN; lt: INTEGER;
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog) & (from # nd.id));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last))
		END;
		lt := nd.termOf[nd.last];
		upToDate := (logTerm > lt) OR (logTerm = lt) & (index >= nd.last);
		canVote := (nd.vote = none) OR (nd.vote = from);
		IF (term = nd.term) & upToDate & canVote THEN nd.vote := from; nd.elapsed := 0 END
	END HandleVote;

	PROCEDURE StepHigher* (nd: Node; term, from: INTEGER; append: BOOLEAN);
	(* Step: письмо большего срока — узел становится последователем *)
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (term > nd.term));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires((0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last))
		END;
		IF append THEN BecomeFollower(nd, term, from) ELSE BecomeFollower(nd, term, none) END
	END StepHigher;

	PROCEDURE VoteResp* (nd: Node; term: INTEGER; ok: BOOLEAN);
	(* ветвь voteResp из Step *)
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (nd.last < maxLog - 1) & (nd.votes < 1000000000));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last))
		END;
		IF (nd.role = candidate) & (term = nd.term) & ok THEN
			INC(nd.votes);
			IF nd.votes >= nd.maj THEN BecomeLeader(nd) END
		END
	END VoteResp;

	PROCEDURE Truncate (nd: Node; last: INTEGER);
	(* отбросить записи после last *)
	BEGIN
		IF F.check THEN F.Requires((nd # NIL) & (last >= 0)); F.Ensures(nd.last = last) END;
		nd.last := last;
		IF nd.stable > last THEN nd.stable := last END
	END Truncate;

	PROCEDURE HandleAppend* (nd: Node; term, from, prev, pterm, n, eterm, mcommit: INTEGER);
	(* одно письмо AppendEntries срока term с n записями срока eterm после prev (без снимков); m.term > nd.term — StepHigher *)
		VAR k, i, lastNew, last0, j: INTEGER;
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (nd.last >= 0) & (prev >= 0) & (n >= 0) & (prev + n < maxLog) & (nd.last < maxLog));
			(* свойство кластера: письмо лидера текущего срока не расходится с журналом узла до его commit — записи письма с
				индексом <= commit совпадают; доказано в RaftCluster.Append (ASSERT из SystemInv для того же кода) *)
			F.Requires((term # nd.term) OR F.AllInt(j, F.Implies((prev < j) & (j <= prev + n) & (j <= nd.commit) & (j <= nd.last), nd.termOf[j] = eterm)));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last))
		END;
		IF term = nd.term THEN
			IF nd.role # follower THEN nd.role := follower END;
			nd.leader := from; nd.elapsed := 0;
			IF (prev <= nd.last) & (nd.termOf[prev] = pterm) THEN
				k := 0; last0 := nd.last;
				WHILE k < n DO
					IF F.check THEN F.Invariant((k >= 0) & (k <= n) & (nd.last >= prev + k) & ((nd.last <= last0) OR (nd.last <= prev + k))
						& (nd.applied <= nd.commit) & (0 <= nd.applied) & (nd.role = follower) & (nd.commit <= nd.last)
						& F.AllInt(j, F.Implies((prev + k < j) & (j <= prev + n) & (j <= nd.commit) & (j <= nd.last), nd.termOf[j] = eterm))); F.Decreases(n - k) END;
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
	BEGIN
		IF F.check THEN
			F.Requires((nd # NIL) & (nd.id >= 0) & (applyHi <= nd.commit));
			F.In(nd.role, "follower candidate leader preCandidate");
			F.Requires(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last));
			F.Ensures(((nd.role # leader) OR (nd.leader = nd.id) & (nd.vote = nd.id)) & ((nd.role # candidate) OR (nd.vote = nd.id))
				& (0 <= nd.applied) & (nd.applied <= nd.commit) & (nd.commit <= nd.last))
		END;
		IF applyHi > nd.applied THEN nd.applied := applyHi END
	END Advance;

BEGIN
	IF F.check THEN
		F.States("Role", "follower candidate leader preCandidate");
		F.Transition("Role", "-> follower; follower -> preCandidate | candidate; preCandidate -> preCandidate | candidate | follower; candidate -> candidate | preCandidate | leader | follower; leader -> follower");
		F.StateField("Role", "Node.role")
	END
END RaftRole.
