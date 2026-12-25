import TapeBound.WalkBound

/-!
Shared exits and the remaining walker states.
-/

namespace TapeBound

theorem parse_comma_fails (w : Walker) :
    parsePrimitive w 0x2C false = (w, false) := by
  simp [parsePrimitive, isDigit]

theorem step_arrayValue_padding (w : Walker) (h : Pot w) (hs : w.state = .arrayValue)
    (hpad : w.nreal ≤ w.pos) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  have hpos : w.pos = w.nreal + 1 := by
    have := h.value_pos (Or.inl hs)
    have := h.array_value_ne hs
    omega
  have hpadc := h.array_value_pad hs (by omega)
  have hpeek : w.peek = 0x2C := by
    have := peek_of_sentinel h (Or.inr hpos)
    rw [this, hpadc]
  simp [step, hs, Walker.advance, hpeek, parse_comma_fails]
  have := pot_stored_le h
  omega

theorem peek_in_range {w : Walker} (h : Pot w) (hp : w.pos < w.indexes.length) :
    w.peek = readIndex w.input w.pad (w.indexes.getD w.pos 0) := by
  have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos) hp
  have hd : w.indexes.drop w.pos =
      w.indexes.getD w.pos 0 :: w.indexes.drop (w.pos + 1) := by
    rw [hdrop]
    simp [List.getD, hp]
  exact peek_drop w _ _ hd

