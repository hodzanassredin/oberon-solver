---------------------------- MODULE RaftElection ----------------------------
(***************************************************************************)
(* Election fragment of ../Raft.tla, for the inductive-invariant checks    *)
(* (Apalache, TLAPS).  It over-approximates the election part of Raft.tla  *)
(* with a fixed configuration (Membership = FALSE: voters = Server):       *)
(*  - PreVote, the vote lease and the log up-to-date check are dropped     *)
(*    (each only disables steps), so Campaign may fire from any            *)
(*    non-leader and a vote may be refused for any reason;                 *)
(*  - every way a server learns a higher term (AppReq, SnapReq, AppResp,   *)
(*    a refused VoteReq...) is AdoptTerm with an arbitrary higher term;    *)
(*  - StepDown (CheckQuorum, removal) and Restart keep term and vote, as   *)
(*    RaftKvStorage does; Restart forgets votes; Demote is a Candidate     *)
(*    (or any role) that gets AppReq/SnapReq of its own term: Follower,    *)
(*    term, vote and votes kept;                                           *)
(*  - no bounds: terms are unbounded, messages are never consumed.         *)
(* The log, commit and configuration variables do not influence the        *)
(* election steps of Raft.tla except through the dropped guards.           *)
(* `voted` is a ghost history of granted votes <<voter, term, candidate>>. *)
(***************************************************************************)
EXTENDS Integers, FiniteSets

CONSTANTS
    \* @type: Set(Str);
    Server,
    \* @type: Str;
    Nil

Follower == "F"  Candidate == "C"  Leader == "L"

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

vars == <<term, vote, role, votes, msgs, elected, voted>>

IsQuorum(Q) == Q \subseteq Server /\ Cardinality(Q) >= Cardinality(Server) \div 2 + 1

Init ==
    /\ term = [i \in Server |-> 0]
    /\ vote = [i \in Server |-> Nil]
    /\ role = [i \in Server |-> Follower]
    /\ votes = [i \in Server |-> {}]
    /\ msgs = {}
    /\ elected = {}
    /\ voted = {}

(* Raft.tla Timeout + Campaign *)
Campaign(i) ==
    /\ role[i] # Leader
    /\ term' = [term EXCEPT ![i] = term[i] + 1]
    /\ vote' = [vote EXCEPT ![i] = i]
    /\ role' = [role EXCEPT ![i] = Candidate]
    /\ votes' = [votes EXCEPT ![i] = {i}]
    /\ voted' = voted \cup {<<i, term[i] + 1, i>>}
    /\ msgs' = msgs \cup {[type |-> "VoteReq", from |-> i, to |-> p, term |-> term[i] + 1, ok |-> FALSE]
                           : p \in Server \ {i}}
    /\ UNCHANGED elected

(* Raft.tla RecvOther, VoteReq branch (HandleVote) *)
\* @type: (Str, { type: Str, from: Str, to: Str, term: Int, ok: Bool }) => Bool;
HandleVoteReq(i, m) ==
    /\ m.type = "VoteReq" /\ m.to = i
    /\ \E logOk \in BOOLEAN :
       LET up == m.term > term[i]
           t1 == IF up THEN m.term ELSE term[i]
           v1 == IF up THEN Nil ELSE vote[i]
           grant == m.term = t1 /\ logOk /\ (v1 = Nil \/ v1 = m.from)
       IN /\ term' = [term EXCEPT ![i] = t1]
          /\ vote' = [vote EXCEPT ![i] = IF grant THEN m.from ELSE v1]
          /\ role' = [role EXCEPT ![i] = IF up THEN Follower ELSE role[i]]
          /\ voted' = IF grant THEN voted \cup {<<i, t1, m.from>>} ELSE voted
          /\ msgs' = msgs \cup {[type |-> "VoteResp", from |-> i, to |-> m.from, term |-> t1, ok |-> grant]}
          /\ UNCHANGED <<votes, elected>>

(* Raft.tla RecvOther, VoteResp branch *)
\* @type: (Str, { type: Str, from: Str, to: Str, term: Int, ok: Bool }) => Bool;
HandleVoteResp(i, m) ==
    /\ m.type = "VoteResp" /\ m.to = i
    /\ LET up == m.term > term[i]
           t1 == IF up THEN m.term ELSE term[i]
           r1 == IF up THEN Follower ELSE role[i]
       IN /\ term' = [term EXCEPT ![i] = t1]
          /\ vote' = [vote EXCEPT ![i] = IF up THEN Nil ELSE vote[i]]
          /\ role' = [role EXCEPT ![i] = r1]
          /\ votes' = [votes EXCEPT ![i] =
                IF r1 = Candidate /\ m.term = t1 /\ m.ok THEN votes[i] \cup {m.from} ELSE votes[i]]
          /\ UNCHANGED <<msgs, elected, voted>>

