import TapeBound.Field

/-!
Upper bound for the executable tape model.
-/

namespace TapeBound

theorem step_arrayValue (w : Walker) (h : Pot w) (hs : w.state = .arrayValue) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  by_cases hreal : w.pos < w.nreal
  · exact step_arrayValue_real w h hs hreal
  · exact step_arrayValue_padding w h hs (by omega)

theorem step_preserves (w : Walker) (h : Pot w) :
    match step w with
    | .done stored => stored ≤ w.input.length + 5
    | .cont w' => Pot w' := by
  cases hs : w.state with
  | arrayBegin => exact step_arrayBegin w h hs
  | arrayValue => exact step_arrayValue w h hs
  | arrayContinue => exact step_arrayContinue w h hs
  | objectBegin => exact step_objectBegin w h hs
  | objectField => exact step_objectField w h hs
  | objectContinue => exact step_objectContinue w h hs
  | scopeEnd => exact step_scopeEnd w h hs

theorem parse_input (w : Walker) (b : UInt8) (root : Bool) :
    (parsePrimitive w b root).1.input = w.input :=
  (parsePrimitive_same_fields w b root).1

def StepResult.input? : StepResult → Option (List UInt8)
  | .done _ => none
  | .cont w => some w.input

theorem step_input? (w : Walker) :
    (step w).input? = none ∨ (step w).input? = some w.input := by
  cases hst : w.state
  case arrayBegin =>
    by_cases hd : w.maxDepth ≤ w.depth + 1
    · simp [step, hst, hd, StepResult.input?, Walker.advance]
    · simp [step, hst, hd, StepResult.input?, Walker.advance]
  case arrayValue =>
    simp [step, hst, StepResult.input?, Walker.advance]
    by_cases hobj : w.peek = 0x7B ∧
        ({ w with pos := w.pos + 1, state := .arrayValue } : Walker).peek = 0x7D
    · simp [hobj.1, hobj.2, StepResult.input?, Walker.advance]
    · by_cases harr : w.peek = 0x5B ∧
          ({ w with pos := w.pos + 1, state := .arrayValue } : Walker).peek = 0x5D
      · simp [hobj, harr.1, harr.2, StepResult.input?, Walker.advance]
      · by_cases ho : w.peek = 0x7B
        · have hne : ¬ ({ w with pos := w.pos + 1, state := .arrayValue } : Walker).peek = 0x7D := by
            intro hclose
            exact hobj ⟨ho, hclose⟩
          simp [hobj, harr, ho, hne, StepResult.input?, Walker.advance]
        · by_cases ha : w.peek = 0x5B
          · have hne : ¬ ({ w with pos := w.pos + 1, state := .arrayValue } : Walker).peek = 0x5D := by
              intro hclose
              exact harr ⟨ha, hclose⟩
            simp [hobj, harr, ho, ha, hne, StepResult.input?, Walker.advance]
          · by_cases hok :
                (parsePrimitive ({ w with pos := w.pos + 1, state := .arrayValue } : Walker) w.peek false).2 = true
            · simp [hobj, harr, ho, ha, hok, StepResult.input?, parse_input, Walker.advance]
            · have hfalse :
                  (parsePrimitive ({ w with pos := w.pos + 1, state := .arrayValue } : Walker) w.peek false).2 = false := by
                cases hb : (parsePrimitive ({ w with pos := w.pos + 1, state := .arrayValue } : Walker) w.peek false).2
                · rfl
                · exact (hok hb).elim
              simp [hobj, harr, ho, ha, hfalse, StepResult.input?, parse_input, Walker.advance]
  case arrayContinue =>
    simp [step, hst, StepResult.input?, Walker.advance]
    by_cases hc : w.peek = 0x2C
    · simp [hc, StepResult.input?, Walker.advance]
    · by_cases hcl : w.peek = 0x5D
      · simp [hc, hcl, StepResult.input?, Walker.advance]
      · simp [hc, hcl, StepResult.input?, Walker.advance]
  case objectBegin =>
    by_cases hd : w.maxDepth ≤ w.depth + 1
    · simp [step, hst, hd, StepResult.input?]
    · simp [step, hst, hd, StepResult.input?, Walker.advance]
      let w1 : Walker := { w with
        depth := w.depth + 1
        isArray := setAt w.isArray (w.depth + 1) false
        startAt := setAt w.startAt (w.depth + 1) w.tape.ptr
        tape := w.tape.skip
        state := .objectBegin }
      by_cases hkey : w1.peek = 0x22
      · by_cases hok : (parsePrimitive w1.advance.1 0x22 false).2 = true
        · have hok' :
              (parsePrimitive
                { w1 with pos := w1.pos + 1 } 0x22 false).2 = true := by
            simpa [Walker.advance] using hok
          simp [hkey, hok', StepResult.input?, parse_input, Walker.advance, w1]
        · have hfalse :
              (parsePrimitive { w1 with pos := w1.pos + 1 } 0x22 false).2 = false := by
            cases hb : (parsePrimitive w1.advance.1 0x22 false).2
            · simpa [Walker.advance] using hb
            · exact (hok hb).elim
          simp [hkey, hfalse, StepResult.input?, parse_input, Walker.advance, w1]
      · simp [hkey, StepResult.input?, Walker.advance, w1]
  case objectField =>
    simp [step, hst, StepResult.input?, Walker.advance]
    by_cases hc : w.peek = 0x3A
    · let v : Walker := { w with pos := w.pos + 1, state := .objectField }
      by_cases hobj : v.peek = 0x7B ∧ ({ v with pos := v.pos + 1 } : Walker).peek = 0x7D
      · simp [hc, hobj.1, hobj.2, StepResult.input?, Walker.advance, v]
      · by_cases harr : v.peek = 0x5B ∧ ({ v with pos := v.pos + 1 } : Walker).peek = 0x5D
        · simp [hc, hobj, harr.1, harr.2, StepResult.input?, Walker.advance, v]
        · by_cases ho : v.peek = 0x7B
          · have hne : ¬ ({ v with pos := v.pos + 1 } : Walker).peek = 0x7D := by
              intro hclose; exact hobj ⟨ho, hclose⟩
            simp [hc, hobj, harr, ho, hne, StepResult.input?, Walker.advance, v]
          · by_cases ha : v.peek = 0x5B
            · have hne : ¬ ({ v with pos := v.pos + 1 } : Walker).peek = 0x5D := by
                intro hclose; exact harr ⟨ha, hclose⟩
              simp [hc, hobj, harr, ho, ha, hne, StepResult.input?, Walker.advance, v]
            · by_cases hok :
                  (parsePrimitive ({ v with pos := v.pos + 1 } : Walker) v.peek false).2 = true
              · simp [hc, hobj, harr, ho, ha, hok, StepResult.input?, parse_input, Walker.advance, v]
              · have hfalse :
                    (parsePrimitive ({ v with pos := v.pos + 1 } : Walker) v.peek false).2 = false := by
                  cases hb : (parsePrimitive ({ v with pos := v.pos + 1 } : Walker) v.peek false).2
                  · rfl
                  · exact (hok hb).elim
                simp [hc, hobj, harr, ho, ha, hfalse, StepResult.input?, parse_input, Walker.advance, v]
    · simp [hc, StepResult.input?, Walker.advance]
  case objectContinue =>
    simp [step, hst, StepResult.input?, Walker.advance]
    by_cases hc : w.peek = 0x2C
    · by_cases hkey : ({ w with pos := w.pos + 1, state := .objectContinue } : Walker).peek = 0x22
      · by_cases hok :
            (parsePrimitive ({ w with pos := w.pos + 2, state := .objectContinue } : Walker) 0x22 false).2 = true
        · simp [hc, hkey, hok, StepResult.input?, parse_input, Walker.advance]
        · have hfalse :
              (parsePrimitive ({ w with pos := w.pos + 2, state := .objectContinue } : Walker) 0x22 false).2 = false := by
            cases hb : (parsePrimitive ({ w with pos := w.pos + 2, state := .objectContinue } : Walker) 0x22 false).2
            · rfl
            · exact (hok hb).elim
          simp [hc, hkey, hfalse, StepResult.input?, parse_input, Walker.advance]
      · simp [hc, hkey, StepResult.input?, Walker.advance]
    · by_cases hcl : w.peek = 0x7D
      · simp [hc, hcl, StepResult.input?, Walker.advance]
      · simp [hc, hcl, StepResult.input?, Walker.advance]
  case scopeEnd =>
    by_cases hz : w.depth - 1 = 0
    · simp [step, hst, hz, StepResult.input?]
    · by_cases ha : listGetBool w.isArray (w.depth - 1) = true
      · simp [step, hst, hz, ha, StepResult.input?]
      · simp [step, hst, hz, ha, StepResult.input?]

theorem step_cont_input (w w' : Walker) (h : step w = .cont w') :
    w'.input = w.input := by
  have := step_input? w
  cases this with
  | inl hnone =>
    simp [h, StepResult.input?] at hnone
  | inr hsome =>
    simp [h, StepResult.input?] at hsome
    exact hsome

theorem runWalk_bound (fuel : Nat) (w : Walker) (h : Pot w) :
    runWalk w fuel ≤ w.input.length + 5 := by
  induction fuel generalizing w with
  | zero =>
    simp [runWalk]
    exact done_bound h
  | succ fuel ih =>
    simp [runWalk]
    have := step_preserves w h
    cases hstep : step w with
    | done stored =>
      simp [hstep] at this
      exact this
    | cont w' =>
      simp [hstep] at this
      have hbound := ih w' this
      have hin : w'.input = w.input := step_cont_input w w' hstep
      simpa [hin] using hbound

theorem stage1Go_len_ge (rest : List UInt8) (i : Nat) (inStr esc prev : Bool)
    (idx : List Nat) :
    idx.length ≤ (stage1Go i rest inStr esc prev idx).1.length := by
  induction rest generalizing i inStr esc prev idx with
  | nil =>
    simp [stage1Go]
    by_cases hin : inStr
    · simp [hin]
    · simp [hin]
      by_cases hempty : idx = []
      · simp [hempty]
      · simp [hempty]
  | cons c cs ih =>
    simp [stage1Go]
    split
    · split
      · exact ih _ _ _ _ _
      · split
        · exact ih _ _ _ _ _
        · split
          · exact ih _ _ _ _ _
          · exact ih _ _ _ _ _
    · split
      · split
        · have := ih (i+1) true false false (idx ++ [i])
          simp at this
          omega
        · exact ih _ _ _ _ _
      · split
        · exact ih _ _ _ _ _
        · split
          · have := ih (i+1) false false true (idx ++ [i])
            simp at this
            omega
          · split
            · have := ih (i+1) false false false (idx ++ [i])
              simp at this
              omega
            · exact ih _ _ _ _ _

theorem stage1Go_ok_nonempty (rest : List UInt8) (i : Nat) (inStr esc prev : Bool)
    (idx : List Nat)
    (hok : (stage1Go i rest inStr esc prev idx).2 = none) :
    (stage1Go i rest inStr esc prev idx).1 ≠ [] := by
  induction rest generalizing i inStr esc prev idx with
  | nil =>
    simp [stage1Go] at hok ⊢
    split at hok
    · simp at hok
    · split at hok
      · simp at hok
      · simp_all
  | cons c cs ih =>
    unfold stage1Go at hok ⊢
    by_cases hin : inStr
    · simp [hin] at hok ⊢
      by_cases hesc : esc
      · simp [hesc] at hok ⊢
        exact ih _ _ _ _ _ hok
      · simp [hesc] at hok ⊢
        by_cases hb : isBackslash c
        · simp [hb] at hok ⊢
          exact ih _ _ _ _ _ hok
        · simp [hb] at hok ⊢
          by_cases hq : isQuote c
          · simp [hq] at hok ⊢
            exact ih _ _ _ _ _ hok
          · simp [hq] at hok ⊢
            exact ih _ _ _ _ _ hok
    · simp [hin] at hok ⊢
      by_cases hq : isQuote c
      · simp [hq] at hok ⊢
        by_cases hp : prev
        · simp [hp] at hok ⊢
          exact ih _ _ _ _ _ hok
        · simp [hp] at hok ⊢
          exact ih _ _ _ _ _ hok
      · simp [hq] at hok ⊢
        by_cases hw : isWs c
        · simp [hw] at hok ⊢
          exact ih _ _ _ _ _ hok
        · simp [hw] at hok ⊢
          by_cases hop : isOp c
          · simp [hop] at hok ⊢
            exact ih _ _ _ _ _ hok
          · simp [hop] at hok ⊢
            by_cases hp : prev
            · simp [hp] at hok ⊢
              exact ih _ _ _ _ _ hok
            · simp [hp] at hok ⊢
              exact ih _ _ _ _ _ hok

theorem stage1_ok_nreal_pos {input : List UInt8}
    (hok : (stage1List input).2 = none) :
    0 < (stage1List input).1.length := by
  have := stage1Go_ok_nonempty input 0 false false true [] hok
  cases hidx : (stage1List input).1 with
  | nil => exact (this hidx).elim
  | cons x xs => simp

theorem root_base_ge_one {input : List UInt8} {indexes : List Nat} {nreal : Nat}
    (h : IndexesOk input indexes nreal) (hn : 1 < nreal) :
    1 ≤ baseAt indexes nreal 1 input.length := by
  have h0 : 0 < nreal := by omega
  have hb := base_advance_real h h0
  have hbase0 : 0 ≤ baseAt indexes nreal 0 input.length := Nat.zero_le _
  unfold baseAt at hb ⊢
  simp [hn] at hb ⊢
  omega

def rootWalker (input : List UInt8) (pad : UInt8) (maxDepth : Nat) : Walker :=
  let indexes0 := (stage1List input).1
  {
    input := input
    pad := pad
    indexes := finishIndexes indexes0 input.length
    nreal := indexes0.length
    pos := 1
    tape := { ptr := 1, stored := 0 }
    depth := 0
    maxDepth := maxDepth
    isArray := List.replicate (maxDepth + 2) false
    startAt := List.replicate (maxDepth + 2) 0
    state := .arrayBegin
  }

theorem pot_root_array (input : List UInt8) (pad : UInt8) (maxDepth : Nat)
    (hok : (stage1List input).2 = none)
    (hn : 1 < (stage1List input).1.length)
    (hlast : readIndex input pad ((stage1List input).1.getD ((stage1List input).1.length - 1) 0) = 0x5D)
    (hfirst : input.getD 0 0 ≠ 0x5D ∧ input.getD 0 0 ≠ 0x7D)
    (hcomma : input.getD 0 0 ≠ 0x2C) :
    Pot { rootWalker input pad maxDepth with state := .arrayBegin } := by
  let w := { rootWalker input pad maxDepth with state := .arrayBegin }
  have hokI : IndexesOk input w.indexes w.nreal := {
    nreal_eq := rfl
    indexes_eq := rfl
    stage_ok := hok
  }
  have hbase := root_base_ge_one hokI hn
  refine {
    ok := hokI
    stored_le := by simp [w, rootWalker]
    charge := by
      simp [w, rootWalker, expecting]
    start_len := by simp [w, rootWalker]
    array_len := by simp [w, rootWalker]
    depth_len := by simp [w, rootWalker]
    starts := by intro d hd hle; simp [w, rootWalker] at hle; omega
    pad_ptr := by intro hge _ _ _; simp [w, rootWalker] at hge; omega
    continue_pad_ptr := by intro hs'; simp [w] at hs'
    close_ptr_bound := by intro hs'; simp [w] at hs'
    tight_array_begin := by
      intro _
      simp [w, rootWalker]
      exact hbase
    tight_array_continue := by intro hs'; simp [w] at hs'
    tight_array_value := by intro hs'; simp [w] at hs'
    tight_object_continue := by intro hs'; simp [w] at hs'
    tight_object_begin := by intro hs'; simp [w] at hs'
    tight_object_field := by intro hs'; simp [w] at hs'
    object_field_pos := by intro hs'; simp [w] at hs'
    first_sentinel_ptr := by intro hs'; simp [w] at hs'
    first_sentinel_object_ptr := by intro hs'; simp [w] at hs'
    scope_pad_ptr := by intro hs'; simp [w] at hs'
    late_array_ptr := by intro hs'; simp [w] at hs'
    late_object_ptr := by intro hs'; simp [w] at hs'
    begin_pos := by intro _; simp [w, rootWalker]; exact hn
    depth_pos := by intro hs'; simp [w] at hs'
    value_pos := by intro hs'; simp [w] at hs'
    pos_pos := by simp [w, rootWalker]
    array_cont_pos := by intro hs'; simp [w] at hs'
    object_cont_pos := by intro hs'; simp [w] at hs'
    array_cont_pad := by intro hs'; simp [w] at hs'
    object_cont_pad := by intro hs'; simp [w] at hs'
    array_value_ne := by intro hs'; simp [w] at hs'
    array_value_pad := by intro hs' hlt; simp [w] at hs'
    first_byte := hfirst
    first_comma := hcomma
    last_token := by
      intro _
      left
      have hlen : (stage1List input).1.length = w.nreal := rfl
      have hget : w.indexes.getD (w.nreal - 1) 0 =
          (stage1List input).1.getD ((stage1List input).1.length - 1) 0 := by
        have hlt : (stage1List input).1.length - 1 < (stage1List input).1.length := by
          have := stage1_ok_nreal_pos hok
          omega
        rw [show w.indexes = finishIndexes (stage1List input).1 input.length from rfl]
        exact finish_get_real _ _ _ hlt
      change readIndex input pad (w.indexes.getD (w.nreal - 1) 0) = 0x5D
      rw [hget]
      exact hlast
    scope_pos := by intro hs'; simp [w] at hs'
    scope_tight := by intro hs'; simp [w] at hs'
    scope_first := by intro hs'; simp [w] at hs'
    scope_array_pad := by intro hs'; simp [w] at hs'
    scope_pad_ne_comma := by intro hs'; simp [w] at hs'
  }

theorem pot_root_object (input : List UInt8) (pad : UInt8) (maxDepth : Nat)
    (hok : (stage1List input).2 = none)
    (hn : 1 < (stage1List input).1.length)
    (hlast : readIndex input pad ((stage1List input).1.getD ((stage1List input).1.length - 1) 0) = 0x7D)
    (hfirst : input.getD 0 0 ≠ 0x5D ∧ input.getD 0 0 ≠ 0x7D)
    (hcomma : input.getD 0 0 ≠ 0x2C) :
    Pot { rootWalker input pad maxDepth with state := .objectBegin } := by
  let w := { rootWalker input pad maxDepth with state := .objectBegin }
  have hokI : IndexesOk input w.indexes w.nreal := {
    nreal_eq := rfl
    indexes_eq := rfl
    stage_ok := hok
  }
  have hbase := root_base_ge_one hokI hn
  refine {
    ok := hokI
    stored_le := by simp [w, rootWalker]
    charge := by
      simp [w, rootWalker, expecting]
    start_len := by simp [w, rootWalker]
    array_len := by simp [w, rootWalker]
    depth_len := by simp [w, rootWalker]
    starts := by intro d hd hle; simp [w, rootWalker] at hle; omega
    pad_ptr := by intro hge _ _ _; simp [w, rootWalker] at hge; omega
    continue_pad_ptr := by intro hs'; simp [w] at hs'
    close_ptr_bound := by intro hs'; simp [w] at hs'
    tight_array_begin := by intro hs'; simp [w] at hs'
    tight_array_continue := by intro hs'; simp [w] at hs'
    tight_array_value := by intro hs'; simp [w] at hs'
    tight_object_continue := by intro hs'; simp [w] at hs'
    tight_object_begin := by
      intro _
      change 1 ≤ baseAt w.indexes w.nreal 1 input.length + 1
      have hb : 1 ≤ baseAt w.indexes w.nreal 1 input.length := by
        simpa [w, rootWalker] using hbase
      omega
    tight_object_field := by intro hs'; simp [w] at hs'
    object_field_pos := by intro hs'; simp [w] at hs'
    first_sentinel_ptr := by intro hs'; simp [w] at hs'
    first_sentinel_object_ptr := by intro hs'; simp [w] at hs'
    scope_pad_ptr := by intro hs'; simp [w] at hs'
    late_array_ptr := by intro hs'; simp [w] at hs'
    late_object_ptr := by intro hs'; simp [w] at hs'
    begin_pos := by intro _; simp [w, rootWalker]; exact hn
    depth_pos := by intro hs'; simp [w] at hs'
    value_pos := by intro hs'; simp [w] at hs'
    pos_pos := by simp [w, rootWalker]
    array_cont_pos := by intro hs'; simp [w] at hs'
    object_cont_pos := by intro hs'; simp [w] at hs'
    array_cont_pad := by intro hs'; simp [w] at hs'
    object_cont_pad := by intro hs'; simp [w] at hs'
    array_value_ne := by intro hs'; simp [w] at hs'
    array_value_pad := by intro hs' hlt; simp [w] at hs'
    first_byte := hfirst
    first_comma := hcomma
    last_token := by
      intro _
      right
      have hlt : (stage1List input).1.length - 1 < (stage1List input).1.length := by
        have := stage1_ok_nreal_pos hok
        omega
      have hget : w.indexes.getD (w.nreal - 1) 0 =
          (stage1List input).1.getD ((stage1List input).1.length - 1) 0 := by
        rw [show w.indexes = finishIndexes (stage1List input).1 input.length from rfl]
        exact finish_get_real _ _ _ hlt
      change readIndex input pad (w.indexes.getD (w.nreal - 1) 0) = 0x7D
      rw [hget]
      exact hlast
    scope_pos := by intro hs'; simp [w] at hs'
    scope_tight := by intro hs'; simp [w] at hs'
    scope_first := by intro hs'; simp [w] at hs'
    scope_array_pad := by intro hs'; simp [w] at hs'
    scope_pad_ne_comma := by intro hs'; simp [w] at hs'
  }

theorem tapeWordsList_eq (buf : List UInt8) (pad : UInt8) (maxDepth : Nat)
    (herr : (stage1List buf).2 = none) :
    tapeWordsList buf pad maxDepth =
      (let indexes0 := (stage1List buf).1
       let indexes := finishIndexes indexes0 buf.length
       let nreal := indexes0.length
       let w0 : Walker := {
         input := buf, pad := pad, indexes := indexes, nreal := nreal, pos := 0,
         tape := {}, depth := 0, maxDepth := maxDepth,
         isArray := List.replicate (maxDepth + 2) false,
         startAt := List.replicate (maxDepth + 2) 0,
         state := .arrayBegin }
       let w := { w0 with tape := w0.tape.skip }
       if nreal == 0 then 0
       else
         let (w, value) := w.advance
         if value == 0x7B && w.lastStructural != 0x7D then w.tape.stored
         else if value == 0x5B && w.lastStructural != 0x5D then w.tape.stored
         else if value == 0x7B && w.peek == 0x7D then
           let (w, _) := w.advance
           documentEnd { w with tape := w.tape.append.append }
         else if value == 0x5B && w.peek == 0x5D then
           let (w, _) := w.advance
           documentEnd { w with tape := w.tape.append.append }
         else if value == 0x7B then
           runWalk { w with state := .objectBegin } (4 * (indexes.length + 2))
         else if value == 0x5B then
           runWalk { w with state := .arrayBegin } (4 * (indexes.length + 2))
         else
           let (w, ok) := parsePrimitive w value true
           if ok then documentEnd w else w.tape.stored) := by
  simp [tapeWordsList, herr]

theorem lastStructural_read {w : Walker} (hn : 0 < w.nreal) :
    w.lastStructural = readIndex w.input w.pad (w.indexes.getD (w.nreal - 1) 0) := by
  have hne : w.nreal ≠ 0 := Nat.ne_of_gt hn
  simp [Walker.lastStructural, hne, listGetNat]

theorem stage1Go_append_prefix (rest : List UInt8) (i : Nat) (inStr esc prev : Bool)
    (idx : List Nat) :
    ∃ tail, (stage1Go i rest inStr esc prev idx).1 = idx ++ tail := by
  induction rest generalizing i inStr esc prev idx with
  | nil =>
    refine ⟨[], ?_⟩
    simp [stage1Go]
    by_cases hin : inStr
    · simp [hin]
    · simp [hin]
      by_cases hempty : idx = []
      · simp [hempty]
      · simp [hempty]
  | cons c cs ih =>
    unfold stage1Go
    by_cases hin : inStr
    · simp [hin]
      by_cases hesc : esc
      · simp [hesc]; exact ih _ _ _ _ _
      · simp [hesc]
        by_cases hb : isBackslash c
        · simp [hb]; exact ih _ _ _ _ _
        · simp [hb]
          by_cases hq : isQuote c
          · simp [hq]; exact ih _ _ _ _ _
          · simp [hq]; exact ih _ _ _ _ _
    · simp [hin]
      by_cases hq : isQuote c
      · simp [hq]
        by_cases hp : prev
        · simp [hp]
          rcases ih (i+1) true false false (idx ++ [i]) with ⟨tail, htail⟩
          exact ⟨i :: tail, by simp [htail]⟩
        · simp [hp]; exact ih _ _ _ _ _
      · simp [hq]
        by_cases hw : isWs c
        · simp [hw]; exact ih _ _ _ _ _
        · simp [hw]
          by_cases hop : isOp c
          · simp [hop]
            rcases ih (i+1) false false true (idx ++ [i]) with ⟨tail, htail⟩
            exact ⟨i :: tail, by simp [htail]⟩
          · simp [hop]
            by_cases hp : prev
            · simp [hp]
              rcases ih (i+1) false false false (idx ++ [i]) with ⟨tail, htail⟩
              exact ⟨i :: tail, by simp [htail]⟩
            · simp [hp]; exact ih _ _ _ _ _

theorem stage1Go_prefix_zero (rest : List UInt8) (i : Nat) (inStr esc prev : Bool) :
    (stage1Go i rest inStr esc prev [0]).1.getD 0 0 = 0 := by
  have hlen := stage1Go_len_ge rest i inStr esc prev [0]
  cases hidx : (stage1Go i rest inStr esc prev [0]).1 with
  | nil =>
    simp [hidx] at hlen
  | cons x xs =>
    -- stage1Go only appends, so the original head stays at the front
    have happ := stage1Go_append_prefix rest i inStr esc prev [0]
    simp [hidx] at happ
    simpa [List.getD] using happ

theorem stage1_first_zero_of_op (c : UInt8) (cs : List UInt8)
    (hop : isOp c = true)
    (hok : (stage1List (c :: cs)).2 = none) :
    (stage1List (c :: cs)).1.getD 0 0 = 0 := by
  have hq : isQuote c = false := isOp_ne_quote hop
  have hw : isWs c = false := by
    by_cases hws : isWs c = true
    · have hcws : c.toNat = 0x20 ∨ c.toNat = 0x09 ∨ c.toNat = 0x0A ∨ c.toNat = 0x0D := by
        simp [isWs] at hws
        rcases hws with ((h | h) | h) | h <;> simp [h]
      have hcop : c.toNat = 0x7B ∨ c.toNat = 0x7D ∨ c.toNat = 0x5B ∨ c.toNat = 0x5D ∨
          c.toNat = 0x3A ∨ c.toNat = 0x2C := by
        simp [isOp] at hop
        rcases hop with (((((h | h) | h) | h) | h) | h) <;> simp [h]
      rcases hcws with h | h | h | h <;> rcases hcop with g | g | g | g | g | g <;> omega
    · cases h : isWs c
      · rfl
      · exact (hws h).elim
  have hscan : (stage1List (c :: cs)).1 =
      (stage1Go 1 cs false false true [0]).1 := by
    simp [stage1List, stage1Go, hq, hw, hop]
  have hhead := stage1Go_prefix_zero cs 1 false false true
  simpa [hscan] using hhead

theorem peek_pos0 {w : Walker} (h : IndexesOk w.input w.indexes w.nreal)
    (hn : 0 < w.nreal) (hpos : w.pos = 0) :
    w.peek = readIndex w.input w.pad (w.indexes.getD 0 0) := by
  have hlen : w.indexes.length = w.nreal + 3 := by
    rw [h.indexes_eq, h.nreal_eq]
    simp [finishIndexes]
  have hp : w.pos < w.indexes.length := by omega
  have hdrop := List.drop_eq_getElem_cons (l := w.indexes) (i := w.pos) hp
  have hd : w.indexes.drop w.pos =
      w.indexes.getD w.pos 0 :: w.indexes.drop (w.pos + 1) := by
    rw [hdrop]
    simp [List.getD, hp]
  have := peek_drop w _ _ hd
  simpa [hpos] using this

theorem isOp_close_or_comma {c : UInt8}
    (h : c = 0x5D ∨ c = 0x7D ∨ c = 0x2C) : isOp c = true := by
  rcases h with h | h | h <;> simp [isOp, h]

theorem readIndex_zero {xs : List UInt8} {pad : UInt8} (h : 0 < xs.length) :
    readIndex xs pad 0 = xs.getD 0 0 := by
  cases xs with
  | nil => cases h
  | cons c cs => simp [readIndex, List.getD, get]

theorem stage1_ok_input_nonempty {buf : List UInt8}
    (hok : (stage1List buf).2 = none) : buf ≠ [] := by
  intro h
  subst h
  simp [stage1List, stage1Go] at hok

def rootPos0 (buf : List UInt8) (pad : UInt8) (maxDepth : Nat) : Walker :=
  {
    input := buf
    pad := pad
    indexes := finishIndexes (stage1List buf).1 buf.length
    nreal := (stage1List buf).1.length
    pos := 0
    tape := { ptr := 1, stored := 0 }
    depth := 0
    maxDepth := maxDepth
    isArray := List.replicate (maxDepth + 2) false
    startAt := List.replicate (maxDepth + 2) 0
    state := .arrayBegin
  }

theorem root_indexes_ok (buf : List UInt8) (pad : UInt8) (maxDepth : Nat)
    (hok : (stage1List buf).2 = none) :
    IndexesOk buf (rootPos0 buf pad maxDepth).indexes (rootPos0 buf pad maxDepth).nreal := {
  nreal_eq := rfl
  indexes_eq := rfl
  stage_ok := hok
}

theorem root_first_byte_ok (buf : List UInt8) (pad : UInt8) (maxDepth : Nat)
    (hok : (stage1List buf).2 = none)
    (hopen : (rootPos0 buf pad maxDepth).peek = 0x7B ∨
      (rootPos0 buf pad maxDepth).peek = 0x5B) :
    buf.getD 0 0 ≠ 0x5D ∧ buf.getD 0 0 ≠ 0x7D ∧ buf.getD 0 0 ≠ 0x2C := by
  have hne := stage1_ok_input_nonempty hok
  have hnpos := stage1_ok_nreal_pos hok
  have hlen : 0 < buf.length := by
    cases buf with
    | nil => exact (hne rfl).elim
    | cons _ _ => simp
  have hpeek := peek_pos0 (w := rootPos0 buf pad maxDepth)
    (root_indexes_ok buf pad maxDepth hok)
    (by simp [rootPos0]; exact hnpos)
    (by simp [rootPos0])
  refine ⟨?_, ?_, ?_⟩
  · intro hc
    have hop : isOp (buf.getD 0 0) = true := isOp_close_or_comma (Or.inl hc)
    cases buf with
    | nil => exact (hne rfl).elim
    | cons c cs =>
      have hc' : c = 0x5D := by simpa [List.getD] using hc
      have h0 := stage1_first_zero_of_op c cs (by simpa [hc'] using hop) hok
      have hidx : (rootPos0 (c :: cs) pad maxDepth).indexes.getD 0 0 = 0 := by
        have hlt : 0 < (stage1List (c :: cs)).1.length := hnpos
        have hfin := finish_get_real (stage1List (c :: cs)).1 (c :: cs).length 0 hlt
        have hsame : (rootPos0 (c :: cs) pad maxDepth).indexes.getD 0 0 =
            (stage1List (c :: cs)).1.getD 0 0 := by
          simpa [rootPos0] using hfin
        rw [hsame, h0]
      have : (rootPos0 (c :: cs) pad maxDepth).peek = 0x5D := by
        have hp : (rootPos0 (c :: cs) pad maxDepth).peek =
            readIndex (c :: cs) pad
              ((rootPos0 (c :: cs) pad maxDepth).indexes.getD 0 0) := by
          simpa [rootPos0] using hpeek
        rw [hp, hidx, readIndex_zero hlen]
        simpa [List.getD] using hc'
      cases hopen with
      | inl h7 =>
        have : (0x5D : UInt8) = 0x7B := this.symm.trans h7
        cases this
      | inr h5 =>
        have : (0x5D : UInt8) = 0x5B := this.symm.trans h5
        cases this
  · intro hc
    have hop : isOp (buf.getD 0 0) = true :=
      isOp_close_or_comma (Or.inr (Or.inl hc))
    cases buf with
    | nil => exact (hne rfl).elim
    | cons c cs =>
      have hc' : c = 0x7D := by simpa [List.getD] using hc
      have h0 := stage1_first_zero_of_op c cs (by simpa [hc'] using hop) hok
      have hidx : (rootPos0 (c :: cs) pad maxDepth).indexes.getD 0 0 = 0 := by
        have hlt : 0 < (stage1List (c :: cs)).1.length := hnpos
        have hfin := finish_get_real (stage1List (c :: cs)).1 (c :: cs).length 0 hlt
        have hsame : (rootPos0 (c :: cs) pad maxDepth).indexes.getD 0 0 =
            (stage1List (c :: cs)).1.getD 0 0 := by
          simpa [rootPos0] using hfin
        rw [hsame, h0]
      have : (rootPos0 (c :: cs) pad maxDepth).peek = 0x7D := by
        have hp : (rootPos0 (c :: cs) pad maxDepth).peek =
            readIndex (c :: cs) pad
              ((rootPos0 (c :: cs) pad maxDepth).indexes.getD 0 0) := by
          simpa [rootPos0] using hpeek
        rw [hp, hidx, readIndex_zero hlen]
        simpa [List.getD] using hc'
      cases hopen with
      | inl h7 =>
        have : (0x7D : UInt8) = 0x7B := this.symm.trans h7
        cases this
      | inr h5 =>
        have : (0x7D : UInt8) = 0x5B := this.symm.trans h5
        cases this
  · intro hc
    have hop : isOp (buf.getD 0 0) = true :=
      isOp_close_or_comma (Or.inr (Or.inr hc))
    cases buf with
    | nil => exact (hne rfl).elim
    | cons c cs =>
      have hc' : c = 0x2C := by simpa [List.getD] using hc
      have h0 := stage1_first_zero_of_op c cs (by simpa [hc'] using hop) hok
      have hidx : (rootPos0 (c :: cs) pad maxDepth).indexes.getD 0 0 = 0 := by
        have hlt : 0 < (stage1List (c :: cs)).1.length := hnpos
        have hfin := finish_get_real (stage1List (c :: cs)).1 (c :: cs).length 0 hlt
        have hsame : (rootPos0 (c :: cs) pad maxDepth).indexes.getD 0 0 =
            (stage1List (c :: cs)).1.getD 0 0 := by
          simpa [rootPos0] using hfin
        rw [hsame, h0]
      have : (rootPos0 (c :: cs) pad maxDepth).peek = 0x2C := by
        have hp : (rootPos0 (c :: cs) pad maxDepth).peek =
            readIndex (c :: cs) pad
              ((rootPos0 (c :: cs) pad maxDepth).indexes.getD 0 0) := by
          simpa [rootPos0] using hpeek
        rw [hp, hidx, readIndex_zero hlen]
        simpa [List.getD] using hc'
      cases hopen with
      | inl h7 =>
        have : (0x2C : UInt8) = 0x7B := this.symm.trans h7
        cases this
      | inr h5 =>
        have : (0x2C : UInt8) = 0x5B := this.symm.trans h5
        cases this

theorem root_nreal_gt_one (buf : List UInt8) (pad : UInt8) (maxDepth : Nat)
    (hok : (stage1List buf).2 = none)
    (hopen : (rootPos0 buf pad maxDepth).peek = 0x7B ∨
      (rootPos0 buf pad maxDepth).peek = 0x5B)
    (hlast : (rootWalker buf pad maxDepth).lastStructural = 0x7D ∨
      (rootWalker buf pad maxDepth).lastStructural = 0x5D)
    (hne : (rootPos0 buf pad maxDepth).peek ≠
      (rootWalker buf pad maxDepth).lastStructural) :
    1 < (stage1List buf).1.length := by
  have hnpos := stage1_ok_nreal_pos hok
  by_cases hlt : 1 < (stage1List buf).1.length
  · exact hlt
  · have heq : (stage1List buf).1.length = 1 := by omega
    have hpeek := peek_pos0 (w := rootPos0 buf pad maxDepth)
      (root_indexes_ok buf pad maxDepth hok)
      (by simp [rootPos0]; exact hnpos)
      (by simp [rootPos0])
    have hlastRead := lastStructural_read (w := rootWalker buf pad maxDepth) (by
      simpa [rootWalker] using hnpos)
    have hidx :
        (rootPos0 buf pad maxDepth).indexes.getD 0 0 =
          (rootWalker buf pad maxDepth).indexes.getD
            ((rootWalker buf pad maxDepth).nreal - 1) 0 := by
      simp [rootPos0, rootWalker, heq]
    have : (rootPos0 buf pad maxDepth).peek =
        (rootWalker buf pad maxDepth).lastStructural := by
      rw [hpeek, hlastRead]
      simp [rootPos0, rootWalker] at hidx ⊢
      rw [heq] at hidx ⊢
    exact (hne this).elim

theorem tape_words_le (buf : List UInt8) (pad : UInt8) (maxDepth : Nat) :
    tapeWordsList buf pad maxDepth ≤ buf.length + 5 := by
  cases herr : (stage1List buf).2 with
  | some e =>
    simp [tapeWordsList, herr]
  | none =>
    rw [tapeWordsList_eq buf pad maxDepth herr]
    let nreal := (stage1List buf).1.length
    by_cases hn0 : nreal = 0
    · simp [nreal, hn0]
    · have hnpos : 0 < nreal := Nat.pos_of_ne_zero hn0
      simp [nreal, hn0]
      rw [← show nreal = (stage1List buf).1.length from rfl]
      -- After the root skip and first advance the tape pointer is 1 and stored is 0.
      let value := ({
        input := buf
        pad := pad
        indexes := finishIndexes (stage1List buf).1 buf.length
        nreal := nreal
        pos := 0
        tape := { ptr := 1, stored := 0 }
        depth := 0
        maxDepth := maxDepth
        isArray := List.replicate (maxDepth + 2) false
        startAt := List.replicate (maxDepth + 2) 0
        state := .arrayBegin
      } : Walker).peek
      let w : Walker := {
        input := buf
        pad := pad
        indexes := finishIndexes (stage1List buf).1 buf.length
        nreal := nreal
        pos := 1
        tape := { ptr := 1, stored := 0 }
        depth := 0
        maxDepth := maxDepth
        isArray := List.replicate (maxDepth + 2) false
        startAt := List.replicate (maxDepth + 2) 0
        state := .arrayBegin
      }
      have hred :
          (let w0 : Walker := {
              input := buf, pad := pad,
              indexes := finishIndexes (stage1List buf).1 buf.length,
              nreal := nreal, pos := 0, tape := {}, depth := 0, maxDepth := maxDepth,
              isArray := List.replicate (maxDepth + 2) false,
              startAt := List.replicate (maxDepth + 2) 0,
              state := .arrayBegin }
           let w := { w0 with tape := w0.tape.skip }
           let (w, value) := w.advance
           if value == 0x7B && w.lastStructural != 0x7D then w.tape.stored
           else if value == 0x5B && w.lastStructural != 0x5D then w.tape.stored
           else if value == 0x7B && w.peek == 0x7D then
             let (w, _) := w.advance
             documentEnd { w with tape := w.tape.append.append }
           else if value == 0x5B && w.peek == 0x5D then
             let (w, _) := w.advance
             documentEnd { w with tape := w.tape.append.append }
           else if value == 0x7B then
             runWalk { w with state := .objectBegin }
               (4 * ((finishIndexes (stage1List buf).1 buf.length).length + 2))
           else if value == 0x5B then
             runWalk { w with state := .arrayBegin }
               (4 * ((finishIndexes (stage1List buf).1 buf.length).length + 2))
           else
             let (w, ok) := parsePrimitive w value true
             if ok then documentEnd w else w.tape.stored) =
          (if value == 0x7B && w.lastStructural != 0x7D then w.tape.stored
           else if value == 0x5B && w.lastStructural != 0x5D then w.tape.stored
           else if value == 0x7B && w.peek == 0x7D then
             documentEnd { w.advance.1 with tape := w.advance.1.tape.append.append }
           else if value == 0x5B && w.peek == 0x5D then
             documentEnd { w.advance.1 with tape := w.advance.1.tape.append.append }
           else if value == 0x7B then
             runWalk { w with state := .objectBegin }
               (4 * ((finishIndexes (stage1List buf).1 buf.length).length + 2))
           else if value == 0x5B then
             runWalk { w with state := .arrayBegin }
               (4 * ((finishIndexes (stage1List buf).1 buf.length).length + 2))
           else
             let (w', ok) := parsePrimitive w value true
             if ok then documentEnd w' else w'.tape.stored) := by
        simp [Walker.advance, Tape.skip, w, value]
      have hstored0 :
          ({ input := buf, pad := pad,
              indexes := finishIndexes (stage1List buf).1 buf.length,
              nreal := nreal, pos := 0, tape := ({ } : Tape).skip, depth := 0,
              maxDepth := maxDepth,
              isArray := List.replicate (maxDepth + 2) false,
              startAt := List.replicate (maxDepth + 2) 0,
              state := .arrayBegin } : Walker).advance.1.tape.stored = 0 := by
        simp [Walker.advance, Tape.skip]
      have hemptyEnd :
          documentEnd
            { input := buf, pad := pad,
              indexes := finishIndexes (stage1List buf).1 buf.length,
              nreal := nreal, pos := 2,
              tape := ({ ptr := 1 } : Tape).append.append, depth := 0,
              maxDepth := maxDepth,
              isArray := List.replicate (maxDepth + 2) false,
              startAt := List.replicate (maxDepth + 2) 0,
              state := .arrayBegin } ≤ buf.length + 5 := by
        simp [documentEnd, Tape.append, Tape.store]
        try omega
      repeat' split
      all_goals
        first
        | (rw [hstored0]; omega)
        | (simp [Walker.advance, Tape.skip]; exact hemptyEnd)
        | (simp [documentEnd, Tape.append, Tape.store, Walker.advance, Tape.skip]; omega)
        | skip
      -- Object walk.
      case neg.isFalse.isFalse.isFalse.isFalse.isTrue =>
        have hvalue : value = 0x7B := by
          simp_all [value, Walker.advance, Tape.skip]
        have hlast : w.lastStructural = 0x7D := by
          simp_all [w, value, Walker.advance, Tape.skip, bne_iff_ne]
        have hpeek : w.peek ≠ 0x7D := by
          simp_all [w, value, Walker.advance, Tape.skip]
        have hopen : (rootPos0 buf pad maxDepth).peek = 0x7B ∨
            (rootPos0 buf pad maxDepth).peek = 0x5B := by
          left
          simpa [rootPos0, value] using hvalue
        have hlastR : (rootWalker buf pad maxDepth).lastStructural = 0x7D ∨
            (rootWalker buf pad maxDepth).lastStructural = 0x5D := by
          left
          simpa [rootWalker, w] using hlast
        have hnePL : (rootPos0 buf pad maxDepth).peek ≠
            (rootWalker buf pad maxDepth).lastStructural := by
          intro heq
          have hclose : (rootPos0 buf pad maxDepth).peek = 0x7D := by
            have hl : (rootWalker buf pad maxDepth).lastStructural = w.lastStructural := by
              simp [rootWalker, w, nreal]
            rw [heq, hl, hlast]
          have : value = 0x7D := by
            simpa [rootPos0, value] using hclose
          have hneByte : (0x7B : UInt8) ≠ 0x7D := by decide
          exact hneByte (hvalue.symm.trans this)
        have hn := root_nreal_gt_one buf pad maxDepth herr hopen hlastR hnePL
        have hbytes := root_first_byte_ok buf pad maxDepth herr hopen
        have hlastRead :
            readIndex buf pad ((stage1List buf).1.getD ((stage1List buf).1.length - 1) 0) = 0x7D := by
          have hread := lastStructural_read (w := rootWalker buf pad maxDepth) (by
            simpa [rootWalker] using stage1_ok_nreal_pos herr)
          have hlt : (stage1List buf).1.length - 1 < (stage1List buf).1.length := by
            have := stage1_ok_nreal_pos herr
            omega
          have hget :
              (rootWalker buf pad maxDepth).indexes.getD
                ((rootWalker buf pad maxDepth).nreal - 1) 0 =
              (stage1List buf).1.getD ((stage1List buf).1.length - 1) 0 := by
            simpa [rootWalker] using finish_get_real (stage1List buf).1 buf.length _ hlt
          have : (rootWalker buf pad maxDepth).lastStructural = 0x7D := by
            simpa [rootWalker, w, nreal] using hlast
          rw [← hget]
          simpa [rootWalker] using hread.symm.trans this
        have hpot := pot_root_object buf pad maxDepth herr hn hlastRead
          ⟨hbytes.1, hbytes.2.1⟩ hbytes.2.2
        have hwalk := runWalk_bound
          (4 * ((finishIndexes (stage1List buf).1 buf.length).length + 2))
          { rootWalker buf pad maxDepth with state := .objectBegin } hpot
        have hsame :
            ({ w with state := .objectBegin } : Walker) =
              { rootWalker buf pad maxDepth with state := .objectBegin } := by
          simp [w, rootWalker, nreal]
        simpa [hsame] using hwalk
      -- Array walk.
      case neg.isFalse.isFalse.isFalse.isFalse.isFalse.isTrue =>
        rename_i _hobjInc harrInc _hemptyObj hemptyArr _hnotObj harr
        clear hred hstored0 hemptyEnd
        have hvalue : value = 0x5B := by
          simpa [value, Walker.advance, Tape.skip] using harr
        have hlast : w.lastStructural = 0x5D := by
          have hne : ¬ w.lastStructural = 0x5D → False := by
            intro hne
            apply harrInc
            constructor
            · simpa [Walker.advance, Tape.skip, value] using hvalue
            · simpa [w, Walker.advance, Tape.skip] using hne
          exact Classical.byContradiction hne
        have hpeek : w.peek ≠ 0x5D := by
          intro hp
          apply hemptyArr
          constructor
          · simpa [Walker.advance, Tape.skip, value] using hvalue
          · simpa [w, Walker.advance, Tape.skip] using hp
        have hopen : (rootPos0 buf pad maxDepth).peek = 0x7B ∨
            (rootPos0 buf pad maxDepth).peek = 0x5B := by
          right
          simpa [rootPos0, value] using hvalue
        have hlastR : (rootWalker buf pad maxDepth).lastStructural = 0x7D ∨
            (rootWalker buf pad maxDepth).lastStructural = 0x5D := by
          right
          simpa [rootWalker, w] using hlast
        have hnePL : (rootPos0 buf pad maxDepth).peek ≠
            (rootWalker buf pad maxDepth).lastStructural := by
          intro heq
          have hclose : (rootPos0 buf pad maxDepth).peek = 0x5D := by
            have hl : (rootWalker buf pad maxDepth).lastStructural = w.lastStructural := by
              simp [rootWalker, w, nreal]
            rw [heq, hl, hlast]
          have : value = 0x5D := by
            simpa [rootPos0, value] using hclose
          have hneByte : (0x5B : UInt8) ≠ 0x5D := by decide
          exact hneByte (hvalue.symm.trans this)
        have hn := root_nreal_gt_one buf pad maxDepth herr hopen hlastR hnePL
        have hbytes := root_first_byte_ok buf pad maxDepth herr hopen
        have hlastRead :
            readIndex buf pad ((stage1List buf).1.getD ((stage1List buf).1.length - 1) 0) = 0x5D := by
          have hread := lastStructural_read (w := rootWalker buf pad maxDepth) (by
            simpa [rootWalker] using stage1_ok_nreal_pos herr)
          have hlt : (stage1List buf).1.length - 1 < (stage1List buf).1.length := by
            have := stage1_ok_nreal_pos herr
            omega
          have hget :
              (rootWalker buf pad maxDepth).indexes.getD
                ((rootWalker buf pad maxDepth).nreal - 1) 0 =
              (stage1List buf).1.getD ((stage1List buf).1.length - 1) 0 := by
            simpa [rootWalker] using finish_get_real (stage1List buf).1 buf.length _ hlt
          have : (rootWalker buf pad maxDepth).lastStructural = 0x5D := by
            simpa [rootWalker, w, nreal] using hlast
          rw [← hget]
          simpa [rootWalker] using hread.symm.trans this
        have hpot := pot_root_array buf pad maxDepth herr hn hlastRead
          ⟨hbytes.1, hbytes.2.1⟩ hbytes.2.2
        have hwalk := runWalk_bound
          (4 * ((finishIndexes (stage1List buf).1 buf.length).length + 2))
          { rootWalker buf pad maxDepth with state := .arrayBegin } hpot
        have hsame :
            ({ w with state := .arrayBegin } : Walker) =
              { rootWalker buf pad maxDepth with state := .arrayBegin } := by
          simp [w, rootWalker, nreal]
        simpa [hsame] using hwalk
      -- Successful root primitive.
      case neg.isFalse.isFalse.isFalse.isFalse.isFalse.isFalse.isTrue =>
        clear hred hstored0 hemptyEnd
        dsimp [Walker.advance, Tape.skip]
        have hp := parsePrimitive_ptr w value true
        have hs := parsePrimitive_stored w value true (by simp [w])
        have hwptr : w.tape.ptr = 1 := rfl
        have hptr : (parsePrimitive w value true).1.tape.ptr ≤ 3 := by
          rcases hp with h | h | h <;> omega
        have hst : (parsePrimitive w value true).1.tape.stored ≤ 3 := by omega
        have hsame :
            parsePrimitive
              { input := buf, pad := pad,
                indexes := finishIndexes (stage1List buf).1 buf.length,
                nreal := nreal, pos := 1, tape := { ptr := 1 }, depth := 0,
                maxDepth := maxDepth,
                isArray := List.replicate (maxDepth + 2) false,
                startAt := List.replicate (maxDepth + 2) 0,
                state := .arrayBegin }
              ({ input := buf, pad := pad,
                  indexes := finishIndexes (stage1List buf).1 buf.length,
                  nreal := nreal, pos := 0, tape := { ptr := 1 }, depth := 0,
                  maxDepth := maxDepth,
                  isArray := List.replicate (maxDepth + 2) false,
                  startAt := List.replicate (maxDepth + 2) 0,
                  state := .arrayBegin } : Walker).peek
              true =
            parsePrimitive w value true := by
          simp [w, value]
        simp [hsame]
        have hend : documentEnd (parsePrimitive w value true).1 ≤ 4 := by
          simp [documentEnd, Tape.append, Tape.store]
          omega
        omega
      -- Failed root primitive. Both parse outcomes are bounded here as well.
      case neg.isFalse.isFalse.isFalse.isFalse.isFalse.isFalse.isFalse =>
        clear hred hstored0 hemptyEnd
        dsimp [Walker.advance, Tape.skip]
        have hp := parsePrimitive_ptr w value true
        have hs := parsePrimitive_stored w value true (by simp [w])
        have hwptr : w.tape.ptr = 1 := rfl
        have hptr : (parsePrimitive w value true).1.tape.ptr ≤ 3 := by
          rcases hp with h | h | h <;> omega
        have hst : (parsePrimitive w value true).1.tape.stored ≤ 3 := by omega
        have hsame :
            parsePrimitive
              { input := buf, pad := pad,
                indexes := finishIndexes (stage1List buf).1 buf.length,
                nreal := nreal, pos := 1, tape := { ptr := 1 }, depth := 0,
                maxDepth := maxDepth,
                isArray := List.replicate (maxDepth + 2) false,
                startAt := List.replicate (maxDepth + 2) 0,
                state := .arrayBegin }
              ({ input := buf, pad := pad,
                  indexes := finishIndexes (stage1List buf).1 buf.length,
                  nreal := nreal, pos := 0, tape := { ptr := 1 }, depth := 0,
                  maxDepth := maxDepth,
                  isArray := List.replicate (maxDepth + 2) false,
                  startAt := List.replicate (maxDepth + 2) 0,
                  state := .arrayBegin } : Walker).peek
              true =
            parsePrimitive w value true := by
          simp [w, value]
        cases hok : (parsePrimitive w value true).2
        · simp [hok, hsame]
          omega
        · simp [hok, hsame]
          have hend : documentEnd (parsePrimitive w value true).1 ≤ 4 := by
            simp [documentEnd, Tape.append, Tape.store]
            omega
          omega

end TapeBound
