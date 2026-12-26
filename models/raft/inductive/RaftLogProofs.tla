--------------------------- MODULE RaftLogProofs ---------------------------
(***************************************************************************)
(* TLAPS proof of LogMatching for the log fragment RaftLog, for any finite *)
(* set of servers and any bounds MaxTerm, MaxLog (no bound on messages).   *)
(* The election facts come from RaftElectionProofs: every step of RaftLog  *)
(* is a step of RaftElection on its variables (Simulation), so the proved  *)
(* inductive invariant IndInv of the election fragment holds in RaftLog.   *)
(* Check: scripts/raft_tlaps.sh                                            *)
(***************************************************************************)
EXTENDS RaftLog, RaftElectionProofs

ASSUME Bounds == MaxTerm \in Nat /\ MaxLog \in Nat

LMInv == IndInv /\ LTypeOK /\ LogInv

USE DEF Follower, Candidate, Leader

\* LTypeOK in pieces (the SMT backend does not cope with all of it at once)
Ty1 == term \in [Server -> 0..MaxTerm]
Ty2 == log \in [Server -> [Idx -> 0..MaxTerm]]
Ty3 == len \in [Server -> 0..MaxLog]
Ty4 == commit \in [Server -> 0..MaxLog]
Ty5 == matchI \in [Server -> [Server -> 0..MaxLog]]
Ty6 == tlog \in [Terms -> [Idx -> 0..MaxTerm]]
Ty7 == tlen \in [Terms -> 0..MaxLog]
Ty8 == \A m \in msgs : m.term \in Terms
Ty9 == \A r \in vinfo : r[1] \in Server /\ r[2] \in Terms /\ r[3] \in 0..MaxLog /\ r[4] \in 0..MaxTerm
Ty10 == \A m \in amsgs : m.type \in {"AppReq", "AppResp"} /\ m.from \in Server /\ m.to \in Server
                         /\ m.term \in Terms /\ m.idx \in 0..MaxLog /\ m.cnt \in 0..MaxLog
                         /\ m.ents \in [Idx -> 0..MaxTerm] /\ m.commit \in 0..MaxLog /\ m.match \in 0..MaxLog
Ty11 == \A e \in electedL : e[1] \in Terms /\ e[2] \in Server /\ e[3] \in 0..MaxTerm /\ e[4] \in 0..MaxLog
Ty12 == \A v \in votedL : v[1] \in Server /\ v[2] \in Terms /\ v[3] \in Server
                         /\ v[4] \in 0..MaxTerm /\ v[5] \in 0..MaxLog /\ v[6] \in BOOLEAN
Ty13 == \A c \in committedG : c[1] \in Idx /\ c[2] \in Terms /\ c[3] \in Terms

RoleTy == role \in [Server -> {Follower, Candidate, Leader}] /\ vote \in [Server -> Server \cup {Nil}]

LEMMA RoleType == IndInv => RoleTy
BY DEF IndInv, VoteInv, TypeOK, RoleTy

LEMMA TySplit == LTypeOK <=> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13
BY DEF LTypeOK, Ty1, Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13

LEMMA TySplitP == LTypeOK' <=> (Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13)'
BY DEF LTypeOK, Ty1, Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13

\* flat consequences of the types
TF ==
    /\ \A i \in Server : term[i] \in 0..MaxTerm /\ len[i] \in 0..MaxLog /\ commit[i] \in 0..MaxLog
                        /\ \A k \in Idx : log[i][k] \in 0..MaxTerm
    /\ \A t \in Terms : tlen[t] \in 0..MaxLog /\ \A k \in Idx : tlog[t][k] \in 0..MaxTerm
    /\ \A m \in amsgs : m.term \in Terms /\ m.idx \in 0..MaxLog /\ m.cnt \in 0..MaxLog /\ m.commit \in 0..MaxLog
                       /\ \A k \in Idx : m.ents[k] \in 0..MaxTerm

LEMMA TypeFacts == LTypeOK => TF
<1> SUFFICES ASSUME LTypeOK PROVE TF OBVIOUS
<1> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty6 /\ Ty7 /\ Ty10 BY TySplit
<1>1. \A i \in Server : term[i] \in 0..MaxTerm BY DEF Ty1, RoleTy
<1>2. \A i \in Server : len[i] \in 0..MaxLog BY DEF Ty3
<1>3. \A i \in Server : commit[i] \in 0..MaxLog BY DEF Ty4
<1>4. \A i \in Server : \A k \in Idx : log[i][k] \in 0..MaxTerm BY DEF Ty2
<1>5. \A t \in Terms : tlen[t] \in 0..MaxLog BY DEF Ty7
<1>6. \A t \in Terms : \A k \in Idx : tlog[t][k] \in 0..MaxTerm BY DEF Ty6
<1>7. \A m \in amsgs : m.term \in Terms /\ m.idx \in 0..MaxLog /\ m.cnt \in 0..MaxLog /\ m.commit \in 0..MaxLog
    BY DEF Ty10
<1>8. \A m \in amsgs : \A k \in Idx : m.ents[k] \in 0..MaxTerm BY DEF Ty10
<1> QED BY <1>1, <1>2, <1>3, <1>4, <1>5, <1>6, <1>7, <1>8 DEF TF

-----------------------------------------------------------------------------
LEMMA Simulation == IndInv /\ LTypeOK /\ [LNext]_allvars => [Next]_vars
<1> SUFFICES ASSUME IndInv, LTypeOK, [LNext]_allvars PROVE [Next]_vars
    OBVIOUS
<1> Ty1 /\ Ty10 BY TySplit
<1> USE DEF Ty1, Ty10
<1>1. CASE UNCHANGED allvars BY <1>1 DEF allvars, evars, vars
<1>2. ASSUME NEW i \in Server, NEW m \in msgs, NEW r \in vinfo, LHandleVoteReq(i, m, r)
      PROVE HandleVoteReq(i, m)
    <2> DEFINE logOk == r[4] > LastTerm(i) \/ (r[4] = LastTerm(i) /\ r[3] >= len[i])
    <2>1. logOk \in BOOLEAN OBVIOUS
    <2> QED BY <1>2, <2>1 DEF LHandleVoteReq, HandleVoteReq
<1>3. ASSUME NEW i \in Server, NEW m \in amsgs, HandleAppReq(i, m)
      PROVE AdoptTerm(i, m.term) \/ Demote(i)
    <2>1. CASE m.term > term[i]
        BY <1>3, <2>1 DEF HandleAppReq, AdoptTerm
    <2>2. CASE ~(m.term > term[i])
        <3>1. m.term = term[i] BY <1>3, <2>2 DEF HandleAppReq
        <3>0. Ty1 BY TySplit
        <3>a. term' = [term EXCEPT ![i] = m.term] /\ vote' = [vote EXCEPT ![i] = IF m.term > term[i] THEN Nil ELSE vote[i]]
            BY <1>3 DEF HandleAppReq
        <3>b. vote \in [Server -> Server \cup {Nil}] BY DEF IndInv, VoteInv, TypeOK
        <3>2. term' = term /\ vote' = vote BY <3>0, <3>a, <3>b, <3>1, <2>2 DEF Ty1, RoleTy
        <3> QED BY <1>3, <3>2 DEF HandleAppReq, Demote
    <2> QED BY <2>1, <2>2
<1>4. ASSUME NEW i \in Server,
             \/ Propose(i) \/ (\E n \in Idx : LeaderCommit(i, n))
             \/ (\E p \in Server, prev \in 0..MaxLog, cnt \in 0..MaxLog : LeaderSend(i, p, prev, cnt))
             \/ \E m \in amsgs : HandleAppResp(i, m)
      PROVE UNCHANGED vars
    BY <1>4 DEF Propose, LeaderCommit, LeaderSend, HandleAppResp, evars, vars
<1>5. ASSUME NEW i \in Server, LNext!(i) PROVE [Next]_vars
    <2> SUFFICES Next \/ UNCHANGED vars OBVIOUS
    <2>a. ASSUME NEW m \in msgs, NEW r \in vinfo, LHandleVoteReq(i, m, r) PROVE Next
        BY <2>a, <1>2 DEF Next
    <2>b. ASSUME NEW m \in msgs, LHandleVoteResp(i, m) PROVE Next
        BY <2>b DEF Next, LHandleVoteResp
    <2>c. ASSUME NEW m \in amsgs, HandleAppReq(i, m) PROVE Next
        <3>1. m.term \in Int
            BY DEF Terms
        <3>2. AdoptTerm(i, m.term) \/ Demote(i) BY <2>c, <1>3
        <3>3. (\E t \in Int : AdoptTerm(i, t)) \/ Demote(i) BY <3>1, <3>2
        <3> QED BY <3>3 DEF Next
    <2>d. ASSUME NEW t \in Terms, LAdoptTerm(i, t) PROVE Next
        <3>1. t \in Int BY DEF Terms
        <3> QED BY <2>d, <3>1 DEF Next, LAdoptTerm
    <2>e. CASE LCampaign(i) BY <2>e DEF Next, LCampaign
    <2>f. CASE LBecomeLeader(i) BY <2>f DEF Next, LBecomeLeader
    <2>g. CASE LDemote(i) BY <2>g DEF Next, LDemote
    <2>h. CASE LRestart(i) BY <2>h DEF Next, LRestart
    <2>k. CASE Propose(i) \/ (\E n \in Idx : LeaderCommit(i, n))
               \/ (\E p \in Server, prev \in 0..MaxLog, cnt \in 0..MaxLog : LeaderSend(i, p, prev, cnt))
               \/ \E m \in amsgs : HandleAppResp(i, m)
        BY <2>k, <1>4
    <2> QED BY <2>a, <2>b, <2>c, <2>d, <2>e, <2>f, <2>g, <2>h, <2>k, <1>5
