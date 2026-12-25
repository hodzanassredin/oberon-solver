MODULE RaftCluster;
(* Кластер Raft как машина состояний (TASK.md 16.3, docs/discussion/state-machines.md 7): три узла, сроки до MT,
	журнал до L записей. Шаги — атомарные: тайм-аут (кандидат следующего срока), голос (RequestVote с ответом:
	проверка срока, одного голоса в сроке и свежести журнала), победа (голос ещё одного узла — большинство из трёх),
	запрос клиента (запись лидера), репликация (AppendEntries лидера: последователь принимает журнал лидера целиком
	и поднимает commit), фиксация (лидер фиксирует запись своего срока, которая есть ещё у одного узла).
	Призрачные переменные — история: vf (голос узла в сроке), ld (лидер срока), tlog/tlast (журнал лидера срока),
	cm/ack (наибольшая фиксация лидера срока и узел, подтвердивший её), cw (срок фиксации, от которой commit узла).
	Formal.SystemInv — индуктивный инвариант: Election Safety, Log Matching (через историю журналов) и Leader
	Completeness (каждая фиксация срока t есть в журнале лидера любого большего срока; commit узла <= last и его
	префикс — зафиксированный). Экземпляры кванторов по узлам, срокам и индексам выписаны явно (генератор —
	scripts/raft_cluster_gen.py). Отличия от Raft: письма не теряются и не дублируются отдельно (шаг атомарен),
	последователь берёт журнал лидера целиком (без prev/конфликта), без PreVote, снимков и смены состава. *)

	IMPORT F := Formal;

	CONST
		N = 3; L = 2; MT = 3; L1 = L + 1; T1 = MT + 1;
		follower = 0; candidate = 1; leader = 2; none = -1;

	VAR
		term-, role-, last-, commit-, cw-: ARRAY N OF INTEGER;
		lg-: ARRAY N * L1 OF INTEGER;	(* lg[n * L1 + k] — срок записи k узла n; k = 0 — нуль *)
		vf-: ARRAY N * T1 OF INTEGER;	(* vf[n * T1 + t] — за кого узел n голосовал в сроке t *)
		ld-, tlast-, cm-, ack-: ARRAY T1 OF INTEGER;
		tlog-: ARRAY T1 * L1 OF INTEGER;	(* tlog[t * L1 + k] — журнал лидера срока t *)

	PROCEDURE Timeout* (i: INTEGER);
	BEGIN
		IF F.check THEN F.Step; F.Requires((0 <= i) & (i < N) & (role[i] # leader) & (term[i] < MT)) END;
		term[i] := term[i] + 1; role[i] := candidate; vf[i * T1 + term[i]] := i
	END Timeout;

	PROCEDURE Vote* (i, j: INTEGER);	(* i голосует за кандидата j *)
	BEGIN
		IF F.check THEN F.Step;
			F.Requires((0 <= i) & (i < N) & (0 <= j) & (j < N) & (i # j) & (role[j] = candidate) & (term[i] <= term[j])
				& (vf[i * T1 + term[j]] = none)
				& ((lg[j * L1 + last[j]] > lg[i * L1 + last[i]]) OR (lg[j * L1 + last[j]] = lg[i * L1 + last[i]]) & (last[j] >= last[i])))
		END;
		IF term[i] < term[j] THEN term[i] := term[j]; role[i] := follower END;
		vf[i * T1 + term[j]] := j
	END Vote;

	PROCEDURE Win* (j, v: INTEGER);	(* кандидат j с голосом v # j — лидер *)
	BEGIN
		IF F.check THEN F.Step;
			F.Requires((0 <= j) & (j < N) & (0 <= v) & (v < N) & (v # j) & (role[j] = candidate) & (vf[v * T1 + term[j]] = j))
		END;
		role[j] := leader; ld[term[j]] := j; tlast[term[j]] := last[j];
		tlog[term[j] * L1 + 1] := lg[j * L1 + 1]; tlog[term[j] * L1 + 2] := lg[j * L1 + 2]
	END Win;

	PROCEDURE Request* (l: INTEGER);	(* запись клиента у лидера *)
	BEGIN
		IF F.check THEN F.Step; F.Requires((0 <= l) & (l < N) & (role[l] = leader) & (last[l] < L)) END;
		last[l] := last[l] + 1; lg[l * L1 + last[l]] := term[l]; tlog[term[l] * L1 + last[l]] := term[l]; tlast[term[l]] := last[l]
	END Request;

	PROCEDURE Replicate* (l, f: INTEGER);	(* AppendEntries лидера l узлу f (с ответом) *)
	BEGIN
		IF F.check THEN F.Step;
			F.Requires((0 <= l) & (l < N) & (0 <= f) & (f < N) & (l # f) & (role[l] = leader) & (term[f] <= term[l]))
		END;
		term[f] := term[l]; role[f] := follower;
		lg[f * L1 + 1] := lg[l * L1 + 1]; lg[f * L1 + 2] := lg[l * L1 + 2]; last[f] := last[l];
		IF commit[l] > commit[f] THEN commit[f] := commit[l]; cw[f] := cw[l] END
	END Replicate;

	PROCEDURE Append* (l, f, p: INTEGER);
	(* Код узла вместо Replicate (16.4): RaftRole.StepHigher + RaftRole.HandleAppend узла f на письме лидера l (prev = p,
		pterm = lg[l, p], записи p + 1..last[l] из журнала лидера, mcommit = commit[l]), перенесённые на массивы модели;
		цикл по записям развёрнут (L = 2), Truncate не обнуляет хвост (как в коде). Охрана — проверка prev/pterm кода и
		last[f] <= last[l] (письмо несёт весь хвост лидера). Доказано: (1) предусловие RaftRole.HandleAppend (AppendSafe
		письма) следует из SystemInv — ASSERT в начале, не допущение; (2) результат — ровно шаг Replicate (уточнение:
		ASSERT в конце); (3) SystemInv сохраняется (как у любого шага). *)
		VAR n, k, i, e, mc, lg1, lg2, last1, c1: INTEGER;
	BEGIN
		IF F.check THEN F.Step;
			F.Requires((0 <= l) & (l < N) & (0 <= f) & (f < N) & (l # f) & (role[l] = leader) & (term[f] <= term[l])
				& (0 <= p) & (p <= last[l]) & (p <= last[f]) & (lg[f * L1 + p] = lg[l * L1 + p]) & (last[f] <= last[l]))
		END;
		(* предусловие RaftRole.HandleAppend для этого письма: записи письма с индексом <= commit узла совпадают с журналом узла *)
		ASSERT(~((p < 1) & (1 <= last[l]) & (1 <= commit[f]) & (1 <= last[f])) OR (lg[f * L1 + 1] = lg[l * L1 + 1]));
		ASSERT(~((p < 2) & (2 <= last[l]) & (2 <= commit[f]) & (2 <= last[f])) OR (lg[f * L1 + 2] = lg[l * L1 + 2]));
		(* что дал бы Replicate *)
		lg1 := lg[l * L1 + 1]; lg2 := lg[l * L1 + 2]; last1 := last[l];
		IF commit[l] > commit[f] THEN c1 := commit[l] ELSE c1 := commit[f] END;
		n := last[l] - p; mc := commit[l];
		term[f] := term[l]; role[f] := follower;	(* StepHigher / HandleAppend: последователь срока лидера *)
		k := 0;
		IF k < n THEN	(* тело цикла HandleAppend, k = 0 *)
			i := p + 1 + k; e := lg[l * L1 + i];
			IF i <= last[f] THEN
				IF lg[f * L1 + i] # e THEN last[f] := i - 1; last[f] := last[f] + 1; lg[f * L1 + i] := e END
			ELSE last[f] := last[f] + 1; lg[f * L1 + i] := e
			END;
			k := k + 1
		END;
		IF k < n THEN	(* k = 1 *)
			i := p + 1 + k; e := lg[l * L1 + i];
			IF i <= last[f] THEN
				IF lg[f * L1 + i] # e THEN last[f] := i - 1; last[f] := last[f] + 1; lg[f * L1 + i] := e END
			ELSE last[f] := last[f] + 1; lg[f * L1 + i] := e
			END;
			k := k + 1
		END;
		IF mc < p + n THEN i := mc ELSE i := p + n END;
		IF i > commit[f] THEN commit[f] := i; cw[f] := cw[l] END;
		(* уточнение: состояние после кода — состояние после Replicate(l, f) *)
		ASSERT((lg[f * L1 + 1] = lg1) & (lg[f * L1 + 2] = lg2) & (last[f] = last1) & (commit[f] = c1))
	END Append;

	PROCEDURE Commit* (l, k, f: INTEGER);	(* лидер l фиксирует запись k своего срока, она есть и у f *)
	BEGIN
		IF F.check THEN F.Step;
			F.Requires((0 <= l) & (l < N) & (0 <= f) & (f < N) & (l # f) & (role[l] = leader) & (term[f] = term[l])
				& (1 <= k) & (k <= last[l]) & (cm[term[l]] < k) & (lg[l * L1 + k] = term[l]) & (k <= last[f]) & (lg[f * L1 + k] = term[l]))
		END;
		cm[term[l]] := k; ack[term[l]] := f;
		IF k > commit[l] THEN commit[l] := k; cw[l] := term[l] END
	END Commit;

BEGIN
	IF F.check THEN
		F.SystemState("term, role, last, commit, cw, lg, vf, ld, tlast, cm, ack, tlog");
		(* gen: begin *)
		F.SystemInv((* Ranges *)
			((0 <= term[0]) & (term[0] <= MT) & (0 <= role[0]) & (role[0] <= leader) & (0 <= commit[0]) & (commit[0] <= last[0]) & (last[0] <= L) & (0 <= cw[0]) & (cw[0] <= term[0]) & (lg[0] = 0)) &
			((0 <= term[1]) & (term[1] <= MT) & (0 <= role[1]) & (role[1] <= leader) & (0 <= commit[1]) & (commit[1] <= last[1]) & (last[1] <= L) & (0 <= cw[1]) & (cw[1] <= term[1]) & (lg[3] = 0)) &
			((0 <= term[2]) & (term[2] <= MT) & (0 <= role[2]) & (role[2] <= leader) & (0 <= commit[2]) & (commit[2] <= last[2]) & (last[2] <= L) & (0 <= cw[2]) & (cw[2] <= term[2]) & (lg[6] = 0)) &
			((0 <= lg[1]) & (lg[1] <= term[0]) & (~(1 > last[0]) OR (lg[1] = 0))) &
			((0 <= lg[2]) & (lg[2] <= term[0]) & (~(2 > last[0]) OR (lg[2] = 0))) &
			((0 <= lg[4]) & (lg[4] <= term[1]) & (~(1 > last[1]) OR (lg[4] = 0))) &
			((0 <= lg[5]) & (lg[5] <= term[1]) & (~(2 > last[1]) OR (lg[5] = 0))) &
			((0 <= lg[7]) & (lg[7] <= term[2]) & (~(1 > last[2]) OR (lg[7] = 0))) &
			((0 <= lg[8]) & (lg[8] <= term[2]) & (~(2 > last[2]) OR (lg[8] = 0))) &
			((lg[1] <= lg[2]) OR (2 > last[0])) &
			((lg[4] <= lg[5]) OR (2 > last[1])) &
			((lg[7] <= lg[8]) OR (2 > last[2])) &
			((none <= vf[0]) & (vf[0] < N)) &
			((none <= vf[1]) & (vf[1] < N)) &
			((none <= vf[2]) & (vf[2] < N)) &
			((none <= vf[3]) & (vf[3] < N)) &
			((none <= vf[4]) & (vf[4] < N)) &
			((none <= vf[5]) & (vf[5] < N)) &
			((none <= vf[6]) & (vf[6] < N)) &
			((none <= vf[7]) & (vf[7] < N)) &
			((none <= vf[8]) & (vf[8] < N)) &
			((none <= vf[9]) & (vf[9] < N)) &
			((none <= vf[10]) & (vf[10] < N)) &
			((none <= vf[11]) & (vf[11] < N)) &
			(vf[0] = none) &
			(vf[4] = none) &
			(vf[8] = none) &
			((none <= ld[1]) & (ld[1] < N) & (0 <= tlast[1]) & (tlast[1] <= L) & (0 <= cm[1]) & (cm[1] <= tlast[1]) & (none <= ack[1]) & (ack[1] < N)) &
			((none <= ld[2]) & (ld[2] < N) & (0 <= tlast[2]) & (tlast[2] <= L) & (0 <= cm[2]) & (cm[2] <= tlast[2]) & (none <= ack[2]) & (ack[2] < N)) &
			((none <= ld[3]) & (ld[3] < N) & (0 <= tlast[3]) & (tlast[3] <= L) & (0 <= cm[3]) & (cm[3] <= tlast[3]) & (none <= ack[3]) & (ack[3] < N)) &
			((ld[0] = none) & (tlast[0] = 0) & (cm[0] = 0)) &
			((0 <= tlog[4]) & (tlog[4] <= 1) & (~(1 > tlast[1]) OR (tlog[4] = 0))) &
			((0 <= tlog[5]) & (tlog[5] <= 1) & (~(2 > tlast[1]) OR (tlog[5] = 0))) &
			((0 <= tlog[7]) & (tlog[7] <= 2) & (~(1 > tlast[2]) OR (tlog[7] = 0))) &
			((0 <= tlog[8]) & (tlog[8] <= 2) & (~(2 > tlast[2]) OR (tlog[8] = 0))) &
			((0 <= tlog[10]) & (tlog[10] <= 3) & (~(1 > tlast[3]) OR (tlog[10] = 0))) &
			((0 <= tlog[11]) & (tlog[11] <= 3) & (~(2 > tlast[3]) OR (tlog[11] = 0))) &
			(tlog[0] = 0) &
			(tlog[1] = 0) &
			(tlog[2] = 0) &
			(tlog[3] = 0) &
			(tlog[6] = 0) &
			(tlog[9] = 0) &
			((tlog[4] <= tlog[5]) OR (2 > tlast[1])) &
			((tlog[7] <= tlog[8]) OR (2 > tlast[2])) &
			((tlog[10] <= tlog[11]) OR (2 > tlast[3])) &
			((~(ld[1] = none) OR (tlast[1] = 0))) &
			((~(ld[2] = none) OR (tlast[2] = 0))) &
			((~(ld[3] = none) OR (tlast[3] = 0))));
		F.SystemInv((* Votes *)
			((~(vf[1] # none) OR ((1 <= term[0]) & (term[vf[1]] >= 1)))) &
			((~(vf[2] # none) OR ((2 <= term[0]) & (term[vf[2]] >= 2)))) &
			((~(vf[3] # none) OR ((3 <= term[0]) & (term[vf[3]] >= 3)))) &
			((~(vf[5] # none) OR ((1 <= term[1]) & (term[vf[5]] >= 1)))) &
			((~(vf[6] # none) OR ((2 <= term[1]) & (term[vf[6]] >= 2)))) &
			((~(vf[7] # none) OR ((3 <= term[1]) & (term[vf[7]] >= 3)))) &
			((~(vf[9] # none) OR ((1 <= term[2]) & (term[vf[9]] >= 1)))) &
			((~(vf[10] # none) OR ((2 <= term[2]) & (term[vf[10]] >= 2)))) &
			((~(vf[11] # none) OR ((3 <= term[2]) & (term[vf[11]] >= 3)))) &
			((~(role[0] # follower) OR ((term[0] >= 1) & (vf[(0) * T1 + term[0]] = 0)))) &
			((~(role[1] # follower) OR ((term[1] >= 1) & (vf[(1) * T1 + term[1]] = 1)))) &
			((~(role[2] # follower) OR ((term[2] >= 1) & (vf[(2) * T1 + term[2]] = 2)))) &
			((~(role[0] = candidate) OR (ld[term[0]] # 0))) &
			((~(role[1] = candidate) OR (ld[term[1]] # 1))) &
			((~(role[2] = candidate) OR (ld[term[2]] # 2))) &
			((~(role[0] = leader) OR (ld[term[0]] = 0))) &
			((~(role[1] = leader) OR (ld[term[1]] = 1))) &
			((~(role[2] = leader) OR (ld[term[2]] = 2))) &
			((~(ld[1] = 0) OR ((vf[1] = 0) & ((vf[5] = 0) OR (vf[9] = 0)) & (term[0] >= 1) & (~(term[0] = 1) OR (role[0] = leader))))) &
			((~(ld[1] = 1) OR ((vf[5] = 1) & ((vf[1] = 1) OR (vf[9] = 1)) & (term[1] >= 1) & (~(term[1] = 1) OR (role[1] = leader))))) &
			((~(ld[1] = 2) OR ((vf[9] = 2) & ((vf[1] = 2) OR (vf[5] = 2)) & (term[2] >= 1) & (~(term[2] = 1) OR (role[2] = leader))))) &
			((~(ld[2] = 0) OR ((vf[2] = 0) & ((vf[6] = 0) OR (vf[10] = 0)) & (term[0] >= 2) & (~(term[0] = 2) OR (role[0] = leader))))) &
			((~(ld[2] = 1) OR ((vf[6] = 1) & ((vf[2] = 1) OR (vf[10] = 1)) & (term[1] >= 2) & (~(term[1] = 2) OR (role[1] = leader))))) &
			((~(ld[2] = 2) OR ((vf[10] = 2) & ((vf[2] = 2) OR (vf[6] = 2)) & (term[2] >= 2) & (~(term[2] = 2) OR (role[2] = leader))))) &
			((~(ld[3] = 0) OR ((vf[3] = 0) & ((vf[7] = 0) OR (vf[11] = 0)) & (term[0] >= 3) & (~(term[0] = 3) OR (role[0] = leader))))) &
			((~(ld[3] = 1) OR ((vf[7] = 1) & ((vf[3] = 1) OR (vf[11] = 1)) & (term[1] >= 3) & (~(term[1] = 3) OR (role[1] = leader))))) &
			((~(ld[3] = 2) OR ((vf[11] = 2) & ((vf[3] = 2) OR (vf[7] = 2)) & (term[2] >= 3) & (~(term[2] = 3) OR (role[2] = leader))))));
		F.SystemInv((* ElectionSafety *)
			((~((role[0] = leader) & (role[1] = leader)) OR (term[0] # term[1]))) &
			((~((role[0] = leader) & (role[2] = leader)) OR (term[0] # term[2]))) &
			((~((role[1] = leader) & (role[2] = leader)) OR (term[1] # term[2]))));
		F.SystemInv((* LogHistory *)
			((~(role[0] = candidate) OR (lg[1] < term[0]))) &
			((~(role[0] = candidate) OR (lg[2] < term[0]))) &
			((~(role[1] = candidate) OR (lg[4] < term[1]))) &
			((~(role[1] = candidate) OR (lg[5] < term[1]))) &
			((~(role[2] = candidate) OR (lg[7] < term[2]))) &
			((~(role[2] = candidate) OR (lg[8] < term[2]))) &
			((~(lg[1] > 0) OR ((ld[lg[1]] # none) & (1 <= tlast[lg[1]]) & (lg[1] = tlog[(lg[1]) * L1 + 1])))) &
			((~(lg[2] > 0) OR ((ld[lg[2]] # none) & (2 <= tlast[lg[2]]) & (lg[1] = tlog[(lg[2]) * L1 + 1]) & (lg[2] = tlog[(lg[2]) * L1 + 2])))) &
			((~(lg[4] > 0) OR ((ld[lg[4]] # none) & (1 <= tlast[lg[4]]) & (lg[4] = tlog[(lg[4]) * L1 + 1])))) &
			((~(lg[5] > 0) OR ((ld[lg[5]] # none) & (2 <= tlast[lg[5]]) & (lg[4] = tlog[(lg[5]) * L1 + 1]) & (lg[5] = tlog[(lg[5]) * L1 + 2])))) &
			((~(lg[7] > 0) OR ((ld[lg[7]] # none) & (1 <= tlast[lg[7]]) & (lg[7] = tlog[(lg[7]) * L1 + 1])))) &
			((~(lg[8] > 0) OR ((ld[lg[8]] # none) & (2 <= tlast[lg[8]]) & (lg[7] = tlog[(lg[8]) * L1 + 1]) & (lg[8] = tlog[(lg[8]) * L1 + 2])))) &
			((~(tlog[4] > 0) OR ((tlog[4] < 1) OR (tlog[4] = 1)))) &
			((~(tlog[5] > 0) OR ((tlog[5] < 1) OR (tlog[5] = 1)))) &
			((~(tlog[7] > 0) OR ((tlog[7] < 2) OR (tlog[7] = 2)))) &
			((~(tlog[8] > 0) OR ((tlog[8] < 2) OR (tlog[8] = 2)))) &
			((~(tlog[10] > 0) OR ((tlog[10] < 3) OR (tlog[10] = 3)))) &
			((~(tlog[11] > 0) OR ((tlog[11] < 3) OR (tlog[11] = 3)))) &
			((~((tlog[4] > 0) & (tlog[4] < 1)) OR ((ld[tlog[4]] # none) & (1 <= tlast[tlog[4]]) & (tlog[4] = tlog[(tlog[4]) * L1 + 1])))) &
			((~((tlog[5] > 0) & (tlog[5] < 1)) OR ((ld[tlog[5]] # none) & (2 <= tlast[tlog[5]]) & (tlog[4] = tlog[(tlog[5]) * L1 + 1]) & (tlog[5] = tlog[(tlog[5]) * L1 + 2])))) &
			((~((tlog[7] > 0) & (tlog[7] < 2)) OR ((ld[tlog[7]] # none) & (1 <= tlast[tlog[7]]) & (tlog[7] = tlog[(tlog[7]) * L1 + 1])))) &
			((~((tlog[8] > 0) & (tlog[8] < 2)) OR ((ld[tlog[8]] # none) & (2 <= tlast[tlog[8]]) & (tlog[7] = tlog[(tlog[8]) * L1 + 1]) & (tlog[8] = tlog[(tlog[8]) * L1 + 2])))) &
			((~((tlog[10] > 0) & (tlog[10] < 3)) OR ((ld[tlog[10]] # none) & (1 <= tlast[tlog[10]]) & (tlog[10] = tlog[(tlog[10]) * L1 + 1])))) &
			((~((tlog[11] > 0) & (tlog[11] < 3)) OR ((ld[tlog[11]] # none) & (2 <= tlast[tlog[11]]) & (tlog[10] = tlog[(tlog[11]) * L1 + 1]) & (tlog[11] = tlog[(tlog[11]) * L1 + 2])))) &
			((~(role[0] = leader) OR ((tlast[term[0]] = last[0]) & (lg[1] = tlog[(term[0]) * L1 + 1]) & (lg[2] = tlog[(term[0]) * L1 + 2])))) &
			((~(role[1] = leader) OR ((tlast[term[1]] = last[1]) & (lg[4] = tlog[(term[1]) * L1 + 1]) & (lg[5] = tlog[(term[1]) * L1 + 2])))) &
			((~(role[2] = leader) OR ((tlast[term[2]] = last[2]) & (lg[7] = tlog[(term[2]) * L1 + 1]) & (lg[8] = tlog[(term[2]) * L1 + 2])))));
		F.SystemInv((* LogMatching *)
			((~((1 <= last[0]) & (1 <= last[1]) & (lg[1] = lg[4])) OR ((lg[1] = lg[4])))) &
			((~((2 <= last[0]) & (2 <= last[1]) & (lg[2] = lg[5])) OR ((lg[1] = lg[4]) & (lg[2] = lg[5])))) &
			((~((1 <= last[0]) & (1 <= last[2]) & (lg[1] = lg[7])) OR ((lg[1] = lg[7])))) &
			((~((2 <= last[0]) & (2 <= last[2]) & (lg[2] = lg[8])) OR ((lg[1] = lg[7]) & (lg[2] = lg[8])))) &
			((~((1 <= last[1]) & (1 <= last[2]) & (lg[4] = lg[7])) OR ((lg[4] = lg[7])))) &
			((~((2 <= last[1]) & (2 <= last[2]) & (lg[5] = lg[8])) OR ((lg[4] = lg[7]) & (lg[5] = lg[8])))));
		F.SystemInv((* Committed *)
			((~(cm[1] > 0) OR ((ld[1] # none) & (ack[1] # none) & (ack[1] # ld[1]) & (tlog[1 * L1 + cm[1]] = 1) & ((term[ld[1]] >= 1) & (last[ld[1]] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(ld[1]) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(ld[1]) * L1 + 2] = tlog[(1) * L1 + 2])))) & ((term[ack[1]] >= 1) & (last[ack[1]] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(ack[1]) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(ack[1]) * L1 + 2] = tlog[(1) * L1 + 2]))))))) &
			((~(cm[2] > 0) OR ((ld[2] # none) & (ack[2] # none) & (ack[2] # ld[2]) & (tlog[2 * L1 + cm[2]] = 2) & ((term[ld[2]] >= 2) & (last[ld[2]] >= cm[2]) & ((~(1 <= cm[2]) OR (lg[(ld[2]) * L1 + 1] = tlog[(2) * L1 + 1]))) & ((~(2 <= cm[2]) OR (lg[(ld[2]) * L1 + 2] = tlog[(2) * L1 + 2])))) & ((term[ack[2]] >= 2) & (last[ack[2]] >= cm[2]) & ((~(1 <= cm[2]) OR (lg[(ack[2]) * L1 + 1] = tlog[(2) * L1 + 1]))) & ((~(2 <= cm[2]) OR (lg[(ack[2]) * L1 + 2] = tlog[(2) * L1 + 2]))))))) &
			((~(cm[3] > 0) OR ((ld[3] # none) & (ack[3] # none) & (ack[3] # ld[3]) & (tlog[3 * L1 + cm[3]] = 3) & ((term[ld[3]] >= 3) & (last[ld[3]] >= cm[3]) & ((~(1 <= cm[3]) OR (lg[(ld[3]) * L1 + 1] = tlog[(3) * L1 + 1]))) & ((~(2 <= cm[3]) OR (lg[(ld[3]) * L1 + 2] = tlog[(3) * L1 + 2])))) & ((term[ack[3]] >= 3) & (last[ack[3]] >= cm[3]) & ((~(1 <= cm[3]) OR (lg[(ack[3]) * L1 + 1] = tlog[(3) * L1 + 1]))) & ((~(2 <= cm[3]) OR (lg[(ack[3]) * L1 + 2] = tlog[(3) * L1 + 2]))))))) &
			((~((ld[2] # none) & (cm[1] > 0)) OR ((tlast[2] >= cm[1]) & ((~(1 <= cm[1]) OR (tlog[7] = tlog[4]))) & ((~(2 <= cm[1]) OR (tlog[8] = tlog[5])))))) &
			((~((ld[3] # none) & (cm[1] > 0)) OR ((tlast[3] >= cm[1]) & ((~(1 <= cm[1]) OR (tlog[10] = tlog[4]))) & ((~(2 <= cm[1]) OR (tlog[11] = tlog[5])))))) &
			((~((ld[3] # none) & (cm[2] > 0)) OR ((tlast[3] >= cm[2]) & ((~(1 <= cm[2]) OR (tlog[10] = tlog[7]))) & ((~(2 <= cm[2]) OR (tlog[11] = tlog[8])))))) &
			((~((vf[2] = 1) & (role[1] = candidate) & (term[1] = 2) & (cm[1] > 0) & ((ld[1] = 0) OR (ack[1] = 0))) OR ((last[1] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(1) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(1) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[3] = 1) & (role[1] = candidate) & (term[1] = 3) & (cm[1] > 0) & ((ld[1] = 0) OR (ack[1] = 0))) OR ((last[1] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(1) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(1) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[3] = 1) & (role[1] = candidate) & (term[1] = 3) & (cm[2] > 0) & ((ld[2] = 0) OR (ack[2] = 0))) OR ((last[1] >= cm[2]) & ((~(1 <= cm[2]) OR (lg[(1) * L1 + 1] = tlog[(2) * L1 + 1]))) & ((~(2 <= cm[2]) OR (lg[(1) * L1 + 2] = tlog[(2) * L1 + 2])))))) &
			((~((vf[2] = 2) & (role[2] = candidate) & (term[2] = 2) & (cm[1] > 0) & ((ld[1] = 0) OR (ack[1] = 0))) OR ((last[2] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(2) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(2) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[3] = 2) & (role[2] = candidate) & (term[2] = 3) & (cm[1] > 0) & ((ld[1] = 0) OR (ack[1] = 0))) OR ((last[2] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(2) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(2) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[3] = 2) & (role[2] = candidate) & (term[2] = 3) & (cm[2] > 0) & ((ld[2] = 0) OR (ack[2] = 0))) OR ((last[2] >= cm[2]) & ((~(1 <= cm[2]) OR (lg[(2) * L1 + 1] = tlog[(2) * L1 + 1]))) & ((~(2 <= cm[2]) OR (lg[(2) * L1 + 2] = tlog[(2) * L1 + 2])))))) &
			((~((vf[6] = 0) & (role[0] = candidate) & (term[0] = 2) & (cm[1] > 0) & ((ld[1] = 1) OR (ack[1] = 1))) OR ((last[0] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(0) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(0) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[7] = 0) & (role[0] = candidate) & (term[0] = 3) & (cm[1] > 0) & ((ld[1] = 1) OR (ack[1] = 1))) OR ((last[0] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(0) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(0) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[7] = 0) & (role[0] = candidate) & (term[0] = 3) & (cm[2] > 0) & ((ld[2] = 1) OR (ack[2] = 1))) OR ((last[0] >= cm[2]) & ((~(1 <= cm[2]) OR (lg[(0) * L1 + 1] = tlog[(2) * L1 + 1]))) & ((~(2 <= cm[2]) OR (lg[(0) * L1 + 2] = tlog[(2) * L1 + 2])))))) &
			((~((vf[6] = 2) & (role[2] = candidate) & (term[2] = 2) & (cm[1] > 0) & ((ld[1] = 1) OR (ack[1] = 1))) OR ((last[2] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(2) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(2) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[7] = 2) & (role[2] = candidate) & (term[2] = 3) & (cm[1] > 0) & ((ld[1] = 1) OR (ack[1] = 1))) OR ((last[2] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(2) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(2) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[7] = 2) & (role[2] = candidate) & (term[2] = 3) & (cm[2] > 0) & ((ld[2] = 1) OR (ack[2] = 1))) OR ((last[2] >= cm[2]) & ((~(1 <= cm[2]) OR (lg[(2) * L1 + 1] = tlog[(2) * L1 + 1]))) & ((~(2 <= cm[2]) OR (lg[(2) * L1 + 2] = tlog[(2) * L1 + 2])))))) &
			((~((vf[10] = 0) & (role[0] = candidate) & (term[0] = 2) & (cm[1] > 0) & ((ld[1] = 2) OR (ack[1] = 2))) OR ((last[0] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(0) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(0) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[11] = 0) & (role[0] = candidate) & (term[0] = 3) & (cm[1] > 0) & ((ld[1] = 2) OR (ack[1] = 2))) OR ((last[0] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(0) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(0) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[11] = 0) & (role[0] = candidate) & (term[0] = 3) & (cm[2] > 0) & ((ld[2] = 2) OR (ack[2] = 2))) OR ((last[0] >= cm[2]) & ((~(1 <= cm[2]) OR (lg[(0) * L1 + 1] = tlog[(2) * L1 + 1]))) & ((~(2 <= cm[2]) OR (lg[(0) * L1 + 2] = tlog[(2) * L1 + 2])))))) &
			((~((vf[10] = 1) & (role[1] = candidate) & (term[1] = 2) & (cm[1] > 0) & ((ld[1] = 2) OR (ack[1] = 2))) OR ((last[1] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(1) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(1) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[11] = 1) & (role[1] = candidate) & (term[1] = 3) & (cm[1] > 0) & ((ld[1] = 2) OR (ack[1] = 2))) OR ((last[1] >= cm[1]) & ((~(1 <= cm[1]) OR (lg[(1) * L1 + 1] = tlog[(1) * L1 + 1]))) & ((~(2 <= cm[1]) OR (lg[(1) * L1 + 2] = tlog[(1) * L1 + 2])))))) &
			((~((vf[11] = 1) & (role[1] = candidate) & (term[1] = 3) & (cm[2] > 0) & ((ld[2] = 2) OR (ack[2] = 2))) OR ((last[1] >= cm[2]) & ((~(1 <= cm[2]) OR (lg[(1) * L1 + 1] = tlog[(2) * L1 + 1]))) & ((~(2 <= cm[2]) OR (lg[(1) * L1 + 2] = tlog[(2) * L1 + 2])))))) &
			((commit[0] <= cm[cw[0]]) & ((~(1 <= commit[0]) OR (lg[(0) * L1 + 1] = tlog[(cw[0]) * L1 + 1]))) & ((~(2 <= commit[0]) OR (lg[(0) * L1 + 2] = tlog[(cw[0]) * L1 + 2])))) &
			((commit[1] <= cm[cw[1]]) & ((~(1 <= commit[1]) OR (lg[(1) * L1 + 1] = tlog[(cw[1]) * L1 + 1]))) & ((~(2 <= commit[1]) OR (lg[(1) * L1 + 2] = tlog[(cw[1]) * L1 + 2])))) &
			((commit[2] <= cm[cw[2]]) & ((~(1 <= commit[2]) OR (lg[(2) * L1 + 1] = tlog[(cw[2]) * L1 + 1]))) & ((~(2 <= commit[2]) OR (lg[(2) * L1 + 2] = tlog[(cw[2]) * L1 + 2])))));
		F.SystemInv((* AppendSafe *)
			((~((role[0] = leader) & (term[1] <= term[0])) OR ((commit[1] <= last[0]) & ((~(1 <= commit[1]) OR (lg[4] = lg[1]))) & ((~(2 <= commit[1]) OR (lg[5] = lg[2])))))) &
			((~((role[0] = leader) & (term[2] <= term[0])) OR ((commit[2] <= last[0]) & ((~(1 <= commit[2]) OR (lg[7] = lg[1]))) & ((~(2 <= commit[2]) OR (lg[8] = lg[2])))))) &
			((~((role[1] = leader) & (term[0] <= term[1])) OR ((commit[0] <= last[1]) & ((~(1 <= commit[0]) OR (lg[1] = lg[4]))) & ((~(2 <= commit[0]) OR (lg[2] = lg[5])))))) &
			((~((role[1] = leader) & (term[2] <= term[1])) OR ((commit[2] <= last[1]) & ((~(1 <= commit[2]) OR (lg[7] = lg[4]))) & ((~(2 <= commit[2]) OR (lg[8] = lg[5])))))) &
			((~((role[2] = leader) & (term[0] <= term[2])) OR ((commit[0] <= last[2]) & ((~(1 <= commit[0]) OR (lg[1] = lg[7]))) & ((~(2 <= commit[0]) OR (lg[2] = lg[8])))))) &
			((~((role[2] = leader) & (term[1] <= term[2])) OR ((commit[1] <= last[2]) & ((~(1 <= commit[1]) OR (lg[4] = lg[7]))) & ((~(2 <= commit[1]) OR (lg[5] = lg[8])))))));
		(* gen: end *)
	END;
	(* gen: begin *)
	term[0] := 0; term[1] := 0; term[2] := 0;
	role[0] := follower; role[1] := follower; role[2] := follower;
	last[0] := 0; last[1] := 0; last[2] := 0;
	commit[0] := 0; commit[1] := 0; commit[2] := 0;
	cw[0] := 0; cw[1] := 0; cw[2] := 0;
	lg[0] := 0; lg[1] := 0; lg[2] := 0; lg[3] := 0; lg[4] := 0; lg[5] := 0; lg[6] := 0; lg[7] := 0; lg[8] := 0;
	vf[0] := none; vf[1] := none; vf[2] := none; vf[3] := none; vf[4] := none; vf[5] := none; vf[6] := none; vf[7] := none; vf[8] := none; vf[9] := none; vf[10] := none; vf[11] := none;
	ld[0] := none; ld[1] := none; ld[2] := none; ld[3] := none;
	tlast[0] := 0; tlast[1] := 0; tlast[2] := 0; tlast[3] := 0;
	cm[0] := 0; cm[1] := 0; cm[2] := 0; cm[3] := 0;
	ack[0] := none; ack[1] := none; ack[2] := none; ack[3] := none;
	tlog[0] := 0; tlog[1] := 0; tlog[2] := 0; tlog[3] := 0; tlog[4] := 0; tlog[5] := 0; tlog[6] := 0; tlog[7] := 0; tlog[8] := 0; tlog[9] := 0; tlog[10] := 0; tlog[11] := 0;
	(* gen: end *)
END RaftCluster.
