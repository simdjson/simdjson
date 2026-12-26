import TapeBound.Step

/-!
Preservation of the stage-2 potential across one `walk_document` step.
-/

namespace TapeBound

theorem documentEnd_le (w : Walker) (hptr : w.tape.ptr ≤ w.input.length + 4)
    (hst : w.tape.stored ≤ w.tape.ptr) :
    documentEnd w ≤ w.input.length + 5 := by
  have h1 : w.tape.append.stored ≤ w.tape.append.ptr := stored_le_ptr_append hst
  have h2 : w.tape.append.ptr = w.tape.ptr + 1 := rfl
  simp [documentEnd, Tape.store]
  have : w.tape.append.stored ≤ w.input.length + 5 := by omega
  exact Nat.max_le.2 ⟨this, by omega⟩

theorem pot_ptr_le {w : Walker} (h : Pot w) :
    w.tape.ptr ≤ w.input.length + 4 := by
  have hb := indexesOk_base_le h.ok w.pos
  have hp := h.charge
  omega

theorem advance_pot_base {w : Walker} (h : Pot w) :
    baseAt w.indexes w.nreal w.pos w.input.length ≤
      baseAt w.indexes w.nreal (w.pos + 1) w.input.length :=
  (base_after_advance h.ok).1

/-- Closing a container writes the end word and the saved start word. -/
theorem close_ptr (w : Walker) :
    (w.tape.append.store (listGetNat w.startAt w.depth)).ptr = w.tape.ptr + 1 := rfl

theorem close_stored {w : Walker} (h : Pot w) (hd : 0 < w.depth) :
    (w.tape.append.store (listGetNat w.startAt w.depth)).stored ≤ w.tape.ptr + 1 := by
  have hstart := h.starts _ hd (Nat.le_refl w.depth)
  have happ : w.tape.append.stored ≤ w.tape.ptr + 1 := by
    have := stored_le_ptr_append h.stored_le
    simpa [Tape.append] using this
  have hlt : listGetNat w.startAt w.depth < w.tape.ptr + 1 :=
    Nat.lt_succ_of_lt hstart
  simp [Tape.store, listGetNat]
  exact Nat.max_le.2 ⟨happ, Nat.succ_le_of_lt hlt⟩

