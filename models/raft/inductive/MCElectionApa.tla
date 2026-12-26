--------------------------- MODULE MCElectionApa ---------------------------
(* Apalache harness for RaftElection (see scripts/raft_apalache.sh).       *)
(* Initiation:   --cinit=ConstInitN --init=Init    --inv=IndInv --length=0 *)
(* Consecution:  --cinit=ConstInitN --init=IndInit --inv=IndInv --length=1 *)
(* IndInit is an arbitrary state satisfying IndInv: terms are unbounded    *)
(* integers; only the number of messages / history records is bounded     *)
(* (Gen(k) = up to k elements, Apalache's symbolic set).                   *)
EXTENDS Integers, FiniteSets, Apalache

CONSTANTS
    \* @type: Set(Str);
    Server,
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
    voted

INSTANCE RaftElection

ConstInit3 == Server = {"s1", "s2", "s3"} /\ K = 6
ConstInit5 == Server = {"s1", "s2", "s3", "s4", "s5"} /\ K = 8
ConstInit7 == Server = {"s1", "s2", "s3", "s4", "s5", "s6", "s7"} /\ K = 10

IndInit ==
    /\ term \in [Server -> Int]
    /\ vote \in [Server -> Server \cup {Nil}]
    /\ role \in [Server -> {Follower, Candidate, Leader}]
    /\ votes \in [Server -> SUBSET Server]
    /\ msgs = Gen(K)
    /\ elected = Gen(K)
    /\ voted = Gen(2 * K)
    /\ IndInv

\* vacuity check: IndInit must reach a state with two elected leaders (of
\* different terms) and a granted response in flight; Apalache must report a
\* counterexample to this "invariant"
NotRich == ~(Cardinality(elected) >= 2 /\ \E m \in msgs : m.type = "VoteResp" /\ m.ok)
=============================================================================
