set_option autoImplicit false
set_option maxHeartbeats 400000
set_option linter.unusedVariables false
open Classical

theorem obv_packet : forall (v_a : Int -> Int),
    (h_mono : (forall q_i : Int, ((v_a q_i) <= (v_a (q_i + 1))))) ->
    (forall q_k : Int, ((q_k >= 0) -> (forall q_i_1 : Int, ((v_a q_i_1) <= (v_a (q_i_1 + q_k)))))) := by
