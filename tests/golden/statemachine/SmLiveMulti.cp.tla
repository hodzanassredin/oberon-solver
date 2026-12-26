---- MODULE SmLiveMulti ----
(* extracted by bin/obv extract-tla from SmLiveMulti.cp (TASK.md 16.3): the system state, the steps and the system invariant of the module *)
EXTENDS Integers

VARIABLES todo, batch, done, req, ack, pend
vars == <<todo, batch, done, req, ack, pend>>
Bound == 3

Init ==
  /\ todo = 2
  /\ batch = 0
  /\ done = 0
  /\ req = 0
  /\ ack = 0
  /\ pend = 0

Work ==
  /\ ((done = 0) /\ (batch > 0))
  /\ batch' = (batch - 1)
  /\ UNCHANGED <<todo, done, req, ack, pend>>

Refill ==
  /\ (((done = 0) /\ (batch = 0)) /\ (todo > 0))
  /\ todo' = (todo - 1)
  /\ batch' = 3
  /\ UNCHANGED <<done, req, ack, pend>>

Finish ==
  /\ (((done = 0) /\ (batch = 0)) /\ (todo = 0))
  /\ done' = 1
  /\ UNCHANGED <<todo, batch, req, ack, pend>>

Request ==
  /\ (req = 0)
  /\ req' = 1
  /\ ack' = 0
  /\ pend' = 2
  /\ UNCHANGED <<todo, batch, done>>

Serve(k) ==
  /\ ((((req = 1) /\ (ack = 0)) /\ (k >= 1)) /\ (k <= pend))
  /\ ack' = (IF ((pend - k) = 0) THEN 1 ELSE ack)
  /\ pend' = (pend - k)
  /\ UNCHANGED <<todo, batch, done, req>>

Reset ==
  /\ (ack = 1)
  /\ req' = 0
  /\ ack' = 0
  /\ UNCHANGED <<todo, batch, done, pend>>

Next == Work \/ Refill \/ Finish \/ Request \/ (\E k \in -Bound..Bound : Serve(k)) \/ Reset
Spec == Init /\ [][Next]_vars

Inv == ((((((((((((((todo >= 0) /\ (todo <= 2)) /\ (batch >= 0)) /\ (batch <= 3)) /\ (done >= 0)) /\ (done <= 1)) /\ (req >= 0)) /\ (req <= 1)) /\ (ack >= 0)) /\ (ack <= 1)) /\ (pend >= 0)) /\ (pend <= 2)) /\ ((ack = 0) \/ (req = 1))) /\ (((req = 0) \/ (ack = 1)) \/ (pend >= 1)))
Fairness == WF_vars(Work \/ Refill \/ Finish) /\ WF_vars((\E k \in -Bound..Bound : Serve(k)))
LiveSpec == Spec /\ Fairness
Live1 == <>((done = 1))
Live2 == ((req = 1) ~> (ack = 1))
Live == Live1 /\ Live2
Small == /\ todo \in -Bound..Bound /\ batch \in -Bound..Bound /\ done \in -Bound..Bound /\ req \in -Bound..Bound /\ ack \in -Bound..Bound /\ pend \in -Bound..Bound
====
