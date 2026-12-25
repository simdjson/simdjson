/-!
Byte helpers shared by the model. These match the character classes used by
stage 1 (`src/generic/stage1/json_scanner.h`) and by stage 2
(`src/generic/stage2/json_iterator.h`).
-/

namespace TapeBound

/-- JSON whitespace: space, tab, LF, CR. -/
def isWs (c : UInt8) : Bool :=
  c == 0x20 || c == 0x09 || c == 0x0A || c == 0x0D

/-- Structural characters, called operators in the stage 1 scanner. -/
def isOp (c : UInt8) : Bool :=
  c == 0x7B || c == 0x7D || c == 0x5B || c == 0x5D || c == 0x3A || c == 0x2C

def isDigit (c : UInt8) : Bool :=
  0x30 ≤ c && c ≤ 0x39

def isQuote (c : UInt8) : Bool := c == 0x22
def isBackslash (c : UInt8) : Bool := c == 0x5C

def byteAt (input : Array UInt8) (i : Nat) : UInt8 :=
  if h : i < input.size then input[i] else 0

end TapeBound
