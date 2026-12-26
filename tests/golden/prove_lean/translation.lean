set_option autoImplicit false
set_option maxHeartbeats 400000
set_option linter.unusedVariables false
open Classical

theorem obv_packet : forall (v_a : Int -> Int) (v_b : Prop) (v_n : Int) (len : (Int -> Int) -> Int),
    (h_hb : (v_b <-> (v_n > 0))) ->
    (h_hlen : ((len v_a) >= 0)) ->
    (h_inc_gt : (forall q_x : Int, ((q_x + 1) > q_x))) ->
    (h_neg : (exists q_y : Int, (q_y = (-v_n)))) ->
    ((Not (((fun j : Int => if j = v_n then 5 else v_a j) v_n) = 4)) /\ (v_b \/ (v_n <= 0)) /\ ((((v_n * 3) / 2) % 7) < 7) /\ (((len v_a) + 1) >= (-1)) /\ ((v_b <-> True) -> (v_n > (-3)))) := by