theorem peek_real {w : Walker} (h : Pot w) (hp : w.pos < w.nreal) :
    w.peek = w.input.getD (w.indexes.getD w.pos 0) 0 := by
  have hlen := indexes_length h
  have hp' : w.pos < w.indexes.length := by omega
  rw [peek_in_range h hp']
  have hidx : w.indexes.getD w.pos 0 < w.input.length :=
    indexesOk_real_lt h.ok hp
  have hlt : w.indexes[w.pos]?.getD 0 < w.input.length := hidx
  simp [readIndex, hlt, get]

theorem parse_ptr_le {w : Walker} (b : UInt8) :
    (parsePrimitive w b false).1.tape.ptr ≤ w.tape.ptr + 2 := by
  have := parsePrimitive_ptr w b false
  omega

theorem parse_stored_le {w : Walker} (b : UInt8)
    (hst : w.tape.stored ≤ w.tape.ptr) :
    (parsePrimitive w b false).1.tape.stored ≤
      (parsePrimitive w b false).1.tape.ptr :=
  parsePrimitive_stored w b false hst

theorem arrayValue_after_advance_ptr {w : Walker} (h : Pot w)
    (hs : w.state = .arrayValue) (hreal : w.pos < w.nreal) :
    w.tape.ptr ≤ baseAt w.indexes w.nreal (w.pos + 1) w.input.length := by
  have ht := h.tight_array_value hs hreal
  have hb := real_advance_base h hreal
  omega


theorem last_real_is_close {w : Walker} (h : Pot w) (hn : 0 < w.nreal) :
    w.input.getD (w.indexes.getD (w.nreal - 1) 0) 0 = 0x5D ∨
    w.input.getD (w.indexes.getD (w.nreal - 1) 0) 0 = 0x7D := by
  have hlast := h.last_token hn
  have hidx : w.indexes.getD (w.nreal - 1) 0 < w.input.length :=
    indexesOk_real_lt h.ok (by omega)
  have hread : readIndex w.input w.pad (w.indexes.getD (w.nreal - 1) 0) =
      w.input.getD (w.indexes.getD (w.nreal - 1) 0) 0 := by
    have hlt : w.indexes[w.nreal - 1]?.getD 0 < w.input.length := hidx
    simp [readIndex, hlt, get]
  cases hlast with
  | inl h5 =>
    left
    rw [← hread, h5]
  | inr h7 =>
    right
    rw [← hread, h7]

theorem open_advance_lt_nreal {w : Walker} (h : Pot w) (hp : w.pos < w.nreal)
    (hopen : w.peek = 0x5B ∨ w.peek = 0x7B) :
    w.pos + 1 < w.nreal := by
  by_cases hlt : w.pos + 1 < w.nreal
  · exact hlt
  · have heq : w.pos + 1 = w.nreal := by omega
    have hn : 0 < w.nreal := by omega
    have hbyte := peek_real h hp
    have hlast := last_real_is_close h hn
    have hidx : w.indexes.getD (w.nreal - 1) 0 = w.indexes.getD w.pos 0 := by
      congr 1
      omega
    rw [hbyte] at hopen
    rw [← hidx] at hopen
    cases hlast with
    | inl h5 =>
      cases hopen with
      | inl hb =>
        have : (0x5D : UInt8) = 0x5B := h5.symm.trans hb
        cases this
      | inr hb =>
        have : (0x5D : UInt8) = 0x7B := h5.symm.trans hb
        cases this
    | inr h7 =>
      cases hopen with
      | inl hb =>
        have : (0x7D : UInt8) = 0x5B := h7.symm.trans hb
        cases this
      | inr hb =>
        have : (0x7D : UInt8) = 0x7B := h7.symm.trans hb
        cases this


theorem pot_arrayBegin_after_open (w : Walker) (h : Pot w)
    (hs : w.state = .arrayValue) (hreal : w.pos < w.nreal)
    (hopen : w.peek = 0x5B) :
    Pot { w.advance.1 with state := .arrayBegin } := by
  let w1 := w.advance.1
  have hnext : w.pos + 1 < w.nreal :=
    open_advance_lt_nreal h hreal (Or.inl hopen)
  have hptr := arrayValue_after_advance_ptr h hs hreal
  have hdepth := h.depth_pos (Or.inl hs)
  refine {
    ok := indexesOk_same h (by simp [w1, Walker.advance]) (by simp [w1, Walker.advance])
      (by simp [w1, Walker.advance])
    stored_le := by simpa [w1, Walker.advance] using h.stored_le
    charge := by
      simp [w1, Walker.advance, expecting]
      have hbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length =
          baseAt w1.indexes w1.nreal w1.pos w1.input.length := by
        simp [w1, Walker.advance]
      omega
    start_len := by simpa [w1, Walker.advance] using h.start_len
    array_len := by simpa [w1, Walker.advance] using h.array_len
    depth_len := by simpa [w1, Walker.advance] using h.depth_len
    starts := by
      intro d hd hle
      simpa [w1, Walker.advance] using h.starts d hd hle
    pad_ptr := by
      intro hge _ _ _
      simp [w1, Walker.advance] at hge
      omega
    late_array_ptr := by intro hs'; simp at hs'
    late_object_ptr := by intro hs'; simp at hs'
    begin_pos := by
      intro _
      simp [w1, Walker.advance]
      exact hnext
    depth_pos := by intro hst; simp at hst
    value_pos := by intro hst; simp at hst
    pos_pos := by simp [w1, Walker.advance]
    array_cont_pos := by intro hs'; simp at hs'
    object_cont_pos := by intro hs'; simp at hs'
    array_cont_pad := by intro hs'; simp at hs'
    object_cont_pad := by intro hs'; simp at hs'
    array_value_ne := by intro hs'; simp at hs'
    array_value_pad := by intro hs' hlt; simp at hs'
    tight_array_begin := by
      intro _
      have hbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length =
          baseAt w1.indexes w1.nreal w1.pos w1.input.length := by
        simp [w1, Walker.advance]
      simpa [w1, Walker.advance, hbase] using hptr
    tight_array_continue := by intro hs'; simp at hs'
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by intro hs'; simp at hs'
    tight_object_field := by intro hs'; simp at hs'
    tight_object_begin := by
      intro _
      have hbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length =
          baseAt w1.indexes w1.nreal w1.pos w1.input.length := by
        simp [w1, Walker.advance]
      have : w.tape.ptr ≤ baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 := by
        omega
      simpa [w1, Walker.advance, hbase] using this
    object_field_pos := by intro hs'; simp at hs'
    continue_pad_ptr := by intro hs'; simp at hs'
    close_ptr_bound := by intro hs'; simp at hs'
    first_sentinel_ptr := by intro hs'; simp at hs'
    scope_pad_ptr := by intro hs'; simp at hs'
    first_byte := by simpa [w1, Walker.advance] using h.first_byte
    first_comma := by simpa [w1, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w1, Walker.advance] using h.last_token hn
    scope_pos := by intro hs'; simp at hs'
    scope_array_pad := by intro hs'; simp at hs'
    scope_pad_ne_comma := by intro hs'; simp at hs'
    scope_tight := by intro hs'; simp at hs'
    scope_first := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by intro hs'; simp at hs'
  }


theorem pot_arrayContinue_after_value (w : Walker) (h : Pot w)
    (hs : w.state = .arrayValue) (hreal : w.pos < w.nreal)
    (w2 : Walker)
    (hfields : w2.input = w.input ∧ w2.indexes = w.indexes ∧ w2.nreal = w.nreal ∧
      w2.pos = w.pos + 1 ∧ w2.depth = w.depth ∧ w2.startAt = w.startAt ∧
      w2.isArray = w.isArray ∧ w2.maxDepth = w.maxDepth ∧ w2.pad = w.pad)
    (hptr : w2.tape.ptr ≤ w.tape.ptr + 2)
    (hptrge : w.tape.ptr ≤ w2.tape.ptr)
    (hst : w2.tape.stored ≤ w2.tape.ptr)
    (hstate : w2.state = .arrayContinue) :
    Pot w2 := by
  have hbaseptr := arrayValue_after_advance_ptr h hs hreal
  have hnextbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length =
      baseAt w2.indexes w2.nreal w2.pos w2.input.length := by
    simp [hfields]
  have hdepth := h.depth_pos (Or.inl hs)
  have hpos2 : w2.pos ≤ w.nreal := by
    have := hfields.2.2.2.1
    omega
  refine {
    ok := by
      simpa [hfields.1, hfields.2.1, hfields.2.2.1] using h.ok
    stored_le := hst
    charge := by
      simp [hstate, expecting]
      omega
    start_len := by simpa [hfields] using h.start_len
    array_len := by simpa [hfields] using h.array_len
    depth_len := by simpa [hfields] using h.depth_len
    starts := by
      intro d hd hle
      have := h.starts d hd (by simpa [hfields] using hle)
      simpa [hfields] using Nat.lt_of_lt_of_le this hptrge
    pad_ptr := by
      intro _ hsne ha ho
      simp [hstate] at ha
    late_array_ptr := by
      intro _ hlate
      simp [hfields] at hlate
      omega
    late_object_ptr := by intro hs'; simp [hstate] at hs'
    begin_pos := by intro hbeg; simp [hstate] at hbeg
    depth_pos := by intro _; simpa [hfields] using hdepth
    value_pos := by intro hval; simp [hstate] at hval
    pos_pos := by simp [hfields]
    array_cont_pos := by
      intro _
      simp [hfields]
      omega
    object_cont_pos := by intro hs'; simp [hstate] at hs'
    array_cont_pad := by
      intro _ heq
      -- a real value cannot be followed immediately by the second sentinel
      simp [hfields] at heq
      omega
    object_cont_pad := by intro hs'; simp [hstate] at hs'
    array_value_ne := by intro hs'; simp [hstate] at hs'
    array_value_pad := by intro hs' hlt; simp [hstate] at hs'
    tight_array_begin := by intro hs'; simp [hstate] at hs'
    tight_array_continue := by
      intro _ hlt
      have : w2.tape.ptr ≤ baseAt w2.indexes w2.nreal w2.pos w2.input.length + 2 := by
        omega
      exact this
    tight_array_value := by intro hs'; simp [hstate] at hs'
    tight_object_continue := by intro hs'; simp [hstate] at hs'
    tight_object_field := by intro hs'; simp [hstate] at hs'
    tight_object_begin := by intro hs'; simp [hstate] at hs'
    object_field_pos := by intro hs'; simp [hstate] at hs'
    continue_pad_ptr := by
      intro _ hge hle
      -- after a real value, the next position is at most nreal
      have hpos : w2.pos ≤ w.nreal := hpos2
      have heq : w2.pos = w.nreal := by omega
      have hbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length = w.input.length := by
        have : w.pos + 1 = w.nreal := by simpa [hfields] using heq
        simp [baseAt, this]
      have : w2.tape.ptr ≤ w.input.length + 2 := by omega
      have hlen : w2.input.length = w.input.length := by simp [hfields]
      omega
    close_ptr_bound := by
      intro _ hge hle
      have heq : w2.pos = w.nreal := by
        simp [hfields] at hge hle
        omega
      have hbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length = w.input.length := by
        have : w.pos + 1 = w.nreal := by simpa [hfields] using heq
        simp [baseAt, this]
      have : w2.tape.ptr ≤ w.input.length + 2 := by omega
      have hlen : w2.input.length = w.input.length := by simp [hfields]
      omega
    first_sentinel_ptr := by
      intro _ heq
      have hbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length = w.input.length := by
        have : w.pos + 1 = w.nreal := by simpa [hfields] using heq
        simp [baseAt, this]
      have hlen : w2.input.length = w.input.length := by simp [hfields]
      omega
    scope_pad_ptr := by intro hs'; simp [hstate] at hs'
    first_byte := by simpa [hfields.1] using h.first_byte
    first_comma := by simpa [hfields.1] using h.first_comma
    last_token := by
      intro hn
      have hn' : 0 < w.nreal := by simpa [hfields.2.2.1] using hn
      simpa [hfields.1, hfields.2.1, hfields.2.2.1, hfields.2.2.2.2.2.2.2.2] using h.last_token hn'
    scope_pos := by intro hs'; simp [hstate] at hs'
    scope_array_pad := by intro hs'; simp [hstate] at hs'
    scope_pad_ne_comma := by intro hs'; simp [hstate] at hs'
    scope_tight := by intro hs'; simp [hstate] at hs'
    scope_first := by intro hs'; simp [hstate] at hs'
    first_sentinel_object_ptr := by intro hs'; simp [hstate] at hs'
  }




theorem parse_fields (w : Walker) (b : UInt8) :
    (parsePrimitive w b false).1.input = w.input ∧
    (parsePrimitive w b false).1.indexes = w.indexes ∧
    (parsePrimitive w b false).1.nreal = w.nreal ∧
    (parsePrimitive w b false).1.pos = w.pos ∧
    (parsePrimitive w b false).1.depth = w.depth ∧
    (parsePrimitive w b false).1.startAt = w.startAt ∧
    (parsePrimitive w b false).1.isArray = w.isArray ∧
    (parsePrimitive w b false).1.maxDepth = w.maxDepth ∧
    (parsePrimitive w b false).1.pad = w.pad := by
  have := parsePrimitive_same_fields w b false
  refine ⟨this.1, this.2.1, this.2.2.1, this.2.2.2.1, this.2.2.2.2.1,
    this.2.2.2.2.2.1, this.2.2.2.2.2.2.1, this.2.2.2.2.2.2.2, ?_⟩
  dsimp [parsePrimitive, primitiveRaw]
  split <;> try split <;> try split <;> try split <;> try split <;> try split <;> try split <;> try split
  all_goals simp

theorem parse_ptr_ge (w : Walker) (b : UInt8) :
    w.tape.ptr ≤ (parsePrimitive w b false).1.tape.ptr := by
  have := parsePrimitive_ptr w b false
  omega

theorem pot_objectBegin_after_open (w : Walker) (h : Pot w)
    (hs : w.state = .arrayValue) (hreal : w.pos < w.nreal)
    (hopen : w.peek = 0x7B) :
    Pot { w.advance.1 with state := .objectBegin } := by
  let w1 := w.advance.1
  have hnext : w.pos + 1 < w.nreal :=
    open_advance_lt_nreal h hreal (Or.inr hopen)
  have hptr := arrayValue_after_advance_ptr h hs hreal
  have hdepth := h.depth_pos (Or.inl hs)
  refine {
    ok := indexesOk_same h (by simp [w1, Walker.advance]) (by simp [w1, Walker.advance])
      (by simp [w1, Walker.advance])
    stored_le := by simpa [w1, Walker.advance] using h.stored_le
    charge := by
      simp [w1, Walker.advance, expecting]
      have hbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length =
          baseAt w1.indexes w1.nreal w1.pos w1.input.length := by
        simp [w1, Walker.advance]
      omega
    start_len := by simpa [w1, Walker.advance] using h.start_len
    array_len := by simpa [w1, Walker.advance] using h.array_len
    depth_len := by simpa [w1, Walker.advance] using h.depth_len
    starts := by
      intro d hd hle
      simpa [w1, Walker.advance] using h.starts d hd hle
    pad_ptr := by
      intro hge _ _ _
      simp [w1, Walker.advance] at hge
      omega
    late_array_ptr := by intro hs'; simp at hs'
    late_object_ptr := by intro hs'; simp at hs'
    begin_pos := by
      intro _
      simp [w1, Walker.advance]
      exact hnext
    depth_pos := by intro hst; simp at hst
    value_pos := by intro hst; simp at hst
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
    tight_object_begin := by
      intro _
      have hbase : baseAt w.indexes w.nreal (w.pos + 1) w.input.length =
          baseAt w1.indexes w1.nreal w1.pos w1.input.length := by
        simp [w1, Walker.advance]
      have : w.tape.ptr ≤ baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 := by
        omega
      simpa [w1, Walker.advance, hbase] using this
    object_field_pos := by intro hs'; simp at hs'
    continue_pad_ptr := by intro hs'; simp at hs'
    close_ptr_bound := by intro hs'; simp at hs'
    first_sentinel_ptr := by intro hs'; simp at hs'
    scope_pad_ptr := by intro hs'; simp at hs'
    first_byte := by simpa [w1, Walker.advance] using h.first_byte
    first_comma := by simpa [w1, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w1, Walker.advance] using h.last_token hn
    scope_pos := by intro hs'; simp at hs'
    scope_array_pad := by intro hs'; simp at hs'
    scope_pad_ne_comma := by intro hs'; simp at hs'
    scope_tight := by intro hs'; simp at hs'
    scope_first := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by intro hs'; simp at hs'
  }



theorem empty_array_pot (w : Walker) (h : Pot w) (hs : w.state = .arrayValue)
    (hreal : w.pos < w.nreal) (hopa : w.peek = 0x5B)
    (hempty : w.advance.1.peek = 0x5D) :
    Pot { w.advance.1.advance.1 with
      tape := w.advance.1.advance.1.tape.append.append
      state := .arrayContinue } := by
  let w2 := w.advance.1.advance.1
  have hptr0 := arrayValue_after_advance_ptr h hs hreal
  have hdepth := h.depth_pos (Or.inl hs)
  have hpos2 : w2.pos = w.pos + 2 := by simp [w2, Walker.advance]
  refine {
    ok := indexesOk_same h (by simp [w2, Walker.advance]) (by simp [w2, Walker.advance])
      (by simp [w2, Walker.advance])
    stored_le := by
      have h1 := stored_le_ptr_append h.stored_le
      have h2 := stored_le_ptr_append h1
      simpa [w2, Walker.advance, Tape.append] using h2
    charge := by
      simp [w2, Walker.advance, expecting, Tape.append, Tape.store]
      change w.tape.ptr ≤
        baseAt w.indexes w.nreal (w.pos + 1 + 1) w.input.length + 2
      have hb := real_advance_base h hreal
      have hnext : w.pos + 1 < w.nreal :=
        open_advance_lt_nreal h hreal (Or.inl hopa)
      have hb2 : baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 ≤
          baseAt w.indexes w.nreal (w.pos + 2) w.input.length :=
        Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      rw [hadd]
      omega
    start_len := by simpa [w2, Walker.advance] using h.start_len
    array_len := by simpa [w2, Walker.advance] using h.array_len
    depth_len := by simpa [w2, Walker.advance] using h.depth_len
    starts := by
      intro d hd hle
      have := h.starts d hd (by simpa [w2, Walker.advance] using hle)
      change w.startAt.getD d 0 < w.tape.ptr + 2
      omega
    pad_ptr := by intro _ hsne ha ho; simp at ha
    late_array_ptr := by
      intro _ hlate
      simp [w2, Walker.advance] at hlate
      omega
    late_object_ptr := by intro hs'; simp at hs'
    begin_pos := by intro hbeg; simp at hbeg
    depth_pos := by intro _; simpa [w2, Walker.advance] using hdepth
    value_pos := by intro hval; simp at hval
    pos_pos := by simp [w2, Walker.advance]
    array_cont_pos := by
      intro _
      simp [w2, Walker.advance]
      have := open_advance_lt_nreal h hreal (Or.inl hopa)
      omega
    object_cont_pos := by intro hs'; simp at hs'
    array_cont_pad := by
      intro _ heq
      simp [w2, Walker.advance] at heq
      have hpos1 : w.pos + 1 = w.nreal := by omega
      have hs1 : w.advance.1.peek = w.pad := by
        have hidx : w.indexes.getD (w.pos + 1) 0 = w.input.length := by
          rw [hpos1]
          exact indexes_sentinel0 h
        have hdrop : w.indexes.drop (w.pos + 1) =
            w.indexes.getD (w.pos + 1) 0 :: w.indexes.drop (w.pos + 2) := by
          have hlt : w.pos + 1 < w.indexes.length := by
            have := indexes_length h
            omega
          have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos + 1) hlt
          rw [hdrop]
          simp [List.getD, hlt]
        have := peek_drop w.advance.1 _ _ (by simpa [Walker.advance] using hdrop)
        rw [this]
        unfold readIndex
        have hnot : ¬ w.indexes[w.pos + 1]?.getD 0 < w.input.length := by
          change ¬ w.indexes.getD (w.pos + 1) 0 < w.input.length
          rw [hidx]
          exact Nat.lt_irrefl _
        have heqidx : w.indexes[w.pos + 1]?.getD 0 = w.input.length := hidx
        have hin : w.advance.1.input = w.input := by simp [Walker.advance]
        have hpad : w.advance.1.pad = w.pad := by simp [Walker.advance]
        simp [hin, hpad, hnot, heqidx]
      rw [hempty] at hs1
      intro hcomma
      have hpad : w.pad = 0x5D := hs1.symm
      have : (0x5D : UInt8) = 0x2C := hpad.symm.trans hcomma
      cases this
    object_cont_pad := by intro hs'; simp at hs'
    array_value_ne := by intro hs'; simp at hs'
    array_value_pad := by intro hs' hlt; simp at hs'
    tight_array_begin := by intro hs'; simp at hs'
    tight_array_continue := by
      intro _ hlt
      simp [w2, Walker.advance, Tape.append, Tape.store]
      change w.tape.ptr ≤
        baseAt w.indexes w.nreal (w.pos + 1 + 1) w.input.length
      have hb := real_advance_base h hreal
      have hnext : w.pos + 1 < w.nreal :=
        open_advance_lt_nreal h hreal (Or.inl hopa)
      have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      rw [hadd]
      have hstep : w.tape.ptr ≤
          baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 :=
        Nat.le_trans hptr0 (Nat.le_succ _)
      exact Nat.le_trans hstep hb2
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by intro hs'; simp at hs'
    tight_object_field := by intro hs'; simp at hs'
    tight_object_begin := by intro hs'; simp at hs'
    object_field_pos := by intro hs'; simp at hs'
    continue_pad_ptr := by
      intro _ hge hle
      simp [w2, Walker.advance, Tape.append, Tape.store]
      change w.tape.ptr ≤ w.input.length + 1
      have hb := indexesOk_base_le h.ok (w.pos + 1)
      omega
    close_ptr_bound := by
      intro _ hge hle
      simp [w2, Walker.advance, Tape.append, Tape.store]
      change w.tape.ptr ≤ w.input.length + 1
      have hb := indexesOk_base_le h.ok (w.pos + 1)
      omega
    first_sentinel_ptr := by
      intro _ heq
      simp [w2, Walker.advance, Tape.append, Tape.store] at heq ⊢
      have hnext := open_advance_lt_nreal h hreal (Or.inl hopa)
      have hb := indexesOk_base_le h.ok (w.pos + 1)
      omega
    scope_pad_ptr := by intro hs'; simp at hs'
    first_byte := by simpa [w2, Walker.advance] using h.first_byte
    first_comma := by simpa [w2, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w2, Walker.advance] using h.last_token hn
    scope_pos := by intro hs'; simp at hs'
    scope_array_pad := by intro hs'; simp at hs'
    scope_pad_ne_comma := by intro hs'; simp at hs'
    scope_tight := by intro hs'; simp at hs'
    scope_first := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by intro hs'; simp at hs'
  }

