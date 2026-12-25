import TapeBound.States

/-!
Potential preservation for the three object states.
-/

namespace TapeBound

theorem parse_quote (w : Walker) :
    parsePrimitive w 0x22 false = ({ w with tape := w.tape.append }, true) := by
  simp [parsePrimitive]

theorem objectBegin_ptr_le {w : Walker} (h : Pot w) (hs : w.state = .objectBegin) :
    w.tape.ptr ≤ baseAt w.indexes w.nreal w.pos w.input.length + 2 := by
  have := h.charge
  simp [hs, expecting] at this
  omega

theorem step_objectBegin (w : Walker) (h : Pot w) (hs : w.state = .objectBegin) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  have hbegin := h.begin_pos (Or.inr hs)
  have hptr0 := objectBegin_ptr_le h hs
  have hbase := indexesOk_base_le h.ok w.pos
  by_cases hd : w.depth + 1 ≥ w.maxDepth
  · have hstep : step w = .done w.tape.stored := by
      unfold step
      rw [hs]
      simp [hd]
    rw [hstep]
    have := pot_stored_le h
    omega
  · skip
    let w1 : Walker := { w with
      depth := w.depth + 1
      isArray := setAt w.isArray (w.depth + 1) false
      startAt := setAt w.startAt (w.depth + 1) w.tape.ptr
      tape := w.tape.skip }
    have hlt : w.depth + 1 < w.startAt.length := by
      have : w.depth + 1 < w.maxDepth := Nat.lt_of_not_ge hd
      have := h.start_len
      omega
    by_cases hkey : w1.advance.2 = 0x22
    · have hpeek : w1.peek = 0x22 := by
        simpa [Walker.advance] using hkey
      have hstep : step w =
          .cont { (parsePrimitive w1.advance.1 0x22 false).1 with state := .objectField } := by
        unfold step
        rw [hs]
        simp [hd]
        have hp : ({ w with
            depth := w.depth + 1
            isArray := setAt w.isArray (w.depth + 1) false
            startAt := setAt w.startAt (w.depth + 1) w.tape.ptr
            tape := w.tape.skip
            state := .objectBegin } : Walker).advance.2 = 0x22 := by
          simpa [w1, hs] using hkey
        rw [hp]
        simp [parse_quote, Walker.advance, w1]
      have hparse := parse_quote w1.advance.1
      rw [hstep, hparse]
      let w2 : Walker := { w1.advance.1 with
        tape := w1.advance.1.tape.append
        state := .objectField }
      have hpos2 : w2.pos = w.pos + 1 := by simp [w2, w1, Walker.advance]
      have hptr2 : w2.tape.ptr = w.tape.ptr + 2 := by
        simp [w2, w1, Walker.advance, Tape.skip, Tape.append, Tape.store]
      refine {
        ok := h.ok
        stored_le := by
          have := stored_le_ptr_append (stored_le_ptr_skip h.stored_le)
          simpa [w2, w1, Walker.advance] using this
        charge := by
          simp [w2, w1, Walker.advance, expecting, Tape.skip, Tape.append, Tape.store]
          change w.tape.ptr ≤
            baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1
          have hb := real_advance_base h hbegin
          omega
        start_len := by
          simp [w2, w1, Walker.advance, setAtLen, h.start_len]
        array_len := by
          simp [w2, w1, Walker.advance, setAtLen, h.array_len]
        depth_len := by
          simp [w2, w1, Walker.advance, setAtLen]
          have := h.start_len
          omega
        starts := by
          intro d hdpos hle
          simp [w2, w1, Walker.advance, Tape.skip, Tape.append, Tape.store]
          by_cases heq : d = w.depth + 1
          · subst heq
            change (setAt w.startAt (w.depth + 1) w.tape.ptr).getD (w.depth + 1) 0 <
              w.tape.ptr + 2
            rw [getD_set_eq _ _ _ _ hlt]
            omega
          · have hne : w.depth + 1 ≠ d := fun hh => heq hh.symm
            change (setAt w.startAt (w.depth + 1) w.tape.ptr).getD d 0 < w.tape.ptr + 2
            rw [getD_set_ne _ _ _ _ _ hne]
            have hdle : d ≤ w.depth := by
              change d ≤ w.depth + 1 at hle
              omega
            have := h.starts d hdpos hdle
            omega
        pad_ptr := by
          intro hge _ _ _
          simp [w2, w1, Walker.advance, Tape.skip, Tape.append, Tape.store] at hge ⊢
          have hb := base_le_len_pred h.ok hbegin
          omega
        continue_pad_ptr := by intro hs'; simp [w2] at hs'
        close_ptr_bound := by intro hs'; simp [w2] at hs'
        tight_array_begin := by intro hs'; simp [w2] at hs'
        tight_array_continue := by intro hs'; simp [w2] at hs'
        tight_array_value := by intro hs'; simp [w2] at hs'
        tight_object_continue := by intro hs'; simp [w2] at hs'
        tight_object_field := by
          intro _
          have hkeybyte : w.input.getD (w.indexes.getD w.pos 0) 0 = 0x22 := by
            have := peek_real h hbegin
            -- w1 has the same position as w
            have hp : w1.peek = w.peek := by simp [w1, Walker.peek]
            rw [← hp, hpeek] at this
            exact this.symm
          have hgap := indexesOk_quote_gap h.ok (pos := w.pos + 1)
            (by omega) (by omega)
            (by
              have : w.pos + 1 - 1 = w.pos := by omega
              simpa [this] using hkeybyte)
          have hptr0 := h.tight_object_begin hs
          simp [w2, w1, Walker.advance, Tape.skip, Tape.append, Tape.store]
          have hbase :
              baseAt w.indexes w.nreal w.pos w.input.length + 2 ≤
                baseAt w.indexes w.nreal (w.pos + 1) w.input.length := by
            simpa using hgap
          omega
        tight_object_begin := by intro hs'; simp [w2] at hs'
        object_field_pos := by
          intro _
          simp [w2, w1, Walker.advance]
          omega
        first_sentinel_ptr := by intro hs'; simp [w2] at hs'
        first_sentinel_object_ptr := by intro hs'; simp [w2] at hs'
        scope_pad_ptr := by intro hs'; simp [w2] at hs'
        late_array_ptr := by intro hs'; simp [w2] at hs'
        late_object_ptr := by intro hs'; simp [w2] at hs'
        begin_pos := by intro hbeg; simp [w2] at hbeg
        depth_pos := by
          intro _
          change 0 < w.depth + 1
          omega
        value_pos := by
          intro _
          simp [w2, w1, Walker.advance]
          omega
        pos_pos := by simp [w2, w1, Walker.advance]
        array_cont_pos := by intro hs'; simp [w2] at hs'
        object_cont_pos := by intro hs'; simp [w2] at hs'
        array_cont_pad := by intro hs'; simp [w2] at hs'
        object_cont_pad := by intro hs'; simp [w2] at hs'
        array_value_ne := by intro hs'; simp [w2] at hs'
        array_value_pad := by intro hs' hlt; simp [w2] at hs'
        first_byte := h.first_byte
        first_comma := h.first_comma
        last_token := h.last_token
        scope_pos := by intro hs'; simp [w2] at hs'
        scope_tight := by intro hs'; simp [w2] at hs'
        scope_first := by intro hs'; simp [w2] at hs'
        scope_array_pad := by intro hs'; simp [w2] at hs'
        scope_pad_ne_comma := by intro hs'; simp [w2] at hs'
      }
    · have hne : w1.peek ≠ 0x22 := by
        intro heq
        apply hkey
        simpa [Walker.advance] using heq
      have hstep : step w = .done w1.advance.1.tape.stored := by
        unfold step
        rw [hs]
        simp [hd]
        have hp : ({ w with
            depth := w.depth + 1
            isArray := setAt w.isArray (w.depth + 1) false
            startAt := setAt w.startAt (w.depth + 1) w.tape.ptr
            tape := w.tape.skip
            state := .objectBegin } : Walker).peek ≠ 0x22 := by
          simpa [w1, hs] using hne
        simp [hp, w1, Walker.advance]
      rw [hstep]
      have hstored := stored_le_ptr_skip h.stored_le
      have : w1.tape.ptr = w.tape.ptr + 1 := rfl
      have hb := base_le_len_pred h.ok hbegin
      have : w1.advance.1.tape.stored ≤ w.input.length + 3 := by
        change w.tape.skip.stored ≤ w.input.length + 3
        have hsle : w.tape.skip.stored ≤ w.tape.skip.ptr := hstored
        have hptr : w.tape.skip.ptr = w.tape.ptr + 1 := rfl
        omega
      omega


