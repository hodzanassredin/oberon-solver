------------------------ MODULE RaftLogCommitProofs ------------------------
(***************************************************************************)
(* TLAPS part of LeaderCompleteness and StateMachineSafety for RaftLog,    *)
(* any finite Server, any MaxTerm, MaxLog, no bound on messages:           *)
(*  - LIndInv => LeaderCompleteness /\ StateMachineSafety (PropsFromInv);  *)
(*  - initiation LInit => LIndInv (LInitInv);                              *)
(*  - consecution LIndInv /\ A => LIndInv' for the actions A = LCampaign,  *)
(*    LHandleVoteReq, LHandleVoteResp, LAdoptTerm, LDemote, LRestart,      *)
(*    LeaderSend, HandleAppResp, Propose (StepCampaignC, StepVoteReqC,     *)
(*    StepEvars, StepSendC, StepAppRespC, StepProposeC), and ElectedLInv'  *)
(*    for LBecomeLeader (BecomeLeaderElectedL);                            *)
(*  - LSpec /\ [](LIndInv /\ [LNext]_allvars => LIndInv') =>               *)
(*    [](LeaderCompleteness /\ StateMachineSafety) (SafetyIfInductive).    *)
(* Not proved here (not stated, so no step is left unproved):            *)
(* consecution for LeaderCommit, HandleAppReq and the rest of LBecomeLeader *)
(* (the "smallest later leader lacking the entry" argument of CommitQ and  *)
(* LeaderCompleteT); those are checked by Apalache for 3 servers           *)
(* (MCLogApa.tla, scripts/raft_apalache_log.sh).                           *)
(* Check: scripts/raft_tlaps.sh commit                                     *)
(***************************************************************************)
EXTENDS RaftLogProofs, NaturalsInduction

USE DEF Follower, Candidate, Leader

\* two committed entries at the same index are equal
LEMMA CommittedUnique ==
    ASSUME LTypeOK, CommitInTlog, LeaderCompleteT,
           NEW c \in committedG, NEW d \in committedG, c[1] = d[1]
    PROVE c[2] = d[2]
<1>0. Ty13 /\ Ty7 BY TySplit
<1>1. Has(c[3], c[1], c[2]) /\ Has(d[3], d[1], d[2]) BY DEF CommitInTlog
<1>2. c[1] \in Idx /\ c[3] \in Terms /\ d[3] \in Terms BY <1>0 DEF Ty13
<1>6. tlen[c[3]] \in 0..MaxLog /\ tlen[d[3]] \in 0..MaxLog BY <1>0, <1>2 DEF Ty7
<1>7. tlen[c[3]] > 0 /\ tlen[d[3]] > 0 BY <1>1, <1>2, <1>6 DEF Has, Idx
<1>3. CASE c[3] = d[3] BY <1>1, <1>3 DEF Has
<1>4. CASE c[3] < d[3]
    <2>1. Has(d[3], c[1], c[2]) BY <1>7, <1>2, <1>4 DEF LeaderCompleteT
    <2> QED BY <2>1, <1>1 DEF Has
<1>5. CASE d[3] < c[3]
    <2>1. Has(c[3], d[1], d[2]) BY <1>7, <1>2, <1>5 DEF LeaderCompleteT
    <2> QED BY <2>1, <1>1 DEF Has
<1> QED BY <1>2, <1>3, <1>4, <1>5 DEF Terms

LEMMA LCFromInv == LIndInv => LeaderCompleteness
<1> SUFFICES ASSUME LIndInv, NEW i \in Server, role[i] = Leader, NEW c \in committedG, c[3] <= term[i]
             PROVE c[1] <= len[i] /\ log[i][c[1]] = c[2]
    BY DEF LeaderCompleteness
<1>0. Ty1 /\ Ty13 /\ Ty7 BY TySplit DEF LIndInv
<1>1. len[i] >= 1 /\ len[i] = tlen[term[i]] /\ Agree(log[i], tlog[term[i]], len[i])
    BY DEF LIndInv, LogInv, LeaderLog
<1>4. term[i] >= 1 BY DEF LIndInv, LogInv, RoleTerm, Follower, Leader
<1>5. tlen[term[i]] \in Int /\ term[i] \in Int BY <1>0, <1>4 DEF Ty1, Ty7, Terms
<1>2. c[1] \in Idx /\ c[3] \in Terms /\ term[i] \in Terms BY <1>0, <1>4 DEF Ty13, Ty1, Terms, Idx
<1>3. Has(term[i], c[1], c[2])
    <2>1. CASE c[3] = term[i] BY <2>1 DEF LIndInv, CommitInTlog
    <2>2. CASE c[3] < term[i]
        <3>1. tlen[term[i]] > 0 BY <1>1, <1>5
        <3> QED BY <2>2, <3>1, <1>2 DEF LIndInv, LeaderCompleteT
    <2> QED BY <2>1, <2>2, <1>2 DEF Terms
<1>6. c[1] <= len[i] BY <1>1, <1>3 DEF Has
<1> QED BY <1>1, <1>2, <1>3, <1>6 DEF Has, Agree

LEMMA SMSFromInv == LIndInv => StateMachineSafety
<1> SUFFICES ASSUME LIndInv PROVE StateMachineSafety OBVIOUS
<1>0. LTypeOK /\ CommitInTlog /\ LeaderCompleteT /\ CommitInv BY DEF LIndInv
<1>1. ASSUME NEW i \in Server, NEW n \in Idx, n <= commit[i]
      PROVE \E c \in committedG : c[1] = n /\ c[2] = log[i][n]
    BY <1>0, <1>1 DEF CommitInv
<1>2. ASSUME NEW i \in Server, NEW j \in Server, NEW n \in Idx,
             n <= commit[i], n <= commit[j], n <= len[i], n <= len[j]
      PROVE log[i][n] = log[j][n]
    <2>1. PICK c \in committedG : c[1] = n /\ c[2] = log[i][n] BY <1>1, <1>2
    <2>2. PICK d \in committedG : d[1] = n /\ d[2] = log[j][n] BY <1>1, <1>2
    <2> QED BY <2>1, <2>2, <1>0, CommittedUnique
<1>3. ASSUME NEW i \in Server, NEW c \in committedG, c[1] <= Min(commit[i], len[i])
      PROVE log[i][c[1]] = c[2]
    <2>0. Ty4 /\ Ty13 BY <1>0, TySplit
    <2>1. c[1] \in Idx /\ commit[i] \in Int /\ len[i] \in Int BY <2>0, <1>0, TypeFacts DEF Ty13, TF
    <2>4. Min(commit[i], len[i]) <= commit[i] BY <2>1 DEF Min
    <2>5. c[1] <= Min(commit[i], len[i]) BY <1>3
    <2>2. c[1] <= commit[i] BY <2>1, <2>4, <2>5 DEF Idx, Min
    <2>3. PICK d \in committedG : d[1] = c[1] /\ d[2] = log[i][c[1]] BY <1>1, <2>1, <2>2
    <2> QED BY <2>3, <1>0, CommittedUnique
<1> QED BY <1>2, <1>3 DEF StateMachineSafety

THEOREM PropsFromInv == LIndInv => LeaderCompleteness /\ StateMachineSafety
BY LCFromInv, SMSFromInv

-----------------------------------------------------------------------------
\* ElectedLInv after BecomeLeader: the old records keep their witnesses
\* (votedL unchanged), the new one has the witness W = votes[i]
LEMMA ElectedLFrame ==
    ASSUME ElectedLInv, votedL' = votedL, NEW e0, NEW W,
           electedL' = electedL \cup {e0},
           IsQuorum(W),
           \A j \in W : \E v \in votedL :
               v[1] = j /\ v[2] = e0[1] /\ v[3] = e0[2] /\ v[6]
               /\ (v[4] < e0[3] \/ (v[4] = e0[3] /\ v[5] <= e0[4]))
    PROVE ElectedLInv'
<1> SUFFICES ASSUME NEW e \in electedL'
             PROVE \E Q \in SUBSET Server : IsQuorum(Q) /\ \A j \in Q : \E v \in votedL' :
                       v[1] = j /\ v[2] = e[1] /\ v[3] = e[2] /\ v[6]
                       /\ (v[4] < e[3] \/ (v[4] = e[3] /\ v[5] <= e[4]))
    BY DEF ElectedLInv
<1>1. CASE e \in electedL BY <1>1 DEF ElectedLInv
<1>2. CASE e = e0
    <2>1. W \in SUBSET Server BY DEF IsQuorum
    <2> QED BY <1>2, <2>1
<1> QED BY <1>1, <1>2

-----------------------------------------------------------------------------
(* Consecution for the steps that change only term, vote, role, votes:     *)
(* LHandleVoteResp, LAdoptTerm, LDemote, LRestart; LeaderSend and         *)
(* HandleAppResp                                                           *)
LIndRest ==
    /\ ReqInv /\ VotedLLink /\ VoteUp /\ VotedEarly /\ ElectedLInv
    /\ Mono /\ ElectLog /\ AppReqCommit
    /\ MatchInv /\ AppRespInv /\ CommitBound /\ CommitInv /\ CommitInTlog /\ LeaderCompleteT
    /\ CommitQ

LEMMA LIndSplit == LIndInv <=> IndInv /\ LTypeOK /\ LogInv /\ LIndRest
BY DEF LIndInv, LIndRest

LEMMA LIndSplitP == LIndInv' <=> IndInv' /\ LTypeOK' /\ LogInv' /\ LIndRest'
BY DEF LIndInv, LIndRest

\* AckOK only gets easier when the acknowledging server's term grows
LEMMA AckMono ==
    ASSUME NEW p \in Server, NEW T, NEW N, AckOK(p, T, N),
           term'[p] \in Int, term[p] \in Int, term'[p] >= term[p], T \in Int,
           UNCHANGED <<log, len, tlog, tlen, votedL>>
    PROVE AckOK(p, T, N)'
<1>1. term'[p] >= T BY DEF AckOK
<1>2. (\/ \E k \in Idx : N <= k /\ k <= len[p] /\ log[p][k] >= T
       \/ LackBetween(T, N, term[p]))'
    <2>1. CASE \E k \in Idx : N <= k /\ k <= len[p] /\ log[p][k] >= T BY <2>1
    <2>2. CASE LackBetween(T, N, term[p])
        <3>1. PICK t \in Terms : T < t /\ t <= term[p] /\ tlen[t] > 0 /\ ~Has(t, N, T) BY <2>2 DEF LackBetween
        <3>2. t <= term'[p] BY <3>1 DEF Terms
        <3> QED BY <3>1, <3>2 DEF LackBetween, Has
    <2> QED BY <2>1, <2>2 DEF AckOK
<1>3. (\A v \in votedL : v[1] = p /\ v[2] > T /\ v[6] =>
          \/ v[4] > T \/ (v[4] = T /\ v[5] >= N)
          \/ LackBetween(T, N, v[2] - 1))'
    BY DEF AckOK, LackBetween, Has
<1> QED BY <1>1, <1>2, <1>3 DEF AckOK

LEMMA EvarFrame ==
    ASSUME LIndInv, LTypeOK',
           UNCHANGED <<log, len, commit, vinfo, amsgs, electedL, votedL, tlog, tlen, committedG>>,
           UNCHANGED <<msgs, elected, voted>>,
           \A j \in Server : role'[j] = Leader => matchI'[j] = matchI[j],
           \A j \in Server : term'[j] >= term[j],
           \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j],
           \A j \in Server : role'[j] = Candidate => role[j] = Candidate /\ term'[j] = term[j]
    PROVE LIndRest'
<1>0. LTypeOK /\ LIndRest BY LIndSplit
<1>t. TF /\ Ty1 /\ Ty1' /\ Ty9 /\ Ty12 /\ Ty13 BY <1>0, TypeFacts, TySplit, TySplitP
<1>i. \A j \in Server : term[j] \in Int /\ term'[j] \in Int BY <1>t DEF Ty1
<1>L. \A j \in Server : LastTerm(j)' = LastTerm(j) BY DEF LastTerm
<1>1. ReqInv'
    <2>1. \A r \in vinfo : r[2] <= term'[r[1]]
        BY <1>0, <1>i, <1>t DEF LIndRest, ReqInv, Ty9, Terms
    <2>2. \A r \in vinfo : role'[r[1]] = Candidate /\ term'[r[1]] = r[2] =>
              r[3] = len'[r[1]] /\ r[4] = LastTerm(r[1])'
        BY <1>0, <1>t, <1>L DEF LIndRest, ReqInv, Ty9
    <2> QED BY <1>0, <2>1, <2>2 DEF LIndRest, ReqInv
<1>2. VotedLLink' /\ VotedEarly' /\ ElectedLInv' /\ Mono' /\ ElectLog' /\ AppReqCommit'
      /\ AppRespInv' /\ CommitBound' /\ CommitInTlog' /\ LeaderCompleteT'
    <2>1. VotedLLink' /\ VotedEarly' /\ ElectedLInv' /\ Mono' /\ ElectLog' /\ AppReqCommit'
        BY <1>0 DEF LIndRest, VotedLLink, VotedEarly, ElectedLInv, Mono, ElectLog, AppReqCommit
    <2>2. CommitBound' /\ CommitInTlog' /\ LeaderCompleteT'
        BY <1>0 DEF LIndRest, CommitBound, CommitInTlog, LeaderCompleteT, Has
    <2>3. AppRespInv'
        <3> SUFFICES ASSUME NEW m \in amsgs', m.type = "AppResp"
                     PROVE AckUpTo(m.from, m.term, m.match)'
            BY DEF AppRespInv
        <3>1. AckUpTo(m.from, m.term, m.match) BY <1>0 DEF LIndRest, AppRespInv
        <3>2. m.from \in Server /\ m.term \in Int BY <1>0 DEF LTypeOK, Terms
        <3> QED BY <3>1, <3>2, <1>i, AckMono DEF AckUpTo
    <2> QED BY <2>1, <2>2, <2>3
<1>3. VoteUp'
    <2>1. \A v \in votedL : term'[v[3]] >= v[2] BY <1>0, <1>i, <1>t DEF LIndRest, VoteUp, Ty12, Terms
    <2>2. \A v \in votedL : role'[v[3]] = Candidate /\ term'[v[3]] = v[2] => UpToDateWrt(v[3], v[4], v[5])'
        BY <1>0, <1>t, <1>L DEF LIndRest, VoteUp, UpToDateWrt, Ty12
    <2> QED BY <2>1, <2>2 DEF VoteUp
<1>4. MatchInv'
    <2> SUFFICES ASSUME NEW i \in Server, role'[i] = Leader, NEW p \in Server \ {i}
                 PROVE AckUpTo(p, term[i], matchI[i][p])'
        BY DEF MatchInv
    <2>1. role[i] = Leader /\ term'[i] = term[i] OBVIOUS
    <2>2. AckUpTo(p, term[i], matchI[i][p]) BY <2>1, <1>0 DEF LIndRest, MatchInv
    <2> QED BY <2>1, <2>2, <1>i, AckMono DEF AckUpTo
<1>5. CommitInv'
    BY <1>0, <1>i, <1>t DEF LIndRest, CommitInv, Ty13, Terms
<1>6. CommitQ'
    <2> SUFFICES ASSUME NEW c \in committedG
                 PROVE \E N \in Idx :
                          /\ c[1] <= N /\ Has(c[3], N, c[3]) /\ <<N, c[3], c[3]>> \in committedG
                          /\ \E Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N)'
        BY DEF CommitQ, Has
    <2>1. PICK N \in Idx : /\ c[1] <= N /\ Has(c[3], N, c[3]) /\ <<N, c[3], c[3]>> \in committedG
                           /\ \E Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N)
        BY <1>0 DEF LIndRest, CommitQ
    <2>2. PICK Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N) BY <2>1
    <2>3. c[3] \in Int BY <1>t DEF Ty13, Terms
    <2>4. \A p \in Q : AckOK(p, c[3], N)' BY <2>2, <2>3, <1>i, AckMono
    <2> QED BY <2>1, <2>2, <2>4
