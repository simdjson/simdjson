import TapeBound.Potential

/-!
One `walk_document` step preserves the potential, except for the final
`documentEnd`, which writes the root word and stays within `len + 5`.
-/

namespace TapeBound

theorem advance_pos (w : Walker) : w.advance.1.pos = w.pos + 1 := rfl
theorem advance_tape (w : Walker) : w.advance.1.tape = w.tape := rfl
theorem advance_indexes (w : Walker) : w.advance.1.indexes = w.indexes := rfl
theorem advance_input (w : Walker) : w.advance.1.input = w.input := rfl
theorem advance_nreal (w : Walker) : w.advance.1.nreal = w.nreal := rfl

theorem base_after_advance {w : Walker} (h : IndexesOk w.input w.indexes w.nreal) :
    baseAt w.indexes w.nreal w.pos w.input.length ≤
      baseAt w.indexes w.nreal (w.pos + 1) w.input.length ∧
    (w.pos < w.nreal →
      baseAt w.indexes w.nreal w.pos w.input.length <
        baseAt w.indexes w.nreal (w.pos + 1) w.input.length) := by
  constructor
  · by_cases hp : w.pos < w.nreal
    · exact Nat.le_of_lt (base_advance_real h hp)
    · exact Nat.le_of_eq (base_advance_sentinel hp)
  · intro hp
    exact base_advance_real h hp

theorem span_from_end (xs : List UInt8) (stop : Nat) :
    span xs xs.length stop = [] := by
  simp [span, List.drop_length]

theorem numberWrites_nil : numberWrites [] = false := by
  simp [numberWrites]

theorem parsePrimitive_same_fields (w : Walker) (b : UInt8) (root : Bool) :
    (parsePrimitive w b root).1.input = w.input ∧
    (parsePrimitive w b root).1.indexes = w.indexes ∧
    (parsePrimitive w b root).1.nreal = w.nreal ∧
    (parsePrimitive w b root).1.pos = w.pos ∧
    (parsePrimitive w b root).1.depth = w.depth ∧
    (parsePrimitive w b root).1.startAt = w.startAt ∧
    (parsePrimitive w b root).1.isArray = w.isArray ∧
    (parsePrimitive w b root).1.maxDepth = w.maxDepth := by
  dsimp [parsePrimitive, primitiveRaw]
  split <;> try split <;> try split <;> try split <;> try split <;> try split <;> try split <;> try split
  all_goals simp

theorem parsePrimitive_ptr (w : Walker) (b : UInt8) (root : Bool) :
    (parsePrimitive w b root).1.tape.ptr = w.tape.ptr ∨
    (parsePrimitive w b root).1.tape.ptr = w.tape.ptr + 1 ∨
    (parsePrimitive w b root).1.tape.ptr = w.tape.ptr + 2 := by
  dsimp [parsePrimitive, primitiveRaw]
  split <;> try split <;> try split <;> try split <;> try split <;> try split <;> try split <;> try split
  all_goals simp [Tape.append, Tape.append2, Tape.store]

theorem parsePrimitive_stored (w : Walker) (b : UInt8) (root : Bool)
    (h : w.tape.stored ≤ w.tape.ptr) :
    (parsePrimitive w b root).1.tape.stored ≤ (parsePrimitive w b root).1.tape.ptr := by
  dsimp [parsePrimitive, primitiveRaw]
  split <;> try split <;> try split <;> try split <;> try split <;> try split <;> try split <;> try split
  all_goals
    first
    | exact h
    | exact stored_le_ptr_append h
    | exact stored_le_ptr_append (stored_le_ptr_append h)

theorem getD_set_eq {α} (xs : List α) (i : Nat) (v d : α) (h : i < xs.length) :
    (setAt xs i v).getD i d = v := by
  induction xs generalizing i with
  | nil => cases h
  | cons x xs ih =>
    cases i with
    | zero => simp [setAt, List.getD]
    | succ i =>
      have : i < xs.length := Nat.lt_of_succ_lt_succ h
      simpa [setAt, List.getD] using ih i this

theorem getD_set_ne {α} (xs : List α) (i j : Nat) (v d : α) (hne : i ≠ j) :
    (setAt xs i v).getD j d = xs.getD j d := by
  induction xs generalizing i j with
  | nil => simp [setAt, List.getD]
  | cons x xs ih =>
    cases i with
    | zero =>
      cases j with
      | zero => exact (hne rfl).elim
      | succ j => simp [setAt, List.getD]
    | succ i =>
      cases j with
      | zero => simp [setAt, List.getD]
      | succ j =>
        have : i ≠ j := by omega
        simpa [setAt, List.getD] using ih i j this

theorem peek_drop (w : Walker) (idx : Nat) (rest : List Nat)
    (h : w.indexes.drop w.pos = idx :: rest) :
    w.peek = readIndex w.input w.pad idx := by
  simp [Walker.peek, h]

theorem span_ge_length (xs : List UInt8) (start stop : Nat) (h : xs.length ≤ start) :
    span xs start stop = [] := by
  have : xs.drop start = [] := List.drop_eq_nil_of_le h
  simp [span, this]

theorem numberWrites_empty : numberWrites [] = false := rfl

theorem primitiveRaw_of_sentinel (w : Walker)
    (hpos : w.pos ≠ 0)
    (hidx : w.input.length ≤ listGetNat w.indexes (w.pos - 1)) :
    primitiveRaw w false = [] := by
  simp [primitiveRaw, hpos]
  exact span_ge_length _ _ _ hidx

end TapeBound
