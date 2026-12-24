set_option linter.unusedSimpArgs false
/-
  Lean check of the two trusted COUNT axioms emitted by Smt.CountPreamble
  (bb/Obv/Mod/Smt.cp, TCB.md, TASK.md 10.11).

  Model: an SMT array (Array Int Int) is a total function Int -> Int;
  (store a i w) is `upd a i w`. cnt_arr is defined concretely as the number of
  k in [lo, hi) with a k = v. Both axioms are proved as theorems about this
  definition, so the axiom set is consistent (this definition is a model) and
  each axiom is a true statement about the intended function.

  Correspondence (sorted lines: A2 <-> first assert, A1 <-> second; select a i = a i,
  store a i w = upd a i w, ite/and/<=/< as in Lean). The emitted preamble is
  frozen in lean/count_preamble.smt2; scripts/gate.sh checks that Smt.cp still
  emits exactly these lines and that each of them appears verbatim below.
  Patterns (:pattern) only guide instantiation and do not affect soundness.
  A2 states the exact delta (+1, -1 or 0) when lo <= i < hi and 0 otherwise.

(assert (forall ((a (Array Int Int)) (i Int) (w Int) (v Int) (lo Int) (hi Int)) (! (= (cnt_arr (store a i w) v lo hi) (+ (cnt_arr a v lo hi) (ite (and (<= lo i) (< i hi)) (- (ite (= w v) 1 0) (ite (= (select a i) v) 1 0)) 0))) :pattern ((cnt_arr (store a i w) v lo hi)))))
(assert (forall ((a (Array Int Int)) (v Int) (lo Int) (hi Int)) (! (=> (<= hi lo) (= (cnt_arr a v lo hi) 0)) :pattern ((cnt_arr a v lo hi)))))
(declare-fun cnt_arr ((Array Int Int) Int Int Int) Int)
-/

def upd (a : Int → Int) (i w : Int) : Int → Int := fun k => if k = i then w else a k

def cnt_arr (a : Int → Int) (v lo hi : Int) : Int :=
  if h : hi ≤ lo then 0
  else cnt_arr a v lo (hi - 1) + (if a (hi - 1) = v then 1 else 0)
termination_by (hi - lo).toNat
decreasing_by omega

theorem cnt_step (a : Int → Int) (v lo hi : Int) (h : ¬ hi ≤ lo) :
    cnt_arr a v lo hi = cnt_arr a v lo (hi - 1) + (if a (hi - 1) = v then 1 else 0) := by
  rw [cnt_arr]; simp [h]

theorem A1 (a : Int → Int) (v lo hi : Int) (h : hi ≤ lo) : cnt_arr a v lo hi = 0 := by
  rw [cnt_arr]; simp [h]

theorem A2_aux (a : Int → Int) (i w v lo : Int) :
    ∀ (n : Nat) (hi : Int), (hi - lo).toNat = n →
    cnt_arr (upd a i w) v lo hi =
      cnt_arr a v lo hi +
        (if lo ≤ i ∧ i < hi then (if w = v then 1 else 0) - (if a i = v then 1 else 0) else 0) := by
  intro n
  induction n with
  | zero =>
    intro hi hn
    have h : hi ≤ lo := by omega
    rw [A1 _ _ _ _ h, A1 _ _ _ _ h]
    have : ¬ (lo ≤ i ∧ i < hi) := by omega
    simp [this]
  | succ n ih =>
    intro hi hn
    have h : ¬ hi ≤ lo := by omega
    rw [cnt_step _ _ _ _ h, cnt_step _ _ _ _ h]
    rw [ih (hi - 1) (by omega)]
    simp only [upd]
    by_cases hk : hi - 1 = i
    · subst hk
      have h1 : ¬ (lo ≤ hi - 1 ∧ hi - 1 < hi - 1) := by omega
      have h2 : lo ≤ hi - 1 ∧ hi - 1 < hi := by omega
      by_cases hw : w = v <;> by_cases ha : a (hi - 1) = v <;> simp [h1, h2, hw, ha] <;> omega
    · have hk' : ¬ hi - 1 = i := hk
      by_cases hr : lo ≤ i ∧ i < hi - 1
      · have h2 : lo ≤ i ∧ i < hi := by omega
        simp [hk', hr, h2]; omega
      · have h2 : ¬ (lo ≤ i ∧ i < hi) := by omega
        simp [hk', hr, h2]

theorem A2 (a : Int → Int) (i w v lo hi : Int) :
    cnt_arr (upd a i w) v lo hi =
      cnt_arr a v lo hi +
        (if lo ≤ i ∧ i < hi then (if w = v then 1 else 0) - (if a i = v then 1 else 0) else 0) :=
  A2_aux a i w v lo _ hi rfl

/-- Sanity (the definition is the intended count): one-element interval. -/
theorem cnt_single (a : Int → Int) (v lo : Int) :
    cnt_arr a v lo (lo + 1) = (if a lo = v then 1 else 0) := by
  rw [cnt_step _ _ _ _ (by omega), A1 _ _ _ _ (by omega)]; simp

#print axioms A1
#print axioms A2