<1> QED BY <1>1, <1>2, <1>3, <1>4, <1>5, <1>6 DEF LIndRest

THEOREM StepEvars ==
    ASSUME LIndInv, NEW i \in Server,
           \/ \E m \in msgs : LHandleVoteResp(i, m)
           \/ \E t \in Terms : LAdoptTerm(i, t)
           \/ LDemote(i) \/ LRestart(i)
    PROVE LIndInv'
<1>0. LMInv BY LIndSplit DEF LMInv
<1>1. IndInv' /\ LTypeOK' /\ LogInv'
    <2>1. [LNext]_allvars BY DEF LNext
    <2> QED BY <2>1, <1>0, StepLM DEF LMInv
<1>t. Ty1 /\ RoleTy /\ Ty8 /\ Ty5 BY <1>0, TySplit, RoleType DEF LMInv
<1>2. CASE \E m \in msgs : LHandleVoteResp(i, m)
    <2>1. PICK m \in msgs : LHandleVoteResp(i, m) BY <1>2
    <2>2. m.term \in Terms /\ term[i] \in 0..MaxTerm BY <1>t DEF Ty8, Ty1
    <2>3. UNCHANGED lvars /\ UNCHANGED <<msgs, elected, voted>> BY <2>1 DEF LHandleVoteResp, HandleVoteResp
    <2>4. /\ \A j \in Server : term'[j] >= term[j]
          /\ \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j]
          /\ \A j \in Server : role'[j] = Candidate => role[j] = Candidate /\ term'[j] = term[j]
        BY <2>1, <2>2, <1>t, Bounds DEF LHandleVoteResp, HandleVoteResp, Ty1, RoleTy, Terms
    <2>5. LIndRest' BY <2>3, <2>4, <1>1, EvarFrame DEF lvars
    <2> QED BY <2>5, <1>1, LIndSplitP
<1>3. CASE \E t \in Terms : LAdoptTerm(i, t)
    <2>1. PICK t \in Terms : LAdoptTerm(i, t) BY <1>3
    <2>3. UNCHANGED lvars /\ UNCHANGED <<msgs, elected, voted>> BY <2>1 DEF LAdoptTerm, AdoptTerm
    <2>4. /\ \A j \in Server : term'[j] >= term[j]
          /\ \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j]
          /\ \A j \in Server : role'[j] = Candidate => role[j] = Candidate /\ term'[j] = term[j]
        BY <2>1, <1>t, Bounds DEF LAdoptTerm, AdoptTerm, Ty1, RoleTy, Terms
    <2>5. LIndRest' BY <2>3, <2>4, <1>1, EvarFrame DEF lvars
    <2> QED BY <2>5, <1>1, LIndSplitP
<1>4. CASE LDemote(i)
    <2>3. UNCHANGED lvars /\ UNCHANGED <<msgs, elected, voted>> BY <1>4 DEF LDemote, Demote
    <2>4. /\ \A j \in Server : term'[j] >= term[j]
          /\ \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j]
          /\ \A j \in Server : role'[j] = Candidate => role[j] = Candidate /\ term'[j] = term[j]
        BY <1>4, <1>t DEF LDemote, Demote, Ty1, RoleTy
    <2>5. LIndRest' BY <2>3, <2>4, <1>1, EvarFrame DEF lvars
    <2> QED BY <2>5, <1>1, LIndSplitP
<1>5. CASE LRestart(i)
    <2>3. UNCHANGED <<log, len, commit, vinfo, amsgs, electedL, votedL, tlog, tlen, committedG>>
          /\ UNCHANGED <<msgs, elected, voted>> BY <1>5 DEF LRestart, Restart
    <2>4. /\ \A j \in Server : term'[j] >= term[j]
          /\ \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j]
          /\ \A j \in Server : role'[j] = Candidate => role[j] = Candidate /\ term'[j] = term[j]
          /\ \A j \in Server : role'[j] = Leader => matchI'[j] = matchI[j]
        BY <1>5, <1>t DEF LRestart, Restart, Ty1, RoleTy, Ty5
    <2>5. LIndRest' BY <2>3, <2>4, <1>1, EvarFrame
    <2> QED BY <2>5, <1>1, LIndSplitP
