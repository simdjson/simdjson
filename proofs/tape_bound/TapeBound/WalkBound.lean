import TapeBound.Preserve

/-!
Preservation for the remaining `walk_document` states, then the upper bound.
-/

namespace TapeBound

theorem pot_ok {w : Walker} (h : Pot w) : IndexesOk w.input w.indexes w.nreal := h.ok
theorem pot_stored {w : Walker} (h : Pot w) : w.tape.stored ≤ w.tape.ptr := h.stored_le
theorem pot_charge {w : Walker} (h : Pot w) :
    w.tape.ptr + expecting w.state ≤
      baseAt w.indexes w.nreal w.pos w.input.length + 4 := h.charge
theorem pot_start_len {w : Walker} (h : Pot w) :
    w.startAt.length = w.maxDepth + 2 := h.start_len
theorem pot_array_len {w : Walker} (h : Pot w) :
    w.isArray.length = w.maxDepth + 2 := h.array_len
theorem pot_depth_len {w : Walker} (h : Pot w) :
    w.depth < w.startAt.length := h.depth_len
theorem pot_starts {w : Walker} (h : Pot w) :
    ∀ d, 0 < d → d ≤ w.depth → w.startAt.getD d 0 < w.tape.ptr := h.starts
theorem pot_pad {w : Walker} (h : Pot w) :
    w.nreal ≤ w.pos → w.state ≠ .scopeEnd →
      w.state ≠ .arrayContinue → w.state ≠ .objectContinue →
      w.tape.ptr ≤ w.input.length + 3 := h.pad_ptr
theorem pot_begin {w : Walker} (h : Pot w) :
    (w.state = .arrayBegin ∨ w.state = .objectBegin) → w.pos < w.nreal := h.begin_pos
theorem pot_depth_pos {w : Walker} (h : Pot w) :
    (w.state = .arrayValue ∨ w.state = .objectField ∨
      w.state = .arrayContinue ∨ w.state = .objectContinue ∨
      w.state = .scopeEnd) → 0 < w.depth := h.depth_pos
theorem pot_value_pos {w : Walker} (h : Pot w) :
    (w.state = .arrayValue ∨ w.state = .objectField) → w.pos ≤ w.nreal + 1 := h.value_pos
theorem pot_pos_pos {w : Walker} (h : Pot w) : 1 ≤ w.pos := h.pos_pos
theorem pot_array_cont_pos {w : Walker} (h : Pot w) :
    w.state = .arrayContinue → w.pos ≤ w.nreal + 2 := h.array_cont_pos
theorem pot_object_cont_pos {w : Walker} (h : Pot w) :
    w.state = .objectContinue → w.pos ≤ w.nreal + 2 := h.object_cont_pos
theorem pot_array_cont_pad {w : Walker} (h : Pot w) :
    w.state = .arrayContinue → w.pos = w.nreal + 1 → w.pad ≠ 0x2C := h.array_cont_pad
theorem pot_array_value_ne {w : Walker} (h : Pot w) :
    w.state = .arrayValue → w.pos ≠ w.nreal := h.array_value_ne
theorem pot_array_value_pad {w : Walker} (h : Pot w) :
    w.state = .arrayValue → w.nreal < w.pos → w.pad = 0x2C := h.array_value_pad
theorem pot_last {w : Walker} (h : Pot w) :
    0 < w.nreal →
      readIndex w.input w.pad (w.indexes.getD (w.nreal - 1) 0) = 0x5D ∨
      readIndex w.input w.pad (w.indexes.getD (w.nreal - 1) 0) = 0x7D := h.last_token

theorem done_bound {w : Walker} (h : Pot w) :
    w.tape.stored ≤ w.input.length + 5 := by
  have := pot_stored_le h
  omega

theorem indexes_length {w : Walker} (h : Pot w) :
    w.indexes.length = w.nreal + 3 := by
  have hok := pot_ok h
  rw [hok.indexes_eq, hok.nreal_eq]
  exact finish_indexes_length _ _

