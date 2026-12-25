----------------------------- MODULE RaftTrace -----------------------------
(***************************************************************************)
(* Trace validation: is a logged run of Raft_devSim (active_bb) a          *)
(* behaviour of Raft.tla?                                                   *)
(*                                                                         *)
(* The log (scripts/raft_trace.py -> TraceData.tla) is a sequence of       *)
(* events Tr[1..]. Each event is one input of the simulator to one node i  *)
(* (a delivered message, a tick, a client proposal or read, a membership   *)
(* request, a crash or a restart) together with                            *)
(*  - sent: the messages the node posted while handling it (the whole      *)
(*    Ready loop of Raft_devSim.Process), and                              *)
(*  - st: the node's state afterwards (term, vote, role, commit, log       *)
(*    after the snapshot, snapshot index, configuration), or alive=FALSE   *)
(*    if the node crashed while handling it.                               *)
(* One event is matched by: at most one input action of the model for that *)
(* event (Receive of exactly the logged message, Timeout/StepDown for a    *)
(* tick, Propose, AddServer, RemoveServer, Restart), any number of the     *)
(* node's follow-up actions (Campaign, BecomeLeader, LeaderSend,           *)
(* LeaderCommit, Promote, Compact; Expire of any node, since the clock is  *)
(* abstract), and a final Match step that compares the node's state with   *)
(* st and the messages the model added to the network with sent.  The     *)
(* trace is a behaviour of the model iff a state with l = Len(Tr) + 1 is   *)
(* reachable: the invariant TraceNotAccepted is then violated.             *)
(***************************************************************************)
EXTENDS Raft, TraceData

VARIABLES l, net0, done

tvars == <<vars, l, net0, done>>

\* a model message without the snapshot bytes (the log carries no state machine)
Proj(m) == [type |-> m.type, from |-> m.from, to |-> m.to, term |-> m.term, idx |-> m.idx,
            lterm |-> m.lterm, ents |-> m.ents, commit |-> m.commit, ok |-> m.ok,
            match |-> m.match, sv |-> m.sv, sl |-> m.sl]

TInit == Init /\ l = 1 /\ net0 = {} /\ done = FALSE /\ TLCSet(1, 0)

E == Tr[l]

\* the messages added so far in this event are among the logged ones; a node
\* that crashed in the middle of the event may have lost its messages (a crash
\* after the save and before the send)
NewOK == E.st.alive => \A m \in net' \ net0 : Proj(m) \in E.sent

Input(i) ==
    CASE E.k = "recv"    -> \E m \in net : /\ Proj(m) = E.m
                                           /\ \/ RecvPreVoteReq(i, m)
                                              \/ RecvPreVoteResp(i, m)
                                              \/ RecvOther(i, m)
      [] E.k = "tick"    -> Timeout(i) \/ StepDown(i)
      [] E.k = "propose" -> Propose(i)
      [] E.k = "add"     -> AddServer(i, E.a)
      [] E.k = "rem"     -> RemoveServer(i, E.a)
      [] E.k = "restart" -> Restart(i)
      [] OTHER           -> FALSE

Inner(i) ==
    \/ Campaign(i) \/ BecomeLeader(i) \/ LeaderCommit(i) \/ Compact(i)
    \/ \E p \in Server : LeaderSend(i, p)
    \/ \E id \in Server : Promote(i, id)
    \/ \E j \in Server : Expire(j)

NodeMatch(i, s) ==
    /\ term[i] = s.term
    /\ vote[i] = s.vote
    /\ role[i] = s.role
    /\ commit[i] = s.commit
    /\ Len(log[i]) = s.last
    /\ snapIdx[i] = s.snap
    /\ SubSeq(log[i], s.snap + 1, s.last) = s.log
    /\ voters[i] = s.voters
    /\ learners[i] = s.learners

Match(i) ==
    /\ E.k # "restart" \/ done          \* a restart must happen
    /\ \A s \in E.sent : \E m \in net : Proj(m) = s
    /\ E.st.alive => NodeMatch(i, E.st)

TNext ==
    /\ l <= Len(Tr)
    /\ LET i == E.i IN
       \/ /\ ~done /\ Input(i) /\ NewOK
          /\ done' = TRUE /\ UNCHANGED <<l, net0>>
       \/ /\ Inner(i) /\ NewOK
          /\ UNCHANGED <<l, net0, done>>
       \/ /\ Match(i)
          /\ l' = l + 1 /\ net0' = net /\ done' = FALSE
          /\ UNCHANGED vars

TSpec == TInit /\ [][TNext]_tvars

\* violated = the whole trace was matched (TLC prints the matching behaviour)
TraceNotAccepted == l <= Len(Tr)

\* how far the search got (printed when a new event index is first reached)
Reached == IF l > TLCGet(1) THEN TLCSet(1, l) /\ PrintT(<<"event", l, Len(Tr)>>) ELSE TRUE
=============================================================================
