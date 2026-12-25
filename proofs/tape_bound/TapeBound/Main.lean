import TapeBound.Bound
import TapeBound.Witness

/-!
`5` is the least constant `c` such that every input of the model writes at
most `length + c` tape words. The README records where the model differs
from the C++ parser.
-/

namespace TapeBound

theorem tape_words_le_add (buf : List UInt8) (pad : UInt8) (maxDepth : Nat) :
    tapeWordsList buf pad maxDepth ≤ buf.length + 5 :=
  tape_words_le buf pad maxDepth

/-- The length-5 witness `[[[1]` writes 10 tape words. -/
theorem witness_exceeds_smaller_constant {c : Nat} (hc : c < 5) :
    ¬ tapeWordsList (witnessList 0) witnessPad 1024 ≤ (witnessList 0).length + c := by
  have hlen : (witnessList 0).length = 5 := witness_length 0
  have hstore : tapeWordsList (witnessList 0) witnessPad 1024 = 10 := witness_stores_zero
  omega

/--
`5` is the least constant `c : Nat` such that
`∀ buf pad maxDepth, tapeWordsList buf pad maxDepth ≤ buf.length + c`.
-/
theorem least_tape_bound_constant :
    (∀ (buf : List UInt8) (pad : UInt8) (maxDepth : Nat),
      tapeWordsList buf pad maxDepth ≤ buf.length + 5) ∧
    ∀ c : Nat, c < 5 →
      ¬ ∀ (buf : List UInt8) (pad : UInt8) (maxDepth : Nat),
        tapeWordsList buf pad maxDepth ≤ buf.length + c := by
  constructor
  · intro buf pad maxDepth
    exact tape_words_le buf pad maxDepth
  · intro c hc hbound
    exact witness_exceeds_smaller_constant hc (hbound (witnessList 0) witnessPad 1024)

#print axioms least_tape_bound_constant

end TapeBound
