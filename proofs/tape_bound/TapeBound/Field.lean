import TapeBound.Objects

/-!
Potential preservation for object fields.
-/

namespace TapeBound

theorem parse_colon_fails (w : Walker) :
    parsePrimitive w 0x3A false = (w, false) := by
  simp [parsePrimitive, isDigit]

theorem field_colon_next {w : Walker} (h : Pot w) (hs : w.state = .objectField)
    (hreal : w.pos < w.nreal) (hcolon : w.peek = 0x3A) :
    w.pos + 1 < w.nreal := by
  by_cases hlt : w.pos + 1 < w.nreal
  · exact hlt
  · have heq : w.pos + 1 = w.nreal := by omega
    have hn : 0 < w.nreal := by omega
    have hbyte := peek_real h hreal
    have hlast := last_real_is_close h hn
    have hidx : w.indexes.getD (w.nreal - 1) 0 = w.indexes.getD w.pos 0 := by
      congr 1
      omega
    have hpeekbyte : w.input.getD (w.indexes.getD w.pos 0) 0 = 0x3A := by
      rw [← hbyte, hcolon]
    cases hlast with
    | inl h5 =>
      have h5' : w.input.getD (w.indexes.getD (w.nreal - 1) 0) 0 = 0x5D := h5
      rw [hidx] at h5'
      have : (0x3A : UInt8) = 0x5D := hpeekbyte.symm.trans h5'
      cases this
    | inr h7 =>
      have h7' : w.input.getD (w.indexes.getD (w.nreal - 1) 0) 0 = 0x7D := h7
      rw [hidx] at h7'
      have : (0x3A : UInt8) = 0x7D := hpeekbyte.symm.trans h7'
      cases this

theorem field_after_colon_ptr {w : Walker} (h : Pot w) (hs : w.state = .objectField)
    (hreal : w.pos < w.nreal) :
    w.tape.ptr ≤ baseAt w.indexes w.nreal (w.pos + 1) w.input.length := by
  have ht := h.tight_object_field hs
  have hb := real_advance_base h hreal
  omega

theorem peek_padding_field {w : Walker} (h : Pot w) (hpos : w.nreal ≤ w.pos)
    (hle : w.pos ≤ w.nreal + 1) :
    w.peek = w.pad := by
  have := peek_of_sentinel h (by
    by_cases heq : w.pos = w.nreal
    · exact Or.inl heq
    · exact Or.inr (by omega))
  exact this

