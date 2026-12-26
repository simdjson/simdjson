import StringBound.Main

/-!
Concrete inputs, checked by evaluation in the kernel: the allocation cannot be
one 64-byte block smaller, and the theorem needs `3 ≤ capacity`.
-/

namespace StringBound

def memOf (l : List UInt8) : Mem := fun i => l.getD i 0

/-- The default DOM parse with a kernel that stores `chunk` bytes at a time. -/
def settings (chunk : Nat) : Settings where
  opts := { chunk := chunk }
  unpadded := false
  numberAsString := false
  maxDepth := 1024
  scalarOk := fun _ => false
  big := fun _ => false
  fuel := 1000
  stale := fun _ => 0

/-- `["","",...,""]` with `k + 1` strings: `3 * k + 4` bytes. -/
def emptyStrings (k : Nat) : List UInt8 :=
  [0x5B, 0x22, 0x22] ++ (List.replicate k [0x2C, 0x22, 0x22]).flatten ++ [0x5D]

/-- 64 empty strings take 193 bytes and reach byte 383 of the 384 allocated. -/
theorem allocation_is_tight :
    domParse (settings 64) (memOf (emptyStrings 63)) 193 1000 = 383 ∧
    stringCapacity 193 = 384 := by
  decide +kernel

/--
The document `""` with a capacity of 2 would overflow with 64-byte stores. The
DOM parser never allocates for fewer than 32 bytes.
-/
theorem small_capacity_overflows :
    stringCapacity 2 < domParse (settings 64) (memOf [0x22, 0x22]) 2 1000 := by
  decide +kernel

#print axioms allocation_is_tight
#print axioms small_capacity_overflows

end StringBound