theorem close_object_pos (w : Walker) (h : Pot w) (hs : w.state = .objectContinue)
    (hclose : w.advance.2 == 0x7D) : w.pos ≤ w.nreal + 1 := by
  have hposle := h.object_cont_pos hs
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
    have hbyte : w.peek = 0x7D := by
      have : w.advance.2 = 0x7D := by simpa [beq_iff_eq] using hclose
      simpa [Walker.advance] using this
    have := h.first_byte.2
    rw [← hpeek, hbyte] at this
    exact (this rfl).elim

theorem close_object_cont (w : Walker) (h : Pot w) (hs : w.state = .objectContinue)
    (_hclose : w.advance.2 == 0x7D) :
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
          exact close_object_pos w h hs _hclose
        have hptr := h.continue_pad_ptr (Or.inr hs) (by omega) hle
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
    first_sentinel_object_ptr := by intro hs'; simp at hs'
    scope_pad_ptr := by
      intro _ hge hle
      -- scopeEnd pointer after a padding close
      have hle' := close_object_pos w h hs _hclose
      by_cases hreal : w.pos < w.nreal
      · have ht := h.tight_object_continue hs hreal
        have hb := base_le_len_pred (pot_ok h) hreal
        have hptr : (w.tape.append.store (listGetNat w.startAt w.depth)).ptr = w.tape.ptr + 1 := rfl
        change w.tape.ptr + 1 ≤ w.input.length + 3
        omega
      · have hpos : w.pos = w.nreal := by
          -- the scope position is one past the closer
          have : w.pos + 1 ≤ w.nreal + 1 := by
            simpa [w1, Walker.advance] using hle
          omega
        have := h.first_sentinel_object_ptr hs hpos
        change w.tape.ptr + 1 ≤ w.input.length + 3
        omega
    first_byte := by simpa [w1, Walker.advance] using h.first_byte
    first_comma := by simpa [w1, Walker.advance] using h.first_comma
    last_token := by intro hn; simpa [w1, Walker.advance] using pot_last h hn
    scope_pos := by
      intro _
      have := close_object_pos w h hs _hclose
      simp [w1, Walker.advance]
      omega
    scope_array_pad := by
      intro _ heq _
      have hpos : w.pos = w.nreal := by
        simp [w1, Walker.advance] at heq
        omega
      have hpeek := peek_of_sentinel h (Or.inl hpos)
      have hbyte : w.peek = 0x7D := by
        have : w.advance.2 = 0x7D := by simpa [beq_iff_eq] using _hclose
        simpa [Walker.advance] using this
      have hpad : w.pad = 0x7D := hpeek.symm.trans hbyte
      intro hcomma
      have : (0x7D : UInt8) = 0x2C := hpad.symm.trans hcomma
      cases this
    scope_pad_ne_comma := by
      intro _ heq
      have hpos : w.pos = w.nreal := by
        simp [w1, Walker.advance] at heq
        omega
      have hpeek := peek_of_sentinel h (Or.inl hpos)
      have hbyte : w.peek = 0x7D := by
        have : w.advance.2 = 0x7D := by simpa [beq_iff_eq] using _hclose
        simpa [Walker.advance] using this
      have hpad : w.pad = 0x7D := hpeek.symm.trans hbyte
      intro hcomma
      have : (0x7D : UInt8) = 0x2C := hpad.symm.trans hcomma
      cases this
    scope_tight := by
      intro _ hreal
      have hpos : w.pos + 1 < w.nreal := by
        simpa [w1, Walker.advance] using hreal
      have hold : w.pos < w.nreal := by omega
      have ht := h.tight_object_continue hs hold
      have hb := real_advance_base h hold
      change w.tape.ptr + 1 ≤
        baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 2
      omega
    scope_first := by
      intro _ heq
      have hpos : w.pos + 1 = w.nreal := by
        simpa [w1, Walker.advance] using heq
      have hold : w.pos < w.nreal := by omega
      have ht := h.tight_object_continue hs hold
      have hb := base_le_len_pred h.ok hold
      change w.tape.ptr + 1 ≤ w.input.length + 2
      omega
  }



