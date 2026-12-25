import TapeBound.Stage1

/-!
Stage 2 potential.

`base` is the byte index of the next real structural token, or `len` once
the walk has reached the two sentinel indexes. A state that still expects a
value is charged one extra word, because a number writes two words.
The invariant is `ptr + expecting ≤ base + 4`. The final root word then
gives `stored ≤ len + 5`.
-/

namespace TapeBound

/-- Extra tape words the current state may still write beyond the bytes seen so far. -/
def expecting : State → Nat
  | .arrayBegin | .objectBegin => 2
  | .arrayValue | .objectField => 1
  | _ => 0

def baseAt (indexes : List Nat) (nreal pos len : Nat) : Nat :=
  if pos < nreal then indexes.getD pos 0 else len

structure IndexesOk (input : List UInt8) (indexes : List Nat) (nreal : Nat) : Prop where
  nreal_eq : nreal = (stage1List input).1.length
  indexes_eq : indexes = finishIndexes (stage1List input).1 input.length
  stage_ok : (stage1List input).2 = none

theorem getD_append_left {α} (xs ys : List α) (d : α) {i : Nat} (h : i < xs.length) :
    (xs ++ ys).getD i d = xs.getD i d := by
  induction xs generalizing i with
  | nil => cases h
  | cons x xs ih =>
    cases i with
    | zero => simp [List.getD]
    | succ i =>
      have : i < xs.length := Nat.lt_of_succ_lt_succ h
      simpa [List.getD] using ih this

theorem finish_get_real (idx : List Nat) (len pos : Nat) (h : pos < idx.length) :
    (finishIndexes idx len).getD pos 0 = idx.getD pos 0 := by
  simpa [finishIndexes] using getD_append_left idx [len, len, 0] 0 h

theorem indexesOk_real_lt {input indexes nreal}
    (h : IndexesOk input indexes nreal) {pos : Nat} (hp : pos < nreal) :
    indexes.getD pos 0 < input.length := by
  have hlen : pos < (stage1List input).1.length := by
    simpa [h.nreal_eq] using hp
  have hlt := stage1_get_lt_len input hlen
  have heq : indexes.getD pos 0 = (stage1List input).1.getD pos 0 := by
    rw [h.indexes_eq]
    exact finish_get_real _ _ _ hlen
  rw [heq]
  exact hlt

theorem indexesOk_base_le {input indexes nreal}
    (h : IndexesOk input indexes nreal) (pos : Nat) :
    baseAt indexes nreal pos input.length ≤ input.length := by
  unfold baseAt
  split
  · exact Nat.le_of_lt (indexesOk_real_lt h ‹_›)
  · exact Nat.le_refl _