theorem step_arrayBegin (w : Walker) (h : Pot w) (hs : w.state = .arrayBegin) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  have hptr := pot_ptr_le h
  have hstored := h.stored_le
  have hpot := h.charge
  simp [hs, expecting] at hpot
  unfold step
  simp [hs]
  by_cases hd : w.depth + 1 ≥ w.maxDepth
  · simp [hd]
    omega
  · simp [hd]
    -- the continued walker
    let w' : Walker := { w with
      depth := w.depth + 1
      isArray := setAt w.isArray (w.depth + 1) true
      startAt := setAt w.startAt (w.depth + 1) w.tape.ptr
      tape := w.tape.skip
      state := .arrayValue }
    -- show Pot w'
    have hlenS : w.startAt.length = w.maxDepth + 2 := h.start_len
    have hlenA : w.isArray.length = w.maxDepth + 2 := h.array_len
    have hdepth : w.depth < w.startAt.length := h.depth_len
    have hlt : w.depth + 1 < w.startAt.length := by
      have : w.depth + 1 < w.maxDepth := Nat.lt_of_not_ge hd
      omega
    have hbegin : w.pos < w.nreal := h.begin_pos (Or.inl hs)
    have hpot' : Pot w' := {
      ok := h.ok
      stored_le := stored_le_ptr_skip hstored
      charge := by simp [w', expecting, Tape.skip]; omega
      start_len := by simp [w', setAtLen, hlenS]
      array_len := by simp [w', setAtLen, hlenA]
      depth_len := by simp [w', setAtLen, hlenS]; omega
      starts := by
        intro d hdpos hle
        simp [w', Tape.skip]
        by_cases heq : d = w.depth + 1
        · subst heq
          change (setAt w.startAt (w.depth + 1) w.tape.ptr).getD (w.depth + 1) 0 <
            w.tape.ptr + 1
          rw [getD_set_eq _ _ _ _ hlt]
          omega
        · have hne : w.depth + 1 ≠ d := fun hh => heq hh.symm
          change (setAt w.startAt (w.depth + 1) w.tape.ptr).getD d 0 < w.tape.ptr + 1
          rw [getD_set_ne _ _ _ _ _ hne]
          have hdle : d ≤ w.depth := by
            simp [w'] at hle
            omega
          have := h.starts d hdpos hdle
          omega
      pad_ptr := by
        intro hpos _ _ _
        simp [w'] at hpos
        omega
      late_array_ptr := by intro hs'; simp [w'] at hs'
      late_object_ptr := by intro hs'; simp [w'] at hs'
      begin_pos := by intro hbeg; simp [w'] at hbeg
      depth_pos := by intro _; simp [w']
      value_pos := by intro _; simp [w']; omega
      pos_pos := by simp [w']; exact h.pos_pos
      array_cont_pos := by intro hs'; simp [w'] at hs'
      object_cont_pos := by intro hs'; simp [w'] at hs'
      array_cont_pad := by intro hs'; simp [w'] at hs'
      object_cont_pad := by intro hs'; simp [w'] at hs'
      array_value_ne := by intro _; simp [w']; omega
      array_value_pad := by intro _ hlt; simp [w'] at hlt; omega
      tight_array_begin := by intro hs'; simp [w'] at hs'
      tight_array_continue := by intro hs'; simp [w'] at hs'
      tight_array_value := by
        intro _ hreal
        have hb := h.tight_array_begin hs
        simp [w', Tape.skip]
        -- begin_pos says the begin state is still on a real token
        have : w.pos < w.nreal := h.begin_pos (Or.inl hs)
        have hbase : baseAt w.indexes w.nreal w.pos w.input.length =
            baseAt w'.indexes w'.nreal w'.pos w'.input.length := by
          simp [w']
        omega
      tight_object_continue := by intro hs'; simp [w'] at hs'
      tight_object_field := by intro hs'; simp [w'] at hs'
      tight_object_begin := by intro hs'; simp [w'] at hs'
      object_field_pos := by intro hs'; simp [w'] at hs'
      continue_pad_ptr := by intro hs'; simp [w'] at hs'
      close_ptr_bound := by intro hs'; simp [w'] at hs'
      first_sentinel_ptr := by intro hs'; simp [w'] at hs'
      scope_pad_ptr := by intro hs'; simp [w'] at hs'
      first_byte := by simpa [w'] using h.first_byte
      first_comma := by simpa [w'] using h.first_comma
      last_token := by intro hn; simpa [w'] using h.last_token hn
      scope_pos := by intro hs'; simp [w'] at hs'
      scope_array_pad := by intro hs'; simp [w'] at hs'
      scope_pad_ne_comma := by intro hs'; simp [w'] at hs'
      scope_tight := by intro hs'; simp [w'] at hs'
      scope_first := by intro hs'; simp [w'] at hs'
      first_sentinel_object_ptr := by intro hs'; simp [w'] at hs'
    }
    simpa [w'] using hpot'

theorem base_le_len_pred {w : Walker} (h : IndexesOk w.input w.indexes w.nreal)
    (hp : w.pos < w.nreal) :
    baseAt w.indexes w.nreal w.pos w.input.length + 1 ≤ w.input.length := by
  have hlt := indexesOk_real_lt h hp
  unfold baseAt
  simp [hp]
  change w.indexes.getD w.pos 0 + 1 ≤ w.input.length
  omega

theorem advance_fields (w : Walker) :
    w.advance.1.input = w.input ∧
    w.advance.1.indexes = w.indexes ∧
    w.advance.1.nreal = w.nreal ∧
    w.advance.1.pos = w.pos + 1 ∧
    w.advance.1.tape = w.tape ∧
    w.advance.1.depth = w.depth ∧
    w.advance.1.startAt = w.startAt ∧
    w.advance.1.isArray = w.isArray ∧
    w.advance.1.maxDepth = w.maxDepth ∧
    w.advance.1.state = w.state := by
  simp [Walker.advance]

end TapeBound