theorem field_open_begin (w : Walker) (h : Pot w) (hs : w.state = .objectField)
    (hreal : w.pos < w.nreal) (hcolon : w.peek = 0x3A)
    (hopen : w.advance.1.peek = 0x7B) :
    Pot { w.advance.1.advance.1 with state := .objectBegin } := by
  let v := w.advance.1
  let w1 := v.advance.1
  have hnext := field_colon_next h hs hreal hcolon
  have hptr := field_after_colon_ptr h hs hreal
  have hdepth := h.depth_pos (Or.inr (Or.inl hs))
  have hopen' : v.peek = 0x7B := hopen
  have hnext2 : v.pos + 1 < v.nreal := by
    -- the value is real, and an opener cannot be the last token
    have hvreal : v.pos < v.nreal := by simpa [v, Walker.advance] using hnext
    -- reuse the array argument on a temporary walker is unnecessary:
    -- last real token is a closer, so an opener at v.pos implies v.pos+1 < nreal
    by_cases hlt : v.pos + 1 < v.nreal
    · exact hlt
    · have heq : v.pos + 1 = v.nreal := by omega
      have hn : 0 < w.nreal := by omega
      have hbyte : v.peek = v.input.getD (v.indexes.getD v.pos 0) 0 := by
        have hlen := indexes_length h
        have hp : v.pos < v.indexes.length := by
          simp [v, Walker.advance]
          omega
        have hdrop := List.drop_eq_getElem_cons (l := v.indexes) (i := v.pos) hp
        have hd : v.indexes.drop v.pos =
            v.indexes.getD v.pos 0 :: v.indexes.drop (v.pos + 1) := by
          rw [hdrop]
          simp [List.getD, hp]
        have hpeek := peek_drop v _ _ hd
        have hidx : v.indexes.getD v.pos 0 < v.input.length := by
          have : w.pos + 1 < w.nreal := hnext
          simpa [v, Walker.advance] using indexesOk_real_lt h.ok this
        have hltb : v.indexes[v.pos]?.getD 0 < v.input.length := hidx
        rw [hpeek]
        simp [readIndex, hltb, get]
      have hlast := last_real_is_close h hn
      have hvpos : v.pos = w.pos + 1 := by simp [v, Walker.advance]
      have hidxeq : w.indexes.getD (w.nreal - 1) 0 = w.indexes.getD (w.pos + 1) 0 := by
        have hvn : v.nreal = w.nreal := by simp [v, Walker.advance]
        have : w.nreal - 1 = w.pos + 1 := by omega
        rw [this]
      have hclose : w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 = 0x5D ∨
          w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 = 0x7D := by
        rw [← hidxeq]
        exact hlast
      have hbyte' : w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 = 0x7B := by
        have : v.peek = w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 := by
          simpa [v, Walker.advance] using hbyte
        rw [← this, hopen']
      cases hclose with
      | inl h5 =>
        have : (0x7B : UInt8) = 0x5D := hbyte'.symm.trans h5
        cases this
      | inr h7 =>
        have : (0x7B : UInt8) = 0x7D := hbyte'.symm.trans h7
        cases this
  refine {
    ok := indexesOk_same h (by simp [w1, v, Walker.advance]) (by simp [w1, v, Walker.advance])
      (by simp [w1, v, Walker.advance])
    stored_le := by simpa [w1, v, Walker.advance] using h.stored_le
    charge := by
      simp [w1, v, Walker.advance, expecting]
      have hb : baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 ≤
          baseAt w.indexes w.nreal (w.pos + 2) w.input.length :=
        Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      have hgoal :
          w.tape.ptr + 2 ≤
            baseAt w.indexes w.nreal (w.pos + 1 + 1) w.input.length + 4 := by
        rw [hadd]
        omega
      simpa using hgoal
    start_len := by simpa [w1, v, Walker.advance] using h.start_len
    array_len := by simpa [w1, v, Walker.advance] using h.array_len
    depth_len := by simpa [w1, v, Walker.advance] using h.depth_len
    starts := by
      intro d hd hle
      simpa [w1, v, Walker.advance] using h.starts d hd hle
    pad_ptr := by
      intro hge _ _ _
      simp [w1, v, Walker.advance] at hge
      have : w.pos + 1 + 1 < w.nreal := by
        simpa [v, Walker.advance] using hnext2
      omega
    continue_pad_ptr := by intro hs'; simp at hs'
    close_ptr_bound := by intro hs'; simp at hs'
    tight_array_begin := by intro hs'; simp at hs'
    tight_array_continue := by intro hs'; simp at hs'
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by intro hs'; simp at hs'
    tight_object_field := by intro hs'; simp at hs'
    tight_object_begin := by
      intro _
      have hb : baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 ≤
          baseAt w.indexes w.nreal (w.pos + 2) w.input.length :=
        Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      have hgoal : w.tape.ptr ≤
          baseAt w.indexes w.nreal (w.pos + 1 + 1) w.input.length + 1 := by
        rw [hadd]
        omega
      simpa [w1, v, Walker.advance] using hgoal
    object_field_pos := by intro hs'; simp at hs'
    first_sentinel_ptr := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by intro hs'; simp at hs'
    scope_pad_ptr := by intro hs'; simp at hs'
    late_array_ptr := by intro hs'; simp at hs'
    late_object_ptr := by intro hs'; simp at hs'
    begin_pos := by
      intro _
      simp [w1, v, Walker.advance]
      simpa [v, Walker.advance] using hnext2
    depth_pos := by intro hst; simp at hst
    value_pos := by intro hst; simp at hst
    pos_pos := by simp [w1, v, Walker.advance]
    array_cont_pos := by intro hs'; simp at hs'
    object_cont_pos := by intro hs'; simp at hs'
    array_cont_pad := by intro hs'; simp at hs'
    object_cont_pad := by intro hs'; simp at hs'
    array_value_ne := by intro hs'; simp at hs'
    array_value_pad := by intro hs' hlt; simp at hs'
    first_byte := by simpa [w1, v, Walker.advance] using h.first_byte
    first_comma := by simpa [w1, v, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w1, v, Walker.advance] using h.last_token hn
    scope_pos := by intro hs'; simp at hs'
    scope_tight := by intro hs'; simp at hs'
    scope_first := by intro hs'; simp at hs'
    scope_array_pad := by intro hs'; simp at hs'
    scope_pad_ne_comma := by intro hs'; simp at hs'
  }

theorem field_open_array (w : Walker) (h : Pot w) (hs : w.state = .objectField)
    (hreal : w.pos < w.nreal) (hcolon : w.peek = 0x3A)
    (hopen : w.advance.1.peek = 0x5B) :
    Pot { w.advance.1.advance.1 with state := .arrayBegin } := by
  let v := w.advance.1
  let w1 := v.advance.1
  have hnext := field_colon_next h hs hreal hcolon
  have hptr := field_after_colon_ptr h hs hreal
  have hdepth := h.depth_pos (Or.inr (Or.inl hs))
  have hopen' : v.peek = 0x5B := hopen
  have hnext2 : v.pos + 1 < v.nreal := by
    -- the value is real, and an opener cannot be the last token
    have hvreal : v.pos < v.nreal := by simpa [v, Walker.advance] using hnext
    -- reuse the array argument on a temporary walker is unnecessary:
    -- last real token is a closer, so an opener at v.pos implies v.pos+1 < nreal
    by_cases hlt : v.pos + 1 < v.nreal
    · exact hlt
    · have heq : v.pos + 1 = v.nreal := by omega
      have hn : 0 < w.nreal := by omega
      have hbyte : v.peek = v.input.getD (v.indexes.getD v.pos 0) 0 := by
        have hlen := indexes_length h
        have hp : v.pos < v.indexes.length := by
          simp [v, Walker.advance]
          omega
        have hdrop := List.drop_eq_getElem_cons (l := v.indexes) (i := v.pos) hp
        have hd : v.indexes.drop v.pos =
            v.indexes.getD v.pos 0 :: v.indexes.drop (v.pos + 1) := by
          rw [hdrop]
          simp [List.getD, hp]
        have hpeek := peek_drop v _ _ hd
        have hidx : v.indexes.getD v.pos 0 < v.input.length := by
          have : w.pos + 1 < w.nreal := hnext
          simpa [v, Walker.advance] using indexesOk_real_lt h.ok this
        have hltb : v.indexes[v.pos]?.getD 0 < v.input.length := hidx
        rw [hpeek]
        simp [readIndex, hltb, get]
      have hlast := last_real_is_close h hn
      have hvpos : v.pos = w.pos + 1 := by simp [v, Walker.advance]
      have hidxeq : w.indexes.getD (w.nreal - 1) 0 = w.indexes.getD (w.pos + 1) 0 := by
        have hvn : v.nreal = w.nreal := by simp [v, Walker.advance]
        have : w.nreal - 1 = w.pos + 1 := by omega
        rw [this]
      have hclose : w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 = 0x5D ∨
          w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 = 0x7D := by
        rw [← hidxeq]
        exact hlast
      have hbyte' : w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 = 0x5B := by
        have : v.peek = w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 := by
          simpa [v, Walker.advance] using hbyte
        rw [← this, hopen']
      cases hclose with
      | inl h5 =>
        have : (0x5B : UInt8) = 0x5D := hbyte'.symm.trans h5
        cases this
      | inr h7 =>
        have : (0x5B : UInt8) = 0x7D := hbyte'.symm.trans h7
        cases this
  refine {
    ok := indexesOk_same h (by simp [w1, v, Walker.advance]) (by simp [w1, v, Walker.advance])
      (by simp [w1, v, Walker.advance])
    stored_le := by simpa [w1, v, Walker.advance] using h.stored_le
    charge := by
      simp [w1, v, Walker.advance, expecting]
      have hb : baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 ≤
          baseAt w.indexes w.nreal (w.pos + 2) w.input.length :=
        Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      have hgoal :
          w.tape.ptr + 2 ≤
            baseAt w.indexes w.nreal (w.pos + 1 + 1) w.input.length + 4 := by
        rw [hadd]
        omega
      simpa using hgoal
    start_len := by simpa [w1, v, Walker.advance] using h.start_len
    array_len := by simpa [w1, v, Walker.advance] using h.array_len
    depth_len := by simpa [w1, v, Walker.advance] using h.depth_len
    starts := by
      intro d hd hle
      simpa [w1, v, Walker.advance] using h.starts d hd hle
    pad_ptr := by
      intro hge _ _ _
      simp [w1, v, Walker.advance] at hge
      have : w.pos + 1 + 1 < w.nreal := by
        simpa [v, Walker.advance] using hnext2
      omega
    continue_pad_ptr := by intro hs'; simp at hs'
    close_ptr_bound := by intro hs'; simp at hs'
    tight_array_begin := by
      intro _
      simp [w1, v, Walker.advance]
      have hb : baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 ≤
          baseAt w.indexes w.nreal (w.pos + 2) w.input.length :=
        Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      have hgoal : w.tape.ptr ≤ baseAt w.indexes w.nreal (w.pos + 1 + 1) w.input.length := by
        rw [hadd]
        omega
      simpa using hgoal
    tight_array_continue := by intro hs'; simp at hs'
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by intro hs'; simp at hs'
    tight_object_field := by intro hs'; simp at hs'
    tight_object_begin := by intro hs'; simp at hs'
    object_field_pos := by intro hs'; simp at hs'
    first_sentinel_ptr := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by intro hs'; simp at hs'
    scope_pad_ptr := by intro hs'; simp at hs'
    late_array_ptr := by intro hs'; simp at hs'
    late_object_ptr := by intro hs'; simp at hs'
    begin_pos := by
      intro _
      simp [w1, v, Walker.advance]
      simpa [v, Walker.advance] using hnext2
    depth_pos := by intro hst; simp at hst
    value_pos := by intro hst; simp at hst
    pos_pos := by simp [w1, v, Walker.advance]
    array_cont_pos := by intro hs'; simp at hs'
    object_cont_pos := by intro hs'; simp at hs'
    array_cont_pad := by intro hs'; simp at hs'
    object_cont_pad := by intro hs'; simp at hs'
    array_value_ne := by intro hs'; simp at hs'
    array_value_pad := by intro hs' hlt; simp at hs'
    first_byte := by simpa [w1, v, Walker.advance] using h.first_byte
    first_comma := by simpa [w1, v, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w1, v, Walker.advance] using h.last_token hn
    scope_pos := by intro hs'; simp at hs'
    scope_tight := by intro hs'; simp at hs'
    scope_first := by intro hs'; simp at hs'
    scope_array_pad := by intro hs'; simp at hs'
    scope_pad_ne_comma := by intro hs'; simp at hs'
  }


theorem field_empty_object (w : Walker) (h : Pot w) (hs : w.state = .objectField)
    (hreal : w.pos < w.nreal) (hcolon : w.peek = 0x3A)
    (hopen : w.advance.1.peek = 0x7B) (hempty : w.advance.1.advance.1.peek = 0x7D) :
    Pot { w.advance.1.advance.1.advance.1 with
      tape := w.advance.1.advance.1.advance.1.tape.append.append
      state := .objectContinue } := by
  let w2 := w.advance.1.advance.1.advance.1
  have hnext := field_colon_next h hs hreal hcolon
  have hptr0 := field_after_colon_ptr h hs hreal
  have hdepth := h.depth_pos (Or.inr (Or.inl hs))
  have hopenNext : w.pos + 1 + 1 < w.nreal := by
    -- opener at the value position cannot be the last token
    have := field_open_begin w h hs hreal hcolon hopen
    exact this.begin_pos (Or.inr rfl)
  refine {
    ok := indexesOk_same h (by simp [w2, Walker.advance]) (by simp [w2, Walker.advance])
      (by simp [w2, Walker.advance])
    stored_le := by
      have h1 := stored_le_ptr_append h.stored_le
      have h2 := stored_le_ptr_append h1
      simpa [w2, Walker.advance, Tape.append] using h2
    charge := by
      simp [w2, Walker.advance, expecting, Tape.append, Tape.store]
      have hb1 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hopenNext)
      have hadd : w.pos + 1 + 1 + 1 = w.pos + 3 := by omega
      have hpos2 : w.pos + 2 = w.pos + 1 + 1 := by omega
      have hb3 := Nat.succ_le_of_lt (base_advance_real h.ok (by omega : w.pos + 2 < w.nreal))
      have hgoal : w.tape.ptr ≤
          baseAt w.indexes w.nreal (w.pos + 3) w.input.length + 2 := by
        have hpos2 : w.pos + 1 + 1 = w.pos + 2 := by omega
        have hpos3 : w.pos + 2 + 1 = w.pos + 3 := by omega
        rw [hpos2] at hb1 hb2
        rw [hpos3] at hb2 hb3
        omega
      simpa [hadd] using hgoal
    start_len := by simpa [w2, Walker.advance] using h.start_len
    array_len := by simpa [w2, Walker.advance] using h.array_len
    depth_len := by simpa [w2, Walker.advance] using h.depth_len
    starts := by
      intro d hd hle
      have := h.starts d hd (by simpa [w2, Walker.advance] using hle)
      have hstart : w.startAt.getD d 0 < w.tape.ptr := this
      have : w.startAt.getD d 0 < w.tape.ptr + 2 := Nat.lt_of_lt_of_le hstart (by omega)
      simpa [w2, Walker.advance, Tape.append, Tape.store] using this
    pad_ptr := by intro _ hsne ha ho; simp at ho
    continue_pad_ptr := by
      intro _ hge hle
      simp [w2, Walker.advance, Tape.append, Tape.store]
      have hb := indexesOk_base_le h.ok (w.pos + 2)
      have hbase : baseAt w.indexes w.nreal (w.pos + 2) w.input.length ≤ w.input.length := hb
      have : w.tape.ptr ≤ w.input.length + 1 := by
        have hb1 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
        have hpos2 : w.pos + 1 + 1 = w.pos + 2 := by omega
        rw [hpos2] at hb1
        omega
      exact this
    close_ptr_bound := by intro hs'; simp at hs'
    tight_array_begin := by intro hs'; simp at hs'
    tight_array_continue := by intro hs'; simp at hs'
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by
      intro _ hlt
      simp [w2, Walker.advance, Tape.append, Tape.store]
      have hb1 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hopenNext)
      have hadd : w.pos + 1 + 1 + 1 = w.pos + 3 := by omega
      have hb3 := Nat.succ_le_of_lt (base_advance_real h.ok (by omega : w.pos + 2 < w.nreal))
      have hgoal : w.tape.ptr ≤
          baseAt w.indexes w.nreal (w.pos + 3) w.input.length := by
        have hpos2 : w.pos + 1 + 1 = w.pos + 2 := by omega
        have hpos3 : w.pos + 2 + 1 = w.pos + 3 := by omega
        rw [hpos2] at hb1 hb2
        rw [hpos3] at hb2 hb3
        omega
      simpa [hadd] using hgoal
    tight_object_field := by intro hs'; simp at hs'
    tight_object_begin := by intro hs'; simp at hs'
    object_field_pos := by intro hs'; simp at hs'
    first_sentinel_ptr := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by
      intro _ heq
      simp [w2, Walker.advance, Tape.append, Tape.store] at heq ⊢
      have hb := indexesOk_base_le h.ok (w.pos + 2)
      have hb3 := indexesOk_base_le h.ok (w.pos + 3)
      have : w.tape.ptr ≤ w.input.length := by
        have hb1 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
        have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hopenNext)
        have hb2' := Nat.succ_le_of_lt (base_advance_real h.ok (by omega : w.pos + 2 < w.nreal))
        have hpos2 : w.pos + 1 + 1 = w.pos + 2 := by omega
        have hpos3 : w.pos + 2 + 1 = w.pos + 3 := by omega
        rw [hpos2] at hb1 hb2
        rw [hpos3] at hb2 hb2'
        omega
      exact this
    scope_pad_ptr := by intro hs'; simp at hs'
    late_array_ptr := by intro hs'; simp at hs'
    late_object_ptr := by
      intro _ hlate
      simp [w2, Walker.advance] at hlate
      omega
    begin_pos := by intro hbeg; simp at hbeg
    depth_pos := by intro _; simpa [w2, Walker.advance] using hdepth
    value_pos := by intro hval; simp at hval
    pos_pos := by simp [w2, Walker.advance]
    array_cont_pos := by intro hs'; simp at hs'
    object_cont_pos := by
      intro _
      simp [w2, Walker.advance]
      omega
    array_cont_pad := by intro hs'; simp at hs'
    object_cont_pad := by
      intro _ heq
      simp [w2, Walker.advance] at heq
      -- the close byte is `}`, so the padding byte cannot be a comma
      have hpos1 : w.pos + 2 = w.nreal := by omega
      have hidx : w.indexes.getD (w.pos + 2) 0 = w.input.length := by
        rw [hpos1]
        exact indexes_sentinel0 h
      have hlt : w.pos + 2 < w.indexes.length := by
        have := indexes_length h
        omega
      have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos + 2) hlt
      have hd : w.indexes.drop (w.pos + 2) =
          w.indexes.getD (w.pos + 2) 0 :: w.indexes.drop (w.pos + 3) := by
        rw [hdrop]
        simp [List.getD, hlt]
      have hpeek := peek_drop w.advance.1.advance.1 _ _ (by
        simpa [Walker.advance] using hd)
      have hpadpeek : w.advance.1.advance.1.peek = w.pad := by
        rw [hpeek]
        unfold readIndex
        have hnot : ¬ w.indexes[w.pos + 2]?.getD 0 < w.input.length := by
          change ¬ w.indexes.getD (w.pos + 2) 0 < w.input.length
          rw [hidx]
          exact Nat.lt_irrefl _
        have heqidx : w.indexes[w.pos + 2]?.getD 0 = w.input.length := hidx
        simp [Walker.advance, hnot, heqidx]
      rw [hempty] at hpadpeek
      intro hcomma
      have hpad : w.pad = 0x7D := hpadpeek.symm
      have : (0x7D : UInt8) = 0x2C := hpad.symm.trans hcomma
      cases this
    array_value_ne := by intro hs'; simp at hs'
    array_value_pad := by intro hs' hlt; simp at hs'
    first_byte := by simpa [w2, Walker.advance] using h.first_byte
    first_comma := by simpa [w2, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w2, Walker.advance] using h.last_token hn
    scope_pos := by intro hs'; simp at hs'
    scope_tight := by intro hs'; simp at hs'
    scope_first := by intro hs'; simp at hs'
    scope_array_pad := by intro hs'; simp at hs'
    scope_pad_ne_comma := by intro hs'; simp at hs'
  }

