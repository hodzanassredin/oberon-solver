------------------------- MODULE RaftElectionProofs -------------------------
(***************************************************************************)
(* TLAPS proof that IndInv of RaftElection is an inductive invariant, hence *)
(* ElectionSafety holds in every reachable state -- for any finite set of   *)
(* servers and unbounded terms and messages.                               *)
(* Check: scripts/raft_tlaps.sh                                            *)
(***************************************************************************)
EXTENDS RaftElection, FiniteSetTheorems, TLAPS

ASSUME ServerFinite == IsFiniteSet(Server)
ASSUME NilNotServer == Nil \notin Server

LEMMA QuorumIntersect ==
    \A Q1, Q2 \in SUBSET Server : IsQuorum(Q1) /\ IsQuorum(Q2) => Q1 \cap Q2 # {}
<1> SUFFICES ASSUME NEW Q1 \in SUBSET Server, NEW Q2 \in SUBSET Server,
                    IsQuorum(Q1), IsQuorum(Q2), Q1 \cap Q2 = {}
             PROVE FALSE
    OBVIOUS
<1>1. IsFiniteSet(Q1) /\ IsFiniteSet(Q2) /\ IsFiniteSet(Q1 \cup Q2)
    BY ServerFinite, FS_Subset
<1>5. Cardinality(Q1 \cap Q2) = 0
    BY FS_EmptySet
<1>6. Cardinality(Q1) \in Nat /\ Cardinality(Q2) \in Nat
    BY <1>1, FS_CardinalityType
<1>2. Cardinality(Q1 \cup Q2) = Cardinality(Q1) + Cardinality(Q2)
    BY <1>1, <1>5, <1>6, FS_Union
<1>3. Cardinality(Q1 \cup Q2) <= Cardinality(Server)
    BY ServerFinite, FS_Subset
<1>4. Cardinality(Server) \in Nat
    BY ServerFinite, FS_CardinalityType
<1> QED BY <1>6, <1>2, <1>3, <1>4 DEF IsQuorum

LEMMA InitInv == Init => IndInv
<1> SUFFICES ASSUME Init PROVE IndInv OBVIOUS
<1>1. VoteInv BY NilNotServer DEF Init, VoteInv, TypeOK, VotedLink, VotedUnique, RespInv, VotesInv,
                                  ElectedInv, ElectionSafety
<1>2. ElectedTerm /\ CandNotElected /\ LeaderElected
    BY DEF Init, ElectedTerm, CandNotElected, LeaderElected, Follower, Candidate, Leader
<1> QED BY <1>1, <1>2 DEF IndInv

LEMMA StepVote == VoteInv /\ [Next]_vars => VoteInv'
<1> SUFFICES ASSUME VoteInv, [Next]_vars PROVE VoteInv'
    OBVIOUS
<1> USE NilNotServer DEF VoteInv, TypeOK, Follower, Candidate, Leader
<1>1. CASE UNCHANGED vars
    BY <1>1 DEF vars, VotedLink, VotedUnique, RespInv, VotesInv, ElectedInv, ElectionSafety,
                IsQuorum
<1>2. ASSUME NEW i \in Server, Campaign(i) PROVE VoteInv'
    <2> USE <1>2 DEF Campaign
    <2>1. TypeOK' OBVIOUS
    <2>2. VotedLink'
        <3> SUFFICES ASSUME NEW v \in voted' PROVE term'[v[1]] >= v[2] /\ (term'[v[1]] = v[2] => vote'[v[1]] = v[3])
            BY DEF VotedLink
        <3>1. CASE v = <<i, term[i] + 1, i>> BY <3>1
        <3>2. CASE v \in voted BY <3>2 DEF VotedLink
        <3> QED BY <3>1, <3>2
    <2>3. VotedUnique'
        <3> SUFFICES ASSUME NEW v \in voted', NEW w \in voted', v[1] = w[1], v[2] = w[2] PROVE v[3] = w[3]
            BY DEF VotedUnique
        <3>1. \A x \in voted : ~(x[1] = i /\ x[2] = term[i] + 1) BY DEF VotedLink
        <3> QED BY <3>1 DEF VotedUnique
    <2>4. RespInv' BY DEF RespInv
    <2>5. VotesInv' BY DEF VotesInv, VotedLink
    <2>6. ElectedInv' BY DEF ElectedInv
    <2>7. ElectionSafety' BY DEF ElectionSafety
    <2> QED BY <2>1, <2>2, <2>3, <2>4, <2>5, <2>6, <2>7