theorem getD_append_right_nat (xs ys : List Nat) (i : Nat) :
    (xs ++ ys).getD (xs.length + i) 0 = ys.getD i 0 := by
  induction xs with
  | nil => simp
  | cons x xs ih =>
    simp [List.getD]
    have : xs.length + 1 + i = xs.length + i + 1 := by omega
    simpa [this] using ih

theorem indexes_sentinel0 {w : Walker} (h : Pot w) :
    w.indexes.getD w.nreal 0 = w.input.length := by
  have hok := pot_ok h
  have hlen : (stage1List w.input).1.length = w.nreal := hok.nreal_eq.symm
  rw [hok.indexes_eq, ← hlen]
  exact finish_get_sentinel0 _ _

theorem indexes_sentinel1 {w : Walker} (h : Pot w) :
    w.indexes.getD (w.nreal + 1) 0 = w.input.length := by
  have hok := pot_ok h
  have hlen : (stage1List w.input).1.length = w.nreal := hok.nreal_eq.symm
  rw [hok.indexes_eq, ← hlen]
  exact finish_get_sentinel1 _ _

theorem indexes_sentinel2 {w : Walker} (h : Pot w) :
    w.indexes.getD (w.nreal + 2) 0 = 0 := by
  have hok := pot_ok h
  rw [hok.indexes_eq, hok.nreal_eq]
  have := getD_append_right_nat (stage1List w.input).1
    [w.input.length, w.input.length, 0] 2
  simpa [finishIndexes] using this

theorem consumed_start_ge_len {w : Walker} (h : Pot w)
    (hpos : w.pos ≠ 0) (hge : w.nreal ≤ w.pos - 1) :
    w.input.length ≤ listGetNat w.indexes (w.pos - 1) ∨
      listGetNat w.indexes (w.pos - 1) = 0 := by
  have hlen := indexes_length h
  by_cases h0 : w.pos - 1 = w.nreal
  · left
    change w.input.length ≤ w.indexes.getD (w.pos - 1) 0
    rw [h0, indexes_sentinel0 h]
    exact Nat.le_refl _
  · by_cases h1 : w.pos - 1 = w.nreal + 1
    · left
      change w.input.length ≤ w.indexes.getD (w.pos - 1) 0
      rw [h1, indexes_sentinel1 h]
      exact Nat.le_refl _
    · right
      have : w.nreal + 2 ≤ w.pos - 1 := by omega
      by_cases h2 : w.pos - 1 = w.nreal + 2
      · change w.indexes.getD (w.pos - 1) 0 = 0
        rw [h2, indexes_sentinel2 h]
      · have hout : ¬ w.pos - 1 < w.indexes.length := by omega
        change w.indexes.getD (w.pos - 1) 0 = 0
        simp [List.getD, hout]

theorem numberWrites_false_of_nil {raw : List UInt8} (h : raw = []) :
    numberWrites raw = false := by
  simp [h, numberWrites]

theorem parse_ptr_le_one_of_empty {w : Walker} {b : UInt8}
    (hraw : primitiveRaw w false = []) :
    (parsePrimitive w b false).1.tape.ptr ≤ w.tape.ptr + 1 := by
  dsimp [parsePrimitive]
  simp [hraw]
  split
  · simp [Tape.append, Tape.store]
  · split
    · simp [numberWrites]
    · split
      · simp [atomOk]
      · split
        · simp [atomOk]
        · split
          · simp [atomOk]
          · simp

theorem padding_value_raw_nil {w : Walker} (h : Pot w)
    (hs : w.state = .arrayValue) (hpad : w.nreal ≤ w.pos) :
    primitiveRaw w.advance.1 false = [] := by
  have hpos := pot_value_pos h (Or.inl hs)
  have hne : w.advance.1.pos ≠ 0 := by
    have := pot_pos_pos h
    simp [Walker.advance]
  have hidx : w.input.length ≤ listGetNat w.advance.1.indexes (w.advance.1.pos - 1) := by
    simp [Walker.advance]
    have : w.pos - 1 + 1 = w.pos := by
      have := pot_pos_pos h
      omega
    -- after advance, pos-1 = old pos
    change w.input.length ≤ w.indexes.getD w.pos 0
    by_cases h0 : w.pos = w.nreal
    · rw [h0, indexes_sentinel0 h]
      exact Nat.le_refl _
    · have : w.pos = w.nreal + 1 := by omega
      rw [this, indexes_sentinel1 h]
      exact Nat.le_refl _
  exact primitiveRaw_of_sentinel w.advance.1 hne hidx