theorem field_empty_array (w : Walker) (h : Pot w) (hs : w.state = .objectField)
    (hreal : w.pos < w.nreal) (hcolon : w.peek = 0x3A)
    (hopen : w.advance.1.peek = 0x5B) (hempty : w.advance.1.advance.1.peek = 0x5D) :
    Pot { w.advance.1.advance.1.advance.1 with
      tape := w.advance.1.advance.1.advance.1.tape.append.append
      state := .objectContinue } := by
  let w2 := w.advance.1.advance.1.advance.1
  have hnext := field_colon_next h hs hreal hcolon
  have hptr0 := field_after_colon_ptr h hs hreal
  have hdepth := h.depth_pos (Or.inr (Or.inl hs))
  have hopenNext : w.pos + 1 + 1 < w.nreal := by
    -- opener at the value position cannot be the last token
    have := field_open_array w h hs hreal hcolon hopen
    exact this.begin_pos (Or.inl rfl)
  refine {
    ok := indexesOk_same h (by simp [w2, Walker.advance]) (by simp [w2, Walker.advance])
      (by simp [w2, Walker.advance])
    stored_le := by
      have h1 := stored_le_ptr_append h.stored_le
      have h2 := stored_le_ptr_append h1
      simpa [w2, Walker.advance, Tape.append] using h2
    charge := by
      simp [w2, Walker.advance, expecting, Tape.append, Tape.store]
      have hb1 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hopenNext)
      have hadd : w.pos + 1 + 1 + 1 = w.pos + 3 := by omega
      have hpos2 : w.pos + 2 = w.pos + 1 + 1 := by omega
      have hb3 := Nat.succ_le_of_lt (base_advance_real h.ok (by omega : w.pos + 2 < w.nreal))
      have hgoal : w.tape.ptr ≤
          baseAt w.indexes w.nreal (w.pos + 3) w.input.length + 2 := by
        have hpos2 : w.pos + 1 + 1 = w.pos + 2 := by omega
        have hpos3 : w.pos + 2 + 1 = w.pos + 3 := by omega
        rw [hpos2] at hb1 hb2
        rw [hpos3] at hb2 hb3
        omega
      simpa [hadd] using hgoal
    start_len := by simpa [w2, Walker.advance] using h.start_len
    array_len := by simpa [w2, Walker.advance] using h.array_len
    depth_len := by simpa [w2, Walker.advance] using h.depth_len
    starts := by
      intro d hd hle
      have := h.starts d hd (by simpa [w2, Walker.advance] using hle)
      have hstart : w.startAt.getD d 0 < w.tape.ptr := this
      have : w.startAt.getD d 0 < w.tape.ptr + 2 := Nat.lt_of_lt_of_le hstart (by omega)
      simpa [w2, Walker.advance, Tape.append, Tape.store] using this
    pad_ptr := by intro _ hsne ha ho; simp at ho
    continue_pad_ptr := by
      intro _ hge hle
      simp [w2, Walker.advance, Tape.append, Tape.store]
      have hb := indexesOk_base_le h.ok (w.pos + 2)
      have hbase : baseAt w.indexes w.nreal (w.pos + 2) w.input.length ≤ w.input.length := hb
      have : w.tape.ptr ≤ w.input.length + 1 := by
        have hb1 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
        have hpos2 : w.pos + 1 + 1 = w.pos + 2 := by omega
        rw [hpos2] at hb1
        omega
      exact this
    close_ptr_bound := by intro hs'; simp at hs'
    tight_array_begin := by intro hs'; simp at hs'
    tight_array_continue := by intro hs'; simp at hs'
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by
      intro _ hlt
      simp [w2, Walker.advance, Tape.append, Tape.store]
      have hb1 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hopenNext)
      have hadd : w.pos + 1 + 1 + 1 = w.pos + 3 := by omega
      have hb3 := Nat.succ_le_of_lt (base_advance_real h.ok (by omega : w.pos + 2 < w.nreal))
      have hgoal : w.tape.ptr ≤
          baseAt w.indexes w.nreal (w.pos + 3) w.input.length := by
        have hpos2 : w.pos + 1 + 1 = w.pos + 2 := by omega
        have hpos3 : w.pos + 2 + 1 = w.pos + 3 := by omega
        rw [hpos2] at hb1 hb2
        rw [hpos3] at hb2 hb3
        omega
      simpa [hadd] using hgoal
    tight_object_field := by intro hs'; simp at hs'
    tight_object_begin := by intro hs'; simp at hs'
    object_field_pos := by intro hs'; simp at hs'
    first_sentinel_ptr := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by
      intro _ heq
      simp [w2, Walker.advance, Tape.append, Tape.store] at heq ⊢
      have hb := indexesOk_base_le h.ok (w.pos + 2)
      have hb3 := indexesOk_base_le h.ok (w.pos + 3)
      have : w.tape.ptr ≤ w.input.length := by
        have hb1 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
        have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hopenNext)
        have hb2' := Nat.succ_le_of_lt (base_advance_real h.ok (by omega : w.pos + 2 < w.nreal))
        have hpos2 : w.pos + 1 + 1 = w.pos + 2 := by omega
        have hpos3 : w.pos + 2 + 1 = w.pos + 3 := by omega
        rw [hpos2] at hb1 hb2
        rw [hpos3] at hb2 hb2'
        omega
      exact this
    scope_pad_ptr := by intro hs'; simp at hs'
    late_array_ptr := by intro hs'; simp at hs'
    late_object_ptr := by
      intro _ hlate
      simp [w2, Walker.advance] at hlate
      omega
    begin_pos := by intro hbeg; simp at hbeg
    depth_pos := by intro _; simpa [w2, Walker.advance] using hdepth
    value_pos := by intro hval; simp at hval
    pos_pos := by simp [w2, Walker.advance]
    array_cont_pos := by intro hs'; simp at hs'
    object_cont_pos := by
      intro _
      simp [w2, Walker.advance]
      omega
    array_cont_pad := by intro hs'; simp at hs'
    object_cont_pad := by
      intro _ heq
      simp [w2, Walker.advance] at heq
      -- the close byte is `}`, so the padding byte cannot be a comma
      have hpos1 : w.pos + 2 = w.nreal := by omega
      have hidx : w.indexes.getD (w.pos + 2) 0 = w.input.length := by
        rw [hpos1]
        exact indexes_sentinel0 h
      have hlt : w.pos + 2 < w.indexes.length := by
        have := indexes_length h
        omega
      have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos + 2) hlt
      have hd : w.indexes.drop (w.pos + 2) =
          w.indexes.getD (w.pos + 2) 0 :: w.indexes.drop (w.pos + 3) := by
        rw [hdrop]
        simp [List.getD, hlt]
      have hpeek := peek_drop w.advance.1.advance.1 _ _ (by
        simpa [Walker.advance] using hd)
      have hpadpeek : w.advance.1.advance.1.peek = w.pad := by
        rw [hpeek]
        unfold readIndex
        have hnot : ¬ w.indexes[w.pos + 2]?.getD 0 < w.input.length := by
          change ¬ w.indexes.getD (w.pos + 2) 0 < w.input.length
          rw [hidx]
          exact Nat.lt_irrefl _
        have heqidx : w.indexes[w.pos + 2]?.getD 0 = w.input.length := hidx
        simp [Walker.advance, hnot, heqidx]
      rw [hempty] at hpadpeek
      intro hcomma
      have hpad : w.pad = 0x5D := hpadpeek.symm
      have : (0x5D : UInt8) = 0x2C := hpad.symm.trans hcomma
      cases this
    array_value_ne := by intro hs'; simp at hs'
    array_value_pad := by intro hs' hlt; simp at hs'
    first_byte := by simpa [w2, Walker.advance] using h.first_byte
    first_comma := by simpa [w2, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w2, Walker.advance] using h.last_token hn
    scope_pos := by intro hs'; simp at hs'
    scope_tight := by intro hs'; simp at hs'
    scope_first := by intro hs'; simp at hs'
    scope_array_pad := by intro hs'; simp at hs'
    scope_pad_ne_comma := by intro hs'; simp at hs'
  }


