import TapeBound.Model

/-!
Stage 1 invariants.

`stage1Go` records a strictly increasing list of indexes, each strictly
below the document length. `finishIndexes` then appends `len`, `len`, `0`,
matching `json_structural_indexer::finish`.
-/

namespace TapeBound

def StrictIncBelow (idx : List Nat) (lo hi : Nat) : Prop :=
  match idx with
  | [] => True
  | x :: xs => lo ≤ x ∧ x < hi ∧ StrictIncBelow xs (x + 1) hi

theorem strict_inc_nil (lo hi : Nat) : StrictIncBelow [] lo hi := trivial

theorem strict_inc_append_one {idx : List Nat} {lo hi i : Nat}
    (h : StrictIncBelow idx lo i) (hlo : lo ≤ i) (hi_i : i < hi) :
    StrictIncBelow (idx ++ [i]) lo hi := by
  induction idx generalizing lo hlo with
  | nil =>
    simp [StrictIncBelow, hi_i, hlo]
  | cons x xs ih =>
    simp [StrictIncBelow] at h ⊢
    rcases h with ⟨hlo', hx, hrest⟩
    refine ⟨hlo', Nat.lt_trans hx hi_i, ?_⟩
    exact ih hrest (Nat.succ_le_of_lt hx)

theorem strict_inc_mono_lo {idx : List Nat} {lo lo' hi : Nat}
    (h : StrictIncBelow idx lo hi) (hle : lo' ≤ lo) :
    StrictIncBelow idx lo' hi := by
  induction idx generalizing lo lo' with
  | nil => trivial
  | cons x xs ih =>
    simp [StrictIncBelow] at h ⊢
    rcases h with ⟨hlo, hx, hrest⟩
    exact ⟨Nat.le_trans hle hlo, hx, hrest⟩

theorem strict_inc_mono_hi {idx : List Nat} {lo hi hi' : Nat}
    (h : StrictIncBelow idx lo hi) (hle : hi ≤ hi') :
    StrictIncBelow idx lo hi' := by
  induction idx generalizing lo with
  | nil => trivial
  | cons x xs ih =>
    simp [StrictIncBelow] at h ⊢
    rcases h with ⟨hlo, hx, hrest⟩
    exact ⟨hlo, Nat.lt_of_lt_of_le hx hle, ih hrest⟩

theorem stage1Go_strict (rest : List UInt8) (i : Nat) (inStr esc prevStart : Bool)
    (idx : List Nat) (hi : Nat)
    (hidx : StrictIncBelow idx 0 i)
    (hhi : i + rest.length = hi) :
    StrictIncBelow (stage1Go i rest inStr esc prevStart idx).1 0 hi := by
  induction rest generalizing i inStr esc prevStart idx with
  | nil =>
    have hi_eq : i = hi := by simpa using hhi
    have hidx' : StrictIncBelow idx 0 hi := by
      simpa [hi_eq] using hidx
    simp [stage1Go]
    split
    · exact hidx'
    · split <;> exact hidx'
  | cons c cs ih =>
    have hlen : i + 1 + cs.length = hi := by
      simp [List.length_cons] at hhi
      omega
    simp [stage1Go]
    -- The definition is a nest of ifs. Split on the same conditions.
    by_cases hin : inStr
    · simp [hin]
      by_cases hesc : esc
      · simp [hesc]
        exact ih (i+1) true false false idx
          (strict_inc_mono_hi hidx (Nat.le_succ i)) hlen
      · simp [hesc]
        by_cases hb : isBackslash c
        · simp [hb]
          exact ih (i+1) true true false idx
            (strict_inc_mono_hi hidx (Nat.le_succ i)) hlen
        · simp [hb]
          by_cases hq : isQuote c
          · simp [hq]
            exact ih (i+1) false false true idx
              (strict_inc_mono_hi hidx (Nat.le_succ i)) hlen
          · simp [hq]
            exact ih (i+1) true false false idx
              (strict_inc_mono_hi hidx (Nat.le_succ i)) hlen
    · simp [hin]
      by_cases hq : isQuote c
      · simp [hq]
        by_cases hp : prevStart
        · simp [hp]
          have hidx' : StrictIncBelow (idx ++ [i]) 0 (i+1) :=
            strict_inc_append_one hidx (Nat.zero_le i) (Nat.lt_succ_self i)
          exact ih (i+1) true false false (idx ++ [i]) hidx' hlen
        · simp [hp]
          exact ih (i+1) true false false idx
            (strict_inc_mono_hi hidx (Nat.le_succ i)) hlen
      · simp [hq]
        by_cases hw : isWs c
        · simp [hw]
          exact ih (i+1) false false true idx
            (strict_inc_mono_hi hidx (Nat.le_succ i)) hlen
        · simp [hw]
          by_cases ho : isOp c
          · simp [ho]
            have hidx' : StrictIncBelow (idx ++ [i]) 0 (i+1) :=
              strict_inc_append_one hidx (Nat.zero_le i) (Nat.lt_succ_self i)
            exact ih (i+1) false false true (idx ++ [i]) hidx' hlen
          · simp [ho]
            by_cases hp : prevStart
            · simp [hp]
              have hidx' : StrictIncBelow (idx ++ [i]) 0 (i+1) :=
                strict_inc_append_one hidx (Nat.zero_le i) (Nat.lt_succ_self i)
              exact ih (i+1) false false false (idx ++ [i]) hidx' hlen
            · simp [hp]
              exact ih (i+1) false false false idx
                (strict_inc_mono_hi hidx (Nat.le_succ i)) hlen

theorem stage1_strict (xs : List UInt8) :
    StrictIncBelow (stage1List xs).1 0 xs.length := by
  unfold stage1List
  exact stage1Go_strict xs 0 false false true [] xs.length trivial (Nat.zero_add _)

theorem strict_inc_length_le {idx : List Nat} {lo hi : Nat}
    (hlohi : lo ≤ hi) (h : StrictIncBelow idx lo hi) : idx.length ≤ hi - lo := by
  induction idx generalizing lo with
  | nil => simp
  | cons x xs ih =>
    simp [StrictIncBelow] at h
    rcases h with ⟨hlo, hx, hrest⟩
    have hx1 : x + 1 ≤ hi := Nat.succ_le_of_lt hx
    have := ih hx1 hrest
    have hlen : (x :: xs).length = xs.length + 1 := rfl
    omega

theorem stage1_length_le (xs : List UInt8) :
    (stage1List xs).1.length ≤ xs.length := by
  have h := stage1_strict xs
  simpa using strict_inc_length_le (Nat.zero_le xs.length) h

theorem finish_indexes_length (idx : List Nat) (len : Nat) :
    (finishIndexes idx len).length = idx.length + 3 := by
  simp [finishIndexes]

theorem strict_inc_get {idx : List Nat} {lo hi : Nat}
    (h : StrictIncBelow idx lo hi) {i : Nat} (hi_i : i < idx.length) :
    lo ≤ idx.getD i 0 ∧ idx.getD i 0 < hi := by
  induction idx generalizing lo i with
  | nil => cases hi_i
  | cons x xs ih =>
    simp [StrictIncBelow] at h
    rcases h with ⟨hlo, hx, hrest⟩
    cases i with
    | zero =>
      simp [List.getD]
      exact ⟨hlo, hx⟩
    | succ i =>
      have hi' : i < xs.length := Nat.lt_of_succ_lt_succ hi_i
      have := ih hrest hi'
      simp [List.getD]
      exact ⟨Nat.le_trans hlo (Nat.le_of_lt (Nat.lt_of_lt_of_le (Nat.lt_succ_self x) this.1)), this.2⟩

theorem strict_inc_get_lt {idx : List Nat} {lo hi : Nat}
    (h : StrictIncBelow idx lo hi) {i : Nat} (hi_i : i + 1 < idx.length) :
    idx.getD i 0 < idx.getD (i + 1) 0 := by
  induction idx generalizing lo i with
  | nil => cases hi_i
  | cons x xs ih =>
    simp [StrictIncBelow] at h
    rcases h with ⟨_, _, hrest⟩
    cases i with
    | zero =>
      have hx1 : 1 < (x :: xs).length := hi_i
      have : 0 < xs.length := Nat.lt_of_succ_lt_succ hx1
      have hget := strict_inc_get hrest this
      simp [List.getD]
      exact Nat.lt_of_succ_le hget.1
    | succ i =>
      have : i + 1 < xs.length := Nat.lt_of_succ_lt_succ hi_i
      simpa [List.getD] using ih hrest this

theorem stage1_get_lt_len (xs : List UInt8) {i : Nat}
    (hi : i < (stage1List xs).1.length) :
    (stage1List xs).1.getD i 0 < xs.length :=
  (strict_inc_get (stage1_strict xs) hi).2

theorem stage1_get_strict (xs : List UInt8) {i : Nat}
    (hi : i + 1 < (stage1List xs).1.length) :
    (stage1List xs).1.getD i 0 < (stage1List xs).1.getD (i + 1) 0 :=
  strict_inc_get_lt (stage1_strict xs) hi

/-- Successful scans only record indexes at or after the current position. -/
theorem stage1Go_new_ge (rest : List UInt8) (i : Nat) (inStr esc prev : Bool)
    (idx : List Nat)
    (hok : (stage1Go i rest inStr esc prev idx).2 = none) :
    ∀ j ∈ (stage1Go i rest inStr esc prev idx).1, j ∈ idx ∨ i ≤ j := by
  induction rest generalizing i inStr esc prev idx with
  | nil =>
    simp [stage1Go] at hok ⊢
    intro j hj
    by_cases hin : inStr
    · simp [hin] at hok
    · simp [hin] at hj
      by_cases hempty : idx = []
      · simp [hempty] at hj
      · simp [hempty] at hj
        exact Or.inl hj
  | cons c cs ih =>
    simp [stage1Go] at hok ⊢
    by_cases hin : inStr
    · simp [hin] at hok ⊢
      by_cases hesc : esc
      · simp [hesc] at hok ⊢
        intro j hj
        cases ih (i+1) true false false idx hok j hj with
        | inl hin => exact Or.inl hin
        | inr hge => exact Or.inr (by omega)
      · simp [hesc] at hok ⊢
        by_cases hb : isBackslash c
        · simp [hb] at hok ⊢
          intro j hj
          cases ih (i+1) true true false idx hok j hj with
          | inl hin => exact Or.inl hin
          | inr hge => exact Or.inr (by omega)
        · simp [hb] at hok ⊢
          by_cases hq : isQuote c
          · simp [hq] at hok ⊢
            intro j hj
            cases ih (i+1) false false true idx hok j hj with
            | inl hin => exact Or.inl hin
            | inr hge => exact Or.inr (by omega)
          · simp [hq] at hok ⊢
            intro j hj
            cases ih (i+1) true false false idx hok j hj with
            | inl hin => exact Or.inl hin
            | inr hge => exact Or.inr (by omega)
    · simp [hin] at hok ⊢
      by_cases hq : isQuote c
      · simp [hq] at hok ⊢
        by_cases hp : prev
        · simp [hp] at hok ⊢
          intro j hj
          cases ih (i+1) true false false (idx ++ [i]) hok j hj with
          | inl hin =>
            simp at hin
            cases hin with
            | inl hidx => exact Or.inl hidx
            | inr heq => exact Or.inr (by omega)
          | inr hge => exact Or.inr (by omega)
        · simp [hp] at hok ⊢
          intro j hj
          cases ih (i+1) true false false idx hok j hj with
          | inl hin => exact Or.inl hin
          | inr hge => exact Or.inr (by omega)
      · simp [hq] at hok ⊢
        by_cases hw : isWs c
        · simp [hw] at hok ⊢
          intro j hj
          cases ih (i+1) false false true idx hok j hj with
          | inl hin => exact Or.inl hin
          | inr hge => exact Or.inr (by omega)
        · simp [hw] at hok ⊢
          by_cases ho : isOp c
          · simp [ho] at hok ⊢
            intro j hj
            cases ih (i+1) false false true (idx ++ [i]) hok j hj with
            | inl hin =>
              simp at hin
              cases hin with
              | inl hidx => exact Or.inl hidx
              | inr heq => exact Or.inr (by omega)
            | inr hge => exact Or.inr (by omega)
          · simp [ho] at hok ⊢
            by_cases hp : prev
            · simp [hp] at hok ⊢
              intro j hj
              cases ih (i+1) false false false (idx ++ [i]) hok j hj with
              | inl hin =>
                simp at hin
                cases hin with
                | inl hidx => exact Or.inl hidx
                | inr heq => exact Or.inr (by omega)
              | inr hge => exact Or.inr (by omega)
            · simp [hp] at hok ⊢
              intro j hj
              cases ih (i+1) false false false idx hok j hj with
              | inl hin => exact Or.inl hin
              | inr hge => exact Or.inr (by omega)


/-- After an opening quote, a successful scan records no index at the next byte. -/
theorem stage1Go_quote_next (cs : List UInt8) (i start : Nat) (idx : List Nat)
    (hok : (stage1Go i cs true false false idx).2 = none)
    (hstart : start + 1 ≤ i) :
    ∀ j ∈ (stage1Go i cs true false false idx).1, j ∈ idx ∨ start + 2 ≤ j := by
  induction cs generalizing i idx with
  | nil =>
    simp [stage1Go] at hok
  | cons c cs ih =>
    simp [stage1Go] at hok ⊢
    by_cases hb : isBackslash c
    · simp [hb] at hok ⊢
      intro j hj
      have := stage1Go_new_ge cs (i+1) true true false idx hok
      cases this j hj with
      | inl hin => exact Or.inl hin
      | inr hge => exact Or.inr (by omega)
    · simp [hb] at hok ⊢
      by_cases hq : isQuote c
      · simp [hq] at hok ⊢
        intro j hj
        have := stage1Go_new_ge cs (i+1) false false true idx hok
        cases this j hj with
        | inl hin => exact Or.inl hin
        | inr hge => exact Or.inr (by omega)
      · simp [hq] at hok ⊢
        exact ih (i+1) idx hok (by omega)


theorem drop_cons_getD (xs : List UInt8) (i : Nat) (c : UInt8) (cs : List UInt8)
    (h : xs.drop i = c :: cs) : xs.getD i 0 = c := by
  induction xs generalizing i with
  | nil => simp at h
  | cons x xs ih =>
    cases i with
    | zero =>
      simp [List.drop] at h
      simp [List.getD, h]
    | succ i =>
      simp [List.drop] at h
      simp [List.getD]
      exact ih i h

theorem drop_succ (xs : List UInt8) (i : Nat) (c : UInt8) (cs : List UInt8)
    (h : xs.drop i = c :: cs) : xs.drop (i + 1) = cs := by
  induction xs generalizing i with
  | nil => simp at h
  | cons x xs ih =>
    cases i with
    | zero =>
      simp [List.drop] at h ⊢
      exact h.2
    | succ i =>
      simp [List.drop] at h ⊢
      exact ih i h

theorem isOp_ne_quote {c : UInt8} (hop : isOp c = true) : isQuote c = false := by
  by_cases hq : isQuote c = true
  · simp [isQuote] at hq
    simp [isOp, hq] at hop
  · cases hqc : isQuote c
    · rfl
    · exact (hq hqc).elim

/-- Outside a string, every recorded quote already has two bytes before the current position. -/
theorem stage1Go_quote_ready (xs rest : List UInt8) (i : Nat)
    (inStr esc prev : Bool) (idx : List Nat)
    (hsuf : xs.drop i = rest)
    (hlen : i + rest.length = xs.length)
    (hok : (stage1Go i rest inStr esc prev idx).2 = none)
    (hready : inStr = false →
      ∀ p ∈ idx, xs.getD p 0 = 0x22 → p + 2 ≤ i)
    (hopen : inStr = true →
      ∀ p ∈ idx, xs.getD p 0 = 0x22 → p + 1 ≤ i) :
    ∀ p ∈ (stage1Go i rest inStr esc prev idx).1,
      xs.getD p 0 = 0x22 → p + 2 ≤ xs.length := by
  induction rest generalizing i inStr esc prev idx with
  | nil =>
    simp [stage1Go] at hok ⊢
    by_cases hin : inStr
    · simp [hin] at hok
    · simp [hin] at hok ⊢
      by_cases hempty : idx = []
      · simp [hempty] at hok
      · simp [hempty] at hok ⊢
        intro p hp hq
        have hi : i = xs.length := by simpa using hlen
        rw [← hi]
        exact hready (by simp [hin]) p hp (by simpa using hq)
  | cons c cs ih =>
    have hsuf' : xs.drop i = c :: cs := by simpa using hsuf
    have hlen' : i + 1 + cs.length = xs.length := by
      have := hlen
      simp at this
      omega
    have hdrop := drop_succ xs i c cs hsuf'
    simp [stage1Go] at hok ⊢
    by_cases hin : inStr
    · simp [hin] at hok ⊢
      by_cases hesc : esc
      · simp [hesc] at hok ⊢
        exact ih (i+1) true false false idx hdrop hlen' hok
          (fun h => by simp at h)
          (fun _ p hp hqp => Nat.le_succ_of_le (hopen (by simp [hin]) p hp (by simpa using hqp)))
      · simp [hesc] at hok ⊢
        by_cases hb : isBackslash c
        · simp [hb] at hok ⊢
          exact ih (i+1) true true false idx hdrop hlen' hok
            (fun h => by simp at h)
            (fun _ p hp hqp => Nat.le_succ_of_le (hopen (by simp [hin]) p hp (by simpa using hqp)))
        · simp [hb] at hok ⊢
          by_cases hq : isQuote c
          · simp [hq] at hok ⊢
            exact ih (i+1) false false true idx hdrop hlen' hok
              (fun _ p hp hqp => Nat.succ_le_succ (hopen (by simp [hin]) p hp (by simpa using hqp)))
              (fun h => by simp at h)
          · simp [hq] at hok ⊢
            exact ih (i+1) true false false idx hdrop hlen' hok
              (fun h => by simp at h)
              (fun _ p hp hqp => Nat.le_succ_of_le (hopen (by simp [hin]) p hp (by simpa using hqp)))
    · simp [hin] at hok ⊢
      by_cases hq : isQuote c
      · simp [hq] at hok ⊢
        by_cases hp : prev
        · simp [hp] at hok ⊢
          exact ih (i+1) true false false (idx ++ [i]) hdrop hlen' hok
            (fun h => by simp at h)
            (fun _ p hp' hqp => by
              have : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hp'
              cases this with
              | inl hold =>
                have hle := hready (by simp [hin]) p hold (by simpa using hqp)
                omega
              | inr heq => subst heq; omega)
        · simp [hp] at hok ⊢
          exact ih (i+1) true false false idx hdrop hlen' hok
            (fun h => by simp at h)
            (fun _ p hp' hqp => by
              have hle := hready (by simp [hin]) p hp' (by simpa using hqp)
              omega)
      · simp [hq] at hok ⊢
        by_cases hw : isWs c
        · simp [hw] at hok ⊢
          exact ih (i+1) false false true idx hdrop hlen' hok
            (fun _ p hp hqp => Nat.le_succ_of_le (hready (by simp [hin]) p hp (by simpa using hqp)))
            (fun h => by simp at h)
        · simp [hw] at hok ⊢
          by_cases hop : isOp c
          · simp [hop] at hok ⊢
            exact ih (i+1) false false true (idx ++ [i]) hdrop hlen' hok
              (fun _ p hp hqp => by
                have : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hp
                cases this with
                | inl hold =>
                  exact Nat.le_succ_of_le (hready (by simp [hin]) p hold (by simpa using hqp))
                | inr heq =>
                  have hc : xs.getD i 0 = c := drop_cons_getD xs i c cs hsuf'
                  have hqf : isQuote c = false := isOp_ne_quote hop
                  have hne : c ≠ 0x22 := by
                    intro heqc
                    simp [isQuote, heqc] at hqf
                  have hbyte : xs.getD p 0 = 0x22 := by simpa using hqp
                  rw [heq, hc] at hbyte
                  exact (hne hbyte).elim)
              (fun h => by simp at h)
          · simp [hop] at hok ⊢
            by_cases hp : prev
            · simp [hp] at hok ⊢
              exact ih (i+1) false false false (idx ++ [i]) hdrop hlen' hok
                (fun _ p hp' hqp => by
                  have : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hp'
                  cases this with
                  | inl hold =>
                    exact Nat.le_succ_of_le (hready (by simp [hin]) p hold (by simpa using hqp))
                  | inr heq =>
                    have hc : xs.getD i 0 = c := drop_cons_getD xs i c cs hsuf'
                    have hne : c ≠ 0x22 := by
                      intro heqc
                      have : isQuote c = true := by simp [isQuote, heqc]
                      simp [hq] at this
                    have hbyte : xs.getD p 0 = 0x22 := by simpa using hqp
                    rw [heq, hc] at hbyte
                    exact (hne hbyte).elim)
                (fun h => by simp at h)
            · simp [hp] at hok ⊢
              exact ih (i+1) false false false idx hdrop hlen' hok
                (fun _ p hp' hqp =>
                  Nat.le_succ_of_le (hready (by simp [hin]) p hp' (by simpa using hqp)))
                (fun h => by simp at h)

/-- A recorded quote is at least two bytes before every later structural index. -/
theorem stage1Go_quote_pair (xs rest : List UInt8) (i : Nat)
    (inStr esc prev : Bool) (idx : List Nat)
    (hsuf : xs.drop i = rest)
    (hok : (stage1Go i rest inStr esc prev idx).2 = none)
    (hbound : ∀ p ∈ idx, p < i)
    (hpair : ∀ p ∈ idx, xs.getD p 0 = 0x22 →
      ∀ q ∈ idx, p < q → p + 2 ≤ q)
    (hready : inStr = false →
      ∀ p ∈ idx, xs.getD p 0 = 0x22 → p + 2 ≤ i)
    (hopen : inStr = true →
      ∀ p ∈ idx, xs.getD p 0 = 0x22 → p + 1 ≤ i) :
    ∀ p ∈ (stage1Go i rest inStr esc prev idx).1,
      xs.getD p 0 = 0x22 →
        ∀ q ∈ (stage1Go i rest inStr esc prev idx).1, p < q → p + 2 ≤ q := by
  induction rest generalizing i inStr esc prev idx with
  | nil =>
    simp [stage1Go] at hok ⊢
    by_cases hin : inStr
    · simp [hin] at hok
    · simp [hin] at hok ⊢
      by_cases hempty : idx = []
      · simp [hempty] at hok
      · simp [hempty] at hok ⊢
        exact hpair
  | cons c cs ih =>
    have hsuf' : xs.drop i = c :: cs := by simpa using hsuf
    have hdrop := drop_succ xs i c cs hsuf'
    simp [stage1Go] at hok ⊢
    by_cases hin : inStr
    · simp [hin] at hok ⊢
      by_cases hesc : esc
      · simp [hesc] at hok ⊢
        exact ih (i+1) true false false idx hdrop hok
          (fun p hp => Nat.lt_succ_of_lt (hbound p hp)) hpair
          (fun h => by simp at h)
          (fun _ p hp hqp => Nat.le_succ_of_le (hopen (by simp [hin]) p hp (by simpa using hqp)))
      · simp [hesc] at hok ⊢
        by_cases hb : isBackslash c
        · simp [hb] at hok ⊢
          exact ih (i+1) true true false idx hdrop hok
            (fun p hp => Nat.lt_succ_of_lt (hbound p hp)) hpair
            (fun h => by simp at h)
            (fun _ p hp hqp => Nat.le_succ_of_le (hopen (by simp [hin]) p hp (by simpa using hqp)))
        · simp [hb] at hok ⊢
          by_cases hq : isQuote c
          · simp [hq] at hok ⊢
            exact ih (i+1) false false true idx hdrop hok
              (fun p hp => Nat.lt_succ_of_lt (hbound p hp)) hpair
              (fun _ p hp hqp => Nat.succ_le_succ (hopen (by simp [hin]) p hp (by simpa using hqp)))
              (fun h => by simp at h)
          · simp [hq] at hok ⊢
            exact ih (i+1) true false false idx hdrop hok
              (fun p hp => Nat.lt_succ_of_lt (hbound p hp)) hpair
              (fun h => by simp at h)
              (fun _ p hp hqp => Nat.le_succ_of_le (hopen (by simp [hin]) p hp (by simpa using hqp)))
    · simp [hin] at hok ⊢
      by_cases hq : isQuote c
      · simp [hq] at hok ⊢
        by_cases hp : prev
        · simp [hp] at hok ⊢
          have hpair' : ∀ p ∈ idx ++ [i], xs.getD p 0 = 0x22 →
              ∀ q ∈ idx ++ [i], p < q → p + 2 ≤ q := by
            intro p hpq hqp q hqmem hpqlt
            have hp' : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hpq
            have hq' : q ∈ idx ∨ q = i := by simpa [List.mem_append] using hqmem
            cases hp' with
            | inl hold =>
              cases hq' with
              | inl qold => exact hpair p hold hqp q qold hpqlt
              | inr hqi =>
                have := hready (by simp [hin]) p hold hqp
                omega
            | inr hpi =>
              cases hq' with
              | inl qold =>
                have := hbound q qold
                omega
              | inr hqi => omega
          have hbound' : ∀ p ∈ idx ++ [i], p < i + 1 := by
            intro p hp
            have : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hp
            cases this with
            | inl hold => exact Nat.lt_succ_of_lt (hbound p hold)
            | inr heq => omega
          -- new indexes after the opening quote are at least i+2
          have hnext := stage1Go_quote_next cs (i+1) i (idx ++ [i]) hok (by omega)
          have hrec := ih (i+1) true false false (idx ++ [i]) hdrop hok hbound' hpair'
            (fun h => by simp at h)
            (fun _ p hp hqp => by
              have : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hp
              cases this with
              | inl hold =>
                have := hready (by simp [hin]) p hold (by simpa using hqp)
                omega
              | inr heq => omega)
          intro p hp hqp q hqmem hpqlt
          by_cases hpi : p = i
          · have hqnew : q ∈ idx ++ [i] ∨ i + 2 ≤ q := by
              simpa [hpi] using hnext q hqmem
            cases hqnew with
            | inl hold =>
              have : q ∈ idx ∨ q = i := by simpa [List.mem_append] using hold
              cases this with
              | inl qold =>
                have := hbound q qold
                omega
              | inr hqi => omega
            | inr hge => simpa [hpi] using hge
          · exact hrec p hp hqp q hqmem hpqlt
        · simp [hp] at hok ⊢
          exact ih (i+1) true false false idx hdrop hok
            (fun p hp => Nat.lt_succ_of_lt (hbound p hp)) hpair
            (fun h => by simp at h)
            (fun _ p hp hqp => by
              have := hready (by simp [hin]) p hp (by simpa using hqp)
              omega)
      · simp [hq] at hok ⊢
        by_cases hw : isWs c
        · simp [hw] at hok ⊢
          exact ih (i+1) false false true idx hdrop hok
            (fun p hp => Nat.lt_succ_of_lt (hbound p hp)) hpair
            (fun _ p hp hqp => Nat.le_succ_of_le (hready (by simp [hin]) p hp (by simpa using hqp)))
            (fun h => by simp at h)
        · simp [hw] at hok ⊢
          by_cases hop : isOp c
          · simp [hop] at hok ⊢
            have hpair' : ∀ p ∈ idx ++ [i], xs.getD p 0 = 0x22 →
                ∀ q ∈ idx ++ [i], p < q → p + 2 ≤ q := by
              intro p hpq hqp q hqmem hpqlt
              have hp' : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hpq
              have hq' : q ∈ idx ∨ q = i := by simpa [List.mem_append] using hqmem
              cases hp' with
              | inl hold =>
                cases hq' with
                | inl qold => exact hpair p hold hqp q qold hpqlt
                | inr hqi =>
                  have := hready (by simp [hin]) p hold hqp
                  omega
              | inr hpi =>
                have hc : xs.getD i 0 = c := drop_cons_getD xs i c cs hsuf'
                have hqf : isQuote c = false := isOp_ne_quote hop
                have hne : c ≠ 0x22 := by
                  intro heqc
                  simp [isQuote, heqc] at hqf
                have hbyte : xs.getD p 0 = 0x22 := by simpa using hqp
                rw [hpi, hc] at hbyte
                exact (hne hbyte).elim
            exact ih (i+1) false false true (idx ++ [i]) hdrop hok
              (fun p hp => by
                have : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hp
                cases this with
                | inl hold => exact Nat.lt_succ_of_lt (hbound p hold)
                | inr heq => omega)
              hpair'
              (fun _ p hp hqp => by
                have : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hp
                cases this with
                | inl hold =>
                  exact Nat.le_succ_of_le (hready (by simp [hin]) p hold (by simpa using hqp))
                | inr heq =>
                  have hc : xs.getD i 0 = c := drop_cons_getD xs i c cs hsuf'
                  have hqf : isQuote c = false := isOp_ne_quote hop
                  have hne : c ≠ 0x22 := by
                    intro heqc
                    simp [isQuote, heqc] at hqf
                  have hbyte : xs.getD p 0 = 0x22 := by simpa using hqp
                  rw [heq, hc] at hbyte
                  exact (hne hbyte).elim)
              (fun h => by simp at h)
          · simp [hop] at hok ⊢
            by_cases hp : prev
            · simp [hp] at hok ⊢
              have hpair' : ∀ p ∈ idx ++ [i], xs.getD p 0 = 0x22 →
                  ∀ q ∈ idx ++ [i], p < q → p + 2 ≤ q := by
                intro p hpq hqp q hqmem hpqlt
                have hp' : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hpq
                have hq' : q ∈ idx ∨ q = i := by simpa [List.mem_append] using hqmem
                cases hp' with
                | inl hold =>
                  cases hq' with
                  | inl qold => exact hpair p hold hqp q qold hpqlt
                  | inr hqi =>
                    have := hready (by simp [hin]) p hold hqp
                    omega
                | inr hpi =>
                  have hc : xs.getD i 0 = c := drop_cons_getD xs i c cs hsuf'
                  have hne : c ≠ 0x22 := by
                    intro heqc
                    have : isQuote c = true := by simp [isQuote, heqc]
                    simp [hq] at this
                  have hbyte : xs.getD p 0 = 0x22 := by simpa using hqp
                  rw [hpi, hc] at hbyte
                  exact (hne hbyte).elim
              exact ih (i+1) false false false (idx ++ [i]) hdrop hok
                (fun p hp => by
                  have : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hp
                  cases this with
                  | inl hold => exact Nat.lt_succ_of_lt (hbound p hold)
                  | inr heq => omega)
                hpair'
                (fun _ p hp hqp => by
                  have : p ∈ idx ∨ p = i := by simpa [List.mem_append] using hp
                  cases this with
                  | inl hold =>
                    exact Nat.le_succ_of_le (hready (by simp [hin]) p hold (by simpa using hqp))
                  | inr heq =>
                    have hc : xs.getD i 0 = c := drop_cons_getD xs i c cs hsuf'
                    have hne : c ≠ 0x22 := by
                      intro heqc
                      have : isQuote c = true := by simp [isQuote, heqc]
                      simp [hq] at this
                    have hbyte : xs.getD p 0 = 0x22 := by simpa using hqp
                    rw [heq, hc] at hbyte
                    exact (hne hbyte).elim)
                (fun h => by simp at h)
            · simp [hp] at hok ⊢
              exact ih (i+1) false false false idx hdrop hok
                (fun p hp => Nat.lt_succ_of_lt (hbound p hp)) hpair
                (fun _ p hp hqp =>
                  Nat.le_succ_of_le (hready (by simp [hin]) p hp (by simpa using hqp)))
                (fun h => by simp at h)

theorem getD_mem {α} [Inhabited α] (xs : List α) {i : Nat} (hi : i < xs.length) :
    xs.getD i default ∈ xs := by
  induction xs generalizing i with
  | nil => cases hi
  | cons x xs ih =>
    cases i with
    | zero => simp [List.getD]
    | succ i =>
      simp [List.getD]
      exact Or.inr (ih (Nat.lt_of_succ_lt_succ hi))

theorem stage1_quote_lt_len (xs : List UInt8)
    (hok : (stage1List xs).2 = none)
    {k : Nat} (hk : k < (stage1List xs).1.length)
    (hq : xs.getD ((stage1List xs).1.getD k 0) 0 = 0x22) :
    (stage1List xs).1.getD k 0 + 2 ≤ xs.length := by
  have hmem : (stage1List xs).1.getD k 0 ∈ (stage1List xs).1 :=
    getD_mem _ hk
  have := stage1Go_quote_ready xs xs 0 false false true []
    (by simp) (by simp) hok
    (fun _ p hp => by simp at hp)
    (fun h => by simp at h)
  exact this _ hmem hq

theorem stage1_quote_gap (xs : List UInt8)
    (hok : (stage1List xs).2 = none)
    {k : Nat} (hk : k + 1 < (stage1List xs).1.length)
    (hq : xs.getD ((stage1List xs).1.getD k 0) 0 = 0x22) :
    (stage1List xs).1.getD k 0 + 2 ≤ (stage1List xs).1.getD (k + 1) 0 := by
  have hp : (stage1List xs).1.getD k 0 ∈ (stage1List xs).1 :=
    getD_mem _ (Nat.lt_of_succ_lt hk)
  have hqmem : (stage1List xs).1.getD (k + 1) 0 ∈ (stage1List xs).1 :=
    getD_mem _ hk
  have hlt := stage1_get_strict xs hk
  have := stage1Go_quote_pair xs xs 0 false false true []
    (by simp) hok
    (fun p hp => by simp at hp)
    (fun p hp => by simp at hp)
    (fun _ p hp => by simp at hp)
    (fun h => by simp at h)
  exact this _ hp hq _ hqmem hlt

end TapeBound



