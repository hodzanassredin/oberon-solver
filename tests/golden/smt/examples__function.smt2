;; AddOne 5:8 postcondition #1
(set-logic ALL)
(set-option :produce-models true)
(declare-const v_AddOne_x Int)
(assert (>= v_AddOne_x 0))
(assert (not (= (+ v_AddOne_x 1) (+ v_AddOne_x 1))))
(check-sat)
