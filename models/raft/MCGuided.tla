---- MODULE MCGuided ----
(***************************************************************************)
(* Guided models.  Unguided BFS does not get deep enough (README), so each  *)
(* guided model starts from a reachable mid-run state (GInit*: s1 has won  *)
(* term 1 and replicated a short log) and constrains the rest with         *)
(* ACTION_CONSTRAINT OnlyS1Leads (no other node ever leaves the follower   *)
(* role).  Witness properties are stated negated ("No...") and listed as   *)
(* invariants: a violation is a trace that reaches the path.  The safety   *)
(* invariants are checked on every state of the same run, so they hold on  *)
(* the paths that reach the witness too.                                   *)
(***************************************************************************)
EXTENDS Raft
CONSTANTS s1, s2, s3

N == Entry(1, "N", Nil)

\* s1 is the leader of term 1 that everybody voted for; lg, cm, mt: logs,
\* commit indices and the leader's match indices; vl: <<voters, learners>>
\* every node has applied (committed config entries of lg[s1][1..cm[s1]])
GState(lg, cm, mt, sv) ==
    LET vl(i) == RebuildVL(lg[i], cm[i], 0, sv, {}) IN
    /\ term = [i \in Server |-> 1]
    /\ vote = [i \in Server |-> s1]
    /\ role = [i \in Server |-> IF i = s1 THEN Leader ELSE Follower]
    /\ leaderOK = [i \in Server |-> TRUE]
    /\ heard = [i \in Server |-> TRUE]
    /\ log = lg
    /\ commit = cm
    /\ applied = cm
    /\ snapIdx = [i \in Server |-> 0]
    /\ voters = [i \in Server |-> vl(i)[1]]
    /\ learners = [i \in Server |-> vl(i)[2]]
    /\ snapV = [i \in Server |-> sv]
    /\ snapL = [i \in Server |-> {}]
    /\ confIndex = [i \in Server |-> LastConf(lg[i], 0)]
    /\ confDirty = [i \in Server |-> LastConf(lg[i], 0) > cm[i]]
    /\ votes = [i \in Server |-> IF i = s1 THEN sv ELSE {}]
    /\ preVotes = [i \in Server |-> {}]
    /\ nextI = [i \in Server |-> [p \in Server |-> IF i = s1 THEN mt[p] + 1 ELSE 1]]
    /\ matchI = [i \in Server |-> [p \in Server |-> IF i = s1 THEN mt[p] ELSE 0]]
    /\ net = {}
    /\ elected = {<<1, s1>>}
    /\ committedG = {<<k, lg[s1][k], 1>> : k \in 1..cm[s1]}

\* old commit rule: s3 has acked 3 entries (s1 may commit 3), s2 has nothing
GInitCommit ==
    GState((s1 :> <<N, N, N>> @@ s2 :> <<>> @@ s3 :> <<N, N, N>>),
           (s1 :> 2 @@ s2 :> 0 @@ s3 :> 2),
           (s1 :> 0 @@ s2 :> 0 @@ s3 :> 3), {s1, s2, s3})

\* membership: voters s1, s2; "AddL s3" is committed, s3 has nothing yet
GInitMembers ==
    LET lg == <<N, Entry(1, "AddL", s3)>> IN
    GState((s1 :> lg @@ s2 :> lg @@ s3 :> <<>>),
           (s1 :> 2 @@ s2 :> 2 @@ s3 :> 0),
           (s1 :> 0 @@ s2 :> 2 @@ s3 :> 0), {s1, s2})

\* promotion: as GInitMembers, but learner s3 has caught up (match 2 at s1),
\* so MaybePromote is enabled; s3 does not know its commit yet
GInitPromote ==
    LET lg == <<N, Entry(1, "AddL", s3)>> IN
    GState((s1 :> lg @@ s2 :> lg @@ s3 :> lg),
           (s1 :> 2 @@ s2 :> 2 @@ s3 :> 0),
           (s1 :> 0 @@ s2 :> 2 @@ s3 :> 2), {s1, s2})

\* snapshots: 2 entries committed on s1 and s2, s3 has nothing
GInitSnap ==
    GState((s1 :> <<N, N>> @@ s2 :> <<N, N>> @@ s3 :> <<>>),
           (s1 :> 2 @@ s2 :> 2 @@ s3 :> 0),
           (s1 :> 0 @@ s2 :> 2 @@ s3 :> 0), {s1, s2, s3})

\* CONSTRAINT: behaviours of at most 12 steps from the guided initial state
\* (MCG_FixedCommit: all of them, no violation; MCG_OldCommit needs 8)
UpTo12 == TLCGet("level") <= 13
UpTo10 == TLCGet("level") <= 11

\* ACTION_CONSTRAINT: s2, s3 stay followers
OnlyS1Leads == \A i \in Server \ {s1} : role'[i] = Follower

\* --- witnesses (expected to be VIOLATED) ---
\* the promotion of learner s3 is committed: s3 is a voter at the leader
NoPromotionCommitted ==
    ~(\E c \in committedG : c[2].kind = "AddV" /\ s3 \in voters[s1])
\* ... and an entry after the promotion is committed (majority of the new
\* configuration s1, s2, s3) and stored on s3
NoCommitAfterPromotion ==
    ~(\E c, d \in committedG : c[2].kind = "AddV" /\ d[1] > c[1] /\ matchI[s1][s3] >= d[1])
\* a removal is committed
NoRemovalCommitted ==
    ~(\E c \in committedG : c[2].kind = "Rem")
\* a follower installed a snapshot (only s1 compacts) and then committed further
NoCommitAfterInstall ==
    ~(\E i \in Server \ {s1} : snapIdx[i] > 0 /\ commit[i] > snapIdx[i])
====
