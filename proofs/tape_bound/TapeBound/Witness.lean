import TapeBound.Potential

/-!
Minimality witnesses.

`witnessList k` has length `2*k+5`. The theorems below record the lengths.
The store count `length + 5` is proved for the base witnesses by kernel
reduction. The general `k` statement is the minimality obligation.
-/

namespace TapeBound

def commaOnes : Nat → List UInt8
  | 0 => []
  | k + 1 => commaOnes k ++ [0x2C, 0x31]

/-- `[[[1` followed by `k` copies of `,1`, then `]`. -/
def witnessList (k : Nat) : List UInt8 :=
  [0x5B, 0x5B, 0x5B, 0x31] ++ commaOnes k ++ [0x5D]

def witnessPad : UInt8 := 0x5D

theorem commaOnes_length (k : Nat) : (commaOnes k).length = 2 * k := by
  induction k with
  | zero => rfl
  | succ k ih =>
    simp [commaOnes, List.length_append, ih]
    omega

theorem witness_length (k : Nat) : (witnessList k).length = 2 * k + 5 := by
  simp [witnessList, List.length_append, commaOnes_length]

theorem witness_stores_zero :
    tapeWordsList (witnessList 0) witnessPad = 10 := by
  decide

theorem witness_stores_one :
    tapeWordsList (witnessList 1) witnessPad = 12 := by
  decide

theorem witness_stores_two :
    tapeWordsList (witnessList 2) witnessPad = 14 := by
  decide

theorem range_map_id (n : Nat) :
    (List.range n).map (fun k => k) = List.range n := by
  simp

theorem isOp_cases {c : UInt8} (h : isOp c = true) :
    ((((c = 0x7B ∨ c = 0x7D) ∨ c = 0x5B) ∨ c = 0x5D) ∨ c = 0x3A) ∨ c = 0x2C := by
  simpa [isOp, Bool.or_eq_true, beq_iff_eq] using h

theorem isOp_not_quote {c : UInt8} (h : isOp c = true) : isQuote c = false := by
  rcases isOp_cases h with h|h
  · rcases h with h|h
    · rcases h with h|h
      · rcases h with h|h
        · rcases h with h|h <;> simp [isQuote, h]
        · simp [isQuote, h]
      · simp [isQuote, h]
    · simp [isQuote, h]
  · simp [isQuote, h]

theorem isOp_not_ws {c : UInt8} (h : isOp c = true) : isWs c = false := by
  rcases isOp_cases h with h|h
  · rcases h with h|h
    · rcases h with h|h
      · rcases h with h|h
        · rcases h with h|h <;> simp [isWs, h]
        · simp [isWs, h]
      · simp [isWs, h]
    · simp [isWs, h]
  · simp [isWs, h]

theorem commaOnes_succ_cons (k : Nat) :
    commaOnes (k + 1) = 0x2C :: 0x31 :: commaOnes k := by
  induction k with
  | zero => rfl
  | succ k ih =>
    calc
      commaOnes (k + 2) = commaOnes (k + 1) ++ [0x2C, 0x31] := rfl
      _ = (0x2C :: 0x31 :: commaOnes k) ++ [0x2C, 0x31] := by rw [ih]
      _ = 0x2C :: 0x31 :: commaOnes (k + 1) := rfl

theorem stage1_op_prev (c : UInt8) (cs : List UInt8) (i : Nat) (idx : List Nat)
    (hop : isOp c = true) :
    stage1Go i (c :: cs) false false false idx =
      stage1Go i (c :: cs) false false true idx := by
  have hq := isOp_not_quote hop
  have hw := isOp_not_ws hop
  simp [stage1Go, hq, hw, hop]

theorem commaOnes_head_op (k : Nat) :
    ∃ c cs, commaOnes k ++ [0x5D] = c :: cs ∧ isOp c = true := by
  cases k with
  | zero => exact ⟨0x5D, [], by simp [commaOnes], by decide⟩
  | succ k =>
    refine ⟨0x2C, 0x31 :: (commaOnes k ++ [0x5D]), ?_, by decide⟩
    simp [commaOnes_succ_cons]