<1> QED BY <1>2, <1>3, <1>4, <1>5

THEOREM StepSendC ==
    ASSUME LIndInv, NEW i \in Server, NEW p \in Server, NEW prev \in 0..MaxLog, NEW cnt \in 0..MaxLog,
           LeaderSend(i, p, prev, cnt)
    PROVE LIndInv'
<1>0. LMInv /\ LIndRest /\ LTypeOK BY LIndSplit DEF LMInv
<1>1. IndInv' /\ LTypeOK' /\ LogInv'
    <2>1. [LNext]_allvars BY DEF LNext
    <2> QED BY <2>1, <1>0, StepLM DEF LMInv
<1> DEFINE nm == [type |-> "AppReq", from |-> i, to |-> p, term |-> term[i], idx |-> prev,
                  cnt |-> cnt, ents |-> log[i], commit |-> commit[i], match |-> 0]
<1>c. amsgs' = amsgs \cup {nm} /\ role[i] = Leader /\ prev + cnt <= len[i]
      /\ UNCHANGED <<evars, log, len, commit, matchI, vinfo, electedL, votedL, tlog, tlen, committedG>>
    BY DEF LeaderSend
<1>2. AppReqCommit'
    <2> SUFFICES ASSUME NEW m \in amsgs', m.type = "AppReq", NEW k \in Idx, k <= m.commit, k <= m.idx + m.cnt
                 PROVE \E c \in committedG : c[1] = k /\ c[2] = m.ents[k] /\ c[3] <= m.term
        BY <1>c DEF AppReqCommit
    <2>1. CASE m \in amsgs BY <2>1, <1>0 DEF LIndRest, AppReqCommit
    <2>2. CASE m = nm BY <2>2, <1>0 DEF LIndRest, CommitInv
    <2> QED BY <1>c, <2>1, <2>2
<1>3. (ReqInv /\ VotedLLink /\ VoteUp /\ VotedEarly /\ ElectedLInv /\ Mono /\ ElectLog
       /\ MatchInv /\ CommitBound /\ CommitInv /\ CommitInTlog /\ LeaderCompleteT /\ CommitQ)'
    BY <1>0, <1>c DEF evars, LIndRest, ReqInv, VotedLLink, VoteUp, VotedEarly, ElectedLInv, Mono, ElectLog,
       MatchInv, CommitBound, CommitInv, CommitInTlog, LeaderCompleteT, CommitQ, AckUpTo, AckOK,
       LackBetween, Has, UpToDateWrt, LastTerm
<1>4. AppRespInv'
    <2> SUFFICES ASSUME NEW m \in amsgs', m.type = "AppResp" PROVE AckUpTo(m.from, m.term, m.match)'
        BY DEF AppRespInv
    <2>1. m \in amsgs BY <1>c
    <2>2. AckUpTo(m.from, m.term, m.match) BY <2>1, <1>0 DEF LIndRest, AppRespInv
    <2> QED BY <2>2, <1>c DEF evars, AckUpTo, AckOK, LackBetween, Has
<1> QED BY <1>1, <1>2, <1>3, <1>4, LIndSplitP DEF LIndRest

THEOREM StepAppRespC ==
    ASSUME LIndInv, NEW i \in Server, NEW m \in amsgs, HandleAppResp(i, m)
    PROVE LIndInv'
<1>0. LMInv /\ LIndRest /\ LTypeOK BY LIndSplit DEF LMInv
<1>1. IndInv' /\ LTypeOK' /\ LogInv'
    <2>1. [LNext]_allvars BY DEF LNext
    <2> QED BY <2>1, <1>0, StepLM DEF LMInv
<1>c. matchI' = [matchI EXCEPT ![i][m.from] = Max(matchI[i][m.from], m.match)]
      /\ m.type = "AppResp" /\ role[i] = Leader /\ m.term = term[i]
      /\ UNCHANGED <<evars, log, len, commit, vinfo, amsgs, electedL, votedL, tlog, tlen, committedG>>
    BY DEF HandleAppResp
<1>t. Ty5 /\ Ty10 BY <1>0, TySplit
<1>2. MatchInv'
    <2> SUFFICES ASSUME NEW j \in Server, role'[j] = Leader, NEW q \in Server \ {j}
                 PROVE AckUpTo(q, term[j], matchI[j][q])'
        BY DEF MatchInv
    <2>1. AckUpTo(q, term[j], matchI[j][q]) BY <1>c, <1>0 DEF LIndRest, MatchInv, evars
    <2>2. CASE j = i /\ q = m.from
        <3>1. AckUpTo(q, term[j], m.match) BY <2>2, <1>c, <1>0 DEF LIndRest, AppRespInv
        <3>2. matchI'[j][q] = Max(matchI[i][m.from], m.match) BY <2>2, <1>c, <1>t DEF Ty5, Ty10
        <3>3. matchI'[j][q] = matchI[j][q] \/ matchI'[j][q] = m.match BY <3>2, <2>2 DEF Max
        <3> QED BY <2>1, <3>1, <3>3, <1>c DEF evars, AckUpTo, AckOK, LackBetween, Has
    <2>3. CASE ~(j = i /\ q = m.from)
        <3>1. matchI'[j][q] = matchI[j][q] BY <2>3, <1>c, <1>t DEF Ty5
        <3> QED BY <2>1, <3>1, <1>c DEF evars, AckUpTo, AckOK, LackBetween, Has
    <2> QED BY <2>2, <2>3
<1>3. (ReqInv /\ VotedLLink /\ VoteUp /\ VotedEarly /\ ElectedLInv /\ Mono /\ ElectLog /\ AppReqCommit
       /\ AppRespInv /\ CommitBound /\ CommitInv /\ CommitInTlog /\ LeaderCompleteT /\ CommitQ)'
    BY <1>0, <1>c DEF evars, LIndRest, ReqInv, VotedLLink, VoteUp, VotedEarly, ElectedLInv, Mono, ElectLog,
       AppReqCommit, AppRespInv, CommitBound, CommitInv, CommitInTlog, LeaderCompleteT, CommitQ, AckUpTo, AckOK,
       LackBetween, Has, UpToDateWrt, LastTerm
<1> QED BY <1>1, <1>2, <1>3, LIndSplitP DEF LIndRest

-----------------------------------------------------------------------------
(* Campaign                                                                *)
\* terms in a log do not decrease: every entry is <= the last one
LEMMA MonoLast ==
    ASSUME LTypeOK, Mono, NEW i \in Server, NEW k \in Idx, k <= len[i]
    PROVE log[i][k] <= LastTerm(i)
<1>0. TF BY TypeFacts
<1> DEFINE P(d) == \A x \in Idx : x + d = len[i] => log[i][x] <= log[i][len[i]]
<1>1. P(0) BY <1>0 DEF TF, Idx
<1>2. ASSUME NEW d \in Nat, P(d) PROVE P(d + 1)
    <2> SUFFICES ASSUME NEW x \in Idx, x + (d + 1) = len[i] PROVE log[i][x] <= log[i][len[i]] OBVIOUS
    <2>0. len[i] \in 0..MaxLog /\ x \in 1..MaxLog BY <1>0 DEF TF, Idx
    <2>1. x + 1 \in Idx /\ (x + 1) + d = len[i] /\ x < len[i] BY <2>0, Bounds DEF Idx
    <2>2. log[i][x + 1] <= log[i][len[i]] BY <2>1, <1>2
    <2>3. log[i][x] <= log[i][x + 1] BY <2>1 DEF Mono
    <2>4. log[i][x] \in Int /\ log[i][x + 1] \in Int /\ log[i][len[i]] \in Int BY <2>1, <1>0 DEF TF, Idx
    <2> QED BY <2>2, <2>3, <2>4
<1>3. \A d \in Nat : P(d) BY <1>1, <1>2, NatInduction
<1>4. len[i] - k \in Nat /\ k + (len[i] - k) = len[i] BY <1>0 DEF TF, Idx
<1>5. len[i] # 0 BY DEF Idx
<1> QED BY <1>3, <1>4, <1>5 DEF LastTerm

\* AckOK survives a step in which i (term t1 >= term[i] afterwards) may
\* record a vote for a log equal to its own (Campaign, HandleVoteReq)
LEMMA AckVote ==
    ASSUME LTypeOK, Mono, NEW i \in Server, NEW c, NEW t1 \in Int, NEW p \in Server, NEW T \in Int, NEW N \in Int,
           AckOK(p, T, N),
           UNCHANGED <<log, len, tlog, tlen>>,
           \A j \in Server : term'[j] \in Int /\ term'[j] >= term[j],
           term'[i] = t1, t1 >= term[i],
           votedL' \subseteq votedL \cup {<<i, t1, c, LastTerm(i), len[i], tlen[t1] = 0>>},
           votedL \subseteq votedL'
    PROVE AckOK(p, T, N)'
<1>0. TF BY TypeFacts
<1>i. term[p] \in Int /\ term[i] \in Int BY <1>0 DEF TF
<1>1. term'[p] >= T BY <1>i DEF AckOK
<1>2. (\/ \E k \in Idx : N <= k /\ k <= len[p] /\ log[p][k] >= T
       \/ LackBetween(T, N, term[p]))'
    <2>1. CASE \E k \in Idx : N <= k /\ k <= len[p] /\ log[p][k] >= T BY <2>1
    <2>2. CASE LackBetween(T, N, term[p])
        <3>1. PICK t \in Terms : T < t /\ t <= term[p] /\ tlen[t] > 0 /\ ~Has(t, N, T) BY <2>2 DEF LackBetween
        <3>2. t <= term'[p] BY <3>1, <1>i DEF Terms
        <3> QED BY <3>1, <3>2 DEF LackBetween, Has
    <2> QED BY <2>1, <2>2 DEF AckOK