theorem input_nonempty_of_ok {w : Walker} (h : Pot w) : w.input ≠ [] := by
  have hok := pot_ok h
  have hn : w.nreal = (stage1List w.input).1.length := hok.nreal_eq
  have hs : (stage1List w.input).2 = none := hok.stage_ok
  intro hempty
  rw [hempty] at hs
  simp [stage1List, stage1Go] at hs

theorem peek_of_sentinel {w : Walker} (h : Pot w)
    (hp : w.pos = w.nreal ∨ w.pos = w.nreal + 1) :
    w.peek = w.pad := by
  have hne := input_nonempty_of_ok h
  have hidx : w.indexes.getD w.pos 0 = w.input.length := by
    cases hp with
    | inl h0 => rw [h0]; exact indexes_sentinel0 h
    | inr h1 => rw [h1]; exact indexes_sentinel1 h
  have hdrop : ∃ rest, w.indexes.drop w.pos = w.indexes.getD w.pos 0 :: rest := by
    have hlen := indexes_length h
    have : w.pos < w.indexes.length := by
      cases hp with
      | inl h0 => omega
      | inr h1 => omega
    refine ⟨w.indexes.drop (w.pos+1), ?_⟩
    -- drop pos = get :: drop (pos+1)
    have hget : w.indexes[w.pos]?.getD 0 = w.indexes.getD w.pos 0 := rfl
    have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos) this
    rw [hdrop]
    simp [List.getD, this]
  rcases hdrop with ⟨rest, hrest⟩
  rw [peek_drop w _ _ hrest]
  unfold readIndex
  have hlt : ¬ w.indexes[w.pos]?.getD 0 < w.input.length := by
    change ¬ w.indexes.getD w.pos 0 < w.input.length
    rw [hidx]; exact Nat.lt_irrefl _
  have heq : w.indexes[w.pos]?.getD 0 = w.input.length := hidx
  simp [hlt, heq]

theorem indexesOk_same {w : Walker} (h : Pot w)
    {input : List UInt8} {indexes : List Nat} {nreal : Nat}
    (hi : input = w.input) (hx : indexes = w.indexes) (hn : nreal = w.nreal) :
    IndexesOk input indexes nreal := by
  simpa [hi, hx, hn] using pot_ok h

theorem real_advance_base {w : Walker} (h : Pot w) (hp : w.pos < w.nreal) :
    baseAt w.indexes w.nreal w.pos w.input.length + 1 ≤
      baseAt w.indexes w.nreal (w.pos + 1) w.input.length :=
  Nat.succ_le_of_lt ((base_after_advance (pot_ok h)).2 hp)

theorem close_array_pos (w : Walker) (h : Pot w) (hs : w.state = .arrayContinue)
    (hclose : w.advance.2 == 0x5D) : w.pos ≤ w.nreal + 1 := by
  have hposle := h.array_cont_pos hs
  by_cases hle : w.pos ≤ w.nreal + 1
  · exact hle
  · have hpos : w.pos = w.nreal + 2 := by omega
    have hlen := indexes_length h
    have hidx : w.indexes.getD w.pos 0 = 0 := by
      rw [hpos]
      exact indexes_sentinel2 h
    have hne := input_nonempty_of_ok h
    have hpeek : w.peek = w.input.getD 0 0 := by
      have : w.pos < w.indexes.length := by omega
      have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos) this
      have hd : w.indexes.drop w.pos = w.indexes.getD w.pos 0 :: w.indexes.drop (w.pos+1) := by
        rw [hdrop]; simp [List.getD, this]
      rw [peek_drop w _ _ hd, hidx]
      have hlenpos : 0 < w.input.length := by
        cases hinput : w.input with
        | nil => simp [hinput] at hne
        | cons _ _ => simp [hinput]
      simp [readIndex, hlenpos, get]
    have hbyte : w.peek = 0x5D := by
      have : w.advance.2 = 0x5D := by simpa [beq_iff_eq] using hclose
      simpa [Walker.advance] using this
    have := h.first_byte.1
    rw [← hpeek, hbyte] at this
    exact (this rfl).elim