<1> QED BY <1>1, <1>5 DEF LNext

LEMMA InitLM == LInit => LMInv
<1> SUFFICES ASSUME LInit PROVE LMInv OBVIOUS
<1>1. IndInv BY InitInv DEF LInit
<1>2. LTypeOK
    <2> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13
        BY Bounds DEF LInit, Init, Ty1, Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13
    <2> QED BY TySplit
<1>3. LogInv BY Bounds DEF LInit, Init, LogInv, RoleTerm, EntryBound, Origin, TlogEl, LeaderLog, AppReqInv, Idx, Terms
<1> QED BY <1>1, <1>2, <1>3 DEF LMInv

LEMMA LastTermType == ASSUME LTypeOK, NEW i \in Server PROVE LastTerm(i) \in 0..MaxTerm
<1>0. Ty2 /\ Ty3 BY TySplit
<1>1. CASE len[i] = 0 BY <1>1, Bounds DEF LastTerm
<1>2. CASE len[i] # 0
  <2>1. len[i] \in 1..MaxLog BY <1>2, <1>0 DEF Ty3
  <2>2. log[i] \in [Idx -> 0..MaxTerm] BY <1>0 DEF Ty2
  <2> QED BY <2>1, <2>2, <1>2 DEF LastTerm, Idx
<1> QED BY <1>1, <1>2

LEMMA AgreeMono == ASSUME NEW f, NEW g, NEW a \in Int, NEW b \in Int, a <= b, Agree(f, g, b)
                   PROVE Agree(f, g, a)
BY DEF Agree, Idx

LEMMA AgreeTrans == ASSUME NEW f, NEW g, NEW h, NEW k, Agree(f, g, k), Agree(g, h, k)
                    PROVE Agree(f, h, k)
BY DEF Agree

\* two leaders of the same term are the same server
LEMMA LeaderUnique == IndInv =>
    \A i, j \in Server : role[i] = Leader /\ role[j] = Leader /\ term[i] = term[j] => i = j
BY DEF IndInv, LeaderElected, VoteInv, ElectionSafety

-----------------------------------------------------------------------------
(* Steps that do not touch logs, tlog or AppReq messages *)
LEMMA LogFrame ==
    ASSUME LTypeOK, LogInv, LTypeOK',
           UNCHANGED <<log, len, tlog, tlen, amsgs, elected>>,
           \A j \in Server : term'[j] >= term[j],
           \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j],
           \A j \in Server : role'[j] # Follower => term'[j] >= 1
    PROVE LogInv'
<1> USE DEF LogInv
<1>0. TF /\ Ty1' BY TypeFacts, TySplitP
<1>1. RoleTerm' BY DEF RoleTerm
<1>2. EntryBound'
    <2>1. \A j \in Server : term'[j] \in Int /\ term[j] \in Int BY <1>0 DEF Ty1, TF
    <2>2. ASSUME NEW j \in Server, NEW k \in Idx, k <= len'[j] PROVE 1 <= log'[j][k] /\ log'[j][k] <= term'[j]
        <3>1. 1 <= log[j][k] /\ log[j][k] <= term[j] BY <2>2 DEF EntryBound
        <3>2. term'[j] >= term[j] OBVIOUS
        <3>0. log'[j][k] = log[j][k] /\ len'[j] = len[j] OBVIOUS
        <3>3. log[j][k] \in Int BY <1>0 DEF TF
        <3> QED BY <3>0, <3>1, <3>2, <3>3, <2>1, <2>2
    <2>3. \A t \in Terms : \A k \in Idx : k <= tlen'[t] => 1 <= tlog'[t][k] /\ tlog'[t][k] <= t
        BY DEF EntryBound
    <2> QED BY <2>2, <2>3 DEF EntryBound
<1>3. Origin' BY DEF Origin
<1>4. TlogEl' BY DEF TlogEl
<1>5. LeaderLog' BY DEF LeaderLog
<1>6. AppReqInv' BY DEF AppReqInv
<1> QED BY <1>1, <1>2, <1>3, <1>4, <1>5, <1>6

LEMMA StepCampaign == ASSUME LMInv, NEW i \in Server, LCampaign(i) PROVE LTypeOK' /\ LogInv'
<1> USE DEF LMInv
<1>0. TF /\ LastTerm(i) \in 0..MaxTerm BY TypeFacts, LastTermType
<1>a. term[i] \in 0..MaxTerm /\ len[i] \in 0..MaxLog /\ term[i] < MaxTerm BY <1>0 DEF TF, LCampaign
<1>b. term[i] + 1 \in Terms BY <1>a, Bounds DEF Terms
<1>c. term' = [term EXCEPT ![i] = term[i] + 1] /\ role' = [role EXCEPT ![i] = Candidate]
      /\ UNCHANGED <<log, len, commit, matchI, amsgs, electedL, tlog, tlen, committedG, elected>>
      /\ vinfo' = vinfo \cup {<<i, term[i] + 1, len[i], LastTerm(i)>>}
      /\ votedL' = votedL \cup {<<i, term[i] + 1, i, LastTerm(i), len[i], tlen[term[i] + 1] = 0>>}
      /\ msgs' = msgs \cup {[type |-> "VoteReq", from |-> i, to |-> p, term |-> term[i] + 1, ok |-> FALSE]
                            : p \in Server \ {i}}
    BY DEF LCampaign, Campaign
<1>1. LTypeOK'
    <2> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY TySplit
    <2>1. Ty1' BY <1>b, <1>c DEF Ty1, Terms
    <2>2. (Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty10 /\ Ty11 /\ Ty13)'
        BY <1>c DEF Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty10, Ty11, Ty13
    <2>3. Ty8' BY <1>b, <1>c DEF Ty8
    <2>4. Ty9' BY <1>a, <1>b, <1>c, <1>0 DEF Ty9
    <2>5. Ty12' BY <1>a, <1>b, <1>c, <1>0 DEF Ty12
    <2> QED BY <2>1, <2>2, <2>3, <2>4, <2>5, TySplitP
<1>2. LogInv'
    <2>0. Ty1 /\ RoleTy BY TySplit, RoleType
    <2>1. \A j \in Server : term'[j] >= term[j] BY <2>0, <1>a, <1>c, Bounds DEF Ty1, RoleTy
    <2>2. \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j] BY <2>0, <1>c DEF Ty1, RoleTy
    <2>3. \A j \in Server : role'[j] # Follower => term'[j] >= 1
        BY <2>0, <1>a, <1>c, Bounds DEF LogInv, RoleTerm, Ty1, RoleTy
    <2> QED BY <1>1, <1>c, <2>1, <2>2, <2>3, LogFrame
<1> QED BY <1>1, <1>2

LEMMA StepVoteReq == ASSUME LMInv, NEW i \in Server, NEW m \in msgs, NEW r \in vinfo, LHandleVoteReq(i, m, r)
                     PROVE LTypeOK' /\ LogInv'
<1> USE DEF LMInv
<1> DEFINE up == m.term > term[i]
           t1 == IF up THEN m.term ELSE term[i]
           v1 == IF up THEN Nil ELSE vote[i]
           grant == m.term = t1 /\ (v1 = Nil \/ v1 = m.from)
                    /\ (r[4] > LastTerm(i) \/ (r[4] = LastTerm(i) /\ r[3] >= len[i]))
<1>c. /\ term' = [term EXCEPT ![i] = t1]
      /\ role' = [role EXCEPT ![i] = IF up THEN Follower ELSE role[i]]
      /\ votedL' = IF grant THEN votedL \cup {<<i, t1, m.from, LastTerm(i), len[i], tlen[t1] = 0>>}
                   ELSE votedL
      /\ msgs' = msgs \cup {[type |-> "VoteResp", from |-> i, to |-> m.from, term |-> t1, ok |-> grant]}
      /\ UNCHANGED <<elected, log, len, commit, matchI, vinfo, amsgs, electedL, tlog, tlen, committedG>>
    BY DEF LHandleVoteReq
<1>0. TF /\ LastTerm(i) \in 0..MaxTerm BY TypeFacts, LastTermType
<1>t. Ty8 BY TySplit
<1>a. m.term \in Terms /\ term[i] \in 0..MaxTerm /\ len[i] \in 0..MaxLog BY <1>0, <1>t DEF TF, Ty8
<1>b. t1 \in Terms /\ t1 >= term[i] BY <1>a, Bounds DEF Terms
<1>f. m.from \in Server BY DEF IndInv, VoteInv, TypeOK
<1>1. LTypeOK'
    <2> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY TySplit
    <2>1. Ty1' BY <1>b, <1>c DEF Ty1, Terms
    <2>2. (Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty13)'
        BY <1>c DEF Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty9, Ty10, Ty11, Ty13
    <2>3. Ty8' BY <1>b, <1>c DEF Ty8
    <2>5. Ty12' BY <1>a, <1>b, <1>c, <1>0, <1>f DEF Ty12
    <2> QED BY <2>1, <2>2, <2>3, <2>5, TySplitP
<1>2. LogInv'
    <2>0. Ty1 /\ RoleTy BY TySplit, RoleType
    <2>1. \A j \in Server : term'[j] >= term[j] BY <2>0, <1>a, <1>b, <1>c, Bounds DEF Ty1, RoleTy
    <2>2. \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j] BY <2>0, <1>c DEF Ty1, RoleTy
    <2>3. \A j \in Server : role'[j] # Follower => term'[j] >= 1
        BY <2>0, <1>a, <1>b, <1>c, Bounds DEF LogInv, RoleTerm, Terms, Ty1, RoleTy
    <2> QED BY <1>1, <1>c, <2>1, <2>2, <2>3, LogFrame