<1>3. ASSUME NEW v \in votedL', v[1] = p, v[2] > T, v[6]
      PROVE (\/ v[4] > T \/ (v[4] = T /\ v[5] >= N)
             \/ LackBetween(T, N, v[2] - 1))'
    <2>1. CASE v \in votedL BY <2>1, <1>3 DEF AckOK, LackBetween, Has
    <2>2. CASE v = <<i, t1, c, LastTerm(i), len[i], tlen[t1] = 0>>
        <3>1. p = i /\ v[2] = t1 /\ v[4] = LastTerm(i) /\ v[5] = len[i] /\ tlen[t1] = 0 BY <2>2, <1>3
        <3>2. CASE \E k \in Idx : N <= k /\ k <= len[p] /\ log[p][k] >= T
            <4>1. PICK k \in Idx : N <= k /\ k <= len[i] /\ log[i][k] >= T BY <3>2, <3>1
            <4>2. log[i][k] <= LastTerm(i) BY <4>1, MonoLast
            <4>3. LastTerm(i) \in Int /\ log[i][k] \in Int /\ len[i] \in Int /\ k \in Int BY <1>0, LastTermType DEF TF, Idx
            <4>4. LastTerm(i) > T \/ (LastTerm(i) = T /\ len[i] >= N) BY <4>1, <4>2, <4>3
            <4> QED BY <3>1, <4>4
        <3>3. CASE LackBetween(T, N, term[p])
            <4>1. PICK t \in Terms : T < t /\ t <= term[i] /\ tlen[t] > 0 /\ ~Has(t, N, T)
                BY <3>3, <3>1 DEF LackBetween
            <4>2. t # t1 BY <4>1, <3>1
            <4>3. t <= t1 - 1 BY <4>1, <4>2, <1>i DEF Terms
            <4> QED BY <4>1, <4>3, <3>1 DEF LackBetween, Has
        <3> QED BY <3>2, <3>3 DEF AckOK
    <2> QED BY <2>1, <2>2, <1>3
<1> QED BY <1>1, <1>2, <1>3 DEF AckOK

THEOREM StepCampaignC ==
    ASSUME LIndInv, NEW i \in Server, LCampaign(i)
    PROVE LIndInv'
<1>0. LMInv /\ LIndRest /\ LTypeOK BY LIndSplit DEF LMInv
<1>1. IndInv' /\ LTypeOK' /\ LogInv'
    <2>1. [LNext]_allvars BY DEF LNext
    <2> QED BY <2>1, <1>0, StepLM DEF LMInv
<1>t. TF /\ Ty1 /\ RoleTy /\ Ty9 /\ Ty12 /\ Ty13 /\ Ty1' BY <1>0, <1>1, TySplit, TySplitP, RoleType, TypeFacts DEF LMInv
<1> DEFINE t1 == term[i] + 1
           nr == <<i, t1, len[i], LastTerm(i)>>
           nv == <<i, t1, i, LastTerm(i), len[i], tlen[t1] = 0>>
<1>c. /\ role[i] # Leader
      /\ term' = [term EXCEPT ![i] = t1]
      /\ role' = [role EXCEPT ![i] = Candidate]
      /\ voted' = voted \cup {<<i, t1, i>>}
      /\ msgs' = msgs \cup {[type |-> "VoteReq", from |-> i, to |-> q, term |-> t1, ok |-> FALSE] : q \in Server \ {i}}
      /\ UNCHANGED elected
      /\ vinfo' = vinfo \cup {nr}
      /\ votedL' = votedL \cup {nv}
      /\ UNCHANGED <<log, len, commit, matchI, amsgs, electedL, tlog, tlen, committedG>>
    BY DEF LCampaign, Campaign
<1>i. \A j \in Server : term[j] \in Int /\ term'[j] \in Int /\ term'[j] >= term[j] BY <1>c, <1>t DEF Ty1, TF
<1>ti. term'[i] = t1 BY <1>c, <1>t DEF Ty1
<1>L. \A j \in Server : LastTerm(j)' = LastTerm(j) BY <1>c DEF LastTerm
<1>R. \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j] /\ j # i
    BY <1>c, <1>t DEF Ty1, RoleTy
<1>mono. Mono BY <1>0 DEF LIndRest
<1>ack. \A q \in Server, T \in Int, N \in Int : AckOK(q, T, N) => AckOK(q, T, N)'
    <2>1. t1 \in Int /\ t1 >= term[i] BY <1>i
    <2> QED BY <2>1, <1>0, <1>mono, <1>c, <1>i, <1>ti, AckVote
<1>1a. ReqInv'
    <2>1. \A m \in msgs' : m.type = "VoteReq" => \E r \in vinfo' : r[1] = m.from /\ r[2] = m.term
        BY <1>0, <1>c DEF LIndRest, ReqInv
    <2>2. ASSUME NEW r \in vinfo' PROVE r[2] <= term'[r[1]]
        <3>1. CASE r = nr BY <3>1, <1>ti, <1>i
        <3>2. CASE r \in vinfo
            <4>1. r[1] \in Server /\ r[2] \in Int BY <3>2, <1>t DEF Ty9, Terms
            <4>2. r[2] <= term[r[1]] BY <3>2, <1>0 DEF LIndRest, ReqInv
            <4> QED BY <4>1, <4>2, <1>i
        <3> QED BY <3>1, <3>2, <1>c
    <2>3. ASSUME NEW r \in vinfo', role'[r[1]] = Candidate, term'[r[1]] = r[2]
          PROVE r[3] = len'[r[1]] /\ r[4] = LastTerm(r[1])'
        <3>1. CASE r = nr BY <3>1, <1>c, <1>L
        <3>2. CASE r \in vinfo /\ r[1] = i
            <4>1. r[2] <= term[i] BY <3>2, <1>0 DEF LIndRest, ReqInv
            <4> QED BY <4>1, <3>2, <2>3, <1>ti, <1>i
        <3>3. CASE r \in vinfo /\ r[1] # i
            <4>1. role[r[1]] = Candidate /\ term[r[1]] = r[2] BY <3>3, <2>3, <1>c, <1>t DEF Ty9, Ty1, RoleTy
            <4> QED BY <4>1, <3>3, <1>0, <1>c, <1>L, <1>t DEF LIndRest, ReqInv, Ty9
        <3> QED BY <3>1, <3>2, <3>3, <1>c
    <2> QED BY <2>1, <2>2, <2>3 DEF ReqInv
<1>1b. VotedLLink' BY <1>0, <1>c DEF LIndRest, VotedLLink
<1>1c. VoteUp'
    <2>1. ASSUME NEW v \in votedL' PROVE term'[v[3]] >= v[2]
        <3>1. CASE v = nv BY <3>1, <1>ti, <1>i
        <3>2. CASE v \in votedL
            <4>1. v[3] \in Server /\ v[2] \in Int BY <3>2, <1>t DEF Ty12, Terms
            <4>2. term[v[3]] >= v[2] BY <3>2, <1>0 DEF LIndRest, VoteUp
            <4> QED BY <4>1, <4>2, <1>i
        <3> QED BY <3>1, <3>2, <1>c
    <2>2. ASSUME NEW v \in votedL', role'[v[3]] = Candidate, term'[v[3]] = v[2]
          PROVE UpToDateWrt(v[3], v[4], v[5])'
        <3>1. CASE v = nv
            <4>1. v[3] = i /\ v[4] = LastTerm(i) /\ v[5] = len[i] BY <3>1
            <4>2. len[i] \in Int /\ len'[i] = len[i] /\ LastTerm(i)' = LastTerm(i) BY <1>t, <1>c, <1>L DEF TF
            <4> QED BY <4>1, <4>2 DEF UpToDateWrt
        <3>2. CASE v \in votedL /\ v[3] = i
            <4>1. term[i] >= v[2] BY <3>2, <1>0 DEF LIndRest, VoteUp
            <4> QED BY <4>1, <3>2, <2>2, <1>ti, <1>i
        <3>3. CASE v \in votedL /\ v[3] # i
            <4>1. role[v[3]] = Candidate /\ term[v[3]] = v[2] BY <3>3, <2>2, <1>c, <1>t DEF Ty12, Ty1, RoleTy
            <4> QED BY <4>1, <3>3, <1>0, <1>c, <1>L, <1>t DEF LIndRest, VoteUp, UpToDateWrt, Ty12
        <3> QED BY <3>1, <3>2, <3>3, <1>c
    <2> QED BY <2>1, <2>2 DEF VoteUp
<1>1d. VotedEarly' /\ ElectedLInv'
    <2>1. VotedEarly' BY <1>0, <1>c DEF LIndRest, VotedEarly
    <2>2. ElectedLInv'
        <3> SUFFICES ASSUME NEW e \in electedL
                     PROVE \E Q \in SUBSET Server : IsQuorum(Q) /\ \A j \in Q : \E v \in votedL' :
                               v[1] = j /\ v[2] = e[1] /\ v[3] = e[2] /\ v[6]
                               /\ (v[4] < e[3] \/ (v[4] = e[3] /\ v[5] <= e[4]))
            BY <1>c DEF ElectedLInv
        <3>1. PICK Q \in SUBSET Server : IsQuorum(Q) /\ \A j \in Q : \E v \in votedL :
                               v[1] = j /\ v[2] = e[1] /\ v[3] = e[2] /\ v[6]
                               /\ (v[4] < e[3] \/ (v[4] = e[3] /\ v[5] <= e[4]))
            BY <1>0 DEF LIndRest, ElectedLInv
        <3> QED BY <3>1, <1>c
    <2> QED BY <2>1, <2>2
<1>1e. (Mono /\ ElectLog /\ AppReqCommit /\ CommitBound /\ CommitInTlog /\ LeaderCompleteT)'
    BY <1>0, <1>c DEF LIndRest, Mono, ElectLog, AppReqCommit, CommitBound, CommitInTlog, LeaderCompleteT, Has
<1>1f. CommitInv'
    BY <1>0, <1>c, <1>i, <1>t DEF LIndRest, CommitInv, Ty13, Terms