theorem empty_object_pot (w : Walker) (h : Pot w) (hs : w.state = .arrayValue)
    (hreal : w.pos < w.nreal) (hopa : w.peek = 0x7B)
    (hempty : w.advance.1.peek = 0x7D) :
    Pot { w.advance.1.advance.1 with
      tape := w.advance.1.advance.1.tape.append.append
      state := .arrayContinue } := by
  let w2 := w.advance.1.advance.1
  have hptr0 := arrayValue_after_advance_ptr h hs hreal
  have hdepth := h.depth_pos (Or.inl hs)
  have hnext : w.pos + 1 < w.nreal :=
    open_advance_lt_nreal h hreal (Or.inr hopa)
  refine {
    ok := indexesOk_same h (by simp [w2, Walker.advance]) (by simp [w2, Walker.advance])
      (by simp [w2, Walker.advance])
    stored_le := by
      have h1 := stored_le_ptr_append h.stored_le
      have h2 := stored_le_ptr_append h1
      simpa [w2, Walker.advance, Tape.append] using h2
    charge := by
      simp [w2, Walker.advance, expecting, Tape.append, Tape.store]
      change w.tape.ptr ≤
        baseAt w.indexes w.nreal (w.pos + 1 + 1) w.input.length + 2
      have hb := real_advance_base h hreal
      have hb2 : baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 ≤
          baseAt w.indexes w.nreal (w.pos + 2) w.input.length :=
        Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      rw [hadd]
      omega
    start_len := by simpa [w2, Walker.advance] using h.start_len
    array_len := by simpa [w2, Walker.advance] using h.array_len
    depth_len := by simpa [w2, Walker.advance] using h.depth_len
    starts := by
      intro d hd hle
      have := h.starts d hd (by simpa [w2, Walker.advance] using hle)
      change w.startAt.getD d 0 < w.tape.ptr + 2
      omega
    pad_ptr := by intro _ hsne ha ho; simp at ha
    late_array_ptr := by
      intro _ hlate
      simp [w2, Walker.advance] at hlate
      omega
    late_object_ptr := by intro hs'; simp at hs'
    begin_pos := by intro hbeg; simp at hbeg
    depth_pos := by intro _; simpa [w2, Walker.advance] using hdepth
    value_pos := by intro hval; simp at hval
    pos_pos := by simp [w2, Walker.advance]
    array_cont_pos := by
      intro _
      simp [w2, Walker.advance]
      omega
    object_cont_pos := by intro hs'; simp at hs'
    array_cont_pad := by
      intro _ heq
      simp [w2, Walker.advance] at heq
      -- `{` is not the last real token, so the closer is still real
      omega
    object_cont_pad := by intro hs'; simp at hs'
    array_value_ne := by intro hs'; simp at hs'
    array_value_pad := by intro hs' hlt; simp at hs'
    tight_array_begin := by intro hs'; simp at hs'
    tight_array_continue := by
      intro _ hlt
      simp [w2, Walker.advance, Tape.append, Tape.store]
      change w.tape.ptr ≤
        baseAt w.indexes w.nreal (w.pos + 1 + 1) w.input.length
      have hb := real_advance_base h hreal
      have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      rw [hadd]
      have hstep : w.tape.ptr ≤
          baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 :=
        Nat.le_trans hptr0 (Nat.le_succ _)
      exact Nat.le_trans hstep hb2
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by intro hs'; simp at hs'
    tight_object_field := by intro hs'; simp at hs'
    tight_object_begin := by intro hs'; simp at hs'
    object_field_pos := by intro hs'; simp at hs'
    continue_pad_ptr := by
      intro _ hge hle
      simp [w2, Walker.advance, Tape.append, Tape.store]
      change w.tape.ptr ≤ w.input.length + 1
      have hb := indexesOk_base_le h.ok (w.pos + 1)
      omega
    close_ptr_bound := by
      intro _ hge hle
      simp [w2, Walker.advance, Tape.append, Tape.store]
      change w.tape.ptr ≤ w.input.length + 1
      have hb := indexesOk_base_le h.ok (w.pos + 1)
      omega
    first_sentinel_ptr := by
      intro _ heq
      simp [w2, Walker.advance, Tape.append, Tape.store] at heq ⊢
      have hb := indexesOk_base_le h.ok (w.pos + 1)
      omega
    scope_pad_ptr := by intro hs'; simp at hs'
    first_byte := by simpa [w2, Walker.advance] using h.first_byte
    first_comma := by simpa [w2, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w2, Walker.advance] using h.last_token hn
    scope_pos := by intro hs'; simp at hs'
    scope_array_pad := by intro hs'; simp at hs'
    scope_pad_ne_comma := by intro hs'; simp at hs'
    scope_tight := by intro hs'; simp at hs'
    scope_first := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by intro hs'; simp at hs'
  }