theorem field_primitive_continue (w : Walker) (h : Pot w) (hs : w.state = .objectField)
    (hreal : w.pos < w.nreal) (hcolon : w.peek = 0x3A)
    (hok : (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).2 = true) :
    Pot { (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).1 with
      state := .objectContinue } := by
  -- the local name `w2` is unfolded in the goals below
  let v := w.advance.1
  let w2 := (parsePrimitive v.advance.1 v.peek false).1
  have hnext := field_colon_next h hs hreal hcolon
  have hptr0 := field_after_colon_ptr h hs hreal
  have hdepth := h.depth_pos (Or.inr (Or.inl hs))
  have hf := parse_fields v.advance.1 v.peek
  have hin : w2.input = w.input := by
    simpa [w2, v, Walker.advance] using hf.1
  have hidx : w2.indexes = w.indexes := by
    simpa [w2, v, Walker.advance] using hf.2.1
  have hn : w2.nreal = w.nreal := by
    simpa [w2, v, Walker.advance] using hf.2.2.1
  have hpos : w2.pos = w.pos + 2 := by
    have := hf.2.2.2.1
    have hv : v.advance.1.pos = w.pos + 2 := by simp [v, Walker.advance]
    simpa [w2, hv] using this
  have hdepth2 : w2.depth = w.depth := by
    simpa [w2, v, Walker.advance] using hf.2.2.2.2.1
  have hstart : w2.startAt = w.startAt := by
    simpa [w2, v, Walker.advance] using hf.2.2.2.2.2.1
  have harr : w2.isArray = w.isArray := by
    simpa [w2, v, Walker.advance] using hf.2.2.2.2.2.2.1
  have hmax : w2.maxDepth = w.maxDepth := by
    have := parse_fields v.advance.1 v.peek
    simpa [w2, v, Walker.advance] using this.2.2.2.2.2.2.2.1
  have hpad : w2.pad = w.pad := by
    simpa [w2, v, Walker.advance] using hf.2.2.2.2.2.2.2.2
  have hp := parse_ptr_le (w := v.advance.1) v.peek
  have hge := parse_ptr_ge v.advance.1 v.peek
  have hst := parse_stored_le (w := v.advance.1) v.peek
    (by simpa [v, Walker.advance] using h.stored_le)
  have hptr : w2.tape.ptr ≤ w.tape.ptr + 2 := by
    simpa [w2, v, Walker.advance] using hp
  have hptrge : w.tape.ptr ≤ w2.tape.ptr := by
    simpa [w2, v, Walker.advance] using hge
  refine {
    ok := by
      change IndexesOk w2.input w2.indexes w2.nreal
      rw [hin, hidx, hn]
      exact h.ok
    stored_le := by simpa [w2] using hst
    charge := by
      simp [expecting]
      change w2.tape.ptr ≤ baseAt w2.indexes w2.nreal w2.pos w2.input.length + 4
      rw [hpos, hidx, hn, hin]
      have hb := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      rw [hadd] at hb
      omega
    start_len := by
      change w2.startAt.length = w2.maxDepth + 2
      rw [hstart, hmax]
      exact h.start_len
    array_len := by
      change w2.isArray.length = w2.maxDepth + 2
      rw [harr, hmax]
      exact h.array_len
    depth_len := by change w2.depth < w2.startAt.length; rw [hdepth2, hstart]; exact h.depth_len
    starts := by
      intro d hd hle
      have hle' : d ≤ w.depth := by
        change d ≤ w2.depth at hle
        simpa [hdepth2] using hle
      have := h.starts d hd hle'
      change w2.startAt.getD d 0 < w2.tape.ptr
      rw [hstart]
      exact Nat.lt_of_lt_of_le this hptrge
    pad_ptr := by intro _ hsne ha ho; simp at ho
    continue_pad_ptr := by
      intro _ hgepos hle
      have hpos : w2.pos = w.pos + 2 := by simp [hpos]
      have : w.pos + 2 = w.nreal := by
        have hge' : w2.nreal ≤ w2.pos := hgepos
        have hle' : w2.pos ≤ w2.nreal + 1 := hle
        rw [hpos, hn] at hge'
        rw [hpos, hn] at hle'
        omega
      have hb := indexesOk_base_le h.ok (w.pos + 1)
      change w2.tape.ptr ≤ w2.input.length + 3
      rw [hin]
      omega
    close_ptr_bound := by intro hs'; simp at hs'
    tight_array_begin := by intro hs'; simp at hs'
    tight_array_continue := by intro hs'; simp at hs'
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by
      intro _ hlt
      have hpos : w2.pos = w.pos + 2 := by simp [hpos]
      have hptr : w2.tape.ptr ≤ w.tape.ptr + 2 := by
        simpa [w2, v, Walker.advance] using hp
      have hb := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      rw [hadd] at hb
      change w2.tape.ptr ≤ baseAt w2.indexes w2.nreal w2.pos w2.input.length + 2
      rw [hidx, hn, hpos, hin]
      omega
    tight_object_field := by intro hs'; simp at hs'
    tight_object_begin := by intro hs'; simp at hs'
    object_field_pos := by intro hs'; simp at hs'
    first_sentinel_ptr := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by
      intro _ heq
      have hpos : w2.pos = w.pos + 2 := by simp [hpos]
      have : w.pos + 2 = w.nreal := by
        change w2.pos = w2.nreal at heq
        rw [hpos, hn] at heq
        exact heq
      have hb := indexesOk_base_le h.ok (w.pos + 1)
      change w2.tape.ptr ≤ w2.input.length + 2
      rw [hin]
      omega
    scope_pad_ptr := by intro hs'; simp at hs'
    late_array_ptr := by intro hs'; simp at hs'
    late_object_ptr := by
      intro _ hlate
      have hpos : w2.pos = w.pos + 2 := by simp [hpos]
      change w2.nreal + 1 < w2.pos at hlate
      rw [hpos, hn] at hlate
      omega
    begin_pos := by intro hbeg; simp at hbeg
    depth_pos := by
      intro _
      change 0 < w2.depth
      rw [hdepth2]
      exact hdepth
    value_pos := by intro hval; simp at hval
    pos_pos := by
      change 1 ≤ w2.pos
      rw [hpos]
      omega
    array_cont_pos := by intro hs'; simp at hs'
    object_cont_pos := by
      intro _
      change w2.pos ≤ w2.nreal + 2
      rw [hpos, hn]
      omega
    array_cont_pad := by intro hs'; simp at hs'
    object_cont_pad := by
      intro _ heq
      -- a real field value cannot land on the second sentinel
      change w2.pos = w2.nreal + 1 at heq
      rw [hpos, hn] at heq
      omega
    array_value_ne := by intro hs'; simp at hs'
    array_value_pad := by intro hs' hlt; simp at hs'
    first_byte := by
      change w2.input.getD 0 0 ≠ 0x5D ∧ w2.input.getD 0 0 ≠ 0x7D
      rw [hin]
      exact h.first_byte
    first_comma := by
      change w2.input.getD 0 0 ≠ 0x2C
      rw [hin]
      exact h.first_comma
    last_token := by
      intro hnpos
      have hnpos' : 0 < w2.nreal := hnpos
      have hn' : 0 < w.nreal := by simpa [hn] using hnpos'
      have hlast := h.last_token hn'
      change
        readIndex w2.input w2.pad (w2.indexes.getD (w2.nreal - 1) 0) = 0x5D ∨
        readIndex w2.input w2.pad (w2.indexes.getD (w2.nreal - 1) 0) = 0x7D
      rw [hin, hpad, hidx, hn]
      exact hlast
    scope_pos := by intro hs'; simp at hs'
    scope_tight := by intro hs'; simp at hs'
    scope_first := by intro hs'; simp at hs'
    scope_array_pad := by intro hs'; simp at hs'
    scope_pad_ne_comma := by intro hs'; simp at hs'
  }

