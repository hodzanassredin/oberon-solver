----------------------------- MODULE MCLogApa -----------------------------
(* Apalache harness for RaftLog (see scripts/raft_apalache_log.sh).        *)
(* Initiation:  --cinit=ConstInitN --init=LInit   --inv=LIndInv --length=0 *)
(* Consecution: --cinit=ConstInitN --init=IndInit --inv=LIndInvLog --next=N_Action   *)
(*              --length=1 (one run per action, scripts/raft_apalache_log.sh)  *)
(* IndInit is an arbitrary state satisfying LIndInv; terms are bounded by  *)
(* MaxTerm and logs by MaxLog (as in Raft.tla), the message and history    *)
(* sets by K (Gen(k) = up to k elements, Apalache's symbolic set).         *)
EXTENDS Integers, FiniteSets, Apalache

CONSTANTS
    \* @type: Set(Str);
    Server,
    \* @type: Int;
    MaxTerm,
    \* @type: Int;
    MaxLog,
    \* @type: Int;
    K

Nil == "nil"

VARIABLES
    \* @type: Str -> Int;
    term,
    \* @type: Str -> Str;
    vote,
    \* @type: Str -> Str;
    role,
    \* @type: Str -> Set(Str);
    votes,
    \* @type: Set({ type: Str, from: Str, to: Str, term: Int, ok: Bool });
    msgs,
    \* @type: Set(<<Int, Str>>);
    elected,
    \* @type: Set(<<Str, Int, Str>>);
    voted,
    \* @type: Str -> (Int -> Int);
    log,
    \* @type: Str -> Int;
    len,
    \* @type: Str -> Int;
    commit,
    \* @type: Str -> (Str -> Int);
    matchI,
    \* @type: Set(<<Str, Int, Int, Int>>);
    vinfo,
    \* @type: Set({ type: Str, from: Str, to: Str, term: Int, idx: Int, cnt: Int, ents: Int -> Int, commit: Int, match: Int });
    amsgs,
    \* @type: Set(<<Int, Str, Int, Int>>);
    electedL,
    \* @type: Set(<<Str, Int, Str, Int, Int, Bool>>);
    votedL,
    \* @type: Int -> (Int -> Int);
    tlog,
    \* @type: Int -> Int;
    tlen,
    \* @type: Set(<<Int, Int, Int>>);
    committedG

INSTANCE RaftLog

ConstInit3 == Server = {"s1", "s2", "s3"} /\ MaxTerm = 3 /\ MaxLog = 3 /\ K = 4
ConstInitS == Server = {"s1", "s2", "s3"} /\ MaxTerm = 3 /\ MaxLog = 2 /\ K = 3
ConstInitT == Server = {"s1", "s2", "s3"} /\ MaxTerm = 3 /\ MaxLog = 2 /\ K = 2

IndInit ==
    /\ term \in [Server -> 0..MaxTerm]
    /\ vote \in [Server -> Server \cup {Nil}]
    /\ role \in [Server -> {Follower, Candidate, Leader}]
    /\ votes \in [Server -> SUBSET Server]
    /\ log \in [Server -> [Idx -> 0..MaxTerm]]
    /\ len \in [Server -> 0..MaxLog]
    /\ commit \in [Server -> 0..MaxLog]
    /\ matchI \in [Server -> [Server -> 0..MaxLog]]
    /\ tlog \in [Terms -> [Idx -> 0..MaxTerm]]
    /\ tlen \in [Terms -> 0..MaxLog]
    /\ msgs = Gen(K)
    /\ vinfo = Gen(K)
    /\ amsgs = Gen(K)
    /\ elected = Gen(MaxTerm)
    /\ electedL = Gen(MaxTerm)
    /\ voted = Gen(2 * K)
    /\ votedL = Gen(2 * K)
    /\ committedG = Gen(K)
    /\ LIndInv

\* the properties of Raft.tla follow from the invariant: check at state 0 of IndInit
Props == LogMatching /\ LeaderCompleteness /\ StateMachineSafety

\* LNext split by action, for parallel consecution checks (--next=N_...)
N_Campaign == \E i \in Server : LCampaign(i)
N_BecomeLeader == \E i \in Server : LBecomeLeader(i)
N_Propose == \E i \in Server : Propose(i)
N_Demote == \E i \in Server : LDemote(i) \/ LRestart(i)
N_AdoptTerm == \E i \in Server, t \in Terms : LAdoptTerm(i, t)
N_Commit == \E i \in Server, n \in Idx : LeaderCommit(i, n)
N_Send == \E i, p \in Server, prev \in 0..MaxLog, cnt \in 0..MaxLog : LeaderSend(i, p, prev, cnt)
N_VoteReq == \E i \in Server, m \in msgs, r \in vinfo : LHandleVoteReq(i, m, r)
N_VoteResp == \E i \in Server, m \in msgs : LHandleVoteResp(i, m)
N_AppReq == \E i \in Server, m \in amsgs : HandleAppReq(i, m)
N_AppResp == \E i \in Server, m \in amsgs : HandleAppResp(i, m)

\* BecomeLeader consecution, one run per group of conjuncts of LIndInvLog'
\* (the whole LIndInvLog' does not finish in 68 min); ElectedLInv' for
\* BecomeLeader is proved by TLAPS (RaftLogCommitProofs.tla,
\* BecomeLeaderElectedL), the rest: BLG1..BLG3, MatchInv, AppRespInv,
\* LeaderCompleteT, CommitQ (scripts/raft_apalache_log.sh)
BLG1 == LTypeOK /\ LogInv
BLG2 == ReqInv /\ VotedLLink /\ VoteUp /\ VotedEarly
BLG3 == Mono /\ ElectLog /\ AppReqCommit /\ CommitBound /\ CommitInv /\ CommitInTlog

\* vacuity: IndInit reaches a state with a committed entry, two leaders of
\* different terms and an AppReq in flight; Apalache must report a
\* counterexample to this "invariant"
NotRich == ~(committedG # {} /\ Cardinality(electedL) >= 2 /\ \E m \in amsgs : m.type = "AppReq" /\ m.cnt > 0)
=============================================================================