<1>3. ASSUME NEW i \in Server, BecomeLeader(i) PROVE VoteInv'
    <2> USE <1>3 DEF BecomeLeader
    <2>1. TypeOK' OBVIOUS
    <2>2. (VotedLink /\ VotedUnique /\ RespInv /\ VotesInv)'
        BY DEF VotedLink, VotedUnique, RespInv, VotesInv
    <2>3. ElectedInv'
        BY DEF ElectedInv, VotesInv
    <2>4. ElectionSafety'
        <3> SUFFICES ASSUME NEW a \in elected', NEW b \in elected', a[1] = b[1] PROVE a[2] = b[2]
            BY DEF ElectionSafety
        <3>1. \A e \in elected' : \E Q \in SUBSET Server :
                  IsQuorum(Q) /\ \A j \in Q : <<j, e[1], e[2]>> \in voted
            BY <2>3 DEF ElectedInv
        <3>2. PICK Qa \in SUBSET Server : IsQuorum(Qa) /\ \A j \in Qa : <<j, a[1], a[2]>> \in voted
            BY <3>1
        <3>3. PICK Qb \in SUBSET Server : IsQuorum(Qb) /\ \A j \in Qb : <<j, b[1], b[2]>> \in voted
            BY <3>1
        <3>4. PICK j \in Qa \cap Qb : TRUE
            BY <3>2, <3>3, QuorumIntersect
        <3> QED BY <3>2, <3>3, <3>4 DEF VotedUnique
    <2> QED BY <2>1, <2>2, <2>3, <2>4
<1>4. ASSUME NEW i \in Server, StepDown(i) PROVE VoteInv'
    BY <1>4 DEF StepDown, VotedLink, VotedUnique, RespInv, VotesInv, ElectedInv, ElectionSafety
<1>d. ASSUME NEW i \in Server, Demote(i) PROVE VoteInv'
    BY <1>d DEF Demote, VotedLink, VotedUnique, RespInv, VotesInv, ElectedInv, ElectionSafety
<1>5. ASSUME NEW i \in Server, Restart(i) PROVE VoteInv'
    BY <1>5 DEF Restart, VotedLink, VotedUnique, RespInv, VotesInv, ElectedInv, ElectionSafety
<1>6. ASSUME NEW i \in Server, NEW t \in Int, AdoptTerm(i, t) PROVE VoteInv'
    <2> USE <1>6 DEF AdoptTerm
    <2>1. TypeOK' OBVIOUS
    <2>2. VotedLink'
        <3> SUFFICES ASSUME NEW v \in voted' PROVE term'[v[1]] >= v[2] /\ (term'[v[1]] = v[2] => vote'[v[1]] = v[3])
            BY DEF VotedLink
        <3>1. CASE v[1] = i BY <3>1 DEF VotedLink
        <3>2. CASE v[1] # i BY <3>2 DEF VotedLink
        <3> QED BY <3>1, <3>2
    <2>3. VotesInv'
        <3> SUFFICES ASSUME NEW k \in Server, role'[k] \in {Candidate, Leader}, NEW j \in votes'[k]
                     PROVE <<j, term'[k], k>> \in voted'
            BY DEF VotesInv
        <3> QED BY DEF VotesInv
    <2> QED BY <2>1, <2>2, <2>3 DEF VotedUnique, RespInv, ElectedInv, ElectionSafety