theorem step_objectContinue_close_or_done (w : Walker) (h : Pot w)
    (hs : w.state = .objectContinue) (hcomma : w.peek ≠ 0x2C) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  by_cases hclose : w.peek = 0x7D
  · have hstep : step w =
        .cont { w.advance.1 with
          tape := w.advance.1.tape.append.store (listGetNat w.advance.1.startAt w.advance.1.depth)
          state := .scopeEnd } := by
      unfold step
      rw [hs]
      simp [hcomma, hclose, Walker.advance]
    rw [hstep]
    have hcloseb : w.advance.2 == 0x7D := by
      simp [Walker.advance, hclose]
    exact close_object_cont w h hs hcloseb
  · have hstep : step w = .done w.advance.1.tape.stored := by
      unfold step
      rw [hs]
      simp [hcomma, hclose, Walker.advance]
    rw [hstep]
    simpa [Walker.advance] using done_bound h




theorem comma_advance_lt_nreal {w : Walker} (h : Pot w) (hp : w.pos < w.nreal)
    (hcomma : w.peek = 0x2C) : w.pos + 1 < w.nreal := by
  by_cases hlt : w.pos + 1 < w.nreal
  · exact hlt
  · have heq : w.pos + 1 = w.nreal := by omega
    have hn : 0 < w.nreal := by omega
    have hbyte := peek_real h hp
    have hlast := last_real_is_close h hn
    have hidx : w.indexes.getD (w.nreal - 1) 0 = w.indexes.getD w.pos 0 := by
      congr 1; omega
    rw [hbyte] at hcomma
    rw [← hidx] at hcomma
    cases hlast with
    | inl h5 =>
      have : (0x5D : UInt8) = 0x2C := h5.symm.trans hcomma
      cases this
    | inr h7 =>
      have : (0x7D : UInt8) = 0x2C := h7.symm.trans hcomma
      cases this

