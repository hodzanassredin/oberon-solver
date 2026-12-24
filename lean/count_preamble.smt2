(assert (forall ((a (Array Int Int)) (i Int) (w Int) (v Int) (lo Int) (hi Int)) (! (= (cnt_arr (store a i w) v lo hi) (+ (cnt_arr a v lo hi) (ite (and (<= lo i) (< i hi)) (- (ite (= w v) 1 0) (ite (= (select a i) v) 1 0)) 0))) :pattern ((cnt_arr (store a i w) v lo hi)))))
(assert (forall ((a (Array Int Int)) (v Int) (lo Int) (hi Int)) (! (=> (<= hi lo) (= (cnt_arr a v lo hi) 0)) :pattern ((cnt_arr a v lo hi)))))
(declare-fun cnt_arr ((Array Int Int) Int Int Int) Int)