<1> QED BY <1>1, <1>2

LEMMA StepVoteResp == ASSUME LMInv, NEW i \in Server, NEW m \in msgs, LHandleVoteResp(i, m)
                      PROVE LTypeOK' /\ LogInv'
<1> USE DEF LMInv
<1> DEFINE up == m.term > term[i]
           t1 == IF up THEN m.term ELSE term[i]
<1>c. /\ term' = [term EXCEPT ![i] = t1]
      /\ role' = [role EXCEPT ![i] = IF up THEN Follower ELSE role[i]]
      /\ UNCHANGED <<msgs, elected, log, len, commit, matchI, vinfo, amsgs, electedL, votedL, tlog, tlen, committedG>>
    BY DEF LHandleVoteResp, HandleVoteResp, lvars
<1>0. TF BY TypeFacts
<1>t. Ty8 BY TySplit
<1>a. m.term \in Terms /\ term[i] \in 0..MaxTerm BY <1>0, <1>t DEF TF, Ty8
<1>b. t1 \in 0..MaxTerm /\ t1 >= term[i] BY <1>a, Bounds DEF Terms
<1>1. LTypeOK'
    <2> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY TySplit
    <2>1. Ty1' BY <1>b, <1>c DEF Ty1, RoleTy
    <2>2. (Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13)'
        BY <1>c DEF Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13
    <2> QED BY <2>1, <2>2, TySplitP
<1>2. LogInv'
    <2>0. Ty1 /\ RoleTy BY TySplit, RoleType
    <2>1. \A j \in Server : term'[j] >= term[j] BY <2>0, <1>a, <1>b, <1>c, Bounds DEF Ty1, RoleTy
    <2>2. \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j] BY <2>0, <1>c DEF Ty1, RoleTy
    <2>3. \A j \in Server : role'[j] # Follower => term'[j] >= 1
        BY <2>0, <1>a, <1>b, <1>c, Bounds DEF LogInv, RoleTerm, Terms, Ty1, RoleTy
    <2> QED BY <1>1, <1>c, <2>1, <2>2, <2>3, LogFrame
<1> QED BY <1>1, <1>2

LEMMA StepSimple == ASSUME LMInv, NEW i \in Server,
                           \/ LDemote(i) \/ LRestart(i) \/ \E t \in Terms : LAdoptTerm(i, t)
                           \/ \E n \in Idx : LeaderCommit(i, n)
                           \/ \E m \in amsgs : HandleAppResp(i, m)
                    PROVE LTypeOK' /\ LogInv'
<1> USE DEF LMInv
<1>0. TF BY TypeFacts
<1> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY TySplit
<1> RoleTy BY RoleType
<1>1. CASE LDemote(i)
    <2>c. role' = [role EXCEPT ![i] = Follower] /\ UNCHANGED <<term, msgs, elected>> /\ UNCHANGED lvars
        BY <1>1 DEF LDemote, Demote
    <2>1. LTypeOK'
        BY <2>c, TySplitP DEF lvars, Ty1, Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13
    <2>2. \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j] BY <2>c DEF Ty1, RoleTy
    <2>3. \A j \in Server : role'[j] # Follower => term'[j] >= 1 BY <2>c DEF Ty1, RoleTy, LogInv, RoleTerm
    <2>4. \A j \in Server : term'[j] >= term[j] BY <2>c, <1>0 DEF Ty1, TF
    <2> QED BY <2>1, <2>2, <2>3, <2>4, <2>c, LogFrame DEF lvars
<1>2. CASE LRestart(i)
    <2>c. role' = [role EXCEPT ![i] = Follower] /\ UNCHANGED <<term, msgs, elected>>
          /\ matchI' = [matchI EXCEPT ![i] = [p \in Server |-> 0]]
          /\ UNCHANGED <<log, len, commit, vinfo, amsgs, electedL, votedL, tlog, tlen, committedG>>
        BY <1>2 DEF LRestart, Restart
    <2>1. LTypeOK'
        <3>1. Ty5' BY <2>c, Bounds DEF Ty5
        <3> QED BY <3>1, <2>c, TySplitP DEF Ty1, Ty2, Ty3, Ty4, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13
    <2>2. \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j] BY <2>c DEF Ty1, RoleTy
    <2>3. \A j \in Server : role'[j] # Follower => term'[j] >= 1 BY <2>c DEF Ty1, RoleTy, LogInv, RoleTerm
    <2>4. \A j \in Server : term'[j] >= term[j] BY <2>c, <1>0 DEF Ty1, TF
    <2> QED BY <2>1, <2>2, <2>3, <2>4, <2>c, LogFrame
<1>3. ASSUME NEW t \in Terms, LAdoptTerm(i, t) PROVE LTypeOK' /\ LogInv'
    <2>c. term' = [term EXCEPT ![i] = t] /\ role' = [role EXCEPT ![i] = Follower] /\ t > term[i]
          /\ UNCHANGED <<msgs, elected>> /\ UNCHANGED lvars
        BY <1>3 DEF LAdoptTerm, AdoptTerm
    <2>a. term[i] \in 0..MaxTerm BY <1>0 DEF TF
    <2>1. LTypeOK'
        <3>1. Ty1' BY <2>c, Bounds DEF Ty1, Terms
        <3> QED BY <3>1, <2>c, TySplitP DEF lvars, Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13
    <2>2. \A j \in Server : term'[j] >= term[j] BY <2>a, <2>c, <1>0, Bounds DEF Terms, Ty1, TF
    <2>3. \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j] BY <2>c DEF Ty1, RoleTy
    <2>4. \A j \in Server : role'[j] # Follower => term'[j] >= 1 BY <2>c DEF Ty1, RoleTy, LogInv, RoleTerm
    <2> QED BY <2>1, <2>2, <2>3, <2>4, <2>c, LogFrame DEF lvars
<1>4. ASSUME NEW n \in Idx, LeaderCommit(i, n) PROVE LTypeOK' /\ LogInv'
    <2>c. commit' = [commit EXCEPT ![i] = n]
          /\ committedG' = committedG \cup
                {<<k, log[i][k], term[i]>> : k \in {x \in Idx : commit[i] < x /\ x <= n}}
          /\ role[i] = Leader /\ n <= len[i] /\ log[i][n] = term[i]
          /\ UNCHANGED <<evars, log, len, matchI, vinfo, amsgs, electedL, votedL, tlog, tlen>>
        BY <1>4 DEF LeaderCommit
    <2>1. LTypeOK'
        <3>1. Ty4' BY <2>c, Bounds DEF Ty4, Idx
        <3>2. term[i] \in Terms BY <2>c, <1>0, Bounds DEF TF, LogInv, RoleTerm, Terms
        <3>3. \A k \in Idx : k <= len[i] => log[i][k] \in Terms BY <1>0 DEF LogInv, EntryBound, Terms, TF
        <3>5. \A k \in {x \in Idx : commit[i] < x /\ x <= n} : k \in Idx /\ log[i][k] \in Terms
            BY <3>3, <2>c, <1>0 DEF TF, Idx
        <3>4. Ty13' BY <2>c, <3>2, <3>5 DEF Ty13
        <3> QED BY <3>1, <3>4, <2>c, TySplitP DEF evars, Ty1, Ty2, Ty3, Ty5, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12
    <2>f1. \A j \in Server : term'[j] >= term[j] BY <2>c, <1>0 DEF evars, TF
    <2>f2. \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j] BY <2>c DEF evars
    <2>f3. \A j \in Server : role'[j] # Follower => term'[j] >= 1 BY <2>c DEF evars, LogInv, RoleTerm
    <2> QED BY <2>1, <2>c, <2>f1, <2>f2, <2>f3, LogFrame DEF evars
<1>5. ASSUME NEW m \in amsgs, HandleAppResp(i, m) PROVE LTypeOK' /\ LogInv'
    <2>c. matchI' = [matchI EXCEPT ![i][m.from] = Max(matchI[i][m.from], m.match)]
          /\ UNCHANGED <<evars, log, len, commit, vinfo, amsgs, electedL, votedL, tlog, tlen, committedG>>
        BY <1>5 DEF HandleAppResp
    <2>1. LTypeOK'
        <3>0. m.from \in Server /\ m.match \in 0..MaxLog BY DEF Ty10
        <3>1. Ty5' BY <2>c, <3>0 DEF Ty5, Max
        <3> QED BY <3>1, <2>c, TySplitP DEF evars, Ty1, Ty2, Ty3, Ty4, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13
    <2>f1. \A j \in Server : term'[j] >= term[j] BY <2>c, <1>0 DEF evars, TF
    <2>f2. \A j \in Server : role'[j] = Leader => role[j] = Leader /\ term'[j] = term[j] BY <2>c DEF evars
    <2>f3. \A j \in Server : role'[j] # Follower => term'[j] >= 1 BY <2>c DEF evars, LogInv, RoleTerm
    <2> QED BY <2>1, <2>c, <2>f1, <2>f2, <2>f3, LogFrame DEF evars
<1> QED BY <1>1, <1>2, <1>3, <1>4, <1>5

LEMMA StepSend == ASSUME LMInv, NEW i \in Server, NEW p \in Server, NEW prev \in 0..MaxLog,
                         NEW cnt \in 0..MaxLog, LeaderSend(i, p, prev, cnt)
                  PROVE LTypeOK' /\ LogInv'
<1> USE DEF LMInv
<1>0. TF BY TypeFacts
<1> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY TySplit
<1> DEFINE nm == [type |-> "AppReq", from |-> i, to |-> p, term |-> term[i], idx |-> prev,
                  cnt |-> cnt, ents |-> log[i], commit |-> commit[i], match |-> 0]