theorem step_objectContinue_comma_pad (w : Walker) (h : Pot w)
    (hs : w.state = .objectContinue) (hpos : w.pos = w.nreal)
    (hcomma : w.peek = 0x2C) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  have hpad : w.pad = 0x2C := by
    have := peek_of_sentinel h (Or.inl hpos)
    exact this.symm.trans hcomma
  have hkey : w.advance.1.peek ≠ 0x22 := by
    have hpos1 : w.pos + 1 = w.nreal + 1 := by omega
    have hidx : w.indexes.getD (w.pos + 1) 0 = w.input.length := by
      rw [hpos1]
      exact indexes_sentinel1 h
    have hlt : w.pos + 1 < w.indexes.length := by
      have := indexes_length h
      omega
    have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos + 1) hlt
    have hd : w.indexes.drop (w.pos + 1) =
        w.indexes.getD (w.pos + 1) 0 :: w.indexes.drop (w.pos + 2) := by
      rw [hdrop]
      simp [List.getD, hlt]
    have hpe : w.advance.1.peek = w.pad := by
      have := peek_drop w.advance.1 _ _ (by simpa [Walker.advance] using hd)
      rw [this]
      unfold readIndex
      have hnot : ¬ w.indexes[w.pos + 1]?.getD 0 < w.input.length := by
        change ¬ w.indexes.getD (w.pos + 1) 0 < w.input.length
        rw [hidx]
        exact Nat.lt_irrefl _
      have heqidx : w.indexes[w.pos + 1]?.getD 0 = w.input.length := hidx
      have hin : w.advance.1.input = w.input := by simp [Walker.advance]
      have hp : w.advance.1.pad = w.pad := by simp [Walker.advance]
      simp [hin, hp, hnot, heqidx]
    intro hquote
    have : w.pad = 0x22 := hpe.symm.trans hquote
    have : (0x2C : UInt8) = 0x22 := hpad.symm.trans this
    cases this
  have hstep : step w = .done w.advance.1.advance.1.tape.stored := by
    unfold step
    rw [hs]
    simp [hcomma, Walker.advance]
    have hk : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x22 := by
      simpa [Walker.advance] using hkey
    simp [hk, Walker.advance]
  rw [hstep]
  simpa [Walker.advance] using done_bound h


