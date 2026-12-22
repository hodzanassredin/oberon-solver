;; Break 16:4 type invariant Counter
(set-logic ALL)
(set-option :produce-models true)
(declare-const v_Break_c_v Int)
(assert (>= v_Break_c_v 0))
(assert (not (>= (- 1) 0)))
(check-sat)
;; Break 14:1 type invariant Counter
(set-logic ALL)
(set-option :produce-models true)
(declare-const v_Break_c_v Int)
(assert (and (>= v_Break_c_v 0) (>= (- 1) 0)))
(assert (not (>= (- 1) 0)))
(check-sat)