theorem close_array_cont (w : Walker) (h : Pot w) (hs : w.state = .arrayContinue)
    (_hclose : w.advance.2 == 0x5D) :
    Pot { w.advance.1 with
      tape := w.advance.1.tape.append.store (listGetNat w.advance.1.startAt w.advance.1.depth)
      state := .scopeEnd } := by
  let w1 := w.advance.1
  have hdepth := pot_depth_pos h (by simp [hs])
  have hcharge := pot_charge h
  simp [hs, expecting] at hcharge
  have hstored := close_stored h hdepth
  refine {
    ok := indexesOk_same h (by simp [w1, Walker.advance]) (by simp [w1, Walker.advance])
      (by simp [w1, Walker.advance])
    stored_le := by simpa [w1, Walker.advance, Tape.append, Tape.store] using hstored
    charge := by
      simp [w1, Walker.advance, expecting, Tape.append, Tape.store]
      by_cases hreal : w.pos < w.nreal
      · have hb := real_advance_base h hreal
        omega
      · have hle : w.pos ≤ w.nreal + 1 := by
          -- filled by the caller once close-position is known
          exact close_array_pos w h hs _hclose
        have hptr := h.close_ptr_bound hs (by omega) hle
        have hbase : baseAt w.indexes w.nreal (w.pos+1) w.input.length = w.input.length := by
          simp [baseAt]; omega
        omega
    start_len := by simpa [w1, Walker.advance] using pot_start_len h
    array_len := by simpa [w1, Walker.advance] using pot_array_len h
    depth_len := by simpa [w1, Walker.advance] using pot_depth_len h
    starts := by
      intro d hd hle
      have hle' : d ≤ w.depth := by simpa [w1, Walker.advance] using hle
      have hs' := pot_starts h d hd hle'
      change w.startAt.getD d 0 < w.tape.ptr + 1
      omega
    pad_ptr := by intro _ hsne; simp at hsne
    late_array_ptr := by intro hs'; simp at hs'
    late_object_ptr := by intro hs'; simp at hs'
    begin_pos := by intro hbeg; simp at hbeg
    depth_pos := by intro _; simpa [w1, Walker.advance] using hdepth
    value_pos := by intro hval; simp at hval
    pos_pos := by simp [w1, Walker.advance]
    array_cont_pos := by intro hs'; simp at hs'
    object_cont_pos := by intro hs'; simp at hs'
    array_cont_pad := by intro hs'; simp at hs'
    object_cont_pad := by intro hs'; simp at hs'
    array_value_ne := by intro hs'; simp at hs'
    array_value_pad := by intro hs' hlt; simp at hs'
    tight_array_begin := by intro hs'; simp at hs'
    tight_array_continue := by intro hs'; simp at hs'
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by intro hs'; simp at hs'
    tight_object_field := by intro hs'; simp at hs'
    tight_object_begin := by intro hs'; simp at hs'
    object_field_pos := by intro hs'; simp at hs'
    continue_pad_ptr := by intro hs'; simp at hs'
    close_ptr_bound := by intro hs'; simp at hs'
    first_sentinel_ptr := by intro hs'; simp at hs'
    scope_pad_ptr := by
      intro _ hge hle
      -- scopeEnd pointer after a padding close
      have hle' := close_array_pos w h hs _hclose
      by_cases hreal : w.pos < w.nreal
      · have ht := h.tight_array_continue hs hreal
        have hb := base_le_len_pred (pot_ok h) hreal
        have hptr : (w.tape.append.store (listGetNat w.startAt w.depth)).ptr = w.tape.ptr + 1 := rfl
        change w.tape.ptr + 1 ≤ w.input.length + 3
        omega
      · have hpos : w.pos = w.nreal := by
          -- the scope position is one past the closer
          have : w.pos + 1 ≤ w.nreal + 1 := by
            simpa [w1, Walker.advance] using hle
          omega
        have := h.first_sentinel_ptr hs hpos
        change w.tape.ptr + 1 ≤ w.input.length + 3
        omega
    first_byte := by simpa [w1, Walker.advance] using h.first_byte
    first_comma := by simpa [w1, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w1, Walker.advance] using pot_last h hn
    scope_pos := by
      intro _
      have := close_array_pos w h hs _hclose
      simp [w1, Walker.advance]
      omega
    scope_array_pad := by
      intro _ heq _
      have hpos : w.pos = w.nreal := by
        simp [w1, Walker.advance] at heq
        omega
      have hpeek := peek_of_sentinel h (Or.inl hpos)
      have hbyte : w.peek = 0x5D := by
        have : w.advance.2 = 0x5D := by simpa [beq_iff_eq] using _hclose
        simpa [Walker.advance] using this
      have hpad : w.pad = 0x5D := hpeek.symm.trans hbyte
      intro hcomma
      have : (0x5D : UInt8) = 0x2C := hpad.symm.trans hcomma
      cases this
    scope_pad_ne_comma := by
      intro _ heq
      have hpos : w.pos = w.nreal := by
        simp [w1, Walker.advance] at heq
        omega
      have hpeek := peek_of_sentinel h (Or.inl hpos)
      have hbyte : w.peek = 0x5D := by
        have : w.advance.2 = 0x5D := by simpa [beq_iff_eq] using _hclose
        simpa [Walker.advance] using this
      have hpad : w.pad = 0x5D := hpeek.symm.trans hbyte
      intro hcomma
      have : (0x5D : UInt8) = 0x2C := hpad.symm.trans hcomma
      cases this
    scope_tight := by
      intro _ hreal
      have hpos : w.pos + 1 < w.nreal := by
        simpa [w1, Walker.advance] using hreal
      have hold : w.pos < w.nreal := by omega
      have ht := h.tight_array_continue hs hold
      have hb := real_advance_base h hold
      change w.tape.ptr + 1 ≤
        baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 2
      omega
    scope_first := by
      intro _ heq
      have hpos : w.pos + 1 = w.nreal := by
        simpa [w1, Walker.advance] using heq
      have hold : w.pos < w.nreal := by omega
      have ht := h.tight_array_continue hs hold
      have hb := base_le_len_pred h.ok hold
      change w.tape.ptr + 1 ≤ w.input.length + 2
      omega
    first_sentinel_object_ptr := by intro hs'; simp at hs'
  }