<1>1g. MatchInv'
    <2> SUFFICES ASSUME NEW j \in Server, role'[j] = Leader, NEW q \in Server \ {j}
                 PROVE AckUpTo(q, term[j], matchI[j][q])'
        BY DEF MatchInv
    <2>1. role[j] = Leader /\ term'[j] = term[j] BY <1>R
    <2>2. AckUpTo(q, term[j], matchI[j][q]) BY <2>1, <1>0 DEF LIndRest, MatchInv
    <2> QED BY <2>1, <2>2, <1>i, <1>ack, <1>c DEF AckUpTo, Idx
<1>1h. AppRespInv'
    <2> SUFFICES ASSUME NEW m \in amsgs', m.type = "AppResp"
                 PROVE AckUpTo(m.from, m.term, m.match)'
        BY DEF AppRespInv
    <2>1. AckUpTo(m.from, m.term, m.match) BY <1>0, <1>c DEF LIndRest, AppRespInv
    <2>2. m.from \in Server /\ m.term \in Int BY <1>0, <1>c DEF LTypeOK, Terms
    <2> QED BY <2>1, <2>2, <1>ack, <1>c DEF AckUpTo, Idx
<1>1i. CommitQ'
    <2> SUFFICES ASSUME NEW c \in committedG
                 PROVE \E N \in Idx :
                          /\ c[1] <= N /\ Has(c[3], N, c[3]) /\ <<N, c[3], c[3]>> \in committedG
                          /\ \E Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N)'
        BY <1>c DEF CommitQ, Has
    <2>1. PICK N \in Idx : /\ c[1] <= N /\ Has(c[3], N, c[3]) /\ <<N, c[3], c[3]>> \in committedG
                           /\ \E Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N)
        BY <1>0 DEF LIndRest, CommitQ
    <2>2. PICK Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N) BY <2>1
    <2>3. c[3] \in Int /\ N \in Int BY <1>t DEF Ty13, Terms, Idx
    <2>4. \A p \in Q : AckOK(p, c[3], N)' BY <2>2, <2>3, <1>ack
    <2> QED BY <2>1, <2>2, <2>4
<1> QED BY <1>1, <1>1a, <1>1b, <1>1c, <1>1d, <1>1e, <1>1f, <1>1g, <1>1h, <1>1i, LIndSplitP DEF LIndRest

-----------------------------------------------------------------------------
(* HandleVoteReq                                                           *)
THEOREM StepVoteReqC ==
    ASSUME LIndInv, NEW i \in Server, NEW m \in msgs, NEW r \in vinfo, LHandleVoteReq(i, m, r)
    PROVE LIndInv'
<1>0. LMInv /\ LIndRest /\ LTypeOK BY LIndSplit DEF LMInv
<1>1. IndInv' /\ LTypeOK' /\ LogInv'
    <2>1. [LNext]_allvars BY DEF LNext
    <2> QED BY <2>1, <1>0, StepLM DEF LMInv
<1>t. TF /\ Ty1 /\ RoleTy /\ Ty8 /\ Ty9 /\ Ty12 /\ Ty13 /\ Ty1' BY <1>0, <1>1, TySplit, TySplitP, RoleType, TypeFacts DEF LMInv
<1> DEFINE up == m.term > term[i]
           t1 == IF up THEN m.term ELSE term[i]
           v1 == IF up THEN Nil ELSE vote[i]
           grant == m.term = t1 /\ (v1 = Nil \/ v1 = m.from)
                    /\ (r[4] > LastTerm(i) \/ (r[4] = LastTerm(i) /\ r[3] >= len[i]))
           nv == <<i, t1, m.from, LastTerm(i), len[i], tlen[t1] = 0>>
<1>c. /\ m.type = "VoteReq" /\ m.to = i /\ r[1] = m.from /\ r[2] = m.term
      /\ term' = [term EXCEPT ![i] = t1]
      /\ role' = [role EXCEPT ![i] = IF up THEN Follower ELSE role[i]]
      /\ votedL' = IF grant THEN votedL \cup {nv} ELSE votedL
      /\ msgs' = msgs \cup {[type |-> "VoteResp", from |-> i, to |-> m.from, term |-> t1, ok |-> grant]}
      /\ UNCHANGED <<elected, log, len, commit, matchI, vinfo, amsgs, electedL, tlog, tlen, committedG>>
    BY DEF LHandleVoteReq
<1>ty. m.term \in Terms /\ term[i] \in 0..MaxTerm /\ m.from \in Server /\ r[3] \in 0..MaxLog /\ r[4] \in 0..MaxTerm
    BY <1>t, <1>c DEF Ty8, Ty1, Ty9
<1>t1. t1 \in Int /\ t1 >= term[i] BY <1>ty DEF Terms
<1>i. \A j \in Server : term[j] \in Int /\ term'[j] \in Int /\ term'[j] >= term[j] BY <1>c, <1>t, <1>t1 DEF Ty1, TF
<1>ti. term'[i] = t1 BY <1>c, <1>t DEF Ty1
<1>L. \A j \in Server : LastTerm(j)' = LastTerm(j) BY <1>c DEF LastTerm
<1>R. \A j \in Server : role'[j] # Follower => role[j] = role'[j] /\ term'[j] = term[j]
    BY <1>c, <1>t DEF Ty1, RoleTy
<1>V. votedL' \subseteq votedL \cup {nv} /\ votedL \subseteq votedL' /\ (grant => nv \in votedL')
    BY <1>c
<1>mono. Mono BY <1>0 DEF LIndRest
<1>ack. \A q \in Server, T \in Int, N \in Int : AckOK(q, T, N) => AckOK(q, T, N)'
    <2> SUFFICES ASSUME NEW q \in Server, NEW T \in Int, NEW N \in Int, AckOK(q, T, N) PROVE AckOK(q, T, N)'
        OBVIOUS
    <2>1. votedL' \subseteq votedL \cup {<<i, t1, m.from, LastTerm(i), len[i], tlen[t1] = 0>>} BY <1>V
    <2>2. UNCHANGED <<log, len, tlog, tlen>> BY <1>c
    <2> QED BY <2>1, <2>2, <1>t1, <1>V, <1>0, <1>mono, <1>i, <1>ti, AckVote
<1>1a. ReqInv'
    <2>1. \A mm \in msgs' : mm.type = "VoteReq" => \E rr \in vinfo' : rr[1] = mm.from /\ rr[2] = mm.term
        BY <1>0, <1>c DEF LIndRest, ReqInv
    <2>2. ASSUME NEW rr \in vinfo' PROVE rr[2] <= term'[rr[1]]
        <3>1. rr[1] \in Server /\ rr[2] \in Int BY <1>c, <1>t DEF Ty9, Terms
        <3>2. rr[2] <= term[rr[1]] BY <1>c, <1>0 DEF LIndRest, ReqInv
        <3> QED BY <3>1, <3>2, <1>i
    <2>3. ASSUME NEW rr \in vinfo', role'[rr[1]] = Candidate, term'[rr[1]] = rr[2]
          PROVE rr[3] = len'[rr[1]] /\ rr[4] = LastTerm(rr[1])'
        <3>1. rr[1] \in Server BY <1>c, <1>t DEF Ty9
        <3>2. role[rr[1]] = Candidate /\ term[rr[1]] = rr[2] BY <3>1, <2>3, <1>R
        <3> QED BY <3>1, <3>2, <1>c, <1>L, <1>0 DEF LIndRest, ReqInv
    <2> QED BY <2>1, <2>2, <2>3 DEF ReqInv
<1>1b. VotedLLink'
    <2>1. grant <=> m.term = t1 /\ (v1 = Nil \/ v1 = m.from)
                    /\ (r[4] > LastTerm(i) \/ (r[4] = LastTerm(i) /\ r[3] >= len[i]))
        OBVIOUS
    <2>2. voted' = IF grant THEN voted \cup {<<i, t1, m.from>>} ELSE voted BY DEF LHandleVoteReq
    <2> QED BY <2>2, <1>c, <1>0 DEF LIndRest, VotedLLink
<1>1c. VoteUp'
    <2>1. ASSUME NEW v \in votedL' PROVE term'[v[3]] >= v[2]
        <3>1. CASE v = nv /\ grant
            <4>1. \E rr \in vinfo : rr[1] = m.from /\ rr[2] = m.term BY <1>c, <1>0 DEF LIndRest, ReqInv
            <4>2. term[m.from] >= m.term BY <4>1, <1>0 DEF LIndRest, ReqInv
            <4>3. v[2] = m.term /\ v[3] = m.from BY <3>1
            <4>4. term[m.from] \in Int /\ term'[m.from] \in Int /\ term'[m.from] >= term[m.from] BY <1>i, <1>ty
            <4>5. m.term \in Int BY <1>ty DEF Terms
            <4>6. term'[m.from] >= m.term BY <4>2, <4>4, <4>5
            <4> QED BY <4>3, <4>6
        <3>2. CASE v \in votedL
            <4>1. v[3] \in Server /\ v[2] \in Int BY <3>2, <1>t DEF Ty12, Terms
            <4>2. term[v[3]] >= v[2] BY <3>2, <1>0 DEF LIndRest, VoteUp
            <4> QED BY <4>1, <4>2, <1>i
        <3> QED BY <3>1, <3>2, <1>c
    <2>2. ASSUME NEW v \in votedL', role'[v[3]] = Candidate, term'[v[3]] = v[2]
          PROVE UpToDateWrt(v[3], v[4], v[5])'
        <3>1. CASE v = nv /\ grant
            <4>1. role[m.from] = Candidate /\ term[m.from] = m.term BY <3>1, <2>2, <1>R, <1>ty
            <4>2. r[3] = len[m.from] /\ r[4] = LastTerm(m.from) BY <4>1, <1>c, <1>0 DEF LIndRest, ReqInv
            <4>3. LastTerm(i) < LastTerm(m.from) \/ (LastTerm(i) = LastTerm(m.from) /\ len[i] <= len[m.from])
                BY <4>2, <3>1, <1>ty, LastTermType, <1>0 DEF TF
            <4>4. v[3] = m.from /\ v[4] = LastTerm(i) /\ v[5] = len[i] BY <3>1
            <4>5. LastTerm(m.from)' = LastTerm(m.from) /\ len'[m.from] = len[m.from] BY <1>L, <1>c, <1>ty
            <4> QED BY <4>3, <4>4, <4>5 DEF UpToDateWrt
        <3>2. CASE v \in votedL
            <4>1. v[3] \in Server BY <3>2, <1>t DEF Ty12
            <4>2. role[v[3]] = Candidate /\ term[v[3]] = v[2] BY <4>1, <2>2, <1>R
            <4> QED BY <4>1, <4>2, <3>2, <1>0, <1>c, <1>L DEF LIndRest, VoteUp, UpToDateWrt
        <3> QED BY <3>1, <3>2, <1>c
    <2> QED BY <2>1, <2>2 DEF VoteUp
<1>1d. VotedEarly' /\ ElectedLInv'
    <2>1. VotedEarly' BY <1>0, <1>c DEF LIndRest, VotedEarly
    <2>2. ElectedLInv'
        <3> SUFFICES ASSUME NEW e \in electedL
                     PROVE \E Q \in SUBSET Server : IsQuorum(Q) /\ \A j \in Q : \E v \in votedL' :
                               v[1] = j /\ v[2] = e[1] /\ v[3] = e[2] /\ v[6]
                               /\ (v[4] < e[3] \/ (v[4] = e[3] /\ v[5] <= e[4]))
            BY <1>c DEF ElectedLInv
        <3>1. PICK Q \in SUBSET Server : IsQuorum(Q) /\ \A j \in Q : \E v \in votedL :
                               v[1] = j /\ v[2] = e[1] /\ v[3] = e[2] /\ v[6]
                               /\ (v[4] < e[3] \/ (v[4] = e[3] /\ v[5] <= e[4]))
            BY <1>0 DEF LIndRest, ElectedLInv
        <3> QED BY <3>1, <1>V
    <2> QED BY <2>1, <2>2
<1>1e. (Mono /\ ElectLog /\ AppReqCommit /\ CommitBound /\ CommitInTlog /\ LeaderCompleteT)'
    BY <1>0, <1>c DEF LIndRest, Mono, ElectLog, AppReqCommit, CommitBound, CommitInTlog, LeaderCompleteT, Has
<1>1f. CommitInv'
    BY <1>0, <1>c, <1>i, <1>t DEF LIndRest, CommitInv, Ty13, Terms
<1>1g. MatchInv'
    <2> SUFFICES ASSUME NEW j \in Server, role'[j] = Leader, NEW q \in Server \ {j}
                 PROVE AckUpTo(q, term[j], matchI[j][q])'
        BY DEF MatchInv
    <2>1. role[j] = Leader /\ term'[j] = term[j] BY <1>R
    <2>2. AckUpTo(q, term[j], matchI[j][q]) BY <2>1, <1>0 DEF LIndRest, MatchInv
    <2> QED BY <2>1, <2>2, <1>i, <1>ack, <1>c DEF AckUpTo, Idx
<1>1h. AppRespInv'
    <2> SUFFICES ASSUME NEW mm \in amsgs', mm.type = "AppResp"
                 PROVE AckUpTo(mm.from, mm.term, mm.match)'
        BY DEF AppRespInv
    <2>1. AckUpTo(mm.from, mm.term, mm.match) BY <1>0, <1>c DEF LIndRest, AppRespInv
    <2>2. mm.from \in Server /\ mm.term \in Int BY <1>0, <1>c DEF LTypeOK, Terms
    <2> QED BY <2>1, <2>2, <1>ack, <1>c DEF AckUpTo, Idx
<1>1i. CommitQ'
    <2> SUFFICES ASSUME NEW c \in committedG
                 PROVE \E N \in Idx :
                          /\ c[1] <= N /\ Has(c[3], N, c[3]) /\ <<N, c[3], c[3]>> \in committedG
                          /\ \E Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N)'
        BY <1>c DEF CommitQ, Has
    <2>1. PICK N \in Idx : /\ c[1] <= N /\ Has(c[3], N, c[3]) /\ <<N, c[3], c[3]>> \in committedG
                           /\ \E Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N)
        BY <1>0 DEF LIndRest, CommitQ
    <2>2. PICK Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N) BY <2>1
    <2>3. c[3] \in Int /\ N \in Int BY <1>t DEF Ty13, Terms, Idx
    <2>4. \A p \in Q : AckOK(p, c[3], N)' BY <2>2, <2>3, <1>ack
    <2> QED BY <2>1, <2>2, <2>4