theorem base_advance_real {input indexes nreal pos}
    (h : IndexesOk input indexes nreal) (hp : pos < nreal) :
    baseAt indexes nreal pos input.length <
      baseAt indexes nreal (pos + 1) input.length := by
  unfold baseAt
  have hp' : pos < nreal := hp
  simp [hp']
  by_cases hnext : pos + 1 < nreal
  · simp [hnext]
    have h1 : pos < (stage1List input).1.length := by simpa [h.nreal_eq] using hp
    have h2 : pos + 1 < (stage1List input).1.length := by simpa [h.nreal_eq] using hnext
    have hlt := stage1_get_strict input (by omega)
    have e1 : indexes.getD pos 0 = (stage1List input).1.getD pos 0 := by
      rw [h.indexes_eq]; exact finish_get_real _ _ _ h1
    have e2 : indexes.getD (pos+1) 0 = (stage1List input).1.getD (pos+1) 0 := by
      rw [h.indexes_eq]; exact finish_get_real _ _ _ h2
    change indexes.getD pos 0 < indexes.getD (pos + 1) 0
    rw [e1, e2]
    exact hlt
  · have hlen : ¬ pos + 1 < nreal := hnext
    simp [hlen]
    exact indexesOk_real_lt h hp

theorem indexesOk_real_get {input indexes nreal pos}
    (h : IndexesOk input indexes nreal) (hp : pos < nreal) :
    indexes.getD pos 0 = (stage1List input).1.getD pos 0 := by
  have h1 : pos < (stage1List input).1.length := by simpa [h.nreal_eq] using hp
  rw [h.indexes_eq]
  exact finish_get_real _ _ _ h1

/-- A quote key is at least two bytes before the following structural index. -/
theorem indexesOk_quote_gap {input indexes nreal pos}
    (h : IndexesOk input indexes nreal)
    (hpos : 0 < pos) (hp : pos ≤ nreal)
    (hq : input.getD (indexes.getD (pos - 1) 0) 0 = 0x22) :
    baseAt indexes nreal (pos - 1) input.length + 2 ≤
      baseAt indexes nreal pos input.length := by
  have hprev : pos - 1 < nreal := by omega
  have eprev := indexesOk_real_get h hprev
  have hkeylt : (stage1List input).1.getD (pos - 1) 0 < input.length :=
    stage1_get_lt_len input (by simpa [h.nreal_eq] using hprev)
  have hbasePrev :
      baseAt indexes nreal (pos - 1) input.length = indexes.getD (pos - 1) 0 := by
    unfold baseAt
    simp [hprev]
  rw [hbasePrev]
  by_cases hnext : pos < nreal
  · have hbaseNext : baseAt indexes nreal pos input.length = indexes.getD pos 0 := by
      unfold baseAt
      simp [hnext]
    rw [hbaseNext, eprev]
    have enext := indexesOk_real_get h hnext
    rw [enext]
    have hadd : pos - 1 + 1 = pos := by omega
    have hgap := stage1_quote_gap input h.stage_ok
      (k := pos - 1)
      (by simpa [hadd, h.nreal_eq] using hnext)
      (by
        change input.getD (indexes.getD (pos - 1) 0) 0 = 0x22 at hq
        rwa [eprev] at hq)
    simpa [hadd] using hgap
  · have hbaseNext : baseAt indexes nreal pos input.length = input.length := by
      unfold baseAt
      simp [hnext]
    rw [hbaseNext, eprev]
    exact stage1_quote_lt_len input h.stage_ok
      (by simpa [h.nreal_eq] using hprev)
      (by
        change input.getD (indexes.getD (pos - 1) 0) 0 = 0x22 at hq
        rwa [eprev] at hq)

theorem base_advance_sentinel {indexes nreal pos len}
    (hp : ¬ pos < nreal) :
    baseAt indexes nreal pos len = baseAt indexes nreal (pos + 1) len := by
  unfold baseAt
  have : ¬ pos + 1 < nreal := by omega
  simp [hp, this]

def setAtLen {α} (xs : List α) (i : Nat) (v : α) :
    (setAt xs i v).length = xs.length := by
  induction xs generalizing i with
  | nil => simp [setAt]
  | cons x xs ih =>
    cases i with
    | zero => simp [setAt]
    | succ i => simp [setAt, ih]

structure Pot (w : Walker) : Prop where
  ok : IndexesOk w.input w.indexes w.nreal
  stored_le : w.tape.stored ≤ w.tape.ptr
  charge :
    w.tape.ptr + expecting w.state ≤
      baseAt w.indexes w.nreal w.pos w.input.length + 4
  start_len : w.startAt.length = w.maxDepth + 2
  array_len : w.isArray.length = w.maxDepth + 2
  depth_len : w.depth < w.startAt.length
  starts : ∀ d, 0 < d → d ≤ w.depth → w.startAt.getD d 0 < w.tape.ptr
  pad_ptr :
    w.nreal ≤ w.pos → w.state ≠ .scopeEnd →
      w.state ≠ .arrayContinue → w.state ≠ .objectContinue →
      w.tape.ptr ≤ w.input.length + 3
  continue_pad_ptr :
    (w.state = .arrayContinue ∨ w.state = .objectContinue) →
      w.nreal ≤ w.pos → w.pos ≤ w.nreal + 1 →
      w.tape.ptr ≤ w.input.length + 3
  close_ptr_bound :
    w.state = .arrayContinue → w.nreal ≤ w.pos → w.pos ≤ w.nreal + 1 →
      w.tape.ptr ≤ w.input.length + 3
  tight_array_begin :
    w.state = .arrayBegin →
      w.tape.ptr ≤ baseAt w.indexes w.nreal w.pos w.input.length
  tight_array_continue :
    w.state = .arrayContinue → w.pos < w.nreal →
      w.tape.ptr ≤ baseAt w.indexes w.nreal w.pos w.input.length + 2
  tight_array_value :
    w.state = .arrayValue → w.pos < w.nreal →
      w.tape.ptr ≤ baseAt w.indexes w.nreal w.pos w.input.length + 1
  tight_object_continue :
    w.state = .objectContinue → w.pos < w.nreal →
      w.tape.ptr ≤ baseAt w.indexes w.nreal w.pos w.input.length + 2
  tight_object_begin :
    w.state = .objectBegin →
      w.tape.ptr ≤ baseAt w.indexes w.nreal w.pos w.input.length + 1
  tight_object_field :
    w.state = .objectField →
      w.tape.ptr ≤ baseAt w.indexes w.nreal w.pos w.input.length + 1
  object_field_pos :
    w.state = .objectField → w.pos ≤ w.nreal
  first_sentinel_ptr :
    w.state = .arrayContinue → w.pos = w.nreal →
      w.tape.ptr ≤ w.input.length + 2
  first_sentinel_object_ptr :
    w.state = .objectContinue → w.pos = w.nreal →
      w.tape.ptr ≤ w.input.length + 2
  scope_pad_ptr :
    w.state = .scopeEnd → w.nreal ≤ w.pos → w.pos ≤ w.nreal + 1 →
      w.tape.ptr ≤ w.input.length + 3
  late_array_ptr :
    w.state = .arrayContinue → w.nreal + 1 < w.pos →
      w.tape.ptr ≤ w.input.length + 4
  late_object_ptr :
    w.state = .objectContinue → w.nreal + 1 < w.pos →
      w.tape.ptr ≤ w.input.length + 4
  begin_pos :
    (w.state = .arrayBegin ∨ w.state = .objectBegin) → w.pos < w.nreal
  depth_pos :
    (w.state = .arrayValue ∨ w.state = .objectField ∨
      w.state = .arrayContinue ∨ w.state = .objectContinue ∨
      w.state = .scopeEnd) → 0 < w.depth
  value_pos :
    (w.state = .arrayValue ∨ w.state = .objectField) → w.pos ≤ w.nreal + 1
  pos_pos : 1 ≤ w.pos
  array_cont_pos : w.state = .arrayContinue → w.pos ≤ w.nreal + 2
  object_cont_pos : w.state = .objectContinue → w.pos ≤ w.nreal + 2
  array_cont_pad : w.state = .arrayContinue → w.pos = w.nreal + 1 → w.pad ≠ 0x2C
  object_cont_pad :
    w.state = .objectContinue → w.pos = w.nreal + 1 → w.pad ≠ 0x2C
  array_value_ne : w.state = .arrayValue → w.pos ≠ w.nreal
  array_value_pad : w.state = .arrayValue → w.nreal < w.pos → w.pad = 0x2C
  first_byte :
    w.input.getD 0 0 ≠ 0x5D ∧ w.input.getD 0 0 ≠ 0x7D
  first_comma : w.input.getD 0 0 ≠ 0x2C
  last_token :
    0 < w.nreal →
      readIndex w.input w.pad (w.indexes.getD (w.nreal - 1) 0) = 0x5D ∨
      readIndex w.input w.pad (w.indexes.getD (w.nreal - 1) 0) = 0x7D
  scope_pos : w.state = .scopeEnd → w.pos ≤ w.nreal + 2
  scope_tight :
    w.state = .scopeEnd → w.pos < w.nreal →
      w.tape.ptr ≤ baseAt w.indexes w.nreal w.pos w.input.length + 2
  scope_first :
    w.state = .scopeEnd → w.pos = w.nreal →
      w.tape.ptr ≤ w.input.length + 2
  scope_array_pad :
    w.state = .scopeEnd → w.pos = w.nreal + 1 →
      listGetBool w.isArray (w.depth - 1) = true → w.pad ≠ 0x2C
  scope_pad_ne_comma :
    w.state = .scopeEnd → w.pos = w.nreal + 1 → w.pad ≠ 0x2C

theorem pot_stored_le {w : Walker} (h : Pot w) :
    w.tape.stored ≤ w.input.length + 4 := by
  have hb := indexesOk_base_le h.ok w.pos
  have hp := h.charge
  have hs := h.stored_le
  omega

theorem pot_sentinel_ptr {w : Walker} (h : Pot w)
    (hp : w.nreal ≤ w.pos) (hs : w.state ≠ .scopeEnd)
    (ha : w.state ≠ .arrayContinue) (ho : w.state ≠ .objectContinue) :
    w.tape.ptr ≤ w.input.length + 3 :=
  h.pad_ptr hp hs ha ho

theorem tape_skip_stored (t : Tape) : t.skip.stored = t.stored := rfl
theorem tape_skip_ptr (t : Tape) : t.skip.ptr = t.ptr + 1 := rfl
theorem tape_append_ptr (t : Tape) : t.append.ptr = t.ptr + 1 := rfl
theorem tape_append_stored (t : Tape) : t.append.stored = Nat.max t.stored (t.ptr + 1) := rfl

theorem stored_le_ptr_append {t : Tape} (h : t.stored ≤ t.ptr) :
    t.append.stored ≤ t.append.ptr := by
  simp [Tape.append, Tape.store]
  exact Nat.max_le.2 ⟨Nat.le_trans h (Nat.le_succ _), Nat.le_refl _⟩

theorem stored_le_ptr_skip {t : Tape} (h : t.stored ≤ t.ptr) :
    t.skip.stored ≤ t.skip.ptr := by
  simp [Tape.skip]; omega

theorem finish_get_sentinel0 (idx : List Nat) (len : Nat) :
    (finishIndexes idx len).getD idx.length 0 = len := by
  induction idx with
  | nil => simp [finishIndexes, List.getD]
  | cons x xs ih => simp [finishIndexes, List.getD, ih]

theorem finish_get_sentinel1 (idx : List Nat) (len : Nat) :
    (finishIndexes idx len).getD (idx.length + 1) 0 = len := by
  induction idx with
  | nil => simp [finishIndexes, List.getD]
  | cons x xs ih => simp [finishIndexes, List.getD, ih]

theorem stored_le_ptr_store {t : Tape} {i : Nat}
    (h : t.stored ≤ t.ptr) (hi : i < t.ptr) :
    (t.store i).stored ≤ t.ptr := by
  simp [Tape.store]
  exact Nat.max_le.2 ⟨h, Nat.succ_le_of_lt hi⟩

theorem getD_append_last_nat (idx : List Nat) (i : Nat) :
    (idx ++ [i]).getD idx.length 0 = i := by
  induction idx with
  | nil => simp [List.getD]
  | cons x xs ih => simp [List.getD, ih]

/-- Quote indexes satisfy the two-byte gap against later indexes or `limit`. -/
def QuoteGap (xs : List UInt8) (idx : List Nat) (limit : Nat) : Prop :=
  ∀ k, k < idx.length →
    xs.getD (idx.getD k 0) 0 = 0x22 →
      idx.getD k 0 + 2 ≤
        (if k + 1 < idx.length then idx.getD (k + 1) 0 else limit)

theorem quoteGap_append (xs : List UInt8) (idx : List Nat) (i limit : Nat)
    (h : QuoteGap xs idx i)
    (hgap : ∀ k < idx.length, xs.getD (idx.getD k 0) 0 = 0x22 → idx.getD k 0 + 2 ≤ i)
    (hnew : xs.getD i 0 = 0x22 → i + 2 ≤ limit) :
    QuoteGap xs (idx ++ [i]) limit := by
  intro k hk hq
  by_cases hlast : k = idx.length
  · subst hlast
    have hget := getD_append_last_nat idx i
    have hnext : ¬ idx.length + 1 < (idx ++ [i]).length := by simp
    simp [hnext, hget]
    exact hnew (by simpa [hget] using hq)
  · have hk' : k < idx.length := by
      have : k < idx.length + 1 := by simpa using hk
      omega
    have e1 : (idx ++ [i]).getD k 0 = idx.getD k 0 := getD_append_left idx [i] 0 hk'
    have hq' : xs.getD (idx.getD k 0) 0 = 0x22 := by
      change xs.getD ((idx ++ [i]).getD k 0) 0 = 0x22 at hq
      rwa [e1] at hq
    by_cases hnext : k + 1 < idx.length
    · have := h k hk' hq'
      have hnext' : k + 1 < (idx ++ [i]).length := by simp; omega
      unfold QuoteGap at this
      have e2 : (idx ++ [i]).getD (k + 1) 0 = idx.getD (k + 1) 0 :=
        getD_append_left idx [i] 0 hnext
      change (idx ++ [i]).getD k 0 + 2 ≤
        (if k + 1 < (idx ++ [i]).length then (idx ++ [i]).getD (k + 1) 0 else limit)
      rw [if_pos hnext', e1, e2]
      have := h k hk' hq'
      unfold QuoteGap at this
      rw [if_pos hnext] at this
      exact this
    · have heq : k + 1 = idx.length := by omega
      have hnext' : k + 1 < (idx ++ [i]).length := by simp; omega
      change (idx ++ [i]).getD k 0 + 2 ≤
        (if k + 1 < (idx ++ [i]).length then (idx ++ [i]).getD (k + 1) 0 else limit)
      rw [if_pos hnext']
      have e2 : (idx ++ [i]).getD (k + 1) 0 = i := by
        rw [heq]
        exact getD_append_last_nat idx i
      rw [e1, e2]
      exact hgap k hk' hq'

end TapeBound