<1>7. ASSUME NEW i \in Server, NEW m \in msgs, HandleVoteReq(i, m) PROVE VoteInv'
    <2> PICK logOk \in BOOLEAN :
          LET up == m.term > term[i]
              t1 == IF up THEN m.term ELSE term[i]
              v1 == IF up THEN Nil ELSE vote[i]
              grant == m.term = t1 /\ logOk /\ (v1 = Nil \/ v1 = m.from)
          IN /\ term' = [term EXCEPT ![i] = t1]
             /\ vote' = [vote EXCEPT ![i] = IF grant THEN m.from ELSE v1]
             /\ role' = [role EXCEPT ![i] = IF up THEN Follower ELSE role[i]]
             /\ voted' = IF grant THEN voted \cup {<<i, t1, m.from>>} ELSE voted
             /\ msgs' = msgs \cup {[type |-> "VoteResp", from |-> i, to |-> m.from,
                                    term |-> t1, ok |-> grant]}
             /\ UNCHANGED <<votes, elected>>
        BY <1>7 DEF HandleVoteReq
    <2> DEFINE up == m.term > term[i]
               t1 == IF up THEN m.term ELSE term[i]
               v1 == IF up THEN Nil ELSE vote[i]
               grant == m.term = t1 /\ logOk /\ (v1 = Nil \/ v1 = m.from)
    <2>0. m.type = "VoteReq" /\ m.to = i
        BY <1>7 DEF HandleVoteReq
    <2>m. m.term \in Nat /\ m.from \in Server
        BY <2>0
    <2>1. TypeOK'
        BY <2>m
    <2>2. VotedLink'
        <3> SUFFICES ASSUME NEW v \in voted' PROVE term'[v[1]] >= v[2] /\ (term'[v[1]] = v[2] => vote'[v[1]] = v[3])
            BY DEF VotedLink
        <3>1. CASE grant /\ v = <<i, t1, m.from>> BY <3>1, <2>m
        <3>2. CASE v \in voted /\ v[1] # i BY <3>2, <2>m DEF VotedLink
        <3>3. CASE v \in voted /\ v[1] = i /\ up BY <3>3, <2>m DEF VotedLink
        <3>4. CASE v \in voted /\ v[1] = i /\ ~up /\ grant BY <3>4, <2>m DEF VotedLink
        <3>5. CASE v \in voted /\ v[1] = i /\ ~up /\ ~grant BY <3>5, <2>m DEF VotedLink
        <3> QED BY <3>1, <3>2, <3>3, <3>4, <3>5
    <2>3. VotedUnique'
        <3> SUFFICES ASSUME NEW v \in voted', NEW w \in voted', v[1] = w[1], v[2] = w[2] PROVE v[3] = w[3]
            BY DEF VotedUnique
        <3>1. ASSUME grant, NEW x \in voted, x[1] = i, x[2] = t1 PROVE x[3] = m.from
            BY <3>1, <2>m DEF VotedLink
        <3> QED BY <3>1 DEF VotedUnique
    <2>4. RespInv'
        BY <2>m DEF RespInv
    <2>5. VotesInv'
        <3> SUFFICES ASSUME NEW k \in Server, role'[k] \in {Candidate, Leader}, NEW j \in votes'[k]
                     PROVE <<j, term'[k], k>> \in voted'
            BY DEF VotesInv
        <3>1. CASE k # i BY <3>1 DEF VotesInv
        <3>2. CASE k = i BY <3>2, <2>m DEF VotesInv
        <3> QED BY <3>1, <3>2
    <2>6. ElectedInv' BY DEF ElectedInv
    <2>7. ElectionSafety' BY DEF ElectionSafety
    <2> QED BY <2>1, <2>2, <2>3, <2>4, <2>5, <2>6, <2>7
<1>8. ASSUME NEW i \in Server, NEW m \in msgs, HandleVoteResp(i, m) PROVE VoteInv'
    <2> USE <1>8 DEF HandleVoteResp
    <2>m. m.term \in Nat /\ m.from \in Server /\ m.type = "VoteResp" /\ m.to = i
        OBVIOUS
    <2>1. TypeOK' BY <2>m
    <2>2. VotedLink'
        <3> SUFFICES ASSUME NEW v \in voted' PROVE term'[v[1]] >= v[2] /\ (term'[v[1]] = v[2] => vote'[v[1]] = v[3])
            BY DEF VotedLink
        <3>1. CASE v[1] = i BY <3>1, <2>m DEF VotedLink
        <3>2. CASE v[1] # i BY <3>2 DEF VotedLink
        <3> QED BY <3>1, <3>2
    <2>a. (VotedUnique /\ RespInv)' BY DEF VotedUnique, RespInv
    <2>3. VotesInv'
        <3> SUFFICES ASSUME NEW k \in Server, role'[k] \in {Candidate, Leader}, NEW j \in votes'[k]
                     PROVE <<j, term'[k], k>> \in voted'
            BY DEF VotesInv
        <3>1. CASE k # i BY <3>1 DEF VotesInv
        <3>2. CASE k = i /\ m.term > term[i] BY <3>2, <2>m
        <3>3. CASE k = i /\ ~(m.term > term[i]) /\ j \in votes[i] BY <3>3, <2>m DEF VotesInv
        <3>4. CASE k = i /\ ~(m.term > term[i]) /\ j \notin votes[i] BY <3>4, <2>m DEF RespInv
        <3> QED BY <3>1, <3>2, <3>3, <3>4
    <2>4. (ElectedInv /\ ElectionSafety)' BY DEF ElectedInv, ElectionSafety
    <2> QED BY <2>1, <2>2, <2>a, <2>3, <2>4