<1> QED BY <1>1, <1>1a, <1>1b, <1>1c, <1>1d, <1>1e, <1>1f, <1>1g, <1>1h, <1>1i, LIndSplitP DEF LIndRest

-----------------------------------------------------------------------------
(* Propose                                                                 *)
THEOREM StepProposeC ==
    ASSUME LIndInv, NEW i \in Server, Propose(i)
    PROVE LIndInv'
<1>0. LMInv /\ LIndRest /\ LTypeOK BY LIndSplit DEF LMInv
<1>1. IndInv' /\ LTypeOK' /\ LogInv'
    <2>1. [LNext]_allvars BY DEF LNext
    <2> QED BY <2>1, <1>0, StepLM DEF LMInv
<1>t. TF /\ Ty1 /\ Ty2 /\ Ty3 /\ Ty6 /\ Ty7 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY <1>0, TySplit, TypeFacts
<1> DEFINE t == term[i]
           L == len[i]
           nl == [log[i] EXCEPT ![L + 1] = t]
<1>c. /\ role[i] = Leader /\ L < MaxLog
      /\ log' = [log EXCEPT ![i] = nl] /\ len' = [len EXCEPT ![i] = L + 1]
      /\ tlog' = [tlog EXCEPT ![t] = nl] /\ tlen' = [tlen EXCEPT ![t] = L + 1]
      /\ UNCHANGED <<evars, commit, matchI, vinfo, amsgs, electedL, votedL, committedG>>
    BY DEF Propose
<1>d. t \in Terms /\ L \in 0..MaxLog /\ L + 1 \in Idx
    BY <1>c, <1>0, <1>t, Bounds DEF TF, LIndInv, LMInv, LogInv, RoleTerm, Terms, Idx
<1>e. log[i] \in [Idx -> 0..MaxTerm] BY <1>t DEF Ty2
<1>f. nl[L + 1] = t /\ \A x \in Idx : x # L + 1 => nl[x] = log[i][x]
    BY <1>d, <1>e DEF Terms
<1>g. /\ \A j \in Server : log'[j] = IF j = i THEN nl ELSE log[j]
      /\ \A j \in Server : len'[j] = IF j = i THEN L + 1 ELSE len[j]
      /\ \A u \in Terms : tlog'[u] = IF u = t THEN nl ELSE tlog[u]
      /\ \A u \in Terms : tlen'[u] = IF u = t THEN L + 1 ELSE tlen[u]
    BY <1>c, <1>d, <1>t DEF Ty2, Ty3, Ty6, Ty7
<1>a. L >= 1 /\ L = tlen[t] /\ Agree(log[i], tlog[t], L) BY <1>c, <1>0 DEF LMInv, LogInv, LeaderLog
<1>eb. log[i][len[i]] <= term[i]
    <2>0. len[i] \in Idx BY <1>a, <1>d, Bounds DEF Idx
    <2>1. \A x \in Idx : x <= len[i] => 1 <= log[i][x] /\ log[i][x] <= term[i]
        BY <1>0 DEF LMInv, LogInv, EntryBound
    <2>2. len[i] <= len[i] => 1 <= log[i][len[i]] /\ log[i][len[i]] <= term[i] BY <2>0, <2>1
    <2>3. len[i] \in Int BY <2>0, Bounds DEF Idx
    <2> QED BY <2>2, <2>3
<1>tl. \A u \in Terms : tlen[u] \in 0..MaxLog /\ tlen'[u] \in Int /\ tlen'[u] >= tlen[u]
    BY <1>g, <1>t, <1>d, <1>a DEF TF
\* Has only gains <<L+1, t>> in tlog[t]
<1>H1. \A u \in Terms, n \in Idx : \A e : Has(u, n, e) => Has(u, n, e)'
    BY <1>g, <1>a, <1>f, <1>tl, <1>d DEF Has, Agree, Idx