(* any other message with a higher term: BecomeFollower *)
AdoptTerm(i, t) ==
    /\ t > term[i]
    /\ term' = [term EXCEPT ![i] = t]
    /\ vote' = [vote EXCEPT ![i] = Nil]
    /\ role' = [role EXCEPT ![i] = Follower]
    /\ UNCHANGED <<votes, msgs, elected, voted>>

BecomeLeader(i) ==
    /\ role[i] = Candidate
    /\ IsQuorum(votes[i])
    /\ role' = [role EXCEPT ![i] = Leader]
    /\ elected' = elected \cup {<<term[i], i>>}
    /\ UNCHANGED <<term, vote, votes, msgs, voted>>

StepDown(i) ==
    /\ role[i] = Leader
    /\ role' = [role EXCEPT ![i] = Follower]
    /\ UNCHANGED <<term, vote, votes, msgs, elected, voted>>

Demote(i) ==
    /\ role' = [role EXCEPT ![i] = Follower]
    /\ UNCHANGED <<term, vote, votes, msgs, elected, voted>>

Restart(i) ==
    /\ role' = [role EXCEPT ![i] = Follower]
    /\ votes' = [votes EXCEPT ![i] = {}]
    /\ UNCHANGED <<term, vote, msgs, elected, voted>>

Next ==
    \E i \in Server :
        \/ Campaign(i) \/ BecomeLeader(i) \/ StepDown(i) \/ Demote(i) \/ Restart(i)
        \/ \E t \in Int : AdoptTerm(i, t)
        \/ \E m \in msgs : HandleVoteReq(i, m) \/ HandleVoteResp(i, m)

Spec == Init /\ [][Next]_vars

-----------------------------------------------------------------------------
ElectionSafety == \A a, b \in elected : a[1] = b[1] => a[2] = b[2]

TypeOK ==
    /\ Nil \notin Server
    /\ term \in [Server -> Nat]
    /\ vote \in [Server -> Server \cup {Nil}]
    /\ role \in [Server -> {Follower, Candidate, Leader}]
    /\ votes \in [Server -> SUBSET Server]
    /\ \A m \in msgs : m.type \in {"VoteReq", "VoteResp"} /\ m.from \in Server /\ m.to \in Server
                       /\ m.term \in Nat /\ m.ok \in BOOLEAN
    /\ \A e \in elected : e[1] \in Nat /\ e[2] \in Server
    /\ \A v \in voted : v[1] \in Server /\ v[2] \in Nat /\ v[3] \in Server

\* a vote, once granted, is recorded; the voter's term never goes below it
\* and while it stays in that term its vote is that candidate
VotedLink ==
    \A v \in voted : term[v[1]] >= v[2] /\ (term[v[1]] = v[2] => vote[v[1]] = v[3])
VotedUnique ==
    \A v, w \in voted : v[1] = w[1] /\ v[2] = w[2] => v[3] = w[3]
RespInv ==
    \A m \in msgs : m.type = "VoteResp" /\ m.ok => <<m.from, m.term, m.to>> \in voted
VotesInv ==
    \A i \in Server : role[i] \in {Candidate, Leader} =>
        \A j \in votes[i] : <<j, term[i], i>> \in voted
ElectedInv ==
    \A e \in elected : \E Q \in SUBSET Server :
        IsQuorum(Q) /\ \A j \in Q : <<j, e[1], e[2]>> \in voted

\* used by the log fragment (RaftLogProofs.tla): a leader is elected in its
\* term, a candidate is not, nobody is elected in a term above its own
ElectedTerm ==
    \A e \in elected : term[e[2]] >= e[1]
CandNotElected ==
    \A i \in Server : role[i] = Candidate => <<term[i], i>> \notin elected
LeaderElected ==
    \A i \in Server : role[i] = Leader => <<term[i], i>> \in elected

VoteInv ==
    /\ TypeOK /\ VotedLink /\ VotedUnique /\ RespInv /\ VotesInv /\ ElectedInv
    /\ ElectionSafety

IndInv == VoteInv /\ ElectedTerm /\ CandNotElected /\ LeaderElected
=============================================================================
