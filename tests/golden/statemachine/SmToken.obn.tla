---- MODULE SmToken ----
(* extracted by bin/obv extract-tla from SmToken.obn (TASK.md 16.3): the system state, the steps and the system invariant of the module *)
EXTENDS Integers

VARIABLES hasA, hasB, netAB, netBA
vars == <<hasA, hasB, netAB, netBA>>
Bound == 3

Init ==
  /\ hasA = 1
  /\ hasB = 0
  /\ netAB = 0
  /\ netBA = 0

SendA ==
  /\ (hasA = 1)
  /\ hasA' = 0
  /\ netAB' = (netAB + 1)
  /\ UNCHANGED <<hasB, netBA>>

RecvB ==
  /\ (netAB > 0)
  /\ hasB' = 1
  /\ netAB' = (netAB - 1)
  /\ UNCHANGED <<hasA, netBA>>

SendB ==
  /\ (hasB = 1)
  /\ hasB' = 0
  /\ netBA' = (netBA + 1)
  /\ UNCHANGED <<hasA, netAB>>

RecvA ==
  /\ (netBA > 0)
  /\ hasA' = 1
  /\ netBA' = (netBA - 1)
  /\ UNCHANGED <<hasB, netAB>>

Dup ==
  /\ (netAB > 0)
  /\ netAB' = (netAB + 1)
  /\ UNCHANGED <<hasA, hasB, netBA>>

Next == SendA \/ RecvB \/ SendB \/ RecvA \/ Dup
Spec == Init /\ [][Next]_vars

Inv == (((((hasA >= 0) /\ (hasB >= 0)) /\ (netAB >= 0)) /\ (netBA >= 0)) /\ ((((hasA + hasB) + netAB) + netBA) = 1))
Small == /\ hasA \in -Bound..Bound /\ hasB \in -Bound..Bound /\ netAB \in -Bound..Bound /\ netBA \in -Bound..Bound
====