theorem field_primitive_fail_bound (w : Walker) (h : Pot w) (hs : w.state = .objectField)
    (hreal : w.pos < w.nreal) (hcolon : w.peek = 0x3A) :
    (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).1.tape.stored ≤
      w.input.length + 5 := by
  have hnext := field_colon_next h hs hreal hcolon
  have hptr0 := field_after_colon_ptr h hs hreal
  have hstored := parse_stored_le (w := w.advance.1.advance.1) w.advance.1.peek
    (by simpa [Walker.advance] using h.stored_le)
  have hp := parse_ptr_le (w := w.advance.1.advance.1) w.advance.1.peek
  have hb := indexesOk_base_le h.ok (w.pos + 1)
  have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
  have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
  rw [hadd] at hb2
  have hptr : (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).1.tape.ptr ≤
      w.input.length + 2 := by
    have hp' : (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).1.tape.ptr ≤
        w.tape.ptr + 2 := by
      simpa [Walker.advance] using hp
    omega
  have hsle := hstored
  omega

theorem step_objectField (w : Walker) (h : Pot w) (hs : w.state = .objectField) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  by_cases hcolon : w.peek = 0x3A
  · by_cases hreal : w.pos < w.nreal
    · have hnext := field_colon_next h hs hreal hcolon
      by_cases hobj : w.advance.1.peek = 0x7B
      · by_cases hempty : w.advance.1.advance.1.peek = 0x7D
        · have hstep : step w =
              .cont { w.advance.1.advance.1.advance.1 with
                tape := w.advance.1.advance.1.advance.1.tape.append.append
                state := .objectContinue } := by
            simp [step, hs, Walker.advance, hcolon]
            intro himp
            have hA : ({ w with pos := w.pos + 1 } : Walker).peek = 0x7B := by
              simpa [Walker.advance] using hobj
            have hB : ({ w with pos := w.pos + 1 + 1 } : Walker).peek = 0x7D := by
              simpa [Walker.advance] using hempty
            exact (himp hA hB).elim
          rw [hstep]
          exact field_empty_object w h hs hreal hcolon hobj hempty
        · have hstep : step w =
              .cont { w.advance.1.advance.1 with state := .objectBegin } := by
            unfold step
            rw [hs]
            simp [Walker.advance, hcolon, hobj]
            have hne : ¬ ({ w with pos := w.pos + 1 + 1 } : Walker).peek = 0x7D := by
              simpa [Walker.advance] using hempty
            split
            · rename_i hboth
              exact (hne hboth.2).elim
            · rename_i hneobj
              have hnotarr : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x5B := by
                intro harr
                have : (0x7B : UInt8) = 0x5B := hobj.symm.trans (by simpa [Walker.advance] using harr)
                cases this
              split
              · rename_i harr
                exact (hnotarr harr.1).elim
              · split
                · rename_i hobj2
                  rfl
                · rename_i hneobj2
                  exact (hneobj2 (by simpa [Walker.advance] using hobj)).elim
          rw [hstep]
          exact field_open_begin w h hs hreal hcolon hobj
      · by_cases harr : w.advance.1.peek = 0x5B
        · by_cases hempty : w.advance.1.advance.1.peek = 0x5D
          · have hstep : step w =
                .cont { w.advance.1.advance.1.advance.1 with
                  tape := w.advance.1.advance.1.advance.1.tape.append.append
                  state := .objectContinue } := by
              unfold step
              rw [hs]
              simp [Walker.advance, hcolon, hobj]
              have hA : ({ w with pos := w.pos + 1 } : Walker).peek = 0x5B := by
                simpa [Walker.advance] using harr
              have hB : ({ w with pos := w.pos + 1 + 1 } : Walker).peek = 0x5D := by
                simpa [Walker.advance] using hempty
              have hobj' : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x7B := by
                simpa [Walker.advance] using hobj
              have hcondObj :
                  ((({ w with pos := w.pos + 1 } : Walker).peek == 0x7B) &&
                    (({ w with pos := w.pos + 1 + 1 } : Walker).peek == 0x7D)) = false := by
                simp [hobj']
              have hcondArr :
                  ((({ w with pos := w.pos + 1 } : Walker).peek == 0x5B) &&
                    (({ w with pos := w.pos + 1 + 1 } : Walker).peek == 0x5D)) = true := by
                simp [hA, hB]
              split
              · rename_i hopen
                exact (hobj' hopen).elim
              · simp [hA, hB]
            rw [hstep]
            exact field_empty_array w h hs hreal hcolon harr hempty
          · have hstep : step w =
                .cont { w.advance.1.advance.1 with state := .arrayBegin } := by
              unfold step
              rw [hs]
              simp [Walker.advance, hcolon, hobj, harr]
              have hne : ¬ ({ w with pos := w.pos + 1 + 1 } : Walker).peek = 0x5D := by
                simpa [Walker.advance] using hempty
              have hobj' : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x7B := by
                simpa [Walker.advance] using hobj
              have harr' : ({ w with pos := w.pos + 1 } : Walker).peek = 0x5B := by
                simpa [Walker.advance] using harr
              split
              · rename_i hopen
                exact (hobj' hopen.1).elim
              · simp [harr, hne]
            rw [hstep]
            exact field_open_array w h hs hreal hcolon harr
        · by_cases hok :
              (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).2 = true
          · have hstep : step w =
                .cont { (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).1 with
                  state := .objectContinue } := by
              unfold step
              rw [hs]
              simp [Walker.advance, hcolon, hobj, harr]
              have hok' :
                  (parsePrimitive ({ w with pos := w.pos + 1 + 1 } : Walker)
                    ({ w with pos := w.pos + 1 } : Walker).peek false).2 = true := by
                simpa [Walker.advance] using hok
              have hobj' : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x7B := by
                simpa [Walker.advance] using hobj
              have harr' : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x5B := by
                simpa [Walker.advance] using harr
              have hcondObj :
                  ((({ w with pos := w.pos + 1 } : Walker).peek == 0x7B) &&
                    (({ w with pos := w.pos + 1 + 1 } : Walker).peek == 0x7D)) = false := by
                simp [hobj']
              have hcondArr :
                  ((({ w with pos := w.pos + 1 } : Walker).peek == 0x5B) &&
                    (({ w with pos := w.pos + 1 + 1 } : Walker).peek == 0x5D)) = false := by
                simp [harr']
              simp [hcondObj, hcondArr, hobj', harr', hok']
            rw [hstep]
            exact field_primitive_continue w h hs hreal hcolon hok
          · have hstep : step w =
                .done (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).1.tape.stored := by
              unfold step
              rw [hs]
              have hflag :
                  (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).2 = false := by
                cases hb : (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).2
                · rfl
                · exact (hok hb).elim
              simp [Walker.advance, hcolon, hobj, harr]
              have hflag' :
                  (parsePrimitive ({ w with pos := w.pos + 1 + 1 } : Walker)
                    ({ w with pos := w.pos + 1 } : Walker).peek false).2 = false := by
                simpa [Walker.advance] using hflag
              have hobj' : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x7B := by
                simpa [Walker.advance] using hobj
              have harr' : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x5B := by
                simpa [Walker.advance] using harr
              have hcondObj :
                  ((({ w with pos := w.pos + 1 } : Walker).peek == 0x7B) &&
                    (({ w with pos := w.pos + 1 + 1 } : Walker).peek == 0x7D)) = false := by
                simp [hobj']
              have hcondArr :
                  ((({ w with pos := w.pos + 1 } : Walker).peek == 0x5B) &&
                    (({ w with pos := w.pos + 1 + 1 } : Walker).peek == 0x5D)) = false := by
                simp [harr']
              simp [hcondObj, hcondArr, hobj', harr', hflag']
            rw [hstep]
            exact field_primitive_fail_bound w h hs hreal hcolon
    · -- padding colon: the value byte is the same padding byte
      have hpos : w.pos = w.nreal := by
        have := h.object_field_pos hs
        omega
      have hpadpeek : w.peek = w.pad :=
        peek_padding_field h (by omega) (by omega)
      have hpad : w.pad = 0x3A := hpadpeek.symm.trans hcolon
      have hstep : step w =
          .done (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).1.tape.stored := by
        unfold step
        rw [hs]
        have hc : (w.peek != 0x3A) = false := by simp [hcolon]
        simp [Walker.advance, hc]
        have hv : w.advance.1.peek = 0x3A := by
          have hlen := indexes_length h
          have hp : w.pos + 1 < w.indexes.length := by omega
          have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos + 1) hp
          have hd : w.indexes.drop (w.pos + 1) =
              w.indexes.getD (w.pos + 1) 0 :: w.indexes.drop (w.pos + 2) := by
            rw [hdrop]
            simp [List.getD, hp]
          have hpeek := peek_drop w.advance.1 _ _ (by simpa [Walker.advance] using hd)
          have hidx : w.indexes.getD (w.pos + 1) 0 = w.input.length := by
            rw [hpos]
            exact indexes_sentinel1 h
          rw [hpeek]
          unfold readIndex
          have hnot : ¬ w.indexes[w.pos + 1]?.getD 0 < w.input.length := by
            change ¬ w.indexes.getD (w.pos + 1) 0 < w.input.length
            rw [hidx]
            exact Nat.lt_irrefl _
          have heqidx : w.indexes[w.pos + 1]?.getD 0 = w.input.length := hidx
          simp [Walker.advance, hnot, heqidx, hpad]
        have hnotobj : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x7B := by
          intro hobj
          have : (0x3A : UInt8) = 0x7B := hv.symm.trans (by simpa [Walker.advance] using hobj)
          cases this
        have hnotarr : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x5B := by
          intro harr
          have : (0x3A : UInt8) = 0x5B := hv.symm.trans (by simpa [Walker.advance] using harr)
          cases this
        split
        · rename_i hboth
          exact (hnotobj hboth.1).elim
        · split
          · rename_i hboth
            exact (hnotarr hboth.1).elim
          · have hv' : ({ w with pos := w.pos + 1 } : Walker).peek = 0x3A := by
              simpa [Walker.advance] using hv
            simp [hv', parse_colon_fails]
      rw [hstep]
      have hstored :
          (parsePrimitive w.advance.1.advance.1 w.advance.1.peek false).1.tape.stored =
            w.tape.stored := by
        have hv : w.advance.1.peek = 0x3A := by
          -- the padding value byte is the colon
          have hlen := indexes_length h
          have hp : w.pos + 1 < w.indexes.length := by omega
          have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos + 1) hp
          have hd : w.indexes.drop (w.pos + 1) =
              w.indexes.getD (w.pos + 1) 0 :: w.indexes.drop (w.pos + 2) := by
            rw [hdrop]
            simp [List.getD, hp]
          have hpeek := peek_drop w.advance.1 _ _ (by simpa [Walker.advance] using hd)
          have hidx : w.indexes.getD (w.pos + 1) 0 = w.input.length := by
            rw [hpos]
            exact indexes_sentinel1 h
          rw [hpeek]
          unfold readIndex
          have hnot : ¬ w.indexes[w.pos + 1]?.getD 0 < w.input.length := by
            change ¬ w.indexes.getD (w.pos + 1) 0 < w.input.length
            rw [hidx]
            exact Nat.lt_irrefl _
          have heqidx : w.indexes[w.pos + 1]?.getD 0 = w.input.length := hidx
          simp [Walker.advance, hnot, heqidx, hpad]
        have hpeek : w.advance.1.peek = 0x3A := hv
        have hparse := parse_colon_fails w.advance.1.advance.1
        -- parse sees the advanced walker and the colon byte
        have : w.advance.1.advance.1.tape.stored = w.tape.stored := by
          simp [Walker.advance]
        rw [show w.advance.1.peek = 0x3A from hpeek] at *
        simp [parse_colon_fails, Walker.advance]
      rw [hstored]
      exact done_bound h
  · exact step_objectField_no_colon w h hs hcolon

end TapeBound