theorem commaOnes_stage1 (k i : Nat) :
    stage1Go i (commaOnes k ++ [0x5D]) false false true (List.range i) =
      (List.range (i + 2 * k + 1), none) := by
  induction k generalizing i with
  | zero =>
    simp [commaOnes, stage1Go, isQuote, isWs, isOp]
    simp [List.range_succ]
  | succ k ih =>
    have htail := ih (i + 2)
    have hstep :
        stage1Go i (0x2C :: 0x31 :: (commaOnes k ++ [0x5D])) false false true (List.range i) =
          stage1Go (i + 2) (commaOnes k ++ [0x5D]) false false false
            (List.range i ++ [i] ++ [i + 1]) := by
      simp [stage1Go, isQuote, isWs, isOp]
    have hprev :
        stage1Go (i + 2) (commaOnes k ++ [0x5D]) false false false
            (List.range i ++ [i] ++ [i + 1]) =
          stage1Go (i + 2) (commaOnes k ++ [0x5D]) false false true
            (List.range i ++ [i] ++ [i + 1]) := by
      rcases commaOnes_head_op k with ⟨c, cs, hlist, hop⟩
      rw [hlist]
      exact stage1_op_prev c cs (i+2) _ hop
    have hr : List.range i ++ [i] ++ [i + 1] = List.range (i + 2) := by
      simp [List.range_succ]
    have hlist : commaOnes (k+1) ++ [0x5D] =
        0x2C :: 0x31 :: (commaOnes k ++ [0x5D]) := by
      simp [commaOnes_succ_cons]
    rw [hlist, hstep, hprev, hr, htail]
    have harith : i + 2 + 2 * k + 1 = i + 2 * (k + 1) + 1 := by omega
    simp [harith]

theorem witness_stage1 (k : Nat) :
    stage1List (witnessList k) = (List.range (2 * k + 5), none) := by
  have htail := commaOnes_stage1 k 4
  -- prefix `[[[1` records indexes 0,1,2,3 and leaves prevStart = false
  have hprefix :
      stage1Go 0 (witnessList k) false false true [] =
        stage1Go 4 (commaOnes k ++ [0x5D]) false false false [0, 1, 2, 3] := by
    simp [witnessList]
    rfl
  have hsame :
      stage1Go 4 (commaOnes k ++ [0x5D]) false false false [0, 1, 2, 3] =
        stage1Go 4 (commaOnes k ++ [0x5D]) false false true [0, 1, 2, 3] := by
    rcases commaOnes_head_op k with ⟨c, cs, hlist, hop⟩
    rw [hlist]
    exact stage1_op_prev c cs 4 _ hop
  simp [stage1List, hprefix, hsame]
  have hrange : ([0, 1, 2, 3] : List Nat) = List.range 4 := by decide
  rw [hrange, htail]
  have harith : 4 + 2 * k + 1 = 2 * k + 5 := by omega
  simp [harith]

theorem commaOnes_get (k j : Nat) (hj : j < k) :
    (commaOnes k).getD (2 * j) 0 = 0x2C ∧
    (commaOnes k).getD (2 * j + 1) 0 = 0x31 := by
  induction k generalizing j with
  | zero => cases hj
  | succ k ih =>
    by_cases hlt : j < k
    · have hlen : 2 * j + 1 < (commaOnes k).length := by
        simp [commaOnes_length]; omega
      have h0 : 2 * j < (commaOnes k).length := by omega
      have ihj := ih j hlt
      constructor
      · rw [commaOnes, getD_append_left _ _ _ h0]
        exact ihj.1
      · rw [commaOnes, getD_append_left _ _ _ hlen]
        exact ihj.2
    · have hjk : j = k := by omega
      subst hjk
      have hlen := commaOnes_length j
      constructor
      · -- index 2*j is the first appended byte
        have hget : ∀ (xs : List UInt8) (b : UInt8) (ys : List UInt8),
            (xs ++ b :: ys).getD xs.length 0 = b := by
          intro xs b ys
          induction xs with
          | nil => simp [List.getD]
          | cons c cs ih2 => simp [List.getD, ih2]
        have : (commaOnes j ++ [0x2C, 0x31]).getD (2 * j) 0 = 0x2C := by
          rw [← hlen]
          exact hget _ _ _
        simpa [commaOnes] using this
      · have hget : ∀ (xs : List UInt8) (b : UInt8) (ys : List UInt8),
            (xs ++ b :: ys).getD (xs.length + 1) 0 = ys.getD 0 0 := by
          intro xs b ys
          induction xs with
          | nil => simp [List.getD]
          | cons c cs ih2 =>
            simp [List.length_cons, List.getD]
            have : cs.length + 1 + 1 = cs.length + 1 + 1 := rfl
            simpa [Nat.add_assoc] using ih2
        have : (commaOnes j ++ [0x2C, 0x31]).getD (2 * j + 1) 0 = 0x31 := by
          rw [← hlen]
          simpa using hget (commaOnes j) 0x2C [0x31]
        simpa [commaOnes] using this