theorem pot_objectField_after_comma (w : Walker) (h : Pot w)
    (hs : w.state = .objectContinue) (hreal : w.pos < w.nreal)
    (hcomma : w.peek = 0x2C) (hkey : w.advance.1.peek = 0x22) :
    Pot { w.advance.1.advance.1 with
      tape := w.advance.1.advance.1.tape.append
      state := .objectField } := by
  let w2 := w.advance.1.advance.1
  have hnext := comma_advance_lt_nreal h hreal hcomma
  have hcharge := h.charge
  simp [hs, expecting] at hcharge
  have hdepth := h.depth_pos (by simp [hs])
  refine {
    ok := indexesOk_same h (by simp [w2, Walker.advance]) (by simp [w2, Walker.advance])
      (by simp [w2, Walker.advance])
    stored_le := by
      have := stored_le_ptr_append h.stored_le
      simpa [w2, Walker.advance] using this
    charge := by
      simp [w2, Walker.advance, expecting, Tape.append, Tape.store]
      change w.tape.ptr ≤
        baseAt w.indexes w.nreal (w.pos + 1 + 1) w.input.length + 2
      have hb1 := real_advance_base h hreal
      have hb2 := Nat.succ_le_of_lt (base_advance_real h.ok hnext)
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      rw [hadd]
      have ht := h.tight_object_continue hs hreal
      have hb1' :
          baseAt w.indexes w.nreal w.pos w.input.length + 2 ≤
            baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 :=
        Nat.succ_le_succ hb1
      have h1 : w.tape.ptr ≤
          baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 :=
        Nat.le_trans ht hb1'
      have hb2' :
          baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 1 ≤
            baseAt w.indexes w.nreal (w.pos + 2) w.input.length := hb2
      have h2 : w.tape.ptr ≤
          baseAt w.indexes w.nreal (w.pos + 2) w.input.length :=
        Nat.le_trans h1 hb2'
      exact Nat.le_trans h2 (Nat.le_add_right _ _)
    start_len := by simpa [w2, Walker.advance] using h.start_len
    array_len := by simpa [w2, Walker.advance] using h.array_len
    depth_len := by simpa [w2, Walker.advance] using h.depth_len
    starts := by
      intro d hd hle
      have := h.starts d hd (by simpa [w2, Walker.advance] using hle)
      change w.startAt.getD d 0 < w.tape.ptr + 1
      omega
    pad_ptr := by
      intro hge _ _ _
      simp [w2, Walker.advance, Tape.append, Tape.store] at hge ⊢
      -- two advances from a real comma keep the field position at most nreal
      have ht := h.tight_object_continue hs hreal
      have hb := base_le_len_pred h.ok hreal
      omega
    continue_pad_ptr := by intro hs'; simp at hs'
    close_ptr_bound := by intro hs'; simp at hs'
    tight_array_begin := by intro hs'; simp at hs'
    tight_array_continue := by intro hs'; simp at hs'
    tight_array_value := by intro hs'; simp at hs'
    tight_object_continue := by intro hs'; simp at hs'
    tight_object_field := by
      intro _
      have hnext := comma_advance_lt_nreal h hreal hcomma
      have hkeybyte :
          w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 = 0x22 := by
        have hlen := indexes_length h
        have hp : w.pos + 1 < w.indexes.length := by omega
        have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos + 1) hp
        have hd : w.indexes.drop (w.pos + 1) =
            w.indexes.getD (w.pos + 1) 0 :: w.indexes.drop (w.pos + 2) := by
          rw [hdrop]
          simp [List.getD, hp]
        have hpeek : w.advance.1.peek =
            readIndex w.input w.pad (w.indexes.getD (w.pos + 1) 0) := by
          simpa [Walker.advance] using peek_drop w.advance.1 _ _ (by
            simpa [Walker.advance] using hd)
        have hidx : w.indexes.getD (w.pos + 1) 0 < w.input.length :=
          indexesOk_real_lt h.ok hnext
        have hlt : w.indexes[w.pos + 1]?.getD 0 < w.input.length := hidx
        have : readIndex w.input w.pad (w.indexes.getD (w.pos + 1) 0) =
            w.input.getD (w.indexes.getD (w.pos + 1) 0) 0 := by
          simp [readIndex, hlt, get]
        rw [hkey] at hpeek
        rw [← this, ← hpeek]
      have hgap := indexesOk_quote_gap h.ok (pos := w.pos + 2)
        (by omega) (by omega)
        (by
          have : w.pos + 2 - 1 = w.pos + 1 := by omega
          simpa [this] using hkeybyte)
      have ht := h.tight_object_continue hs hreal
      have hb1 := real_advance_base h hreal
      have hbase :
          baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 2 ≤
            baseAt w.indexes w.nreal (w.pos + 2) w.input.length := by
        simpa using hgap
      simp [w2, Walker.advance, Tape.append, Tape.store]
      have hsub : w.pos + 2 - 1 = w.pos + 1 := by omega
      have hadd : w.pos + 1 + 1 = w.pos + 2 := by omega
      rw [hsub] at hgap
      rw [hadd]
      omega
    tight_object_begin := by intro hs'; simp at hs'
    object_field_pos := by
      intro _
      have hnext := comma_advance_lt_nreal h hreal hcomma
      simp [w2, Walker.advance]
      omega
    first_sentinel_ptr := by intro hs'; simp at hs'
    first_sentinel_object_ptr := by intro hs'; simp at hs'
    scope_pad_ptr := by intro hs'; simp at hs'
    late_array_ptr := by intro hs'; simp at hs'
    late_object_ptr := by intro hs'; simp at hs'
    begin_pos := by intro hbeg; simp at hbeg
    depth_pos := by intro _; simpa [w2, Walker.advance] using hdepth
    value_pos := by
      intro _
      simp [w2, Walker.advance]
      omega
    pos_pos := by simp [w2, Walker.advance]
    array_cont_pos := by intro hs'; simp at hs'
    object_cont_pos := by intro hs'; simp at hs'
    array_cont_pad := by intro hs'; simp at hs'
    object_cont_pad := by intro hs'; simp at hs'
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


