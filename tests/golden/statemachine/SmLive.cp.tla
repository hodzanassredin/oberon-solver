---- MODULE SmLive ----
(* extracted by bin/obv extract-tla from SmLive.cp (TASK.md 16.3): the system state, the steps and the system invariant of the module *)
EXTENDS Integers

VARIABLES n, done, ticks, budget
vars == <<n, done, ticks, budget>>
Bound == 3

Init ==
  /\ n = 3
  /\ done = 0
  /\ ticks = 0
  /\ budget = 5

Advance ==
  /\ (done = 0)
  /\ n' = (IF (n > 0) THEN (n - 1) ELSE n)
  /\ done' = (IF (n > 0) THEN done ELSE 1)
  /\ UNCHANGED <<ticks, budget>>

Noise ==
  /\ ((done = 0) /\ (ticks < 1000))
  /\ ticks' = (ticks + 1)
  /\ UNCHANGED <<n, done, budget>>

Feed ==
  /\ (((done = 0) /\ (budget > 0)) /\ (n < 10))
  /\ n' = (n + 1)
  /\ budget' = (budget - 1)
  /\ UNCHANGED <<done, ticks>>

Next == Advance \/ Noise \/ Feed
Spec == Init /\ [][Next]_vars

Inv == ((((((n >= 0) /\ (n <= 10)) /\ (done >= 0)) /\ (done <= 1)) /\ (budget >= 0)) /\ (ticks >= 0))
Fairness == WF_vars(Advance)
LiveSpec == Spec /\ Fairness
Live == <>((done = 1))
Small == /\ n \in -Bound..Bound /\ done \in -Bound..Bound /\ ticks \in -Bound..Bound /\ budget \in -Bound..Bound
====