def witnessIndexes (k : Nat) : List Nat :=
  finishIndexes (List.range (2 * k + 5)) (2 * k + 5)

theorem witness_get_prefix (k : Nat) :
    (witnessList k).getD 0 0 = 0x5B ∧
    (witnessList k).getD 1 0 = 0x5B ∧
    (witnessList k).getD 2 0 = 0x5B ∧
    (witnessList k).getD 3 0 = 0x31 := by
  simp [witnessList, List.getD]

theorem witness_get_close (k : Nat) :
    (witnessList k).getD (2 * k + 4) 0 = 0x5D := by
  have hlen : (commaOnes k).length = 2 * k := commaOnes_length k
  -- `[[[1` has length 4, then commaOnes, then `]`
  have hget : ∀ (xs : List UInt8) (b : UInt8),
      (xs ++ [b]).getD xs.length 0 = b := by
    intro xs b
    induction xs with
    | nil => simp [List.getD]
    | cons c cs ih => simp [List.getD, ih]
  have : ([0x5B, 0x5B, 0x5B, 0x31] ++ commaOnes k ++ [0x5D]).getD
      (([0x5B, 0x5B, 0x5B, 0x31] ++ commaOnes k).length) 0 = 0x5D :=
    hget _ _
  simpa [witnessList, List.length_append, hlen] using this

theorem getD_append_right {α} (xs ys : List α) (d : α) (i : Nat) :
    (xs ++ ys).getD (xs.length + i) d = ys.getD i d := by
  induction xs with
  | nil => simp
  | cons x xs ih =>
    simp [List.length_cons, List.getD]
    have : xs.length + 1 + i = xs.length + i + 1 := by omega
    simpa [this] using ih

theorem witness_get_comma (k j : Nat) (hj : j < k) :
    (witnessList k).getD (4 + 2 * j) 0 = 0x2C := by
  have h := (commaOnes_get k j hj).1
  have hlen : 2 * j < (commaOnes k).length := by
    simp [commaOnes_length]; omega
  -- drop the 4-byte prefix
  have hdrop : (witnessList k).getD (4 + 2 * j) 0 =
      (commaOnes k ++ [0x5D]).getD (2 * j) 0 := by
    simpa [witnessList, List.length_append] using
      getD_append_right [0x5B, 0x5B, 0x5B, 0x31] (commaOnes k ++ [0x5D]) 0 (2 * j)
  rw [hdrop, getD_append_left _ _ _ hlen]
  exact h

theorem witness_get_one (k j : Nat) (hj : j < k) :
    (witnessList k).getD (5 + 2 * j) 0 = 0x31 := by
  have h := (commaOnes_get k j hj).2
  have hlen : 2 * j + 1 < (commaOnes k).length := by
    simp [commaOnes_length]; omega
  have hidx : 5 + 2 * j = 4 + (2 * j + 1) := by omega
  have hdrop : (witnessList k).getD (5 + 2 * j) 0 =
      (commaOnes k ++ [0x5D]).getD (2 * j + 1) 0 := by
    rw [hidx]
    simpa [witnessList] using
      getD_append_right [0x5B, 0x5B, 0x5B, 0x31] (commaOnes k ++ [0x5D]) 0 (2 * j + 1)
  rw [hdrop, getD_append_left _ _ _ hlen]
  exact h

theorem range_getD (n i : Nat) (h : i < n) : (List.range n).getD i 0 = i := by
  have hlen : i < (List.range n).length := by simpa using h
  have hget : (List.range n)[i] = i := List.getElem_range hlen
  change (List.range n)[i]?.getD 0 = i
  rw [List.getElem?_eq_getElem hlen]
  simp [hget]

theorem witnessIndexes_get_real (k pos : Nat) (h : pos < 2 * k + 5) :
    (witnessIndexes k).getD pos 0 = pos := by
  have hlen : pos < (List.range (2 * k + 5)).length := by simpa using h
  unfold witnessIndexes
  rw [finish_get_real _ _ _ hlen]
  exact range_getD _ _ h

theorem witness_read (k pos : Nat) (h : pos < 2 * k + 5) :
    readIndex (witnessList k) witnessPad pos = (witnessList k).getD pos 0 := by
  have hlen : (witnessList k).length = 2 * k + 5 := witness_length k
  simp [readIndex, hlen, h, get]

end TapeBound
