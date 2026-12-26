import StringBound.Walk

/-!
Model of the stage 1 scanner (`src/generic/stage1/json_string_scanner.h` and
`json_scanner.h`, and the scalar version in `src/fallback.cpp`), and the proof
that its output satisfies `Indexed`.

As in the SIMD scanner, backslashes are paired everywhere, so that a quote
after an odd run of backslashes is dropped even outside a string.
-/

namespace StringBound

def isWs (t : UInt8) : Bool := t == 0x20 || t == 0x09 || t == 0x0A || t == 0x0D

def isOp (t : UInt8) : Bool := isOpen t || isClose t || t == 0x3A || t == 0x2C

/--
Scan `k` bytes from offset `i`. `inStr`: inside a string. `esc`: the previous
byte is an unescaped backslash. `sc`: the previous byte belongs to a scalar
other than a string. Returns the structural indexes and whether the input ends
inside a string.
-/
def scan (mem : Mem) : Nat → Nat → Bool → Bool → Bool → List Nat × Bool
  | 0, _, inStr, _, _ => ([], inStr)
  | k + 1, i, inStr, esc, sc =>
    let esc' := !esc && mem i == 0x5C
    if inStr then
      if !esc && mem i == 0x22 then scan mem k (i + 1) false false false
      else scan mem k (i + 1) true esc' false
    else if !esc && mem i == 0x22 then
      let r := scan mem k (i + 1) true false false
      if sc then r else (i :: r.1, r.2)
    else if isWs (mem i) then scan mem k (i + 1) false esc' false
    else if isOp (mem i) then
      let r := scan mem k (i + 1) false esc' false
      (i :: r.1, r.2)
    else
      let r := scan mem k (i + 1) false esc' true
      if sc then r else (i :: r.1, r.2)

/-- What `Indexed` asks of the list of indexes, all in `[lo, hi)`. -/
def Good (mem : Mem) (hi : Nat) : Nat → List Nat → Prop
  | _, [] => True
  | lo, x :: xs => lo ≤ x ∧ x < hi ∧
    (mem x = 0x22 → ∃ q, Closes mem (x + 1) q ∧ q < hi ∧ ∀ y, xs.head? = some y → q < y) ∧
    (isNum (mem x) = true → ∀ y, xs.head? = some y →
      ∃ j, x < j ∧ j ≤ y ∧ isDigit (mem j) = false) ∧
    Good mem hi (x + 1) xs