<1>H2. \A u \in Terms, n \in Idx, e \in Int : e < u => (Has(u, n, e)' => Has(u, n, e))
    <2> SUFFICES ASSUME NEW u \in Terms, NEW n \in Idx, NEW e \in Int, e < u, Has(u, n, e)'
                 PROVE Has(u, n, e)
        OBVIOUS
    <2>1. CASE u = t
        <3>1. n <= L + 1 /\ nl[n] = e BY <2>1, <1>g DEF Has
        <3>2. n # L + 1 BY <3>1, <1>f, <2>1
        <3>3. n <= L BY <3>1, <3>2, <1>d DEF Idx
        <3> QED BY <3>1, <3>3, <1>f, <1>a, <2>1 DEF Has, Agree, Idx
    <2>2. CASE u # t BY <2>2, <1>g DEF Has
    <2> QED BY <2>1, <2>2
<1>LB. \A lo \in Int, n \in Idx : \A hi : LackBetween(lo, n, hi) => LackBetween(lo, n, hi)'
    <2> SUFFICES ASSUME NEW lo \in Int, NEW n \in Idx, NEW hi, LackBetween(lo, n, hi)
                 PROVE LackBetween(lo, n, hi)'
        OBVIOUS
    <2>1. PICK u \in Terms : lo < u /\ u <= hi /\ tlen[u] > 0 /\ ~Has(u, n, lo) BY DEF LackBetween
    <2>2. tlen'[u] > 0 BY <2>1, <1>tl
    <2>3. ~Has(u, n, lo)' BY <2>1, <1>H2
    <2> QED BY <2>1, <2>2, <2>3 DEF LackBetween
<1>ack. \A q \in Server, T \in Int, N \in Idx : AckOK(q, T, N) => AckOK(q, T, N)'
    <2> SUFFICES ASSUME NEW q \in Server, NEW T \in Int, NEW N \in Idx, AckOK(q, T, N) PROVE AckOK(q, T, N)'
        OBVIOUS
    <2>1. term'[q] >= T BY <1>c DEF AckOK, evars
    <2>2. (\/ \E k \in Idx : N <= k /\ k <= len[q] /\ log[q][k] >= T
           \/ LackBetween(T, N, term[q]))'
        <3>1. CASE \E k \in Idx : N <= k /\ k <= len[q] /\ log[q][k] >= T
            <4>1. PICK k \in Idx : N <= k /\ k <= len[q] /\ log[q][k] >= T BY <3>1
            <4>2. k <= len'[q] /\ log'[q][k] = log[q][k]
                BY <4>1, <1>g, <1>f, <1>d, <1>t DEF TF, Idx
            <4> QED BY <4>1, <4>2
        <3>2. CASE LackBetween(T, N, term[q]) BY <3>2, <1>LB, <1>c DEF evars
        <3> QED BY <3>1, <3>2 DEF AckOK
    <2>3. (\A v \in votedL : v[1] = q /\ v[2] > T /\ v[6] =>
              \/ v[4] > T \/ (v[4] = T /\ v[5] >= N)
              \/ LackBetween(T, N, v[2] - 1))'
        <3> SUFFICES ASSUME NEW v \in votedL, v[1] = q, v[2] > T, v[6]
                     PROVE (\/ v[4] > T \/ (v[4] = T /\ v[5] >= N)
                            \/ LackBetween(T, N, v[2] - 1))'
            BY <1>c
        <3>1. \/ v[4] > T \/ (v[4] = T /\ v[5] >= N)
              \/ LackBetween(T, N, v[2] - 1)
            BY DEF AckOK
        <3> QED BY <3>1, <1>LB
    <2> QED BY <2>1, <2>2, <2>3 DEF AckOK
<1>up. \A q \in Server, T \in Terms, M \in 0..MaxLog : AckUpTo(q, T, M) => AckUpTo(q, T, M)'
    <2> SUFFICES ASSUME NEW q \in Server, NEW T \in Terms, NEW M \in 0..MaxLog, AckUpTo(q, T, M)
                 PROVE AckUpTo(q, T, M)'
        OBVIOUS
    <2>1. M <= tlen'[T] BY <1>tl DEF AckUpTo
    <2>2. ASSUME NEW n \in Idx, n <= M, tlog'[T][n] = T PROVE AckOK(q, T, n)'
        <3>2. n <= tlen[T] BY <2>2, <1>tl DEF AckUpTo, Idx
        <3>3. tlog'[T][n] = tlog[T][n]
            <4>1. CASE T = t
                <5>1. n <= L /\ n # L + 1 BY <4>1, <3>2, <1>a, <1>d DEF Idx
                <5>2. tlog'[T][n] = nl[n] BY <4>1, <1>g
                <5> QED BY <5>1, <5>2, <4>1, <1>f, <1>a DEF Agree
            <4>2. CASE T # t BY <4>2, <1>g
            <4> QED BY <4>1, <4>2
        <3>4. AckOK(q, T, n) BY <2>2, <3>3 DEF AckUpTo
        <3> QED BY <3>4, <1>ack DEF Terms
    <2> QED BY <2>1, <2>2 DEF AckUpTo
<1>1a. (ReqInv /\ VotedLLink /\ VoteUp /\ VotedEarly /\ ElectedLInv)'
    <2>1. \A j \in Server : role[j] = Candidate => j # i BY <1>c
    <2>2. \A j \in Server : j # i => len'[j] = len[j] /\ log'[j] = log[j] BY <1>g
    <2>3. \A j \in Server : role[j] = Candidate => LastTerm(j)' = LastTerm(j) BY <2>1, <2>2 DEF LastTerm
    <2>4. ReqInv'
        <3>1. \A r \in vinfo : r[1] \in Server BY <1>0 DEF LTypeOK
        <3>2. ASSUME NEW r \in vinfo, role[r[1]] = Candidate, term[r[1]] = r[2]
              PROVE r[3] = len'[r[1]] /\ r[4] = LastTerm(r[1])'
            BY <3>1, <3>2, <2>1, <2>2, <2>3, <1>0 DEF LIndRest, ReqInv
        <3> QED BY <3>2, <1>c, <1>0 DEF LIndRest, ReqInv, evars
    <2>5. VoteUp'
        <3>1. \A v \in votedL : v[3] \in Server BY <1>t DEF Ty12
        <3>2. ASSUME NEW v \in votedL, role[v[3]] = Candidate, term[v[3]] = v[2]
              PROVE UpToDateWrt(v[3], v[4], v[5])'
            <4>1. UpToDateWrt(v[3], v[4], v[5]) BY <3>2, <1>0 DEF LIndRest, VoteUp
            <4>2. len'[v[3]] = len[v[3]] /\ LastTerm(v[3])' = LastTerm(v[3]) BY <3>1, <3>2, <2>1, <2>2, <2>3
            <4> QED BY <4>1, <4>2 DEF UpToDateWrt
        <3> QED BY <3>2, <1>c, <1>0 DEF LIndRest, VoteUp, evars
    <2>6. VotedEarly'
        <3> SUFFICES ASSUME NEW v \in votedL, tlen'[v[2]] = 0 PROVE v[6] BY <1>c DEF VotedEarly
        <3>1. v[2] \in Terms BY <1>t DEF Ty12
        <3>2. tlen[v[2]] = 0 BY <3>1, <1>tl
        <3> QED BY <3>2, <1>0 DEF LIndRest, VotedEarly
    <2> QED BY <2>4, <2>5, <2>6, <1>c, <1>0 DEF LIndRest, VotedLLink, ElectedLInv, evars
<1>1b. Mono'
    <2>1. ASSUME NEW j \in Server, NEW k \in Idx, k < len'[j] PROVE log'[j][k] <= log'[j][k + 1]
        <3>1. CASE j # i BY <3>1, <2>1, <1>g, <1>0 DEF LIndRest, Mono
        <3>2. CASE j = i /\ k < L
            <4>1. k + 1 \in Idx /\ k + 1 # L + 1 /\ k # L + 1 BY <3>2, <1>d, Bounds DEF Idx
            <4> QED BY <3>2, <4>1, <1>f, <1>g, <1>0 DEF LIndRest, Mono
        <3>3. CASE j = i /\ k = L
            <4>1. log[i][L] <= t BY <1>eb
            <4>2. L \in Idx BY <1>a, <1>d DEF Idx
            <4> QED BY <3>3, <4>1, <4>2, <1>f, <1>g, <1>d DEF Idx
        <3> QED BY <3>1, <3>2, <3>3, <2>1, <1>g, <1>d DEF Idx
    <2>2. ASSUME NEW u \in Terms, NEW k \in Idx, k < tlen'[u] PROVE tlog'[u][k] <= tlog'[u][k + 1]
        <3>1. CASE u # t BY <3>1, <2>2, <1>g, <1>0 DEF LIndRest, Mono
        <3>2. CASE u = t /\ k < L
            <4>1. k + 1 \in Idx /\ k + 1 # L + 1 /\ k # L + 1 /\ k + 1 <= L BY <3>2, <1>d, Bounds DEF Idx
            <4>2. log[i][k] <= log[i][k + 1] BY <3>2, <4>1, <1>0 DEF LIndRest, Mono
            <4> QED BY <3>2, <4>1, <4>2, <1>f, <1>g
        <3>3. CASE u = t /\ k = L
            <4>1. log[i][L] <= t BY <1>eb
            <4>2. L \in Idx BY <1>a, <1>d DEF Idx
            <4> QED BY <3>3, <4>1, <4>2, <1>f, <1>g, <1>d DEF Idx
        <3> QED BY <3>1, <3>2, <3>3, <2>2, <1>g, <1>d DEF Idx
    <2> QED BY <2>1, <2>2 DEF Mono
<1>1c. ElectLog'
    <2>1. \A e \in elected : e[1] \in Terms /\ tlen'[e[1]] > 0 BY <1>c, <1>0, <1>tl DEF LIndRest, ElectLog, evars
    <2>2. ASSUME NEW e \in electedL
          PROVE /\ <<e[1], e[2]>> \in elected
                /\ e[4] < tlen'[e[1]] /\ tlog'[e[1]][e[4] + 1] = e[1] /\ e[3] < e[1]
                /\ IF e[4] = 0 THEN e[3] = 0 ELSE tlog'[e[1]][e[4]] = e[3]
        <3>1. /\ <<e[1], e[2]>> \in elected
              /\ e[4] < tlen[e[1]] /\ tlog[e[1]][e[4] + 1] = e[1] /\ e[3] < e[1]
              /\ IF e[4] = 0 THEN e[3] = 0 ELSE tlog[e[1]][e[4]] = e[3]
            BY <1>0 DEF LIndRest, ElectLog
        <3>2. e[1] \in Terms /\ e[4] \in 0..MaxLog BY <1>t DEF Ty11
        <3>3. Has(e[1], e[4] + 1, e[1]) BY <3>1, <3>2, <1>tl DEF Has
        <3>4. e[4] + 1 \in Idx BY <3>1, <3>2, <1>tl, Bounds DEF Idx
        <3>5. Has(e[1], e[4] + 1, e[1])' BY <3>3, <3>4, <3>2, <1>H1
        <3>6. e[4] # 0 => Has(e[1], e[4], e[3])' BY <3>1, <3>2, <1>H1, <1>tl DEF Has, Idx
        <3> QED BY <3>1, <3>2, <3>5, <3>6, <1>c, <1>tl DEF Has, evars
    <2>3. \A e \in elected' : \E f \in electedL' : f[1] = e[1] /\ f[2] = e[2]
        BY <1>c, <1>0 DEF LIndRest, ElectLog, evars
    <2>4. elected' = elected /\ electedL' = electedL BY <1>c DEF evars
    <2> QED BY <2>1, <2>2, <2>3, <2>4 DEF ElectLog
<1>1d. (AppReqCommit /\ CommitBound /\ CommitInTlog /\ LeaderCompleteT)'
    <2>1. AppReqCommit' BY <1>c, <1>0 DEF LIndRest, AppReqCommit
    <2>2. CommitBound' BY <1>c, <1>0, <1>g, <1>t DEF LIndRest, CommitBound, TF
    <2>3. CommitInTlog'
        <3> SUFFICES ASSUME NEW c \in committedG PROVE Has(c[3], c[1], c[2])' BY <1>c DEF CommitInTlog
        <3> QED BY <1>H1, <1>0, <1>t DEF LIndRest, CommitInTlog, Ty13
    <2>4. LeaderCompleteT'
        <3> SUFFICES ASSUME NEW c \in committedG, NEW u \in Terms, u > c[3], tlen'[u] > 0
                     PROVE Has(u, c[1], c[2])'
            BY <1>c DEF LeaderCompleteT
        <3>1. c[1] \in Idx /\ c[3] \in Terms BY <1>t DEF Ty13
        <3>2. CASE tlen[u] > 0 BY <3>2, <3>1, <1>H1, <1>0 DEF LIndRest, LeaderCompleteT
        <3>3. CASE tlen[u] = 0
            \* then u = t, but tlen[t] = L >= 1
            <4>1. u # t BY <3>3, <1>a
            <4> QED BY <4>1, <3>3, <1>g
        <3> QED BY <3>2, <3>3, <1>tl
    <2> QED BY <2>1, <2>2, <2>3, <2>4
<1>1e. CommitInv'
    <2> SUFFICES ASSUME NEW j \in Server, NEW k \in Idx, k <= commit'[j]
                 PROVE \E c \in committedG' : c[1] = k /\ c[2] = log'[j][k] /\ c[3] <= term'[j]
        BY DEF CommitInv
    <2>1. k <= commit[j] /\ commit[j] <= len[j] BY <1>c, <1>0 DEF LIndRest, CommitBound
    <2>2. log'[j][k] = log[j][k] BY <2>1, <1>g, <1>f, <1>t, <1>d DEF TF, Idx
    <2> QED BY <2>1, <2>2, <1>c, <1>0 DEF LIndRest, CommitInv, evars
<1>1f. MatchInv' /\ AppRespInv'
    <2>1. MatchInv'
        <3> SUFFICES ASSUME NEW j \in Server, role[j] = Leader, NEW q \in Server \ {j}
                     PROVE AckUpTo(q, term[j], matchI[j][q])'
            BY <1>c DEF MatchInv, evars
        <3>1. AckUpTo(q, term[j], matchI[j][q]) BY <1>0 DEF LIndRest, MatchInv
        <3>2. term[j] \in Terms /\ matchI[j][q] \in 0..MaxLog
            BY <1>0, <1>t, TySplit DEF LMInv, LogInv, RoleTerm, TF, Ty5, Terms
        <3> QED BY <3>1, <3>2, <1>up, <1>c DEF evars
    <2>2. AppRespInv'
        <3> SUFFICES ASSUME NEW m \in amsgs, m.type = "AppResp" PROVE AckUpTo(m.from, m.term, m.match)'
            BY <1>c DEF AppRespInv
        <3>1. AckUpTo(m.from, m.term, m.match) BY <1>0 DEF LIndRest, AppRespInv
        <3>2. m.from \in Server /\ m.term \in Terms /\ m.match \in 0..MaxLog BY <1>t DEF Ty10
        <3> QED BY <3>1, <3>2, <1>up
    <2> QED BY <2>1, <2>2
<1>1g. CommitQ'
    <2> SUFFICES ASSUME NEW c \in committedG
                 PROVE \E N \in Idx :
                          /\ c[1] <= N /\ Has(c[3], N, c[3])' /\ <<N, c[3], c[3]>> \in committedG
                          /\ \E Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N)'
        BY <1>c DEF CommitQ
    <2>1. PICK N \in Idx : /\ c[1] <= N /\ Has(c[3], N, c[3]) /\ <<N, c[3], c[3]>> \in committedG
                           /\ \E Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N)
        BY <1>0 DEF LIndRest, CommitQ
    <2>2. PICK Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N) BY <2>1
    <2>3. c[3] \in Terms BY <1>t DEF Ty13
    <2>4. \A p \in Q : AckOK(p, c[3], N)' BY <2>2, <2>3, <1>ack DEF Terms
    <2>5. Has(c[3], N, c[3])' BY <2>1, <2>3, <1>H1
    <2> QED BY <2>1, <2>2, <2>4, <2>5