<1>c. amsgs' = amsgs \cup {nm} /\ role[i] = Leader /\ prev + cnt <= len[i]
      /\ UNCHANGED <<evars, log, len, commit, matchI, vinfo, electedL, votedL, tlog, tlen, committedG>>
    BY DEF LeaderSend
<1>a. term[i] \in Terms BY <1>c, <1>0, Bounds DEF TF, LogInv, RoleTerm, Terms
<1>1. LTypeOK'
    <2>1. Ty10'
        <3>1. commit[i] \in 0..MaxLog /\ log[i] \in [Idx -> 0..MaxTerm] BY <1>0 DEF TF, Ty2
        <3>2. nm.term \in Terms /\ nm.idx \in 0..MaxLog /\ nm.cnt \in 0..MaxLog /\ nm.commit \in 0..MaxLog
              /\ nm.ents \in [Idx -> 0..MaxTerm] /\ nm.from \in Server /\ nm.to \in Server /\ nm.match \in 0..MaxLog
            BY <1>a, <3>1, Bounds
        <3> QED BY <1>c, <3>2 DEF Ty10
    <2> QED BY <2>1, <1>c, TySplitP DEF evars, Ty1, Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty8, Ty9, Ty11, Ty12, Ty13
<1>2. AppReqInv'
    <2> SUFFICES ASSUME NEW m \in amsgs', m.type = "AppReq"
                 PROVE tlen[m.term] > 0 /\ m.idx + m.cnt <= tlen[m.term] /\ Agree(m.ents, tlog[m.term], m.idx + m.cnt)
        BY <1>c DEF AppReqInv
    <2>1. CASE m \in amsgs BY <2>1 DEF LogInv, AppReqInv
    <2>2. CASE m = nm
        <3>1. len[i] >= 1 /\ len[i] = tlen[term[i]] /\ Agree(log[i], tlog[term[i]], len[i])
            BY <1>c DEF LogInv, LeaderLog
        <3>2. m.term = term[i] /\ m.idx = prev /\ m.cnt = cnt /\ m.ents = log[i] BY <2>2
        <3>3. prev + cnt <= tlen[term[i]] BY <3>1, <1>c
        <3>4. Agree(log[i], tlog[term[i]], prev + cnt)
            <4>1. len[i] \in Int /\ prev + cnt \in Int BY <1>0 DEF TF
            <4> QED BY <3>1, <4>1, <1>c, AgreeMono
        <3>5. len[i] \in Int /\ prev \in Int /\ cnt \in Int BY <1>0 DEF TF
        <3> QED BY <3>1, <3>2, <3>3, <3>4, <3>5
    <2> QED BY <1>c, <2>1, <2>2
<1>3. (RoleTerm /\ EntryBound /\ Origin /\ TlogEl /\ LeaderLog)'
    BY <1>c DEF evars, LogInv, RoleTerm, EntryBound, Origin, TlogEl, LeaderLog
<1> QED BY <1>1, <1>2, <1>3 DEF LogInv

LEMMA StepPropose == ASSUME LMInv, NEW i \in Server, Propose(i) PROVE LTypeOK' /\ LogInv'
<1> USE DEF LMInv
<1> DEFINE t == term[i]
           L == len[i]
           nl == [log[i] EXCEPT ![L + 1] = t]
<1>0. TF BY TypeFacts
<1> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY TySplit
<1>c. /\ role[i] = Leader /\ L < MaxLog
      /\ log' = [log EXCEPT ![i] = nl] /\ len' = [len EXCEPT ![i] = L + 1]
      /\ tlog' = [tlog EXCEPT ![t] = nl] /\ tlen' = [tlen EXCEPT ![t] = L + 1]
      /\ UNCHANGED <<evars, commit, matchI, vinfo, amsgs, electedL, votedL, committedG>>
    BY DEF Propose
<1>d. t \in Terms /\ L \in 0..MaxLog /\ L + 1 \in Idx BY <1>c, <1>0, Bounds DEF TF, LogInv, RoleTerm, Terms, Idx
<1>e. log[i] \in [Idx -> 0..MaxTerm] BY DEF Ty2
<1>f. nl \in [Idx -> 0..MaxTerm] /\ nl[L + 1] = t /\ \A x \in Idx : x # L + 1 => nl[x] = log[i][x]
    BY <1>d, <1>e DEF Terms
<1>g. /\ \A j \in Server : log'[j] = IF j = i THEN nl ELSE log[j]
      /\ \A j \in Server : len'[j] = IF j = i THEN L + 1 ELSE len[j]
      /\ \A u \in Terms : tlog'[u] = IF u = t THEN nl ELSE tlog[u]
      /\ \A u \in Terms : tlen'[u] = IF u = t THEN L + 1 ELSE tlen[u]
    BY <1>c, <1>d DEF Ty2, Ty3, Ty6, Ty7
<1>a. L >= 1 /\ L = tlen[t] /\ Agree(log[i], tlog[t], L) BY <1>c DEF LogInv, LeaderLog
<1>b. Agree(log[i], nl, L) /\ Agree(tlog[t], nl, L) BY <1>a, <1>f, <1>d DEF Agree, Idx
\* whatever agreed with the old tlog[t] agrees with the new one
<1>h. \A f, k : k <= L /\ k \in Int /\ Agree(f, tlog[t], k) => Agree(f, nl, k)
    <2> SUFFICES ASSUME NEW f, NEW k, k <= L, k \in Int, Agree(f, tlog[t], k) PROVE Agree(f, nl, k) OBVIOUS
    <2>1. Agree(tlog[t], nl, k) BY <1>b, <1>d, AgreeMono
    <2> QED BY <2>1, AgreeTrans
<1>1. LTypeOK'
    <2>1. (Ty2 /\ Ty3 /\ Ty6 /\ Ty7)' BY <1>c, <1>d, <1>f, Bounds DEF Ty2, Ty3, Ty6, Ty7, Idx
    <2> QED BY <2>1, <1>c, TySplitP DEF evars, Ty1, Ty4, Ty5, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13
<1>2. EntryBound'
    <2>1. ASSUME NEW j \in Server, NEW k \in Idx, k <= len'[j] PROVE 1 <= log'[j][k] /\ log'[j][k] <= term'[j]
        <3>1. CASE j # i BY <2>1, <3>1, <1>g, <1>c DEF LogInv, EntryBound, evars
        <3>2. CASE j = i /\ k = L + 1 BY <2>1, <3>2, <1>g, <1>f, <1>d, <1>c DEF evars, Terms
        <3>3. CASE j = i /\ k # L + 1
            <4>1. k <= L BY <2>1, <3>3, <1>g, <1>d, <1>0 DEF TF, Idx
            <4> QED BY <4>1, <3>3, <1>g, <1>f, <1>c DEF LogInv, EntryBound, evars
        <3> QED BY <3>1, <3>2, <3>3
    <2>2. ASSUME NEW u \in Terms, NEW k \in Idx, k <= tlen'[u] PROVE 1 <= tlog'[u][k] /\ tlog'[u][k] <= u
        <3>1. CASE u # t BY <2>2, <3>1, <1>g DEF LogInv, EntryBound
        <3>2. CASE u = t /\ k = L + 1 BY <2>2, <3>2, <1>g, <1>f, <1>d DEF Terms
        <3>3. CASE u = t /\ k # L + 1
            <4>1. k <= L BY <2>2, <3>3, <1>g, <1>d, <1>0 DEF TF, Idx
            <4> QED BY <4>1, <3>3, <1>g, <1>f, <1>c DEF LogInv, EntryBound, evars
        <3> QED BY <3>1, <3>2, <3>3
    <2> QED BY <2>1, <2>2 DEF EntryBound
\* Origin for a log-like object g' that is either unchanged or nl
<1>o. ASSUME NEW g, NEW k \in Idx, k <= L, g[k] \in Terms, k <= tlen[g[k]], Agree(g, tlog[g[k]], k)
      PROVE k <= tlen'[g[k]] /\ Agree(g, tlog'[g[k]], k)
    <2>1. CASE g[k] = t
        <3>1. Agree(g, nl, k) BY <1>o, <2>1, <1>h DEF Idx
        <3> QED BY <1>o, <2>1, <3>1, <1>g, <1>d, <1>a DEF Idx
    <2>2. CASE g[k] # t BY <1>o, <2>2, <1>g
    <2> QED BY <2>1, <2>2