theorem step_arrayValue_real (w : Walker) (h : Pot w) (hs : w.state = .arrayValue)
    (hreal : w.pos < w.nreal) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  by_cases hopa : w.peek = 0x5B
  · by_cases hempty : w.advance.1.peek = 0x5D
    · have hstep : step w =
          .cont { w.advance.1.advance.1 with
            tape := w.advance.1.advance.1.tape.append.append
            state := .arrayContinue } := by
        unfold step
        simp [hs, Walker.advance, hopa]
        exact hempty
      rw [hstep]
      exact empty_array_pot w h hs hreal hopa hempty
    · have hstep : step w = .cont { w.advance.1 with state := .arrayBegin } := by
        unfold step
        simp [hs, Walker.advance, hopa]
        exact hempty
      rw [hstep]
      exact pot_arrayBegin_after_open w h hs hreal hopa
  · by_cases hopeno : w.peek = 0x7B
    · by_cases hempty : w.advance.1.peek = 0x7D
      · have hstep : step w =
            .cont { w.advance.1.advance.1 with
              tape := w.advance.1.advance.1.tape.append.append
              state := .arrayContinue } := by
          unfold step
          simp [hs, Walker.advance, hopeno, hopa]
          exact hempty
        rw [hstep]
        exact empty_object_pot w h hs hreal hopeno hempty
      · have hstep : step w = .cont { w.advance.1 with state := .objectBegin } := by
          unfold step
          simp [hs, Walker.advance, hopeno, hopa]
          exact hempty
        rw [hstep]
        exact pot_objectBegin_after_open w h hs hreal hopeno
    · let w2 := (parsePrimitive w.advance.1 w.peek false).1
      by_cases hok : (parsePrimitive w.advance.1 w.peek false).2 = true
      · have hstep : step w = .cont { w2 with state := .arrayContinue } := by
          unfold step
          simp [hs, Walker.advance, hopa, hopeno]
          have hflag :
              (parsePrimitive { w with pos := w.pos + 1 } w.peek false).2 = true := by
            simpa [Walker.advance, hs] using hok
          rw [hs] at hflag
          have hf0 := parse_fields w.advance.1 w.peek
          simp [hflag, w2, Walker.advance, hf0, hs]
        rw [hstep]
        have hf := parse_fields w.advance.1 w.peek
        refine pot_arrayContinue_after_value w h hs hreal { w2 with state := .arrayContinue }
          ?_ ?_ ?_ ?_ rfl
        · dsimp [w2]
          simpa [Walker.advance] using hf
        · have := parse_ptr_le (w := w.advance.1) w.peek
          simpa [w2, Walker.advance] using this
        · have := parse_ptr_ge w.advance.1 w.peek
          simpa [w2, Walker.advance] using this
        · have := parse_stored_le (w := w.advance.1) w.peek (by simpa [Walker.advance] using h.stored_le)
          simpa [w2] using this
      · have hfalse : (parsePrimitive w.advance.1 w.peek false).2 = false := by
          cases hb : (parsePrimitive w.advance.1 w.peek false).2
          · rfl
          · exact (hok hb).elim
        have hstep : step w = .done w2.tape.stored := by
          unfold step
          simp [hs, Walker.advance, hopa, hopeno]
          have hflag :
              (parsePrimitive { w with pos := w.pos + 1 } w.peek false).2 = false := by
            simpa [Walker.advance, hs] using hfalse
          rw [hs] at hflag
          have hf0 := parse_fields w.advance.1 w.peek
          simp [hflag, w2, Walker.advance, hf0, hs]
        rw [hstep]
        have hstored := parse_stored_le (w := w.advance.1) w.peek
          (by simpa [Walker.advance] using h.stored_le)
        have hp := parse_ptr_le (w := w.advance.1) w.peek
        have hbnd := arrayValue_after_advance_ptr h hs hreal
        have hbase := indexesOk_base_le h.ok (w.pos + 1)
        have hbound : (parsePrimitive w.advance.1 w.peek false).1.tape.stored ≤
            w.input.length + 2 := by
          simp [Walker.advance] at hstored hp ⊢
          rw [hs] at hstored hp ⊢
          omega
        have hle : w2.tape.stored ≤ w.input.length + 2 := by
          simpa [w2] using hbound
        omega