<1> QED BY <1>1, <1>1a, <1>1b, <1>1c, <1>1d, <1>1e, <1>1f, <1>1g, LIndSplitP DEF LIndRest

-----------------------------------------------------------------------------
(* BecomeLeader, ElectedLInv only (the other conjuncts: Apalache)          *)
\* a candidate's term has no leader log yet
LEMMA CandNoTlog ==
    ASSUME LIndInv, NEW i \in Server, role[i] = Candidate, IsQuorum(votes[i])
    PROVE tlen[term[i]] = 0
<1>0. LTypeOK /\ IndInv /\ LogInv BY LIndSplit
<1>t. Ty1 /\ Ty7 BY <1>0, TySplit
<1>1. term[i] \in Terms BY <1>0, <1>t DEF LogInv, RoleTerm, Ty1, Terms
<1> SUFFICES ASSUME tlen[term[i]] # 0 PROVE FALSE BY <1>1, <1>t DEF Ty7
<1>2. tlen[term[i]] > 0 BY <1>1, <1>t DEF Ty7
<1>3. PICK j \in Server : <<term[i], j>> \in elected BY <1>0, <1>1, <1>2 DEF LogInv, TlogEl
<1>4. PICK Q \in SUBSET Server : IsQuorum(Q) /\ \A x \in Q : <<x, term[i], j>> \in voted
    BY <1>0, <1>3 DEF IndInv, VoteInv, ElectedInv
<1>5. \A x \in votes[i] : <<x, term[i], i>> \in voted BY <1>0 DEF IndInv, VoteInv, VotesInv
<1>6. votes[i] \in SUBSET Server BY <1>0 DEF IndInv, VoteInv, TypeOK
<1>7. PICK x \in Q \cap votes[i] : TRUE BY <1>4, <1>6, QuorumIntersect
<1>8. j = i BY <1>4, <1>5, <1>7, <1>0 DEF IndInv, VoteInv, VotedUnique
<1> QED BY <1>3, <1>8, <1>0 DEF IndInv, CandNotElected

THEOREM BecomeLeaderElectedL ==
    ASSUME LIndInv, NEW i \in Server, LBecomeLeader(i)
    PROVE ElectedLInv'
<1>0. LTypeOK /\ IndInv /\ LIndRest BY LIndSplit
<1>c. /\ role[i] = Candidate /\ IsQuorum(votes[i])
      /\ votedL' = votedL
      /\ electedL' = electedL \cup {<<term[i], i, LastTerm(i), len[i]>>}
    BY DEF LBecomeLeader, BecomeLeader
<1>1. tlen[term[i]] = 0 BY <1>c, CandNoTlog
<1>2. \A j \in votes[i] : \E v \in votedL :
          v[1] = j /\ v[2] = term[i] /\ v[3] = i /\ v[6]
          /\ (v[4] < LastTerm(i) \/ (v[4] = LastTerm(i) /\ v[5] <= len[i]))
    <2> SUFFICES ASSUME NEW j \in votes[i]
                 PROVE \E v \in votedL :
                          v[1] = j /\ v[2] = term[i] /\ v[3] = i /\ v[6]
                          /\ (v[4] < LastTerm(i) \/ (v[4] = LastTerm(i) /\ v[5] <= len[i]))
        OBVIOUS
    <2>1. <<j, term[i], i>> \in voted BY <1>0, <1>c DEF IndInv, VoteInv, VotesInv
    <2>2. PICK w \in votedL : w[1] = j /\ w[2] = term[i] /\ w[3] = i BY <2>1, <1>0 DEF LIndRest, VotedLLink
    <2>3. w[6] BY <2>2, <1>1, <1>0 DEF LIndRest, VotedEarly
    <2>4. UpToDateWrt(i, w[4], w[5]) BY <2>2, <1>c, <1>0 DEF LIndRest, VoteUp
    <2> QED BY <2>2, <2>3, <2>4 DEF UpToDateWrt
<1> QED BY <1>0, <1>c, <1>2, ElectedLFrame DEF LIndRest

-----------------------------------------------------------------------------
LEMMA LInitInvA == ASSUME LInit PROVE LIndInv
<1>1. IndInv /\ LTypeOK /\ LogInv BY InitLM DEF LMInv
<1>2. ReqInv /\ VotedLLink /\ VoteUp /\ VotedEarly /\ ElectedLInv
    BY DEF LInit, Init, ReqInv, VotedLLink, VoteUp, VotedEarly, ElectedLInv
<1>3. Mono /\ ElectLog /\ AppReqCommit
    BY DEF LInit, Init, Mono, ElectLog, AppReqCommit, Idx, Terms
<1>4. MatchInv /\ AppRespInv /\ CommitBound /\ CommitInv /\ CommitInTlog /\ LeaderCompleteT /\ CommitQ
    <2>1. MatchInv BY DEF LInit, Init, MatchInv
    <2>2. CommitBound BY DEF LInit, Init, CommitBound
    <2>3. CommitInv BY DEF LInit, Init, CommitInv, Idx
    <2> QED BY <2>1, <2>2, <2>3 DEF LInit, AppRespInv, CommitInTlog, LeaderCompleteT, CommitQ
<1> QED BY <1>1, <1>2, <1>3, <1>4 DEF LIndInv

LEMMA LInitInv == LInit => LIndInv
BY LInitInvA

THEOREM SafetyIfInductive ==
    LSpec /\ [](LIndInv /\ [LNext]_allvars => LIndInv') => [](LeaderCompleteness /\ StateMachineSafety)
<1>1. LSpec /\ [](LIndInv /\ [LNext]_allvars => LIndInv') => []LIndInv BY LInitInv, PTL DEF LSpec
<1> QED BY <1>1, PropsFromInv, PTL
=============================================================================