theorem Good.lower {mem : Mem} {hi lo lo' : Nat} {l : List Nat} (h : Good mem hi lo l)
    (hl : lo' ≤ lo) : Good mem hi lo' l := by
  cases l with
  | nil => trivial
  | cons x xs => exact ⟨Nat.le_trans hl h.1, h.2⟩

theorem Good.head_le {mem : Mem} {hi lo y : Nat} {l : List Nat} (h : Good mem hi lo l)
    (hy : l.head? = some y) : lo ≤ y := by
  cases l with
  | nil => cases hy
  | cons x xs => cases hy; exact h.1

theorem not_num {t : UInt8} (h : isNum t = true) : isWs t = false ∧ isOp t = false ∧ t ≠ 0x22 := by
  refine ⟨?_, ?_, ?_⟩
  · cases e : isWs t
    · rfl
    · simp only [isWs, Bool.or_eq_true, beq_iff_eq] at e
      rcases e with ((rfl | rfl) | rfl) | rfl <;> revert h <;> decide
  · cases e : isOp t
    · rfl
    · simp only [isOp, isOpen, isClose, Bool.or_eq_true, beq_iff_eq] at e
      rcases e with (((rfl | rfl) | rfl | rfl) | rfl) | rfl <;> revert h <;> decide
  · rintro rfl; revert h; decide

theorem not_digit {t : UInt8} (h : isWs t = true ∨ isOp t = true ∨ t = 0x22) :
    isDigit t = false := by
  cases e : isDigit t
  · rfl
  · have := not_num (t := t) (by simp [isNum, e])
    rcases h with h | h | h
    · rw [this.1] at h; cases h
    · rw [this.2.1] at h; cases h
    · exact absurd h this.2.2

/--
The scan from any state. Inside a string, there is a closing quote and the
indexes come after it. After a scalar byte, some byte before the next index is
not a digit. Outside a string, a backslash is a scalar byte: an escaped quote
never starts a token.
-/
theorem scan_good (mem : Mem) (hi : Nat) (k : Nat) :
    ∀ (i : Nat) (inStr esc sc : Bool), i + k = hi →
      (inStr = false → esc = true → sc = true) → (scan mem k i inStr esc sc).2 = false →
      (inStr = true → ∃ q, Closes mem (if esc then i + 1 else i) q ∧ q < hi ∧
        Good mem hi (q + 1) (scan mem k i inStr esc sc).1) ∧
      (inStr = false → Good mem hi i (scan mem k i inStr esc sc).1 ∧
        (sc = true → ∀ y, (scan mem k i inStr esc sc).1.head? = some y →
          ∃ j, i ≤ j ∧ j ≤ y ∧ isDigit (mem j) = false)) := by
  induction k with
  | zero =>
    intro i inStr esc sc _ _ hu
    simp only [scan] at hu ⊢
    subst hu
    exact ⟨(by intro h; cases h), fun _ => ⟨trivial, by intro _ y h; cases h⟩⟩
  | succ k ih =>
    intro i inStr esc sc hik hes hu
    have hik' : i + 1 + k = hi := by omega
    cases inStr with
    | true =>
      refine ⟨fun _ => ?_, (by intro h; cases h)⟩
      simp only [scan, if_true] at hu ⊢
      split at hu <;> rename_i hq <;> simp only [hq, if_true, if_false, Bool.false_eq_true]
      · -- the closing quote
        simp only [Bool.and_eq_true, Bool.not_eq_true', beq_iff_eq] at hq
        have := (ih _ _ _ _ hik' (by simp) hu).2 rfl
        rw [hq.1]
        exact ⟨i, .quote hq.2, by omega, this.1⟩
      · obtain ⟨q, h1, h2, h3⟩ := (ih _ _ _ _ hik' (by simp) hu).1 rfl
        refine ⟨q, ?_, h2, h3⟩
        cases esc with
        | true => simpa using h1
        | false =>
          simp only [Bool.not_false, Bool.true_and, beq_iff_eq] at hq
          by_cases hb : mem i = 0x5C
          · simp [hb] at h1 ⊢
            exact .escape hb h1
          · simp [hb] at h1 ⊢
            exact .plain hq hb h1
    | false =>
      refine ⟨(by intro h; cases h), fun _ => ?_⟩
      simp only [scan, if_false, Bool.false_eq_true] at hu ⊢
      split at hu <;> rename_i hq
      · -- an opening quote
        simp only [hq, if_true]
        simp only [Bool.and_eq_true, Bool.not_eq_true', beq_iff_eq] at hq
        have hnd := not_digit (Or.inr (Or.inr hq.2))
        cases sc with
        | true =>
          simp only [if_true] at hu ⊢
          obtain ⟨q, h1, h2, h3⟩ := (ih _ _ _ _ hik' (by simp) hu).1 rfl
          have hle := h1.le
          simp only [Bool.false_eq_true, if_false] at hle
          have h4 := h3.lower (lo' := i) (by omega)
          exact ⟨h4, fun _ y hy => ⟨i, Nat.le_refl _, h4.head_le hy, hnd⟩⟩
        | false =>
          simp only [Bool.false_eq_true, if_false] at hu ⊢
          obtain ⟨q, h1, h2, h3⟩ := (ih _ _ _ _ hik' (by simp) hu).1 rfl
          have hle := h1.le
          simp only [Bool.false_eq_true, if_false] at hle h1
          refine ⟨⟨Nat.le_refl _, by omega, fun _ => ⟨q, h1, h2, ?_⟩, ?_, h3.lower (by omega)⟩,
            by intro h; cases h⟩
          · intro y hy; have := h3.head_le hy; omega
          · intro hn; exact absurd hq.2 (not_num hn).2.2
      · simp only [hq, if_false, Bool.false_eq_true]
        split at hu <;> rename_i hw
        · -- white space
          simp only [hw, if_true]
          have hb : (mem i == 0x5C) = false := by
            cases e : mem i == 0x5C
            · rfl
            · rw [beq_iff_eq.mp e] at hw; revert hw; decide
          have := (ih _ _ _ _ hik' (by simp [hb]) hu).2 rfl
          have h4 := this.1.lower (lo' := i) (by omega)
          exact ⟨h4, fun _ y hy => ⟨i, Nat.le_refl _, h4.head_le hy, not_digit (Or.inl hw)⟩⟩
        · simp only [hw, if_false, Bool.false_eq_true]
          split at hu <;> rename_i ho
          · -- an operator
            simp only [ho, if_true]
            have hb : (mem i == 0x5C) = false := by
              cases e : mem i == 0x5C
              · rfl
              · rw [beq_iff_eq.mp e] at ho; revert ho; decide
            have := (ih _ _ _ _ hik' (by simp [hb]) hu).2 rfl
            refine ⟨⟨Nat.le_refl _, by omega, ?_, ?_, this.1⟩, ?_⟩
            · intro h; rw [h] at ho; exact absurd ho (by decide)
            · intro hn; rw [(not_num hn).2.1] at ho; cases ho
            · intro _ y hy
              cases hy
              exact ⟨i, Nat.le_refl _, Nat.le_refl _, not_digit (Or.inr (Or.inl ho))⟩
          · -- a scalar byte
            simp only [ho, if_false, Bool.false_eq_true]
            cases sc with
            | true =>
              simp only [if_true] at hu ⊢
              have := (ih _ _ _ _ hik' (by simp) hu).2 rfl
              refine ⟨this.1.lower (by omega), fun _ y hy => ?_⟩
              obtain ⟨j, h1, h2, h3⟩ := this.2 rfl y hy
              exact ⟨j, by omega, h2, h3⟩
            | false =>
              simp only [Bool.false_eq_true, if_false] at hu ⊢
              have := (ih _ _ _ _ hik' (by simp) hu).2 rfl
              refine ⟨⟨Nat.le_refl _, by omega, ?_, ?_, this.1⟩, by intro h; cases h⟩
              · intro h
                have : esc = false := by
                  cases esc
                  · rfl
                  · exact absurd (hes rfl rfl) (by decide)
                simp [this, h] at hq
              · intro _ y hy
                obtain ⟨j, h1, h2, h3⟩ := this.2 rfl y hy
                exact ⟨j, by omega, h2, h3⟩

theorem good_get {mem : Mem} {hi : Nat} : ∀ {l : List Nat} {lo : Nat}, Good mem hi lo l →
    ∀ p, p < l.length → l.getD p 0 < hi ∧
      (p + 1 < l.length → l.getD p 0 < l.getD (p + 1) 0) ∧
      (mem (l.getD p 0) = 0x22 → ∃ q, Closes mem (l.getD p 0 + 1) q ∧ q < hi ∧
        (p + 1 < l.length → q < l.getD (p + 1) 0)) ∧
      (p + 1 < l.length → isNum (mem (l.getD p 0)) = true →
        ∃ j, l.getD p 0 < j ∧ j ≤ l.getD (p + 1) 0 ∧ isDigit (mem j) = false) := by
  intro l
  induction l with
  | nil => intro lo _ p hp; simp at hp
  | cons x xs ih =>
    intro lo h p hp
    obtain ⟨_, h2, h3, h4, h5⟩ := h
    cases p with
    | succ p =>
      have := ih h5 p (by simpa using hp)
      simpa using this
    | zero =>
      have hd : 0 + 1 < (x :: xs).length → xs.head? = some ((x :: xs).getD (0 + 1) 0) := by
        intro hl
        cases xs with
        | nil => simp at hl
        | cons y ys => simp
      refine ⟨h2, fun hl => h5.head_le (hd hl), ?_, fun hl hn => h4 hn _ (hd hl)⟩
      intro hq
      obtain ⟨q, a1, a2, a3⟩ := h3 hq
      exact ⟨q, a1, a2, fun hl => a3 _ (hd hl)⟩

/-- If the document starts with a structural character, that is the first index. -/
theorem scan_first (mem : Mem) (k : Nat) (h : isOp (mem 0) = true) :
    (scan mem (k + 1) 0 false false false).1.getD 0 0 = 0 ∧
    0 < (scan mem (k + 1) 0 false false false).1.length := by
  have h1 : mem 0 ≠ 0x22 := by intro e; rw [e] at h; exact absurd h (by decide)
  have h2 : isWs (mem 0) = false := by
    cases e : isWs (mem 0)
    · rfl
    · simp only [isWs, Bool.or_eq_true, beq_iff_eq] at e
      rcases e with ((e | e) | e) | e <;> rw [e] at h <;> exact absurd h (by decide)
  simp [scan, h1, h2, h]

end StringBound