<1>9. QED
    BY <1>1, <1>2, <1>3, <1>4, <1>d, <1>5, <1>6, <1>7, <1>8 DEF Next

LEMMA StepRest == IndInv /\ [Next]_vars => (ElectedTerm /\ CandNotElected /\ LeaderElected)'
<1> SUFFICES ASSUME IndInv, [Next]_vars PROVE (ElectedTerm /\ CandNotElected /\ LeaderElected)'
    OBVIOUS
<1> USE NilNotServer DEF IndInv, VoteInv, TypeOK, Follower, Candidate, Leader,
        ElectedTerm, CandNotElected, LeaderElected
<1>1. CASE UNCHANGED vars BY <1>1 DEF vars
<1>2. ASSUME NEW i \in Server, Campaign(i) PROVE (ElectedTerm /\ CandNotElected /\ LeaderElected)'
    BY <1>2 DEF Campaign
<1>3. ASSUME NEW i \in Server, BecomeLeader(i) PROVE (ElectedTerm /\ CandNotElected /\ LeaderElected)'
    <2> USE <1>3 DEF BecomeLeader
    <2>1. ElectedTerm' OBVIOUS
    <2>2. LeaderElected' OBVIOUS
    <2>3. CandNotElected'
        <3> SUFFICES ASSUME NEW k \in Server, role'[k] = Candidate, <<term'[k], k>> \in elected'
                     PROVE FALSE
            OBVIOUS
        <3>1. k # i OBVIOUS
        <3> QED BY <3>1
    <2> QED BY <2>1, <2>2, <2>3
<1>4. ASSUME NEW i \in Server, StepDown(i) PROVE (ElectedTerm /\ CandNotElected /\ LeaderElected)'
    BY <1>4 DEF StepDown
<1>d. ASSUME NEW i \in Server, Demote(i) PROVE (ElectedTerm /\ CandNotElected /\ LeaderElected)'
    BY <1>d DEF Demote
<1>5. ASSUME NEW i \in Server, Restart(i) PROVE (ElectedTerm /\ CandNotElected /\ LeaderElected)'
    BY <1>5 DEF Restart
<1>6. ASSUME NEW i \in Server, NEW t \in Int, AdoptTerm(i, t) PROVE (ElectedTerm /\ CandNotElected /\ LeaderElected)'
    BY <1>6 DEF AdoptTerm
<1>7. ASSUME NEW i \in Server, NEW m \in msgs, HandleVoteReq(i, m) PROVE (ElectedTerm /\ CandNotElected /\ LeaderElected)'
    <2> PICK logOk \in BOOLEAN :
          LET up == m.term > term[i]
              t1 == IF up THEN m.term ELSE term[i]
              v1 == IF up THEN Nil ELSE vote[i]
              grant == m.term = t1 /\ logOk /\ (v1 = Nil \/ v1 = m.from)
          IN /\ term' = [term EXCEPT ![i] = t1]
             /\ vote' = [vote EXCEPT ![i] = IF grant THEN m.from ELSE v1]
             /\ role' = [role EXCEPT ![i] = IF up THEN Follower ELSE role[i]]
             /\ voted' = IF grant THEN voted \cup {<<i, t1, m.from>>} ELSE voted
             /\ msgs' = msgs \cup {[type |-> "VoteResp", from |-> i, to |-> m.from,
                                    term |-> t1, ok |-> grant]}
             /\ UNCHANGED <<votes, elected>>
        BY <1>7 DEF HandleVoteReq
    <2> m.term \in Nat BY <1>7 DEF HandleVoteReq
    <2> QED OBVIOUS
<1>8. ASSUME NEW i \in Server, NEW m \in msgs, HandleVoteResp(i, m) PROVE (ElectedTerm /\ CandNotElected /\ LeaderElected)'
    <2> m.term \in Nat BY <1>8 DEF HandleVoteResp
    <2> QED BY <1>8 DEF HandleVoteResp
<1>9. QED
    BY <1>1, <1>2, <1>3, <1>4, <1>d, <1>5, <1>6, <1>7, <1>8 DEF Next

LEMMA StepInv == IndInv /\ [Next]_vars => IndInv'
BY StepVote, StepRest DEF IndInv

THEOREM Safety == Spec => []ElectionSafety
<1>1. Spec => []IndInv
    BY InitInv, StepInv, PTL DEF Spec
<1> QED BY <1>1, PTL DEF IndInv, VoteInv
=============================================================================
