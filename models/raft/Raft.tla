-------------------------------- MODULE Raft --------------------------------
(***************************************************************************)
(* Raft as implemented by RaftCore in active_bb (Raft/ModActive/Core.cp,   *)
(* driven by RaftVNode.Pump, persisted by RaftKvStorage).                  *)
(*                                                                         *)
(* Written from scratch for oberon-solver.  The overall shape (one         *)
(* variable per server field, a message set, a ghost record of committed   *)
(* entries) follows the structure of Diego Ongaro's raft.tla, but the      *)
(* actions follow the code, not the paper.  See README.md for the          *)
(* action <-> procedure table and the list of deviations from the paper.   *)
(*                                                                         *)
(* Abstractions (all of them over-approximate the code, so safety results  *)
(* carry over to the code within the bounds):                              *)
(*  - time: every clock-guarded step (election timeout, CheckQuorum step-  *)
(*    down, expiry of the "heard the leader recently" flag) may happen at  *)
(*    any moment;                                                          *)
(*  - network: a message, once sent, stays in `net` forever and may be     *)
(*    received any number of times in any order (loss = never received);   *)
(*  - one input + the whole Ready loop of RaftVNode.Pump (save, send,      *)
(*    Advance) is one atomic step: the node takes no new input before      *)
(*    Advance, and a crash before the save loses the input together with   *)
(*    its replies (syncFirst), which is the same as the input never        *)
(*    arriving;                                                            *)
(*  - follow-up steps that the code runs right after an input              *)
(*    (BecomeLeader after the last vote, Campaign after the last pre-vote, *)
(*    MaybeCommit, MaybePromote, SendAppend after a reply) are separate    *)
(*    actions that may be delayed;                                         *)
(*  - snapshots: the snapshot of index k is the log prefix 1..k itself     *)
(*    (the state machine is a function of it), and logs keep that prefix;  *)
(*    entries below snapIdx are never read by the actions.                 *)
(***************************************************************************)
EXTENDS Naturals, Sequences, FiniteSets, TLC

CONSTANTS
    Server,         \* set of node ids (model values)
    Nil,            \* "none": no vote, no node
    InitVoters,     \* initial configuration (RaftCore.New: voters 0..n-1)
    MaxTerm,        \* bound on terms
    MaxLog,         \* bound on log length
    Batch,          \* entries per AppendEntries (RaftCore.SetBatch)
    Membership,     \* TRUE: AddServer/RemoveServer/MaybePromote enabled
    Snapshots,      \* TRUE: Compact and InstallSnapshot enabled
    Restarts,       \* TRUE: crash/restart enabled
    MaxMsgs,        \* state constraint on |net|
    Compactors,     \* servers that may Compact (Server; guided configs: the leader only)
    OldCommitRule   \* TRUE: HandleAppend before active_bb 19f79a4a (commit could decrease)

Follower == "F"  PreCandidate == "PC"  Candidate == "C"  Leader == "L"

VARIABLES
    term, vote, role,
    leaderOK,       \* nd.leader # none
    heard,          \* nd.leaderElapsed < nd.timeout
    log,            \* full log (prefix 1..snapIdx stands for the snapshot)
    commit, applied, snapIdx,
    voters, learners, snapV, snapL, confIndex, confDirty,
    votes, preVotes, nextI, matchI,
    net,
    elected,        \* ghost: {<<term, server>>} at BecomeLeader
    committedG      \* ghost: {<<index, entry, term>>} at leader commit

serverVars == <<term, vote, role, leaderOK, heard>>
logVars    == <<log, commit, applied, snapIdx>>
confVars   == <<voters, learners, snapV, snapL, confIndex, confDirty>>
candVars   == <<votes, preVotes>>
leadVars   == <<nextI, matchI>>
ghostVars  == <<elected, committedG>>
vars == <<serverVars, logVars, confVars, candVars, leadVars, net, ghostVars>>

-----------------------------------------------------------------------------
Min(a, b) == IF a < b THEN a ELSE b
Max(a, b) == IF a > b THEN a ELSE b
MaxOf(S)  == CHOOSE x \in S : \A y \in S : y <= x

Entry(t, k, n) == [term |-> t, kind |-> k, node |-> n]
IsConf(e) == e.kind # "N"

TermAt(lg, n) == IF n = 0 THEN 0 ELSE lg[n].term
LastTerm(lg) == TermAt(lg, Len(lg))

\* ApplyTo
ApplyE(vl, e) ==
    CASE e.kind = "AddL" -> <<vl[1] \ {e.node}, vl[2] \cup {e.node}>>
      [] e.kind = "AddV" -> <<vl[1] \cup {e.node}, vl[2] \ {e.node}>>
      [] e.kind = "Rem"  -> <<vl[1] \ {e.node}, vl[2] \ {e.node}>>
      [] OTHER           -> vl

RECURSIVE Fold(_, _, _, _)
Fold(lg, lo, hi, vl) == IF lo > hi THEN vl ELSE Fold(lg, lo + 1, hi, ApplyE(vl, lg[lo]))

LastConf(lg, si) == MaxOf({n \in (si + 1)..Len(lg) : IsConf(lg[n])} \cup {si})

\* Rebuild: snapshot configuration plus committed configuration entries
RebuildVL(lg, cm, si, sv, sl) == Fold(lg, si + 1, Min(cm, Len(lg)), <<sv, sl>>)

Majority(vs) == IF vs = {} THEN 1 ELSE Cardinality(vs) \div 2 + 1

Member(i, p) == p \in voters[i] \cup learners[i]

UpToDate(i, mIdx, mLterm) ==
    \/ mLterm > LastTerm(log[i])
    \/ mLterm = LastTerm(log[i]) /\ mIdx >= Len(log[i])

InLease(i) == role[i] = Leader \/ (leaderOK[i] /\ heard[i])

Msg(type, from, to, t) ==
    [type |-> type, from |-> from, to |-> to, term |-> t, idx |-> 0, lterm |-> 0,
     ents |-> <<>>, commit |-> 0, ok |-> FALSE, match |-> 0, snap |-> <<>>,
     sv |-> {}, sl |-> {}]

Send(ms) == net' = net \cup ms

-----------------------------------------------------------------------------
Init ==
    /\ term = [i \in Server |-> 0]
    /\ vote = [i \in Server |-> Nil]
    /\ role = [i \in Server |-> Follower]
    /\ leaderOK = [i \in Server |-> FALSE]
    /\ heard = [i \in Server |-> FALSE]
    /\ log = [i \in Server |-> <<>>]
    /\ commit = [i \in Server |-> 0]
    /\ applied = [i \in Server |-> 0]
    /\ snapIdx = [i \in Server |-> 0]
    /\ voters = [i \in Server |-> InitVoters]
    /\ learners = [i \in Server |-> {}]
    /\ snapV = [i \in Server |-> InitVoters]
    /\ snapL = [i \in Server |-> {}]
    /\ confIndex = [i \in Server |-> 0]
    /\ confDirty = [i \in Server |-> FALSE]
    /\ votes = [i \in Server |-> {}]
    /\ preVotes = [i \in Server |-> {}]
    /\ nextI = [i \in Server |-> [p \in Server |-> 1]]
    /\ matchI = [i \in Server |-> [p \in Server |-> 0]]
    /\ net = {}
    /\ elected = {}
    /\ committedG = {}

-----------------------------------------------------------------------------
(* Tick of a non-leader with elapsed >= timeout: StartPreVote (Core.cp 436) *)
Timeout(i) ==
    /\ role[i] # Leader
    /\ i \in voters[i]
    /\ term[i] < MaxTerm
    /\ role' = [role EXCEPT ![i] = PreCandidate]
    /\ leaderOK' = [leaderOK EXCEPT ![i] = FALSE]
    /\ preVotes' = [preVotes EXCEPT ![i] = {i}]
    /\ Send({[Msg("PreVoteReq", i, p, term[i] + 1) EXCEPT
                 !.idx = Len(log[i]), !.lterm = LastTerm(log[i])] :
             p \in voters[i] \ {i}})
    /\ UNCHANGED <<term, vote, heard, logVars, confVars, votes, leadVars, ghostVars>>

(* Campaign (Core.cp 417), entered from HandlePreVoteResp / StartPreVote *)
Campaign(i) ==
    /\ role[i] = PreCandidate
    /\ i \in voters[i]
    /\ Cardinality(preVotes[i] \cap voters[i]) >= Majority(voters[i])
    /\ term[i] < MaxTerm
    /\ term' = [term EXCEPT ![i] = term[i] + 1]
    /\ vote' = [vote EXCEPT ![i] = i]
    /\ role' = [role EXCEPT ![i] = Candidate]
    /\ leaderOK' = [leaderOK EXCEPT ![i] = FALSE]
    /\ preVotes' = [preVotes EXCEPT ![i] = {}]
    /\ votes' = [votes EXCEPT ![i] = {i}]
    /\ Send({[Msg("VoteReq", i, p, term[i] + 1) EXCEPT
                 !.idx = Len(log[i]), !.lterm = LastTerm(log[i])] :
             p \in voters[i] \ {i}})
    /\ UNCHANGED <<heard, logVars, confVars, leadVars, ghostVars>>

(* BecomeLeader (Core.cp 404), entered from voteResp in Step (Core.cp 697) *)
BecomeLeader(i) ==
    /\ role[i] = Candidate
    /\ i \in voters[i]
    /\ Cardinality(votes[i] \cap voters[i]) >= Majority(voters[i])
    /\ Len(log[i]) < MaxLog
    /\ role' = [role EXCEPT ![i] = Leader]
    /\ leaderOK' = [leaderOK EXCEPT ![i] = TRUE]
    /\ heard' = [heard EXCEPT ![i] = TRUE]
    /\ nextI' = [nextI EXCEPT ![i] = [p \in Server |-> Len(log[i]) + 1]]
    /\ matchI' = [matchI EXCEPT ![i] = [p \in Server |-> 0]]
    /\ log' = [log EXCEPT ![i] = Append(log[i], Entry(term[i], "N", Nil))]
    /\ elected' = elected \cup {<<term[i], i>>}
    /\ UNCHANGED <<term, vote, commit, applied, snapIdx, confVars, candVars, net, committedG>>

(* Propose (Core.cp 491) *)
Propose(i) ==
    /\ role[i] = Leader
    /\ Len(log[i]) < MaxLog
    /\ log' = [log EXCEPT ![i] = Append(log[i], Entry(term[i], "N", Nil))]
    /\ UNCHANGED <<serverVars, commit, applied, snapIdx, confVars, candVars, leadVars, net, ghostVars>>

(* SendAppend (Core.cp 328): one AppendEntries or InstallSnapshot to p.
   Broadcast sends to members only; the follow-up SendAppend in
   HandleAppendResp goes to whoever answered in this term, even a node that is
   no longer a member (found by trace validation, Raft_devSim seed 5, RunM) *)
LeaderSend(i, p) ==
    /\ role[i] = Leader
    /\ p # i
    /\ \/ Member(i, p)
       \/ \E m \in net : m.type = "AppResp" /\ m.from = p /\ m.to = i /\ m.term = term[i]
    /\ LET prev == nextI[i][p] - 1 IN
       IF prev < snapIdx[i]
       THEN /\ Snapshots
            /\ Send({[Msg("SnapReq", i, p, term[i]) EXCEPT
                        !.idx = snapIdx[i], !.lterm = TermAt(log[i], snapIdx[i]),
                        !.snap = SubSeq(log[i], 1, snapIdx[i]), !.commit = commit[i],
                        !.sv = snapV[i], !.sl = snapL[i]]})
            /\ nextI' = [nextI EXCEPT ![i][p] = snapIdx[i] + 1]
       ELSE LET cnt == Min(Len(log[i]) - prev, Batch) IN
            /\ Send({[Msg("AppReq", i, p, term[i]) EXCEPT
                        !.idx = prev, !.lterm = TermAt(log[i], prev), !.commit = commit[i],
                        !.ents = SubSeq(log[i], prev + 1, prev + cnt)]})
            /\ nextI' = [nextI EXCEPT ![i][p] = prev + cnt + 1]
    /\ UNCHANGED <<serverVars, logVars, confVars, candVars, matchI, ghostVars>>

(* AfterCommit (Core.cp 363): incremental, NOT a Rebuild *)
AfterCommitVL(i, lg, old, new, vl) ==
    Fold(lg, Max(old, snapIdx[i]) + 1, Min(new, Len(lg)), vl)

(* MaybeCommit (Core.cp 381), called from HandleAppendResp and Advance *)
LeaderCommit(i) ==
    /\ role[i] = Leader
    /\ LET Agree(n) == {p \in voters[i] : IF p = i THEN Len(log[i]) >= n ELSE matchI[i][p] >= n}
           Ok == {n \in (commit[i] + 1)..Len(log[i]) :
                    /\ log[i][n].term = term[i]
                    /\ Cardinality(Agree(n)) >= Majority(voters[i])}
       IN /\ Ok # {}
          /\ LET n == MaxOf(Ok)
                 vl == AfterCommitVL(i, log[i], commit[i], n, <<voters[i], learners[i]>>)
                 removed == i \notin vl[1]
             IN /\ commit' = [commit EXCEPT ![i] = n]
                /\ applied' = [applied EXCEPT ![i] = Max(applied[i], n)]
                /\ voters' = [voters EXCEPT ![i] = vl[1]]
                /\ learners' = [learners EXCEPT ![i] = vl[2]]
                /\ confDirty' = [confDirty EXCEPT ![i] = confIndex[i] > n]
                /\ committedG' = committedG \cup
                      {<<k, log[i][k], term[i]>> : k \in (commit[i] + 1)..n}
                /\ IF removed
                   THEN /\ role' = [role EXCEPT ![i] = Follower]
                        /\ leaderOK' = [leaderOK EXCEPT ![i] = FALSE]
                        /\ preVotes' = [preVotes EXCEPT ![i] = {}]
                   ELSE UNCHANGED <<role, leaderOK, preVotes>>
    /\ UNCHANGED <<term, vote, heard, log, snapIdx, snapV, snapL, confIndex, votes,
                   leadVars, net, elected>>

(* CheckQuorum (Core.cp 454): may fire whenever the clock allows *)
StepDown(i) ==
    /\ role[i] = Leader
    /\ role' = [role EXCEPT ![i] = Follower]
    /\ leaderOK' = [leaderOK EXCEPT ![i] = FALSE]
    /\ preVotes' = [preVotes EXCEPT ![i] = {}]
    /\ UNCHANGED <<term, vote, heard, logVars, confVars, votes, leadVars, net, ghostVars>>

(* leaderElapsed reaches timeout *)
Expire(i) ==
    /\ heard[i]
    /\ role[i] # Leader
    /\ heard' = [heard EXCEPT ![i] = FALSE]
    /\ UNCHANGED <<term, vote, role, leaderOK, logVars, confVars, candVars, leadVars, net, ghostVars>>

(* CanChange (Core.cp 739) *)
CanChange(i) ==
    /\ role[i] = Leader
    /\ ~confDirty[i]
    /\ commit[i] >= snapIdx[i]
    /\ TermAt(log[i], commit[i]) = term[i]

AppendConf(i, kind, id) ==
    /\ Len(log[i]) < MaxLog
    /\ log' = [log EXCEPT ![i] = Append(log[i], Entry(term[i], kind, id))]
    /\ confIndex' = [confIndex EXCEPT ![i] = Len(log[i]) + 1]
    /\ confDirty' = [confDirty EXCEPT ![i] = TRUE]
    /\ UNCHANGED <<serverVars, commit, applied, snapIdx, voters, learners, snapV, snapL,
                   candVars, leadVars, net, ghostVars>>

(* AddServer (Core.cp 762) *)
AddServer(i, id) ==
    /\ Membership
    /\ CanChange(i)
    /\ id \notin voters[i] \cup learners[i]
    /\ AppendConf(i, "AddL", id)

(* RemoveServer (Core.cp 776) *)
RemoveServer(i, id) ==
    /\ Membership
    /\ CanChange(i)
    /\ id \in voters[i] \cup learners[i]
    /\ ~(id \in voters[i] /\ Cardinality(voters[i]) <= 1)
    /\ AppendConf(i, "Rem", id)

(* MaybePromote (Core.cp 788), from Advance *)
Promote(i, id) ==
    /\ Membership
    /\ CanChange(i)
    /\ id \in learners[i]
    /\ matchI[i][id] >= commit[i]
    /\ AppendConf(i, "AddV", id)

(* Compact (Core.cp 633) as RaftVNode.Pump calls it: at applied = commit *)
Compact(i) ==
    /\ Snapshots
    /\ i \in Compactors
    /\ applied[i] = commit[i]
    /\ commit[i] > snapIdx[i]
    /\ LET k == commit[i]
           svl == Fold(log[i], snapIdx[i] + 1, k, <<snapV[i], snapL[i]>>)
           vl == RebuildVL(log[i], commit[i], k, svl[1], svl[2])
       IN /\ snapIdx' = [snapIdx EXCEPT ![i] = k]
          /\ snapV' = [snapV EXCEPT ![i] = svl[1]]
          /\ snapL' = [snapL EXCEPT ![i] = svl[2]]
          /\ voters' = [voters EXCEPT ![i] = vl[1]]
          /\ learners' = [learners EXCEPT ![i] = vl[2]]
          /\ confIndex' = [confIndex EXCEPT ![i] = LastConf(log[i], k)]
          /\ confDirty' = [confDirty EXCEPT ![i] = LastConf(log[i], k) > commit[i]]
    /\ UNCHANGED <<serverVars, log, commit, applied, candVars, leadVars, net, ghostVars>>

(* RaftVNode.Stop + Start: RaftKvStorage.Load, RaftCore.New, SetConfig, SetCommit *)
Restart(i) ==
    /\ Restarts
    /\ LET cm == Min(Max(commit[i], snapIdx[i]), Len(log[i]))
           vl == RebuildVL(log[i], cm, snapIdx[i], snapV[i], snapL[i])
       IN /\ commit' = [commit EXCEPT ![i] = cm]
          /\ applied' = [applied EXCEPT ![i] = cm]
          /\ voters' = [voters EXCEPT ![i] = vl[1]]
          /\ learners' = [learners EXCEPT ![i] = vl[2]]
          /\ confIndex' = [confIndex EXCEPT ![i] = LastConf(log[i], snapIdx[i])]
          /\ confDirty' = [confDirty EXCEPT ![i] = LastConf(log[i], snapIdx[i]) > cm]
    /\ role' = [role EXCEPT ![i] = Follower]
    /\ leaderOK' = [leaderOK EXCEPT ![i] = FALSE]
    /\ heard' = [heard EXCEPT ![i] = FALSE]
    /\ votes' = [votes EXCEPT ![i] = {}]
    /\ preVotes' = [preVotes EXCEPT ![i] = {}]
    /\ nextI' = [nextI EXCEPT ![i] = [p \in Server |-> 0 + 1]]
    /\ matchI' = [matchI EXCEPT ![i] = [p \in Server |-> 0]]
    /\ UNCHANGED <<term, vote, log, snapIdx, snapV, snapL, net, ghostVars>>

-----------------------------------------------------------------------------
(* Step (Core.cp 680) *)

\* HandlePreVote (Core.cp 503): no state change
RecvPreVoteReq(i, m) ==
    /\ m.type = "PreVoteReq"
    /\ Send({[Msg("PreVoteResp", i, m.from, m.term) EXCEPT
                !.ok = /\ m.term > term[i]
                       /\ UpToDate(i, m.idx, m.lterm)
                       /\ role[i] # Leader
                       /\ ~heard[i]]})
    /\ UNCHANGED <<serverVars, logVars, confVars, candVars, leadVars, ghostVars>>

\* HandlePreVoteResp (Core.cp 524)
RecvPreVoteResp(i, m) ==
    /\ m.type = "PreVoteResp"
    /\ role[i] = PreCandidate /\ m.term = term[i] + 1 /\ m.ok
    /\ m.from \notin preVotes[i]
    /\ preVotes' = [preVotes EXCEPT ![i] = preVotes[i] \cup {m.from}]
    /\ UNCHANGED <<serverVars, logVars, confVars, votes, leadVars, net, ghostVars>>

\* the rest of Step: lease drop, term adoption, then the handler.
\* t1/v1/r1/l1/p1 are the values after BecomeFollower (Core.cp 322).
RecvOther(i, m) ==
    /\ m.type \in {"VoteReq", "VoteResp", "AppReq", "SnapReq", "AppResp"}
    /\ ~(m.type = "VoteReq" /\ m.term > term[i] /\ InLease(i))
    /\ LET up == m.term > term[i]
           t1 == IF up THEN m.term ELSE term[i]
           v1 == IF up THEN Nil ELSE vote[i]
           r1 == IF up THEN Follower ELSE role[i]
           l1 == IF up THEN m.type \in {"AppReq", "SnapReq"} ELSE leaderOK[i]
           p1 == IF up THEN {} ELSE preVotes[i]
       IN
       CASE m.type = "VoteReq" ->
            \* HandleVote (Core.cp 532)
            LET grant == /\ m.term = t1
                         /\ UpToDate(i, m.idx, m.lterm)
                         /\ (v1 = Nil \/ v1 = m.from)
            IN /\ term' = [term EXCEPT ![i] = t1]
               /\ vote' = [vote EXCEPT ![i] = IF grant THEN m.from ELSE v1]
               /\ role' = [role EXCEPT ![i] = r1]
               /\ leaderOK' = [leaderOK EXCEPT ![i] = l1]
               /\ preVotes' = [preVotes EXCEPT ![i] = p1]
               /\ Send({[Msg("VoteResp", i, m.from, t1) EXCEPT !.ok = grant]})
               /\ UNCHANGED <<heard, logVars, confVars, votes, leadVars, ghostVars>>
         [] m.type = "VoteResp" ->
            /\ term' = [term EXCEPT ![i] = t1]
            /\ vote' = [vote EXCEPT ![i] = v1]
            /\ role' = [role EXCEPT ![i] = r1]
            /\ leaderOK' = [leaderOK EXCEPT ![i] = l1]
            /\ preVotes' = [preVotes EXCEPT ![i] = p1]
            /\ votes' = [votes EXCEPT ![i] =
                  IF i \in voters[i] /\ r1 = Candidate /\ m.term = t1 /\ m.ok
                  THEN votes[i] \cup {m.from} ELSE votes[i]]
            /\ UNCHANGED <<heard, logVars, confVars, leadVars, net, ghostVars>>
         [] m.type = "AppResp" ->
            \* HandleAppendResp (Core.cp 650); the follow-up SendAppend and
            \* MaybeCommit are LeaderSend / LeaderCommit
            LET handle == r1 = Leader /\ m.term = t1
                p == m.from
                mt == Max(matchI[i][p], m.match)
                nOk == IF nextI[i][p] <= mt THEN mt + 1 ELSE nextI[i][p]
                nBad == IF m.match + 1 < nextI[i][p]
                        THEN Max(m.match + 1, matchI[i][p] + 1) ELSE nextI[i][p]
            IN /\ term' = [term EXCEPT ![i] = t1]
               /\ vote' = [vote EXCEPT ![i] = v1]
               /\ role' = [role EXCEPT ![i] = r1]
               /\ leaderOK' = [leaderOK EXCEPT ![i] = l1]
               /\ preVotes' = [preVotes EXCEPT ![i] = p1]
               /\ IF handle /\ m.ok
                  THEN /\ matchI' = [matchI EXCEPT ![i][p] = mt]
                       /\ nextI' = [nextI EXCEPT ![i][p] = nOk]
                  ELSE IF handle
                  THEN /\ nextI' = [nextI EXCEPT ![i][p] = nBad]
                       /\ UNCHANGED matchI
                  ELSE UNCHANGED leadVars
               /\ UNCHANGED <<heard, logVars, confVars, votes, net, ghostVars>>
         [] m.type = "AppReq" ->
            \* HandleAppend (Core.cp 561)
            IF m.term # t1
            THEN /\ term' = [term EXCEPT ![i] = t1]
                 /\ vote' = [vote EXCEPT ![i] = v1]
                 /\ role' = [role EXCEPT ![i] = r1]
                 /\ leaderOK' = [leaderOK EXCEPT ![i] = l1]
                 /\ preVotes' = [preVotes EXCEPT ![i] = p1]
                 /\ Send({Msg("AppResp", i, m.from, t1)})
                 /\ UNCHANGED <<heard, logVars, confVars, votes, leadVars, ghostVars>>
            ELSE
            LET lg == log[i]
                si == snapIdx[i]
                skip0 == IF m.idx < si THEN Min(si - m.idx, Len(m.ents)) ELSE 0
                cnt == Len(m.ents) - skip0
                prev == IF m.idx < si THEN si ELSE m.idx
                pterm == IF m.idx < si THEN TermAt(lg, si) ELSE m.lterm
                ents == SubSeq(m.ents, skip0 + 1, skip0 + cnt)
                reject == prev > Len(lg) \/ TermAt(lg, prev) # pterm
                lt == TermAt(lg, prev)
                hint == IF prev > Len(lg) THEN Len(lg)
                        ELSE MaxOf({k \in 0..(prev - 1) :
                                       k <= commit[i] \/ TermAt(lg, k) # lt})
                C == {k \in 1..cnt : prev + k <= Len(lg) /\ lg[prev + k].term # ents[k].term}
                c == IF C = {} THEN 0 ELSE MaxOf({k \in C : \A j \in C : k <= j})
                newLog == IF c # 0
                          THEN SubSeq(lg, 1, prev + c - 1) \o SubSeq(ents, c, cnt)
                          ELSE IF prev + cnt > Len(lg)
                               THEN lg \o SubSeq(ents, Len(lg) - prev + 1, cnt)
                               ELSE lg
                \* stored entries: positions firstStored..prev+cnt of newLog
                firstStored == IF c # 0 THEN prev + c ELSE Len(lg) + 1
                storedConf == {k \in firstStored..Len(newLog) : IsConf(newLog[k])}
                truncRebuild == c # 0 /\ confIndex[i] > prev + c - 1
                storeRebuild == \E k \in storedConf : k <= commit[i]
                rebuild == truncRebuild \/ storeRebuild
                vl0 == IF rebuild
                       THEN RebuildVL(newLog, commit[i], si, snapV[i], snapL[i])
                       ELSE <<voters[i], learners[i]>>
                ci0 == LastConf(newLog, si)
                cd0 == IF storedConf # {} /\ ~storeRebuild THEN TRUE
                       ELSE IF rebuild THEN ci0 > commit[i] ELSE confDirty[i]
                lastNew == prev + cnt
                \* 19f79a4a: commit is raised only if MIN(m.commit, lastNew) > commit;
                \* before it: IF m.commit > commit THEN commit := MIN(m.commit, lastNew)
                raise == IF OldCommitRule THEN m.commit > commit[i]
                         ELSE Min(m.commit, lastNew) > commit[i]
                newCommit == IF raise THEN Min(m.commit, lastNew) ELSE commit[i]
                vl == IF raise
                      THEN AfterCommitVL(i, newLog, commit[i], newCommit, vl0)
                      ELSE vl0
                cd == IF raise THEN ci0 > newCommit ELSE cd0
            IN /\ term' = [term EXCEPT ![i] = t1]
               /\ vote' = [vote EXCEPT ![i] = v1]
               /\ role' = [role EXCEPT ![i] = Follower]
               /\ leaderOK' = [leaderOK EXCEPT ![i] = TRUE]
               /\ heard' = [heard EXCEPT ![i] = TRUE]
               /\ preVotes' = [preVotes EXCEPT ![i] = IF r1 # Follower THEN {} ELSE p1]
               /\ IF reject
                  THEN /\ Send({[Msg("AppResp", i, m.from, t1) EXCEPT !.match = hint]})
                       /\ UNCHANGED <<logVars, confVars>>
                  ELSE /\ log' = [log EXCEPT ![i] = newLog]
                       /\ commit' = [commit EXCEPT ![i] = newCommit]
                       /\ applied' = [applied EXCEPT ![i] = Max(applied[i], newCommit)]
                       /\ voters' = [voters EXCEPT ![i] = vl[1]]
                       /\ learners' = [learners EXCEPT ![i] = vl[2]]
                       /\ confIndex' = [confIndex EXCEPT ![i] = ci0]
                       /\ confDirty' = [confDirty EXCEPT ![i] = cd]
                       /\ Send({[Msg("AppResp", i, m.from, t1) EXCEPT
                                   !.ok = TRUE, !.match = lastNew]})
                       /\ UNCHANGED <<snapIdx, snapV, snapL>>
               /\ UNCHANGED <<votes, leadVars, ghostVars>>
         [] m.type = "SnapReq" ->
            \* HandleSnapshot (Core.cp 606)
            IF m.term # t1
            THEN /\ term' = [term EXCEPT ![i] = t1]
                 /\ vote' = [vote EXCEPT ![i] = v1]
                 /\ role' = [role EXCEPT ![i] = r1]
                 /\ leaderOK' = [leaderOK EXCEPT ![i] = l1]
                 /\ preVotes' = [preVotes EXCEPT ![i] = p1]
                 /\ Send({Msg("AppResp", i, m.from, t1)})
                 /\ UNCHANGED <<heard, logVars, confVars, votes, leadVars, ghostVars>>
            ELSE
            LET lg == log[i]
                install == m.idx > commit[i]
                keep == IF m.idx <= Len(lg) /\ TermAt(lg, m.idx) = m.lterm
                        THEN Len(lg) - m.idx ELSE 0
                newLog == m.snap \o SubSeq(lg, m.idx + 1, m.idx + keep)
                vl == RebuildVL(newLog, m.idx, m.idx, m.sv, m.sl)
                si2 == IF install THEN m.idx ELSE snapIdx[i]
                cm2 == IF install THEN m.idx ELSE commit[i]
                last2 == IF install THEN Len(newLog) ELSE Len(lg)
            IN /\ term' = [term EXCEPT ![i] = t1]
               /\ vote' = [vote EXCEPT ![i] = v1]
               /\ role' = [role EXCEPT ![i] = Follower]
               /\ leaderOK' = [leaderOK EXCEPT ![i] = TRUE]
               /\ heard' = [heard EXCEPT ![i] = TRUE]
               /\ preVotes' = [preVotes EXCEPT ![i] = IF r1 # Follower THEN {} ELSE p1]
               /\ IF install
                  THEN /\ log' = [log EXCEPT ![i] = newLog]
                       /\ snapIdx' = [snapIdx EXCEPT ![i] = m.idx]
                       /\ commit' = [commit EXCEPT ![i] = m.idx]
                       /\ applied' = [applied EXCEPT ![i] = m.idx]
                       /\ snapV' = [snapV EXCEPT ![i] = m.sv]
                       /\ snapL' = [snapL EXCEPT ![i] = m.sl]
                       /\ voters' = [voters EXCEPT ![i] = vl[1]]
                       /\ learners' = [learners EXCEPT ![i] = vl[2]]
                       /\ confIndex' = [confIndex EXCEPT ![i] = LastConf(newLog, m.idx)]
                       /\ confDirty' = [confDirty EXCEPT ![i] = LastConf(newLog, m.idx) > m.idx]
                  ELSE UNCHANGED <<logVars, confVars>>
               /\ Send({[Msg("AppResp", i, m.from, t1) EXCEPT
                           !.ok = TRUE, !.match = Min(Max(si2, cm2), last2)]})
               /\ UNCHANGED <<votes, leadVars, ghostVars>>

Receive(i) ==
    \E m \in net :
        /\ m.to = i
        /\ \/ RecvPreVoteReq(i, m)
           \/ RecvPreVoteResp(i, m)
           \/ RecvOther(i, m)

\* the network loses a message (also keeps |net| small for TLC)
Drop ==
    /\ \E m \in net : net' = net \ {m}
    /\ UNCHANGED <<serverVars, logVars, confVars, candVars, leadVars, ghostVars>>

-----------------------------------------------------------------------------
Next ==
    \/ Drop
    \/ \E i \in Server :
        \/ Timeout(i) \/ Campaign(i) \/ BecomeLeader(i) \/ Propose(i)
        \/ \E p \in Server : LeaderSend(i, p)
        \/ LeaderCommit(i) \/ StepDown(i) \/ Expire(i)
        \/ \E id \in Server : AddServer(i, id) \/ RemoveServer(i, id) \/ Promote(i, id)
        \/ Compact(i) \/ Restart(i)
        \/ Receive(i)

Spec == Init /\ [][Next]_vars

StateConstraint == Cardinality(net) <= MaxMsgs

-----------------------------------------------------------------------------
(* Safety properties *)

ElectionSafety ==
    \A a, b \in elected : a[1] = b[1] => a[2] = b[2]

LogMatching ==
    \A i, j \in Server : \A n \in 1..Min(Len(log[i]), Len(log[j])) :
        log[i][n].term = log[j][n].term => SubSeq(log[i], 1, n) = SubSeq(log[j], 1, n)

LeaderCompleteness ==
    \A i \in Server : role[i] = Leader =>
        \A c \in committedG : c[3] <= term[i] =>
            c[1] <= Len(log[i]) /\ log[i][c[1]] = c[2]

StateMachineSafety ==
    /\ \A i, j \in Server :
          \A n \in 1..Min(Min(commit[i], commit[j]), Min(Len(log[i]), Len(log[j]))) :
              log[i][n] = log[j][n]
    /\ \A i \in Server : \A c \in committedG :
          c[1] <= Min(commit[i], Len(log[i])) => log[i][c[1]] = c[2]

\* what the state machine of node i has applied is committed and never changes
AppliedSafety ==
    \A i \in Server : \A n \in 1..Min(applied[i], Len(log[i])) :
        \E c \in committedG : c[1] = n /\ c[2] = log[i][n]

\* invariants the code relies on (TermAt ASSERTs, confIndex bookkeeping)
CommitBounds ==
    \A i \in Server : snapIdx[i] <= commit[i] /\ commit[i] <= Len(log[i])
ConfIndexOK ==
    \A i \in Server : confIndex[i] = LastConf(log[i], snapIdx[i])
\* the effective configuration is the one the log and commit index define
ConfigConsistent ==
    \A i \in Server :
        <<voters[i], learners[i]>> = RebuildVL(log[i], commit[i], snapIdx[i], snapV[i], snapL[i])

LeaderAppendOnly ==
    [][\A i \in Server :
         (role[i] = Leader /\ role'[i] = Leader /\ term'[i] = term[i]) =>
             SubSeq(log'[i], 1, Len(log[i])) = log[i]]_vars

\* the documented claim "the commit index never decreases" (Raft.md, Storage.cp);
\* Restart keeps it too (Load + SetCommit restore the saved commit)
CommitMonotone ==
    [][\A i \in Server : commit'[i] >= commit[i]]_vars

=============================================================================