theorem step_scopeEnd (w : Walker) (h : Pot w) (hs : w.state = .scopeEnd) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  have hdepth := h.depth_pos (by simp [hs])
  have hptr := pot_ptr_le h
  unfold step
  simp [hs]
  by_cases hz : w.depth - 1 = 0
  · simp [hz]
    exact documentEnd_le { w with depth := w.depth - 1 } (by simpa using hptr)
      (by simpa using h.stored_le)
  · simp [hz]
    -- the parent container continues at the same position
    let w1 : Walker := { w with depth := w.depth - 1 }
    by_cases harr : listGetBool w.isArray (w.depth - 1) = true
    · simp [harr]
      refine {
        ok := h.ok
        stored_le := h.stored_le
        charge := by
          simp [expecting, hs]
          have := h.charge
          simp [hs, expecting] at this
          omega
        start_len := h.start_len
        array_len := h.array_len
        depth_len := by
          have := h.depth_len
          change w.depth - 1 < w.startAt.length
          omega
        starts := by
          intro d hd hle
          have hle' : d ≤ w.depth := by
            change d ≤ w.depth - 1 at hle
            omega
          have := h.starts d hd hle'
          simpa using this
        pad_ptr := by intro _ hsne ha ho; simp at ha
        late_array_ptr := by
          intro _ hlate
          exact hptr
        late_object_ptr := by intro hs'; simp at hs'
        begin_pos := by intro hbeg; simp at hbeg
        depth_pos := by
          intro _
          change 0 < w.depth - 1
          omega
        value_pos := by intro hval; simp at hval
        pos_pos := h.pos_pos
        array_cont_pos := by
          intro _
          exact h.scope_pos hs
        object_cont_pos := by intro hs'; simp at hs'
        array_cont_pad := by
          intro _ heq
          exact h.scope_array_pad hs heq harr
        object_cont_pad := by intro hs'; simp at hs'
        array_value_ne := by intro hs'; simp at hs'
        array_value_pad := by intro hs' hlt; simp at hs'
        tight_array_begin := by intro hs'; simp at hs'
        tight_array_continue := by
          intro _ hreal
          have := h.charge
          simp [hs, expecting] at this
          exact h.scope_tight hs hreal
        tight_array_value := by intro hs'; simp at hs'
        tight_object_continue := by intro hs'; simp at hs'
        tight_object_field := by intro hs'; simp at hs'
        tight_object_begin := by intro hs'; simp at hs'
        object_field_pos := by intro hs'; simp at hs'
        continue_pad_ptr := by
          intro _ hge hle
          exact h.scope_pad_ptr hs hge hle
        close_ptr_bound := by
          intro _ hge hle
          exact h.scope_pad_ptr hs hge hle
        first_sentinel_ptr := by
          intro _ heq
          exact h.scope_first hs heq
        scope_pad_ptr := by intro hs'; simp at hs'
        first_byte := h.first_byte
        first_comma := h.first_comma
        last_token := h.last_token
        scope_pos := by intro hs'; simp at hs'
        scope_array_pad := by intro hs'; simp at hs'
        scope_pad_ne_comma := by intro hs'; simp at hs'
        scope_tight := by intro hs'; simp at hs'
        scope_first := by intro hs'; simp at hs'
        first_sentinel_object_ptr := by
          intro _ heq
          exact h.scope_first hs heq
      }
    · simp [harr]
      refine {
        ok := h.ok
        stored_le := h.stored_le
        charge := by
          simp [expecting]
          have := h.charge
          simp [hs, expecting] at this
          omega
        start_len := h.start_len
        array_len := h.array_len
        depth_len := by
          have := h.depth_len
          change w.depth - 1 < w.startAt.length
          omega
        starts := by
          intro d hd hle
          have hle' : d ≤ w.depth := by
            change d ≤ w.depth - 1 at hle
            omega
          simpa using h.starts d hd hle'
        pad_ptr := by intro _ hsne ha ho; simp at ho
        late_array_ptr := by intro hs'; simp at hs'
        late_object_ptr := by
          intro _ hlate
          exact hptr
        begin_pos := by intro hbeg; simp at hbeg
        depth_pos := by
          intro _
          change 0 < w.depth - 1
          omega
        value_pos := by intro hval; simp at hval
        pos_pos := h.pos_pos
        array_cont_pos := by intro hs'; simp at hs'
        object_cont_pos := by
          intro _
          exact h.scope_pos hs
        array_cont_pad := by intro hs'; simp at hs'
        object_cont_pad := by
          intro _ heq
          exact h.scope_pad_ne_comma hs heq
        array_value_ne := by intro hs'; simp at hs'
        array_value_pad := by intro hs' hlt; simp at hs'
        tight_array_begin := by intro hs'; simp at hs'
        tight_array_continue := by intro hs'; simp at hs'
        tight_array_value := by intro hs'; simp at hs'
        tight_object_continue := by
          intro _ hreal
          have := h.scope_tight hs hreal
          change w.tape.ptr ≤ baseAt w.indexes w.nreal w.pos w.input.length + 2
          omega
        tight_object_field := by intro hs'; simp at hs'
        tight_object_begin := by intro hs'; simp at hs'
        object_field_pos := by intro hs'; simp at hs'
        continue_pad_ptr := by
          intro _ hge hle
          exact h.scope_pad_ptr hs hge hle
        close_ptr_bound := by intro hs'; simp at hs'
        first_sentinel_ptr := by intro hs'; simp at hs'
        scope_pad_ptr := by intro hs'; simp at hs'
        first_byte := h.first_byte
        first_comma := h.first_comma
        last_token := h.last_token
        scope_pos := by intro hs'; simp at hs'
        scope_array_pad := by intro hs'; simp at hs'
        scope_pad_ne_comma := by intro hs'; simp at hs'
        scope_tight := by intro hs'; simp at hs'
        scope_first := by intro hs'; simp at hs'
        first_sentinel_object_ptr := by
          intro _ heq
          exact h.scope_first hs heq
      }


end TapeBound
