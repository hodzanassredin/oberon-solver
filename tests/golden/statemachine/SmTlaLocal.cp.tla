---- MODULE SmTlaLocal ----
(* extracted by bin/obv extract-tla from SmTlaLocal.cp (TASK.md 16.3): the system state, the steps and the system invariant of the module *)
EXTENDS Integers

VARIABLES a, s
vars == <<a, s>>
Bound == 3

Init ==
  /\ a = [[[k \in 0..2 - 1 |-> 0] EXCEPT ![0] = 1] EXCEPT ![1] = 1]
  /\ s = 0

Move(i) ==
  /\ ((((0 <= i) /\ (i < 2)) /\ (a[i] > 0)) /\ (s < 100))
  /\ a' = [a EXCEPT ![i] = (a[i] - 1)]
  /\ s' = (s + 1)

Fill(i) ==
  /\ ((((0 <= i) /\ (i < 2)) /\ (s > 0)) /\ (a[i] < 100))
  /\ a' = [a EXCEPT ![i] = (a[i] + 1)]
  /\ s' = (s - 1)

Next == (\E i \in -Bound..Bound : Move(i)) \/ (\E i \in -Bound..Bound : Fill(i))
Spec == Init /\ [][Next]_vars

Inv == (((0 <= a[0]) /\ (0 <= a[1])) /\ (0 <= s))
Small == /\ (\A k \in DOMAIN a : a[k] \in -Bound..Bound) /\ s \in -Bound..Bound
====