<1>3. Origin'
    <2>1. ASSUME NEW j \in Server, NEW k \in Idx, k <= len'[j]
          PROVE k <= tlen'[log'[j][k]] /\ Agree(log'[j], tlog'[log'[j][k]], k)
        <3>1. CASE j # i
            <4>1. log'[j] = log[j] /\ len'[j] = len[j] BY <3>1, <1>g
            <4>2. log[j][k] \in Terms /\ k <= tlen[log[j][k]] /\ Agree(log[j], tlog[log[j][k]], k)
                BY <2>1, <4>1, <1>0 DEF LogInv, Origin, EntryBound, Terms, TF
            <4>3. CASE log[j][k] = t
                <5>1. k <= L BY <4>2, <4>3, <1>a
                <5> QED BY <5>1, <4>1, <4>2, <1>o
            <4>4. CASE log[j][k] # t BY <4>1, <4>2, <4>4, <1>g
            <4> QED BY <4>3, <4>4
        <3>2. CASE j = i /\ k = L + 1
            <4>1. log'[i] = nl /\ nl[k] = t /\ tlog'[t] = nl /\ tlen'[t] = L + 1 BY <3>2, <1>g, <1>f, <1>d
            <4>2. log'[j][k] = t BY <3>2, <4>1
            <4>3. k <= tlen'[t] BY <3>2, <4>1, <1>d DEF Idx
            <4>4. Agree(log'[j], tlog'[t], k) BY <3>2, <4>1 DEF Agree
            <4> QED BY <4>2, <4>3, <4>4
        <3>3. CASE j = i /\ k # L + 1
            <4>1. k <= L BY <2>1, <3>3, <1>g, <1>d, <1>0 DEF TF, Idx
            <4>2. log[i][k] \in Terms /\ k <= tlen[log[i][k]] /\ Agree(log[i], tlog[log[i][k]], k)
                BY <4>1, <1>0 DEF LogInv, Origin, EntryBound, Terms, TF
            <4>3. nl[k] = log[i][k] /\ Agree(nl, log[i], k) BY <4>1, <3>3, <1>f, <1>d DEF Agree, Idx
            <4>4. Agree(nl, tlog[nl[k]], k) BY <4>2, <4>3, AgreeTrans
            <4>5. nl[k] \in Terms /\ k <= tlen[nl[k]] BY <4>2, <4>3
            <4>6. k <= tlen'[nl[k]] /\ Agree(nl, tlog'[nl[k]], k) BY <4>1, <4>4, <4>5, <1>o
            <4> QED BY <3>3, <4>6, <1>g
        <3> QED BY <3>1, <3>2, <3>3
    <2>2. ASSUME NEW u \in Terms, NEW k \in Idx, k <= tlen'[u]
          PROVE k <= tlen'[tlog'[u][k]] /\ Agree(tlog'[u], tlog'[tlog'[u][k]], k)
        <3>1. CASE u # t
            <4>1. tlog'[u] = tlog[u] /\ tlen'[u] = tlen[u] BY <3>1, <1>g
            <4>2. tlog[u][k] \in Terms /\ k <= tlen[tlog[u][k]] /\ Agree(tlog[u], tlog[tlog[u][k]], k)
                BY <2>2, <4>1, <1>0 DEF LogInv, Origin, EntryBound, Terms, TF
            <4>3. CASE tlog[u][k] = t
                <5>1. k <= L BY <4>2, <4>3, <1>a
                <5> QED BY <5>1, <4>1, <4>2, <1>o
            <4>4. CASE tlog[u][k] # t BY <4>1, <4>2, <4>4, <1>g
            <4> QED BY <4>3, <4>4
        <3>2. CASE u = t /\ k = L + 1
            <4>1. tlog'[t] = nl /\ nl[k] = t /\ tlen'[t] = L + 1 BY <3>2, <1>g, <1>f, <1>d
            <4>2. tlog'[u][k] = t BY <3>2, <4>1
            <4>3. k <= tlen'[t] BY <3>2, <4>1, <1>d DEF Idx
            <4>4. Agree(tlog'[u], tlog'[t], k) BY <3>2, <4>1 DEF Agree
            <4> QED BY <4>2, <4>3, <4>4
        <3>3. CASE u = t /\ k # L + 1
            <4>1. k <= L BY <2>2, <3>3, <1>g, <1>d, <1>0 DEF TF, Idx
            <4>2. log[i][k] \in Terms /\ k <= tlen[log[i][k]] /\ Agree(log[i], tlog[log[i][k]], k)
                BY <4>1, <1>0 DEF LogInv, Origin, EntryBound, Terms, TF
            <4>3. nl[k] = log[i][k] /\ Agree(nl, log[i], k) BY <4>1, <3>3, <1>f, <1>d DEF Agree, Idx
            <4>4. Agree(nl, tlog[nl[k]], k) BY <4>2, <4>3, AgreeTrans
            <4>5. nl[k] \in Terms /\ k <= tlen[nl[k]] BY <4>2, <4>3
            <4>6. k <= tlen'[nl[k]] /\ Agree(nl, tlog'[nl[k]], k) BY <4>1, <4>4, <4>5, <1>o
            <4> QED BY <3>3, <4>6, <1>g
        <3> QED BY <3>1, <3>2, <3>3
    <2> QED BY <2>1, <2>2 DEF Origin
<1>4. LeaderLog'
    <2> SUFFICES ASSUME NEW j \in Server, role'[j] = Leader
                 PROVE len'[j] >= 1 /\ len'[j] = tlen'[term'[j]] /\ Agree(log'[j], tlog'[term'[j]], len'[j])
        BY DEF LeaderLog
    <2>1. CASE j = i
        <3>1. log'[i] = nl /\ len'[i] = L + 1 /\ tlog'[t] = nl /\ tlen'[t] = L + 1 /\ term'[i] = t
            BY <1>g, <1>d, <1>c DEF evars
        <3>2. L + 1 >= 1 BY <1>d DEF Idx
        <3>3. Agree(nl, nl, L + 1) BY DEF Agree
        <3> QED BY <2>1, <3>1, <3>2, <3>3
    <2>2. CASE j # i
        <3>1. role[j] = Leader /\ term'[j] = term[j] BY <1>c DEF evars
        <3>2. term[j] # t BY <2>2, <3>1, <1>c, LeaderUnique
        <3>3. term[j] \in Terms BY <3>1, <1>0, Bounds DEF TF, LogInv, RoleTerm, Terms
        <3> QED BY <2>2, <3>1, <3>2, <3>3, <1>g DEF LogInv, LeaderLog
    <2> QED BY <2>1, <2>2
<1>5. AppReqInv'
    <2> SUFFICES ASSUME NEW m \in amsgs', m.type = "AppReq"
                 PROVE tlen'[m.term] > 0 /\ m.idx + m.cnt <= tlen'[m.term] /\ Agree(m.ents, tlog'[m.term], m.idx + m.cnt)
        BY DEF AppReqInv
    <2>0. m \in amsgs BY <1>c
    <2>1. tlen[m.term] > 0 /\ m.idx + m.cnt <= tlen[m.term] /\ Agree(m.ents, tlog[m.term], m.idx + m.cnt)
        BY <2>0 DEF LogInv, AppReqInv
    <2>t. m.term \in Terms /\ m.idx \in 0..MaxLog /\ m.cnt \in 0..MaxLog BY <2>0, <1>0 DEF TF
    <2>2. CASE m.term = t
        <3>1. Agree(m.ents, nl, m.idx + m.cnt) BY <2>1, <2>2, <2>t, <1>a, <1>h
        <3>2. tlog'[t] = nl /\ tlen'[t] = L + 1 BY <1>g, <1>d
        <3>3. L \in Int BY <1>d
        <3> QED BY <2>1, <2>2, <2>t, <3>1, <3>2, <3>3, <1>a
    <2>3. CASE m.term # t BY <2>1, <2>3, <2>t, <1>g
    <2> QED BY <2>2, <2>3
<1>6. RoleTerm' BY <1>c DEF evars, LogInv, RoleTerm
<1>7. TlogEl'
    <2>1. tlen[t] > 0 BY <1>a, <1>d
    <2> QED BY <2>1, <1>g, <1>c, <1>d DEF evars, LogInv, TlogEl
<1> QED BY <1>1, <1>2, <1>3, <1>4, <1>5, <1>6, <1>7 DEF LogInv
LEMMA StepBecomeLeader == ASSUME LMInv, IndInv', NEW i \in Server, LBecomeLeader(i) PROVE LTypeOK' /\ LogInv'
<1> USE DEF LMInv
<1> DEFINE t == term[i]
           L == len[i]
           nl == [log[i] EXCEPT ![L + 1] = t]
<1>0. TF BY TypeFacts
<1> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY TySplit
<1>c. /\ role[i] = Candidate /\ L < MaxLog
      /\ role' = [role EXCEPT ![i] = Leader]
      /\ elected' = elected \cup {<<t, i>>}
      /\ log' = [log EXCEPT ![i] = nl] /\ len' = [len EXCEPT ![i] = L + 1]
      /\ matchI' = [matchI EXCEPT ![i] = [p \in Server |-> 0]]
      /\ electedL' = electedL \cup {<<t, i, LastTerm(i), L>>}
      /\ tlog' = [tlog EXCEPT ![t] = nl] /\ tlen' = [tlen EXCEPT ![t] = L + 1]
      /\ UNCHANGED <<term, vote, votes, msgs, voted, commit, vinfo, amsgs, votedL, committedG>>
    BY DEF LBecomeLeader, BecomeLeader
<1>d. t \in Terms /\ L \in 0..MaxLog /\ L + 1 \in Idx BY <1>c, <1>0, Bounds DEF TF, LogInv, RoleTerm, Terms, Idx
<1>e. log[i] \in [Idx -> 0..MaxTerm] BY DEF Ty2
<1>f. nl \in [Idx -> 0..MaxTerm] /\ nl[L + 1] = t /\ \A x \in Idx : x # L + 1 => nl[x] = log[i][x]
    BY <1>d, <1>e DEF Terms
<1>g. /\ \A j \in Server : log'[j] = IF j = i THEN nl ELSE log[j]
      /\ \A j \in Server : len'[j] = IF j = i THEN L + 1 ELSE len[j]
      /\ \A u \in Terms : tlog'[u] = IF u = t THEN nl ELSE tlog[u]
      /\ \A u \in Terms : tlen'[u] = IF u = t THEN L + 1 ELSE tlen[u]
    BY <1>c, <1>d DEF Ty2, Ty3, Ty6, Ty7
\* no leader of t yet: the term of the new entry is fresh
<1>z. tlen[t] = 0
    <2> SUFFICES ASSUME tlen[t] # 0 PROVE FALSE OBVIOUS
    <2>1. tlen[t] > 0 BY <1>0, <1>d DEF TF
    <2>2. PICK j \in Server : <<t, j>> \in elected BY <2>1, <1>d DEF LogInv, TlogEl
    <2>3. <<t, j>> \in elected' /\ <<t, i>> \in elected' BY <2>2, <1>c
    <2>4. j = i BY <2>3 DEF IndInv, VoteInv, ElectionSafety
    <2> QED BY <2>2, <2>4, <1>c DEF IndInv, CandNotElected
\* hence no entry of term t anywhere
<1>y. \A j \in Server : \A k \in Idx : k <= len[j] => log[j][k] # t
    BY <1>z, <1>0 DEF LogInv, Origin, TF, Idx
<1>x. \A u \in Terms : \A k \in Idx : k <= tlen[u] => tlog[u][k] # t
    BY <1>z, <1>0 DEF LogInv, Origin, TF, Idx
<1>1. LTypeOK'
    <2>1. (Ty2 /\ Ty3 /\ Ty6 /\ Ty7)' BY <1>c, <1>d, <1>f, Bounds DEF Ty2, Ty3, Ty6, Ty7, Idx
    <2>2. Ty5' BY <1>c, Bounds DEF Ty5
    <2>3. Ty11'
        <3>1. LastTerm(i) \in 0..MaxTerm BY LastTermType
        <3> QED BY <3>1, <1>c, <1>d DEF Ty11
    <2> QED BY <2>1, <2>2, <2>3, <1>c, TySplitP DEF Ty1, Ty4, Ty8, Ty9, Ty10, Ty12, Ty13
<1>2. EntryBound'
    <2>1. ASSUME NEW j \in Server, NEW k \in Idx, k <= len'[j] PROVE 1 <= log'[j][k] /\ log'[j][k] <= term'[j]
        <3>1. CASE j # i BY <2>1, <3>1, <1>g, <1>c DEF LogInv, EntryBound
        <3>2. CASE j = i /\ k = L + 1 BY <2>1, <3>2, <1>g, <1>f, <1>d, <1>c DEF Terms
        <3>3. CASE j = i /\ k # L + 1
            <4>1. k <= L BY <2>1, <3>3, <1>g, <1>d, <1>0 DEF TF, Idx
            <4> QED BY <4>1, <3>3, <1>g, <1>f, <1>c DEF LogInv, EntryBound
        <3> QED BY <3>1, <3>2, <3>3
    <2>2. ASSUME NEW u \in Terms, NEW k \in Idx, k <= tlen'[u] PROVE 1 <= tlog'[u][k] /\ tlog'[u][k] <= u
        <3>1. CASE u # t BY <2>2, <3>1, <1>g DEF LogInv, EntryBound
        <3>2. CASE u = t /\ k = L + 1 BY <2>2, <3>2, <1>g, <1>f, <1>d DEF Terms
        <3>3. CASE u = t /\ k # L + 1
            <4>1. k <= L BY <2>2, <3>3, <1>g, <1>d, <1>0 DEF TF, Idx
            <4> QED BY <4>1, <3>3, <1>g, <1>f, <1>c DEF LogInv, EntryBound
        <3> QED BY <3>1, <3>2, <3>3
    <2> QED BY <2>1, <2>2 DEF EntryBound
\* an object that was not changed and has no entry t keeps its Origin facts
<1>o. ASSUME NEW g, NEW k \in Idx, g[k] \in Terms, g[k] # t, k <= tlen[g[k]], Agree(g, tlog[g[k]], k)
      PROVE k <= tlen'[g[k]] /\ Agree(g, tlog'[g[k]], k)
    BY <1>o, <1>g
<1>n. ASSUME NEW k \in Idx, k <= L PROVE k <= tlen'[nl[k]] /\ Agree(nl, tlog'[nl[k]], k)
    <2>1. log[i][k] \in Terms /\ k <= tlen[log[i][k]] /\ Agree(log[i], tlog[log[i][k]], k)
        BY <1>n, <1>0 DEF LogInv, Origin, EntryBound, Terms, TF
    <2>2. nl[k] = log[i][k] /\ Agree(nl, log[i], k) BY <1>n, <1>f, <1>d DEF Agree, Idx
    <2>3. Agree(nl, tlog[nl[k]], k) BY <2>1, <2>2, AgreeTrans
    <2>4. nl[k] # t BY <1>n, <1>y, <2>2
    <2> QED BY <2>1, <2>2, <2>3, <2>4, <1>o