theorem step_arrayContinue (w : Walker) (h : Pot w) (hs : w.state = .arrayContinue) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  have hcharge := pot_charge h
  simp [hs, expecting] at hcharge
  have hposle := pot_array_cont_pos h hs
  have hdepth := pot_depth_pos h (by simp [hs])
  have hne := input_nonempty_of_ok h
  unfold step
  simp [hs]
  let w1 := w.advance.1
  let c := w.advance.2
  have hw1pos : w1.pos = w.pos + 1 := rfl
  have hw1tape : w1.tape = w.tape := rfl
  by_cases hcomma : c == 0x2C
  · have hpeek : w.peek = 0x2C := by
      have : c = 0x2C := by
        simpa [beq_iff_eq] using hcomma
      simpa [c, Walker.advance] using this
    simp [hs, step, Walker.advance, hpeek]
    -- comma: next state is arrayValue
    have hpos1 : w1.pos ≤ w.nreal + 1 := by
      by_cases hge : w.nreal + 1 ≤ w.pos
      · have : w.pos = w.nreal + 1 ∨ w.nreal + 1 < w.pos := by omega
        cases this with
        | inl heq =>
          have hpad := pot_array_cont_pad h hs heq
          have hpe : w.peek = w.pad := peek_of_sentinel h (Or.inr heq)
          have : c = w.peek := rfl
          have hc : w.pad = 0x2C := by
            have : c = 0x2C := by simpa [beq_iff_eq] using hcomma
            exact hpe.symm.trans this
          exact (hpad hc).elim
        | inr hlate =>
          have hpos : w.pos = w.nreal + 2 := by omega
          have hpeek0 : w.peek = w.input.getD 0 0 := by
            have hlen := indexes_length h
            have hltpos : w.pos < w.indexes.length := by omega
            have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos) hltpos
            have hd : w.indexes.drop w.pos = 0 :: w.indexes.drop (w.pos+1) := by
              rw [hdrop]
              have hget : w.indexes[w.pos] = 0 := by
                have hg : w.indexes.getD w.pos 0 = 0 := by
                  rw [hpos]; exact indexes_sentinel2 h
                simpa [List.getD, hltpos] using hg
              simp [hget]
            rw [peek_drop w _ _ hd]
            have hlenpos : 0 < w.input.length := by
              cases hinput : w.input with
              | nil => simp [hinput] at hne
              | cons _ _ => simp [hinput]
            simp [readIndex, hlenpos, get]
          have hfirst : w.input.getD 0 0 = 0x2C := by rw [← hpeek0, hpeek]
          have hnot : w.input.getD 0 0 ≠ 0x2C := h.first_comma
          exact (hnot hfirst).elim
      · omega
    -- potential after moving to arrayValue
    have hpot' : Pot { w1 with state := .arrayValue } := {
      ok := indexesOk_same h (by simp [w1, Walker.advance]) (by simp [w1, Walker.advance])
        (by simp [w1, Walker.advance])
      stored_le := by simpa [w1, hw1tape] using pot_stored h
      charge := by
        simp [w1, hw1tape, expecting, Walker.advance]
        by_cases hreal : w.pos < w.nreal
        · have hb := real_advance_base h hreal
          have hbase : baseAt w1.indexes w1.nreal w1.pos w1.input.length =
              baseAt w.indexes w.nreal (w.pos+1) w.input.length := by
            simp [w1, Walker.advance]
          omega
        · have hptr : w.tape.ptr ≤ w.input.length + 3 := by
            have hle : w.pos ≤ w.nreal + 1 := by
              have := hpos1
              simp [w1, Walker.advance] at this
              omega
            have := h.continue_pad_ptr (Or.inl hs) (by omega) hle
            omega
          have hbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length = w.input.length := by
            have hn : ¬ w.pos + 1 < w.nreal := by omega
            simp [baseAt, hn]
          rw [hbase]
          omega
      start_len := by simpa [w1, Walker.advance] using pot_start_len h
      array_len := by simpa [w1, Walker.advance] using pot_array_len h
      depth_len := by simpa [w1, Walker.advance] using pot_depth_len h
      starts := by
        intro d hd hle
        simpa [w1, Walker.advance] using pot_starts h d hd hle
      pad_ptr := by
        intro hge _ _ _
        simp [w1, Walker.advance] at hge ⊢
        by_cases hreal : w.pos < w.nreal
        · have hb := base_le_len_pred (pot_ok h) hreal
          have hch := hcharge
          omega
        · have hle : w.pos ≤ w.nreal + 1 := by
            have := hpos1
            simp [w1, Walker.advance] at this
            omega
          have := h.continue_pad_ptr (Or.inl hs) (by omega) hle
          omega
      late_array_ptr := by intro hs'; simp at hs'
      late_object_ptr := by intro hs'; simp at hs'
      begin_pos := by intro hbeg; simp at hbeg
      depth_pos := by intro _; simpa [w1, Walker.advance] using hdepth
      value_pos := by intro _; simpa [w1, Walker.advance] using hpos1
      pos_pos := by simp [w1, Walker.advance]
      array_cont_pos := by intro hs'; simp at hs'
      object_cont_pos := by intro hs'; simp at hs'
      array_cont_pad := by intro hs'; simp at hs'
      object_cont_pad := by intro hs'; simp at hs'
      array_value_ne := by
        intro _ heq
        have hlast := pot_last h
        simp [w1, Walker.advance] at heq
        by_cases hlt : w.pos + 1 < w.nreal
        · omega
        · by_cases heqn : w.pos + 1 = w.nreal
          · have hn : 0 < w.nreal := by omega
            have := hlast hn
            have hidx : w.indexes.getD (w.nreal - 1) 0 = w.indexes.getD w.pos 0 := by
              congr 1; omega
            have hread : w.peek = readIndex w.input w.pad (w.indexes.getD w.pos 0) := by
              have hlen := indexes_length h
              have : w.pos < w.indexes.length := by omega
              have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos) this
              have : w.indexes.drop w.pos = w.indexes.getD w.pos 0 :: w.indexes.drop (w.pos+1) := by
                rw [hdrop]; simp [List.getD, this]
              exact peek_drop w _ _ this
            have hcommaLast : readIndex w.input w.pad (w.indexes.getD (w.nreal - 1) 0) = 0x2C := by
              rw [hidx, ← hread, hpeek]
            cases this with
            | inl h5 =>
              have : (0x5D : UInt8) = 0x2C := h5.symm.trans hcommaLast
              cases this
            | inr h7 =>
              have : (0x7D : UInt8) = 0x2C := h7.symm.trans hcommaLast
              cases this
          · omega
      array_value_pad := by
        intro _ hlt
        by_cases hreal : w.pos < w.nreal
        · simp [w1, Walker.advance] at hlt
          omega
        · have hpe : w.peek = w.pad := by
            have : w.pos = w.nreal ∨ w.pos = w.nreal + 1 := by
              have := hposle
              omega
            exact peek_of_sentinel h this
          have : w.peek = 0x2C := hpeek
          rw [hpe] at this
          exact this
      tight_array_begin := by intro hs'; simp at hs'
      tight_array_continue := by intro hs'; simp at hs'
      tight_array_value := by
        intro _ hreal
        -- comma case enters arrayValue; tight bound proved from the continue bound
        by_cases hr : w.pos < w.nreal
        · have ht := h.tight_array_continue hs hr
          have hb := real_advance_base h hr
          simp [w1, Walker.advance]
          omega
        · -- padding advance cannot land back on a real token
          simp [w1, Walker.advance] at hreal
          omega
      tight_object_continue := by intro hs'; simp at hs'
      tight_object_field := by intro hs'; simp at hs'
      tight_object_begin := by intro hs'; simp at hs'
      object_field_pos := by intro hs'; simp at hs'
      continue_pad_ptr := by intro hs'; simp at hs'
      close_ptr_bound := by intro hs'; simp at hs'
      first_sentinel_ptr := by intro hs'; simp at hs'
      scope_pad_ptr := by intro hs'; simp at hs'
      first_byte := by simpa [w1, Walker.advance] using h.first_byte
      first_comma := by simpa [w1, Walker.advance] using h.first_comma
      last_token := by intro hn; simpa [w1, Walker.advance] using pot_last h hn
      scope_pos := by intro hs'; simp at hs'
      scope_array_pad := by intro hs'; simp at hs'
      scope_pad_ne_comma := by intro hs'; simp at hs'
      scope_tight := by intro hs'; simp at hs'
      scope_first := by intro hs'; simp at hs'
      first_sentinel_object_ptr := by intro hs'; simp at hs'
      }
    simpa [w1, Walker.advance] using hpot'
  · have hpeek_ne : w.peek ≠ 0x2C := by
      intro heq
      have : (c == 0x2C) = true := by
        simp [c, Walker.advance, heq]
      exact hcomma this
    by_cases hclose : c == 0x5D
    · have hpeek : w.peek = 0x5D := by
        have : c = 0x5D := by simpa [beq_iff_eq] using hclose
        simpa [c, Walker.advance] using this
      simp [hs, step, Walker.advance, hpeek]
      exact close_array_cont w h hs hclose
    · have hpeek_ne2 : w.peek ≠ 0x5D := by
        intro heq
        have : (c == 0x5D) = true := by simp [c, Walker.advance, heq]
        exact hclose this
      simp [hs, step, Walker.advance, hpeek_ne, hpeek_ne2]
      exact done_bound h


end TapeBound