theorem step_objectContinue_comma_real (w : Walker) (h : Pot w)
    (hs : w.state = .objectContinue) (hreal : w.pos < w.nreal)
    (hcomma : w.peek = 0x2C) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  by_cases hkey : w.advance.1.peek = 0x22
  · have hstep : step w =
        .cont { w.advance.1.advance.1 with
          tape := w.advance.1.advance.1.tape.append
          state := .objectField } := by
      unfold step
      rw [hs]
      simp [hcomma, Walker.advance]
      have hk : ({ w with pos := w.pos + 1 } : Walker).peek = 0x22 := by
        simpa [Walker.advance] using hkey
      simp [hk, parse_quote, Walker.advance]
    rw [hstep]
    exact pot_objectField_after_comma w h hs hreal hcomma hkey
  · have hstep : step w = .done w.advance.1.advance.1.tape.stored := by
      unfold step
      rw [hs]
      simp [hcomma, Walker.advance]
      have hk : ¬ ({ w with pos := w.pos + 1 } : Walker).peek = 0x22 := by
        simpa [Walker.advance] using hkey
      simp [hk, Walker.advance]
    rw [hstep]
    simpa [Walker.advance] using done_bound h

theorem step_objectContinue (w : Walker) (h : Pot w) (hs : w.state = .objectContinue) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  by_cases hcomma : w.peek = 0x2C
  · by_cases hreal : w.pos < w.nreal
    · exact step_objectContinue_comma_real w h hs hreal hcomma
    · have hpos : w.pos = w.nreal := by
        have hle := h.object_cont_pos hs
        by_cases heq : w.pos = w.nreal
        · exact heq
        · have : w.pos = w.nreal + 1 ∨ w.pos = w.nreal + 2 := by omega
          cases this with
          | inl heq1 =>
            have hpad := h.object_cont_pad hs heq1
            have hpeek := peek_of_sentinel h (Or.inr heq1)
            have : w.pad = 0x2C := hpeek.symm.trans hcomma
            exact (hpad this).elim
          | inr heq2 =>
            have hlen := indexes_length h
            have hidx : w.indexes.getD w.pos 0 = 0 := by
              rw [heq2]; exact indexes_sentinel2 h
            have hne := input_nonempty_of_ok h
            have hpeek0 : w.peek = w.input.getD 0 0 := by
              have : w.pos < w.indexes.length := by omega
              have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos) this
              have hd : w.indexes.drop w.pos =
                  w.indexes.getD w.pos 0 :: w.indexes.drop (w.pos+1) := by
                rw [hdrop]; simp [List.getD, this]
              rw [peek_drop w _ _ hd, hidx]
              have hlenpos : 0 < w.input.length := by
                cases hinput : w.input with
                | nil => simp [hinput] at hne
                | cons _ _ => simp [hinput]
              simp [readIndex, hlenpos, get]
            have := h.first_comma
            rw [← hpeek0, hcomma] at this
            exact (this rfl).elim
      exact step_objectContinue_comma_pad w h hs hpos hcomma
  · exact step_objectContinue_close_or_done w h hs hcomma


theorem step_objectField_no_colon (w : Walker) (h : Pot w)
    (hs : w.state = .objectField) (hcolon : w.peek ≠ 0x3A) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  have hstep : step w = .done w.advance.1.tape.stored := by
    unfold step
    rw [hs]
    simp [hcolon, Walker.advance]
  rw [hstep]
  simpa [Walker.advance] using done_bound h


theorem objectField_after_colon_ptr {w : Walker} (h : Pot w)
    (hs : w.state = .objectField) (hreal : w.pos < w.nreal) :
    w.tape.ptr ≤ baseAt w.indexes w.nreal (w.pos + 1) w.input.length + 2 := by
  have := h.charge
  simp [hs, expecting] at this
  have hb := real_advance_base h hreal
  omega

end TapeBound