<1>m. ASSUME NEW k \in Idx, k = L + 1 PROVE k <= tlen'[nl[k]] /\ Agree(nl, tlog'[nl[k]], k)
    <2>1. nl[k] = t /\ tlog'[t] = nl /\ tlen'[t] = L + 1 BY <1>m, <1>f, <1>g, <1>d
    <2>2. Agree(nl, nl, k) BY DEF Agree
    <2>3. k <= L + 1 BY <1>m, <1>d DEF Idx
    <2>4. tlen'[nl[k]] = L + 1 /\ tlog'[nl[k]] = nl BY <2>1
    <2> QED BY <2>2, <2>3, <2>4
<1>3. Origin'
    <2>1. ASSUME NEW j \in Server, NEW k \in Idx, k <= len'[j]
          PROVE k <= tlen'[log'[j][k]] /\ Agree(log'[j], tlog'[log'[j][k]], k)
        <3>1. CASE j # i
            <4>1. log'[j] = log[j] /\ len'[j] = len[j] BY <3>1, <1>g
            <4>2. log[j][k] \in Terms /\ k <= tlen[log[j][k]] /\ Agree(log[j], tlog[log[j][k]], k)
                BY <2>1, <4>1, <1>0 DEF LogInv, Origin, EntryBound, Terms, TF
            <4>3. log[j][k] # t BY <2>1, <4>1, <1>y
            <4> QED BY <4>1, <4>2, <4>3, <1>o
        <3>2. CASE j = i
            <4>1. log'[i] = nl /\ len'[i] = L + 1 BY <1>g
            <4>2. k <= L \/ k = L + 1 BY <2>1, <3>2, <4>1, <1>d DEF Idx
            <4> QED BY <3>2, <4>1, <4>2, <1>n, <1>m
        <3> QED BY <3>1, <3>2
    <2>2. ASSUME NEW u \in Terms, NEW k \in Idx, k <= tlen'[u]
          PROVE k <= tlen'[tlog'[u][k]] /\ Agree(tlog'[u], tlog'[tlog'[u][k]], k)
        <3>1. CASE u # t
            <4>1. tlog'[u] = tlog[u] /\ tlen'[u] = tlen[u] BY <3>1, <1>g
            <4>2. tlog[u][k] \in Terms /\ k <= tlen[tlog[u][k]] /\ Agree(tlog[u], tlog[tlog[u][k]], k)
                BY <2>2, <4>1, <1>0 DEF LogInv, Origin, EntryBound, Terms, TF
            <4>3. tlog[u][k] # t BY <2>2, <4>1, <1>x
            <4> QED BY <4>1, <4>2, <4>3, <1>o
        <3>2. CASE u = t
            <4>1. tlog'[t] = nl /\ tlen'[t] = L + 1 BY <1>g, <1>d
            <4>2. k <= L \/ k = L + 1 BY <2>2, <3>2, <4>1, <1>d DEF Idx
            <4> QED BY <3>2, <4>1, <4>2, <1>n, <1>m
        <3> QED BY <3>1, <3>2
    <2> QED BY <2>1, <2>2 DEF Origin
<1>4. LeaderLog'
    <2> SUFFICES ASSUME NEW j \in Server, role'[j] = Leader
                 PROVE len'[j] >= 1 /\ len'[j] = tlen'[term'[j]] /\ Agree(log'[j], tlog'[term'[j]], len'[j])
        BY DEF LeaderLog
    <2>r. RoleTy BY RoleType
    <2>1. CASE j = i
        <3>1. log'[i] = nl /\ len'[i] = L + 1 /\ tlog'[t] = nl /\ tlen'[t] = L + 1 /\ term'[i] = t
            BY <1>g, <1>d, <1>c
        <3>2. L + 1 >= 1 BY <1>d DEF Idx
        <3>3. Agree(nl, nl, L + 1) BY DEF Agree
        <3> QED BY <2>1, <3>1, <3>2, <3>3
    <2>2. CASE j # i
        <3>1. role[j] = Leader /\ term'[j] = term[j] BY <2>2, <2>r, <1>c DEF RoleTy
        <3>2. len[j] >= 1 /\ len[j] = tlen[term[j]] /\ Agree(log[j], tlog[term[j]], len[j])
            BY <3>1 DEF LogInv, LeaderLog
        <3>3. term[j] # t BY <3>2, <1>z
        <3>4. term[j] \in Terms BY <3>1, <1>0, Bounds DEF TF, LogInv, RoleTerm, Terms
        <3> QED BY <2>2, <3>1, <3>2, <3>3, <3>4, <1>g
    <2> QED BY <2>1, <2>2
<1>5. AppReqInv'
    <2> SUFFICES ASSUME NEW m \in amsgs', m.type = "AppReq"
                 PROVE tlen'[m.term] > 0 /\ m.idx + m.cnt <= tlen'[m.term] /\ Agree(m.ents, tlog'[m.term], m.idx + m.cnt)
        BY DEF AppReqInv
    <2>0. m \in amsgs BY <1>c
    <2>1. tlen[m.term] > 0 /\ m.idx + m.cnt <= tlen[m.term] /\ Agree(m.ents, tlog[m.term], m.idx + m.cnt)
        BY <2>0 DEF LogInv, AppReqInv
    <2>t. m.term \in Terms BY <2>0, <1>0 DEF TF
    <2>2. m.term # t BY <2>1, <1>z
    <2> QED BY <2>1, <2>2, <2>t, <1>g
<1>6. RoleTerm'
    <2>r. RoleTy BY RoleType
    <2> QED BY <1>c, <1>d, <2>r DEF LogInv, RoleTerm, RoleTy, Terms
<1>7. TlogEl'
    <2> SUFFICES ASSUME NEW u \in Terms, tlen'[u] > 0 PROVE \E j \in Server : <<u, j>> \in elected'
        BY DEF TlogEl
    <2>1. CASE u = t BY <2>1, <1>c
    <2>2. CASE u # t BY <2>2, <1>g, <1>c DEF LogInv, TlogEl
    <2> QED BY <2>1, <2>2
<1> QED BY <1>1, <1>2, <1>3, <1>4, <1>5, <1>6, <1>7 DEF LogInv

LEMMA StepAppReq == ASSUME LMInv, NEW i \in Server, NEW m \in amsgs, HandleAppReq(i, m)
                    PROVE LTypeOK' /\ LogInv'
<1> USE DEF LMInv
<1> DEFINE t1 == m.term
           prev == m.idx
           last == m.idx + m.cnt
           conflict == \E k \in Idx : prev < k /\ k <= last /\ k <= len[i] /\ log[i][k] # m.ents[k]
           nl == [k \in Idx |-> IF prev < k /\ k <= last THEN m.ents[k] ELSE log[i][k]]
           nc == IF Min(m.commit, last) > commit[i] THEN Min(m.commit, last) ELSE commit[i]
           nlen == IF conflict THEN last ELSE Max(len[i], last)
           resp == [type |-> "AppResp", from |-> i, to |-> m.from, term |-> m.term,
                    idx |-> 0, cnt |-> 0, ents |-> m.ents, commit |-> 0, match |-> last]
<1>0. TF BY TypeFacts
<1> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY TySplit
<1>r. RoleTy BY RoleType
<1>c. /\ m.type = "AppReq" /\ m.to = i /\ t1 >= term[i] /\ prev <= len[i]
      /\ (prev = 0 \/ log[i][prev] = m.ents[prev])
      /\ term' = [term EXCEPT ![i] = t1]
      /\ role' = [role EXCEPT ![i] = Follower]
      /\ log' = [log EXCEPT ![i] = nl]
      /\ len' = [len EXCEPT ![i] = nlen]
      /\ commit' = [commit EXCEPT ![i] = nc]
      /\ amsgs' = amsgs \cup {resp}
      /\ UNCHANGED <<votes, msgs, elected, voted, matchI, vinfo, electedL, votedL, tlog, tlen, committedG>>
    BY DEF HandleAppReq
<1>t. /\ t1 \in Terms /\ prev \in 0..MaxLog /\ m.cnt \in 0..MaxLog /\ m.commit \in 0..MaxLog
      /\ m.from \in Server /\ m.ents \in [Idx -> 0..MaxTerm]
      /\ term[i] \in 0..MaxTerm /\ len[i] \in 0..MaxLog /\ commit[i] \in 0..MaxLog
      /\ log[i] \in [Idx -> 0..MaxTerm]
    BY <1>0 DEF TF, Ty10, Ty2
<1>m. tlen[t1] > 0 /\ last <= tlen[t1] /\ Agree(m.ents, tlog[t1], last)
    BY <1>c DEF LogInv, AppReqInv
<1>b. tlen[t1] \in 0..MaxLog /\ last \in 0..MaxLog BY <1>m, <1>t, <1>0, Bounds DEF TF
<1>g. /\ \A j \in Server : log'[j] = IF j = i THEN nl ELSE log[j]
      /\ \A j \in Server : len'[j] = IF j = i THEN nlen ELSE len[j]
      /\ \A j \in Server : term'[j] = IF j = i THEN t1 ELSE term[j]
      /\ \A j \in Server : role'[j] = IF j = i THEN Follower ELSE role[j]
    BY <1>c, <1>r DEF Ty1, Ty2, Ty3, RoleTy
<1>n. /\ \A k \in Idx : prev < k /\ k <= last => nl[k] = m.ents[k]
      /\ \A k \in Idx : ~(prev < k /\ k <= last) => nl[k] = log[i][k]
    OBVIOUS
<1>l. nlen \in 0..MaxLog /\ (conflict => nlen = last) /\ (~conflict => nlen >= len[i] /\ nlen >= last)
      /\ nlen <= Max(len[i], last)
    BY <1>b, <1>t DEF Max
\* the receiver agrees with the leader of t1 up to prev
<1>p. Agree(log[i], tlog[t1], prev)
    <2>1. CASE prev = 0 BY <2>1 DEF Agree, Idx
    <2>2. CASE prev # 0
        <3>1. prev \in Idx /\ prev <= len[i] /\ prev <= last BY <2>2, <1>c, <1>t DEF Idx
        <3>a. log[i][prev] = m.ents[prev] BY <2>2, <1>c
        <3>b. m.ents[prev] = tlog[t1][prev] BY <3>1, <1>m DEF Agree
        <3>2. log[i][prev] = tlog[t1][prev] BY <3>a, <3>b
        <3>c. 1 <= log[i][prev] /\ log[i][prev] <= term[i] BY <3>1 DEF LogInv, EntryBound
        <3>d. log[i][prev] \in Terms BY <3>c, <1>t, <3>1 DEF Terms
        <3>e. Agree(log[i], tlog[log[i][prev]], prev) BY <3>1 DEF LogInv, Origin
        <3>3. log[i][prev] \in Terms /\ Agree(log[i], tlog[log[i][prev]], prev) BY <3>d, <3>e
        <3>4. prev <= tlen[t1] BY <3>1, <1>m, <1>b, <1>t DEF Idx
        <3>5. Agree(tlog[t1], tlog[tlog[t1][prev]], prev) BY <3>1, <3>4, <1>t DEF LogInv, Origin
        <3> QED BY <3>2, <3>3, <3>5, AgreeTrans DEF Agree
    <2> QED BY <2>1, <2>2
\* the new log agrees with the leader of t1 up to last
<1>q. Agree(nl, tlog[t1], last)
    <2> SUFFICES ASSUME NEW x \in Idx, x <= last PROVE nl[x] = tlog[t1][x] BY DEF Agree
    <2>0. x \in Int /\ prev \in Int /\ last \in Int BY <1>t DEF Idx
    <2>1. CASE x <= prev
        <3>1. nl[x] = log[i][x] BY <2>0, <2>1, <1>n
        <3>2. log[i][x] = tlog[t1][x] BY <2>1, <1>p DEF Agree
        <3> QED BY <3>1, <3>2
    <2>2. CASE x > prev
        <3>1. nl[x] = m.ents[x] BY <2>0, <2>2, <1>n
        <3>2. m.ents[x] = tlog[t1][x] BY <1>m DEF Agree
        <3> QED BY <3>1, <3>2
    <2> QED BY <2>1, <2>2, <1>t DEF Idx
\* without a conflict the new log agrees with the old one up to its length
<1>s. ~conflict => \A k \in Idx : k <= len[i] => Agree(nl, log[i], k)
    <2> SUFFICES ASSUME ~conflict, NEW k \in Idx, k <= len[i], NEW x \in Idx, x <= k PROVE nl[x] = log[i][x]
        BY DEF Agree
    <2>0. x \in Int /\ k \in Int /\ len[i] \in Int BY <1>t DEF Idx
    <2>1. CASE prev < x /\ x <= last
        <3>1. nl[x] = m.ents[x] BY <2>1, <1>n
        <3>2. x <= len[i] BY <2>0
        <3> QED BY <2>1, <3>1, <3>2
    <2>2. CASE ~(prev < x /\ x <= last) BY <2>2, <1>n
    <2> QED BY <2>1, <2>2
<1>1. LTypeOK'
    <2>1. nl \in [Idx -> 0..MaxTerm] BY <1>t
    <2>2. Ty2' BY <2>1, <1>c DEF Ty2
    <2>3. Ty3' BY <1>l, <1>c DEF Ty3
    <2>4. Ty1' BY <1>t, <1>c DEF Ty1, Terms
    <2>5. Ty4'
        <3>1. nc \in 0..MaxLog BY <1>t, <1>b DEF Min
        <3> QED BY <3>1, <1>c DEF Ty4
    <2>6. Ty10'
        <3>1. resp.from \in Server /\ resp.to \in Server /\ resp.term \in Terms /\ resp.idx \in 0..MaxLog
              /\ resp.cnt \in 0..MaxLog /\ resp.ents \in [Idx -> 0..MaxTerm] /\ resp.commit \in 0..MaxLog
              /\ resp.match \in 0..MaxLog /\ resp.type \in {"AppReq", "AppResp"}
            BY <1>t, <1>b, <1>c, Bounds
        <3> QED BY <3>1, <1>c DEF Ty10
    <2> QED BY <2>2, <2>3, <2>4, <2>5, <2>6, <1>c, TySplitP DEF Ty5, Ty6, Ty7, Ty8, Ty9, Ty11, Ty12, Ty13
<1>2. EntryBound'
    <2>1. ASSUME NEW j \in Server, NEW k \in Idx, k <= len'[j] PROVE 1 <= log'[j][k] /\ log'[j][k] <= term'[j]
        <3>1. CASE j # i
            <4>1. log'[j] = log[j] /\ len'[j] = len[j] /\ term'[j] = term[j] BY <3>1, <1>g
            <4> QED BY <2>1, <4>1 DEF LogInv, EntryBound
        <3>2. CASE j = i /\ k <= last
            <4>1. nl[k] = tlog[t1][k] BY <3>2, <1>q DEF Agree
            <4>2. k <= tlen[t1] BY <3>2, <1>m, <1>b, <1>t DEF Idx
            <4>3. 1 <= tlog[t1][k] /\ tlog[t1][k] <= t1 BY <4>2, <1>t DEF LogInv, EntryBound
            <4> QED BY <3>2, <4>1, <4>3, <1>g
        <3>3. CASE j = i /\ ~(k <= last)
            <4>1. ~conflict BY <3>3, <2>1, <1>g, <1>l, <1>b, <1>t DEF Idx
            <4>2. k <= len[i] BY <4>1, <3>3, <2>1, <1>g, <1>l, <1>b, <1>t DEF Max, Idx
            <4>3. nl[k] = log[i][k] BY <3>3, <1>n, <1>t DEF Idx
            <4>4. 1 <= log[i][k] /\ log[i][k] <= term[i] BY <4>2 DEF LogInv, EntryBound
            <4>5. log[i][k] \in Int BY <1>0 DEF TF
            <4> QED BY <3>3, <4>3, <4>4, <4>5, <1>g, <1>c, <1>t DEF Terms
        <3> QED BY <3>1, <3>2, <3>3
    <2>2. \A u \in Terms : \A k \in Idx : k <= tlen'[u] => 1 <= tlog'[u][k] /\ tlog'[u][k] <= u
        BY <1>c DEF LogInv, EntryBound
    <2> QED BY <2>1, <2>2 DEF EntryBound
<1>3. Origin'
    <2>1. ASSUME NEW j \in Server, NEW k \in Idx, k <= len'[j]
          PROVE k <= tlen'[log'[j][k]] /\ Agree(log'[j], tlog'[log'[j][k]], k)
        <3>1. CASE j # i
            <4>1. log'[j] = log[j] /\ len'[j] = len[j] BY <3>1, <1>g
            <4> QED BY <2>1, <4>1, <1>c DEF LogInv, Origin
        <3>2. CASE j = i /\ k <= last
            <4>1. nl[k] = tlog[t1][k] /\ Agree(nl, tlog[t1], k) BY <3>2, <1>q, <1>t, AgreeMono DEF Agree, Idx
            <4>2. k <= tlen[t1] BY <3>2, <1>m, <1>b, <1>t DEF Idx
            <4>3. k <= tlen[tlog[t1][k]] /\ Agree(tlog[t1], tlog[tlog[t1][k]], k) BY <4>2, <1>t DEF LogInv, Origin
            <4>4. Agree(nl, tlog[nl[k]], k) BY <4>1, <4>3, AgreeTrans
            <4> QED BY <3>2, <4>1, <4>3, <4>4, <1>g, <1>c
        <3>3. CASE j = i /\ ~(k <= last)
            <4>1. ~conflict BY <3>3, <2>1, <1>g, <1>l, <1>b, <1>t DEF Idx
            <4>2. k <= len[i] BY <4>1, <3>3, <2>1, <1>g, <1>l, <1>b, <1>t DEF Max, Idx
            <4>3. nl[k] = log[i][k] /\ Agree(nl, log[i], k) BY <4>1, <4>2, <3>3, <1>n, <1>s, <1>t DEF Idx
            <4>4. k <= tlen[log[i][k]] /\ Agree(log[i], tlog[log[i][k]], k) BY <4>2 DEF LogInv, Origin
            <4>5. Agree(nl, tlog[nl[k]], k) BY <4>3, <4>4, AgreeTrans
            <4> QED BY <3>3, <4>3, <4>4, <4>5, <1>g, <1>c
        <3> QED BY <3>1, <3>2, <3>3
    <2>2. \A u \in Terms : \A k \in Idx : k <= tlen'[u] =>
              k <= tlen'[tlog'[u][k]] /\ Agree(tlog'[u], tlog'[tlog'[u][k]], k)
        BY <1>c DEF LogInv, Origin
    <2> QED BY <2>1, <2>2 DEF Origin
<1>4. LeaderLog'
    <2> SUFFICES ASSUME NEW j \in Server, role'[j] = Leader
                 PROVE len'[j] >= 1 /\ len'[j] = tlen'[term'[j]] /\ Agree(log'[j], tlog'[term'[j]], len'[j])
        BY DEF LeaderLog
    <2>1. j # i BY <1>g
    <2> QED BY <2>1, <1>g, <1>c DEF LogInv, LeaderLog
<1>5. AppReqInv'
    <2> SUFFICES ASSUME NEW x \in amsgs', x.type = "AppReq"
                 PROVE tlen'[x.term] > 0 /\ x.idx + x.cnt <= tlen'[x.term] /\ Agree(x.ents, tlog'[x.term], x.idx + x.cnt)
        BY DEF AppReqInv
    <2>1. x \in amsgs BY <1>c
    <2> QED BY <2>1, <1>c DEF LogInv, AppReqInv
<1>6. RoleTerm'
    <2> SUFFICES ASSUME NEW j \in Server, role'[j] # Follower PROVE term'[j] >= 1 BY DEF RoleTerm
    <2>1. j # i BY <1>g
    <2> QED BY <2>1, <1>g DEF LogInv, RoleTerm
<1>7. TlogEl' BY <1>c DEF LogInv, TlogEl
<1> QED BY <1>1, <1>2, <1>3, <1>4, <1>5, <1>6, <1>7 DEF LogInv

-----------------------------------------------------------------------------
LEMMA StepLM == LMInv /\ [LNext]_allvars => LMInv'
<1> SUFFICES ASSUME LMInv, [LNext]_allvars PROVE LMInv'
    OBVIOUS
<1>1. IndInv' BY Simulation, StepInv DEF LMInv
<1>2. LTypeOK' /\ LogInv'
    <2>1. CASE UNCHANGED allvars
        <3> Ty1 /\ Ty2 /\ Ty3 /\ Ty4 /\ Ty5 /\ Ty6 /\ Ty7 /\ Ty8 /\ Ty9 /\ Ty10 /\ Ty11 /\ Ty12 /\ Ty13 BY TySplit DEF LMInv
        <3>1. LTypeOK'
            BY <2>1, TySplitP DEF allvars, evars, lvars, Ty1, Ty2, Ty3, Ty4, Ty5, Ty6, Ty7, Ty8, Ty9, Ty10, Ty11, Ty12, Ty13
        <3>2. LogInv'
            BY <2>1 DEF LMInv, allvars, evars, lvars, LogInv, RoleTerm, EntryBound, Origin, TlogEl, LeaderLog, AppReqInv
        <3> QED BY <3>1, <3>2
    <2>2. ASSUME NEW i \in Server, LNext!(i) PROVE LTypeOK' /\ LogInv'
        <3>1. CASE LCampaign(i) BY <3>1, StepCampaign
        <3>2. CASE LBecomeLeader(i) BY <3>2, <1>1, StepBecomeLeader
        <3>3. CASE Propose(i) BY <3>3, StepPropose
        <3>4. CASE LDemote(i) \/ LRestart(i) \/ (\E t \in Terms : LAdoptTerm(i, t))
                   \/ (\E n \in Idx : LeaderCommit(i, n)) \/ (\E m \in amsgs : HandleAppResp(i, m))
            BY <3>4, StepSimple
        <3>5. ASSUME NEW p \in Server, NEW prev \in 0..MaxLog, NEW cnt \in 0..MaxLog, LeaderSend(i, p, prev, cnt)
              PROVE LTypeOK' /\ LogInv'
            BY <3>5, StepSend
        <3>6. ASSUME NEW m \in msgs, LHandleVoteResp(i, m) PROVE LTypeOK' /\ LogInv'
            BY <3>6, StepVoteResp
        <3>7. ASSUME NEW m \in msgs, NEW r \in vinfo, LHandleVoteReq(i, m, r) PROVE LTypeOK' /\ LogInv'
            BY <3>7, StepVoteReq
        <3>8. ASSUME NEW m \in amsgs, HandleAppReq(i, m) PROVE LTypeOK' /\ LogInv'
            BY <3>8, StepAppReq
        <3>9. ASSUME NEW m \in amsgs, HandleAppResp(i, m) PROVE LTypeOK' /\ LogInv'
            BY <3>9, StepSimple
        <3> QED BY <2>2, <3>1, <3>2, <3>3, <3>4, <3>5, <3>6, <3>7, <3>8, <3>9
    <2> QED BY <2>1, <2>2 DEF LNext
<1> QED BY <1>1, <1>2 DEF LMInv

LEMMA LMInvLogMatching == LMInv => LogMatching
<1> SUFFICES ASSUME LMInv, NEW i \in Server, NEW j \in Server, NEW n \in Idx,
                    n <= len[i], n <= len[j], log[i][n] = log[j][n]
             PROVE Agree(log[i], log[j], n)
    BY DEF LogMatching
<1>1. Agree(log[i], tlog[log[i][n]], n) BY DEF LMInv, LogInv, Origin
<1>2. Agree(log[j], tlog[log[j][n]], n) BY DEF LMInv, LogInv, Origin
<1> QED BY <1>1, <1>2 DEF Agree

THEOREM LogMatchingSafe == LSpec => []LogMatching
<1>1. LSpec => []LMInv BY InitLM, StepLM, PTL DEF LSpec
<1> QED BY <1>1, LMInvLogMatching, PTL

\* and the election fragment's ElectionSafety holds in RaftLog too
THEOREM ElectionSafeLog == LSpec => []ElectionSafety
<1>1. LSpec => []LMInv BY InitLM, StepLM, PTL DEF LSpec
<1> QED BY <1>1, PTL DEF LMInv, IndInv, VoteInv

=============================================================================
