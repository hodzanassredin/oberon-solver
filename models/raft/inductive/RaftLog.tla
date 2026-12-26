------------------------------ MODULE RaftLog ------------------------------
(***************************************************************************)
(* Log fragment of ../Raft.tla (election + AppendEntries + commit) for the *)
(* inductive-invariant checks of LogMatching, LeaderCompleteness and       *)
(* StateMachineSafety (Apalache: MCLogApa.tla; TLAPS: RaftLogProofs.tla).  *)
(* Fixed configuration (Membership = FALSE, voters = Server), no snapshots *)
(* (Snapshots = FALSE), OldCommitRule = FALSE.  See README.md, "Log        *)
(* fragment", for the exact relation to Raft.tla; in short:                *)
(*  - an entry is its term: with Membership = FALSE every entry of         *)
(*    Raft.tla is Entry(t, "N", Nil); a log is an array over 1..MaxLog     *)
(*    with a length (positions above the length are junk);                 *)
(*  - election as in RaftElection.tla (PreVote and the lease dropped),     *)
(*    but votes keep the log up-to-date check;                             *)
(*  - LeaderSend sends any segment prev+1..prev+cnt (nextI is dropped);    *)
(*    the message carries the whole leader log array `ents` (positions     *)
(*    outside the segment, except prev, are a ghost);                      *)
(*  - LeaderCommit may commit any index of the current term that a quorum  *)
(*    has (Raft.tla takes the largest);                                    *)
(*  - rejected AppendEntries / responses are not sent: their only effects  *)
(*    are term adoption (AdoptTerm), Follower (Demote) and nextI;          *)
(*  - the election variables are those of RaftElection.tla (EXTENDS), so *)
(*    every step of RaftLog is a step of RaftElection or leaves its        *)
(*    variables unchanged; the log fields of VoteReq <<idx, lterm>> are in *)
(*    vinfo <<cand, term, idx, lterm>> (one per candidate and term);       *)
(*  - ghosts: votedL <<voter, term, cand, lastTerm, len, early>> (the      *)
(*    voter's log at the vote; early = no leader of that term yet),        *)
(*    electedL <<term, leader, lastTerm, len>> (the leader's log before    *)
(*    its no-op entry), tlog[t]/tlen[t] = the log of the leader of term t  *)
(*    (it only grows), committedG as in Raft.tla (entry = its term).       *)
(***************************************************************************)
EXTENDS RaftElection

CONSTANTS
    \* @type: Int;
    MaxTerm,
    \* @type: Int;
    MaxLog

Idx == 1..MaxLog
Terms == 1..MaxTerm

VARIABLES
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

evars == <<term, vote, role, votes, msgs, elected, voted>>
lvars == <<log, len, commit, matchI, vinfo, amsgs, electedL, votedL, tlog, tlen, committedG>>
allvars == <<evars, lvars>>

Min(a, b) == IF a < b THEN a ELSE b
Max(a, b) == IF a > b THEN a ELSE b
LastTerm(i) == IF len[i] = 0 THEN 0 ELSE log[i][len[i]]
UpToDateWrt(i, lt, ln) == lt < LastTerm(i) \/ (lt = LastTerm(i) /\ ln <= len[i])
\* f and g agree on 1..k
\* @type: (Int -> Int, Int -> Int, Int) => Bool;
Agree(f, g, k) == \A x \in Idx : x <= k => f[x] = g[x]

LInit ==
    /\ Init
    /\ log = [i \in Server |-> [k \in Idx |-> 0]]
    /\ len = [i \in Server |-> 0]
    /\ commit = [i \in Server |-> 0]
    /\ matchI = [i \in Server |-> [p \in Server |-> 0]]
    /\ vinfo = {}
    /\ amsgs = {}
    /\ electedL = {}
    /\ votedL = {}
    /\ tlog = [t \in Terms |-> [k \in Idx |-> 0]]
    /\ tlen = [t \in Terms |-> 0]
    /\ committedG = {}

(* Raft.tla Timeout + Campaign *)
LCampaign(i) ==
    /\ Campaign(i)
    /\ term[i] < MaxTerm
    /\ vinfo' = vinfo \cup {<<i, term[i] + 1, len[i], LastTerm(i)>>}
    /\ votedL' = votedL \cup {<<i, term[i] + 1, i, LastTerm(i), len[i], tlen[term[i] + 1] = 0>>}
    /\ UNCHANGED <<log, len, commit, matchI, amsgs, electedL, tlog, tlen, committedG>>

(* Raft.tla RecvOther, VoteReq branch (HandleVote), with the up-to-date check *)
\* @type: (Str, { type: Str, from: Str, to: Str, term: Int, ok: Bool }, <<Str, Int, Int, Int>>) => Bool;
LHandleVoteReq(i, m, r) ==
    /\ m.type = "VoteReq" /\ m.to = i
    /\ r[1] = m.from /\ r[2] = m.term
    /\ LET up == m.term > term[i]
           t1 == IF up THEN m.term ELSE term[i]
           v1 == IF up THEN Nil ELSE vote[i]
           grant == m.term = t1 /\ (v1 = Nil \/ v1 = m.from)
                    /\ (r[4] > LastTerm(i) \/ (r[4] = LastTerm(i) /\ r[3] >= len[i]))
       IN /\ term' = [term EXCEPT ![i] = t1]
          /\ vote' = [vote EXCEPT ![i] = IF grant THEN m.from ELSE v1]
          /\ role' = [role EXCEPT ![i] = IF up THEN Follower ELSE role[i]]
          /\ voted' = IF grant THEN voted \cup {<<i, t1, m.from>>} ELSE voted
          /\ votedL' = IF grant THEN votedL \cup {<<i, t1, m.from, LastTerm(i), len[i], tlen[t1] = 0>>}
                       ELSE votedL
          /\ msgs' = msgs \cup {[type |-> "VoteResp", from |-> i, to |-> m.from, term |-> t1, ok |-> grant]}
          /\ UNCHANGED <<votes, elected, log, len, commit, matchI, vinfo, amsgs, electedL, tlog, tlen, committedG>>

LHandleVoteResp(i, m) == HandleVoteResp(i, m) /\ UNCHANGED lvars

LAdoptTerm(i, t) == AdoptTerm(i, t) /\ t \in Terms /\ UNCHANGED lvars

(* StepDown (CheckQuorum), and a Candidate that gets a rejected AppReq of its term *)
LDemote(i) == Demote(i) /\ UNCHANGED lvars

(* RaftVNode Stop + Start: term, vote, log, commit kept *)
LRestart(i) ==
    /\ Restart(i)
    /\ matchI' = [matchI EXCEPT ![i] = [p \in Server |-> 0]]
    /\ UNCHANGED <<log, len, commit, vinfo, amsgs, electedL, votedL, tlog, tlen, committedG>>

LBecomeLeader(i) ==
    /\ BecomeLeader(i)
    /\ len[i] < MaxLog
    /\ LET nl == [log[i] EXCEPT ![len[i] + 1] = term[i]] IN
       /\ log' = [log EXCEPT ![i] = nl]
       /\ len' = [len EXCEPT ![i] = len[i] + 1]
       /\ matchI' = [matchI EXCEPT ![i] = [p \in Server |-> 0]]
       /\ electedL' = electedL \cup {<<term[i], i, LastTerm(i), len[i]>>}
       /\ tlog' = [tlog EXCEPT ![term[i]] = nl]
       /\ tlen' = [tlen EXCEPT ![term[i]] = len[i] + 1]
    /\ UNCHANGED <<commit, vinfo, amsgs, votedL, committedG>>

Propose(i) ==
    /\ role[i] = Leader
    /\ len[i] < MaxLog
    /\ LET nl == [log[i] EXCEPT ![len[i] + 1] = term[i]] IN
       /\ log' = [log EXCEPT ![i] = nl]
       /\ len' = [len EXCEPT ![i] = len[i] + 1]
       /\ tlog' = [tlog EXCEPT ![term[i]] = nl]
       /\ tlen' = [tlen EXCEPT ![term[i]] = len[i] + 1]
    /\ UNCHANGED <<evars, commit, matchI, vinfo, amsgs, electedL, votedL, committedG>>

(* SendAppend: AppReq with the segment prev+1..prev+cnt *)
LeaderSend(i, p, prev, cnt) ==
    /\ role[i] = Leader /\ p # i
    /\ prev >= 0 /\ cnt >= 0 /\ prev + cnt <= len[i]
    /\ amsgs' = amsgs \cup {[type |-> "AppReq", from |-> i, to |-> p, term |-> term[i], idx |-> prev,
                             cnt |-> cnt, ents |-> log[i], commit |-> commit[i], match |-> 0]}
    /\ UNCHANGED <<evars, log, len, commit, matchI, vinfo, electedL, votedL, tlog, tlen, committedG>>

(* MaybeCommit: n of the current term held by a quorum *)
LeaderCommit(i, n) ==
    /\ role[i] = Leader
    /\ commit[i] < n /\ n <= len[i]
    /\ log[i][n] = term[i]
    /\ IsQuorum({p \in Server : IF p = i THEN len[i] >= n ELSE matchI[i][p] >= n})
    /\ commit' = [commit EXCEPT ![i] = n]
    /\ committedG' = committedG \cup
          {<<k, log[i][k], term[i]>> : k \in {x \in Idx : commit[i] < x /\ x <= n}}
    /\ UNCHANGED <<evars, log, len, matchI, vinfo, amsgs, electedL, votedL, tlog, tlen>>

(* HandleAppend, accepted: m.term >= term[i] and the entry at prev matches *)
\* @type: (Str, { type: Str, from: Str, to: Str, term: Int, idx: Int, cnt: Int, ents: Int -> Int, commit: Int, match: Int }) => Bool;
HandleAppReq(i, m) ==
    /\ m.type = "AppReq" /\ m.to = i
    /\ m.term >= term[i]
    /\ m.idx <= len[i]
    /\ m.idx = 0 \/ log[i][m.idx] = m.ents[m.idx]
    /\ LET prev == m.idx
           last == m.idx + m.cnt
           conflict == \E k \in Idx : prev < k /\ k <= last /\ k <= len[i] /\ log[i][k] # m.ents[k]
           nl == [k \in Idx |-> IF prev < k /\ k <= last THEN m.ents[k] ELSE log[i][k]]
           nc == IF Min(m.commit, last) > commit[i] THEN Min(m.commit, last) ELSE commit[i]
       IN /\ term' = [term EXCEPT ![i] = m.term]
          /\ vote' = [vote EXCEPT ![i] = IF m.term > term[i] THEN Nil ELSE vote[i]]
          /\ role' = [role EXCEPT ![i] = Follower]
          /\ log' = [log EXCEPT ![i] = nl]
          /\ len' = [len EXCEPT ![i] = IF conflict THEN last ELSE Max(len[i], last)]
          /\ commit' = [commit EXCEPT ![i] = nc]
          /\ amsgs' = amsgs \cup {[type |-> "AppResp", from |-> i, to |-> m.from, term |-> m.term,
                                   idx |-> 0, cnt |-> 0, ents |-> m.ents, commit |-> 0, match |-> last]}
    /\ UNCHANGED <<votes, msgs, elected, voted, matchI, vinfo, electedL, votedL, tlog, tlen, committedG>>

(* HandleAppendResp, success, at the leader of m.term *)
\* @type: (Str, { type: Str, from: Str, to: Str, term: Int, idx: Int, cnt: Int, ents: Int -> Int, commit: Int, match: Int }) => Bool;
HandleAppResp(i, m) ==
    /\ m.type = "AppResp" /\ m.to = i
    /\ role[i] = Leader /\ m.term = term[i]
    /\ matchI' = [matchI EXCEPT ![i][m.from] = Max(matchI[i][m.from], m.match)]
    /\ UNCHANGED <<evars, log, len, commit, vinfo, amsgs, electedL, votedL, tlog, tlen, committedG>>

LNext ==
    \E i \in Server :
        \/ LCampaign(i) \/ LBecomeLeader(i) \/ Propose(i) \/ LDemote(i) \/ LRestart(i)
        \/ \E t \in Terms : LAdoptTerm(i, t)
        \/ \E n \in Idx : LeaderCommit(i, n)
        \/ \E p \in Server, prev \in 0..MaxLog, cnt \in 0..MaxLog : LeaderSend(i, p, prev, cnt)
        \/ \E m \in msgs : LHandleVoteResp(i, m) \/ \E r \in vinfo : LHandleVoteReq(i, m, r)
        \/ \E m \in amsgs : HandleAppReq(i, m) \/ HandleAppResp(i, m)

LSpec == LInit /\ [][LNext]_allvars

-----------------------------------------------------------------------------
(* The properties of Raft.tla, on arrays *)
LogMatching ==
    \A i, j \in Server : \A n \in Idx :
        n <= len[i] /\ n <= len[j] /\ log[i][n] = log[j][n] => Agree(log[i], log[j], n)

LeaderCompleteness ==
    \A i \in Server : role[i] = Leader =>
        \A c \in committedG : c[3] <= term[i] => c[1] <= len[i] /\ log[i][c[1]] = c[2]

StateMachineSafety ==
    /\ \A i, j \in Server : \A n \in Idx :
          n <= commit[i] /\ n <= commit[j] /\ n <= len[i] /\ n <= len[j] => log[i][n] = log[j][n]
    /\ \A i \in Server : \A c \in committedG :
          c[1] <= Min(commit[i], len[i]) => log[i][c[1]] = c[2]

-----------------------------------------------------------------------------
(* Inductive invariant: IndInv of RaftElection and the following *)
LTypeOK ==
    /\ term \in [Server -> 0..MaxTerm]
    /\ log \in [Server -> [Idx -> 0..MaxTerm]]
    /\ len \in [Server -> 0..MaxLog]
    /\ commit \in [Server -> 0..MaxLog]
    /\ matchI \in [Server -> [Server -> 0..MaxLog]]
    /\ tlog \in [Terms -> [Idx -> 0..MaxTerm]]
    /\ tlen \in [Terms -> 0..MaxLog]
    /\ \A m \in msgs : m.term \in Terms
    /\ \A r \in vinfo : r[1] \in Server /\ r[2] \in Terms /\ r[3] \in 0..MaxLog /\ r[4] \in 0..MaxTerm
    /\ \A m \in amsgs : m.type \in {"AppReq", "AppResp"} /\ m.from \in Server /\ m.to \in Server
                        /\ m.term \in Terms /\ m.idx \in 0..MaxLog /\ m.cnt \in 0..MaxLog
                        /\ m.ents \in [Idx -> 0..MaxTerm] /\ m.commit \in 0..MaxLog /\ m.match \in 0..MaxLog
    /\ \A e \in electedL : e[1] \in Terms /\ e[2] \in Server /\ e[3] \in 0..MaxTerm /\ e[4] \in 0..MaxLog
    /\ \A v \in votedL : v[1] \in Server /\ v[2] \in Terms /\ v[3] \in Server
                         /\ v[4] \in 0..MaxTerm /\ v[5] \in 0..MaxLog /\ v[6] \in BOOLEAN
    /\ \A c \in committedG : c[1] \in Idx /\ c[2] \in Terms /\ c[3] \in Terms

\* ---- the log ghosts of the election ----
RoleTerm ==
    \A i \in Server : role[i] # Follower => term[i] >= 1
\* a candidate has not changed its log since it asked for votes
ReqInv ==
    /\ \A m \in msgs : m.type = "VoteReq" => \E r \in vinfo : r[1] = m.from /\ r[2] = m.term
    /\ \A r \in vinfo : r[2] <= term[r[1]]
    /\ \A r \in vinfo : role[r[1]] = Candidate /\ term[r[1]] = r[2] =>
          r[3] = len[r[1]] /\ r[4] = LastTerm(r[1])
VotedLLink ==
    /\ \A v \in votedL : <<v[1], v[2], v[3]>> \in voted
    /\ \A v \in voted : \E w \in votedL : w[1] = v[1] /\ w[2] = v[2] /\ w[3] = v[3]
VoteUp ==
    /\ \A v \in votedL : term[v[3]] >= v[2]
    /\ \A v \in votedL : role[v[3]] = Candidate /\ term[v[3]] = v[2] => UpToDateWrt(v[3], v[4], v[5])
VotedEarly ==
    \A v \in votedL : tlen[v[2]] = 0 => v[6]
ElectedLInv ==
    \A e \in electedL : \E Q \in SUBSET Server :
        IsQuorum(Q) /\ \A j \in Q : \E v \in votedL :
            v[1] = j /\ v[2] = e[1] /\ v[3] = e[2] /\ v[6]
            /\ (v[4] < e[3] \/ (v[4] = e[3] /\ v[5] <= e[4]))

\* ---- logs ----
EntryBound ==
    /\ \A i \in Server : \A k \in Idx : k <= len[i] => 1 <= log[i][k] /\ log[i][k] <= term[i]
    /\ \A t \in Terms : \A k \in Idx : k <= tlen[t] => 1 <= tlog[t][k] /\ tlog[t][k] <= t
Mono ==
    /\ \A i \in Server : \A k \in Idx : k < len[i] => log[i][k] <= log[i][k + 1]
    /\ \A t \in Terms : \A k \in Idx : k < tlen[t] => tlog[t][k] <= tlog[t][k + 1]
\* an entry of term t at k: the prefix 1..k is that of the leader of t
Origin ==
    /\ \A i \in Server : \A k \in Idx : k <= len[i] =>
          k <= tlen[log[i][k]] /\ Agree(log[i], tlog[log[i][k]], k)
    /\ \A t \in Terms : \A k \in Idx : k <= tlen[t] =>
          k <= tlen[tlog[t][k]] /\ Agree(tlog[t], tlog[tlog[t][k]], k)
TlogEl ==
    \A t \in Terms : tlen[t] > 0 => \E j \in Server : <<t, j>> \in elected
ElectLog ==
    /\ \A e \in elected : e[1] \in Terms /\ tlen[e[1]] > 0
    /\ \A e \in electedL :
          /\ <<e[1], e[2]>> \in elected
          /\ e[4] < tlen[e[1]] /\ tlog[e[1]][e[4] + 1] = e[1] /\ e[3] < e[1]
          /\ IF e[4] = 0 THEN e[3] = 0 ELSE tlog[e[1]][e[4]] = e[3]
    /\ \A e \in elected : \E f \in electedL : f[1] = e[1] /\ f[2] = e[2]
LeaderLog ==
    \A i \in Server : role[i] = Leader =>
        len[i] >= 1 /\ len[i] = tlen[term[i]] /\ Agree(log[i], tlog[term[i]], len[i])
AppReqInv ==
    \A m \in amsgs : m.type = "AppReq" =>
        tlen[m.term] > 0 /\ m.idx + m.cnt <= tlen[m.term] /\ Agree(m.ents, tlog[m.term], m.idx + m.cnt)
AppReqCommit ==
    \A m \in amsgs : m.type = "AppReq" =>
        \A k \in Idx : k <= m.commit /\ k <= m.idx + m.cnt =>
            \E c \in committedG : c[1] = k /\ c[2] = m.ents[k] /\ c[3] <= m.term

\* ---- commit ----
Has(t, n, e) == n <= tlen[t] /\ tlog[t][n] = e
\* some leader of a term in lo+1..hi lacks the entry <<n, lo>>
LackBetween(lo, n, hi) == \E t \in Terms : lo < t /\ t <= hi /\ tlen[t] > 0 /\ ~Has(t, n, lo)
\* p acknowledged <<N, T>> (an entry of term T at N, from the leader of T):
\* p keeps an entry >= T at or after N, and every early vote of p in a later
\* term was for a log at least as up-to-date -- unless a later leader lacks it
AckOK(p, T, N) ==
    /\ term[p] >= T
    /\ \/ \E k \in Idx : N <= k /\ k <= len[p] /\ log[p][k] >= T
       \/ LackBetween(T, N, term[p])
    /\ \A v \in votedL : v[1] = p /\ v[2] > T /\ v[6] =>
          \/ v[4] > T \/ (v[4] = T /\ v[5] >= N)
          \/ LackBetween(T, N, v[2] - 1)
AckUpTo(p, T, M) ==
    M <= tlen[T] /\ \A n \in Idx : n <= M /\ tlog[T][n] = T => AckOK(p, T, n)
MatchInv ==
    \A i \in Server : role[i] = Leader => \A p \in Server \ {i} : AckUpTo(p, term[i], matchI[i][p])
AppRespInv ==
    \A m \in amsgs : m.type = "AppResp" => AckUpTo(m.from, m.term, m.match)
CommitBound ==
    \A i \in Server : commit[i] <= len[i]
CommitInv ==
    \A i \in Server : \A k \in Idx : k <= commit[i] =>
        \E c \in committedG : c[1] = k /\ c[2] = log[i][k] /\ c[3] <= term[i]
CommitInTlog ==
    \A c \in committedG : Has(c[3], c[1], c[2])
LeaderCompleteT ==
    \A c \in committedG : \A t \in Terms : t > c[3] /\ tlen[t] > 0 => Has(t, c[1], c[2])
CommitQ ==
    \A c \in committedG : \E N \in Idx :
        /\ c[1] <= N /\ Has(c[3], N, c[3]) /\ <<N, c[3], c[3]>> \in committedG
        /\ \E Q \in SUBSET Server : IsQuorum(Q) /\ \A p \in Q : AckOK(p, c[3], N)

\* enough for LogMatching (RaftLogProofs.tla)
LogInv == RoleTerm /\ EntryBound /\ Origin /\ TlogEl /\ LeaderLog /\ AppReqInv

\* the part beyond IndInv of RaftElection (whose consecution in RaftLog is
\* proved by TLAPS: RaftLogProofs.tla, Simulation + StepInv)
LIndInvLog ==
    /\ LTypeOK /\ LogInv
    /\ ReqInv /\ VotedLLink /\ VoteUp /\ VotedEarly /\ ElectedLInv
    /\ Mono /\ ElectLog /\ AppReqCommit
    /\ MatchInv /\ AppRespInv /\ CommitBound /\ CommitInv /\ CommitInTlog /\ LeaderCompleteT
    /\ CommitQ

LIndInv ==
    /\ IndInv /\ LTypeOK /\ LogInv
    /\ ReqInv /\ VotedLLink /\ VoteUp /\ VotedEarly /\ ElectedLInv
    /\ Mono /\ ElectLog /\ AppReqCommit
    /\ MatchInv /\ AppRespInv /\ CommitBound /\ CommitInv /\ CommitInTlog /\ LeaderCompleteT
    /\ CommitQ
=============================================================================
