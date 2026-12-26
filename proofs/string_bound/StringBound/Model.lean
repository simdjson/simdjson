import StringBound.Unescape

/-!
Model of the DOM stage 2 (`walk_document` in `src/generic/stage2/json_iterator.h`
with the visitor of `src/generic/stage2/tape_builder.h`), restricted to what it
does to the string buffer.

* `loc` is `current_string_buf_loc`, as an offset.
* `hw` is one past the last offset of the string buffer that was stored to.
* Whether an atom or a number is accepted does not matter to the bound, so
  `scalarOk` and `big` are arbitrary functions of its offset. The theorems hold
  for all of them, hence also with `SIMDJSON_ENABLE_NAN_INF`.
-/

namespace StringBound

/-- `document::allocate`: the size of `string_buf`, in bytes. -/
def stringCapacity (capacity : Nat) : Nat :=
  (5 * (capacity / 3) + 64 + 63) / 64 * 64

structure Doc where
  mem : Mem
  len : Nat
  /-- `n_structural_indexes` -/
  n : Nat
  /-- `structural_indexes`; its content past the sentinels is arbitrary -/
  ix : Nat → Nat
  opts : Opts
  streaming : Bool := false
  unpadded : Bool := false
  bounded : Bool := false
  numberAsString : Bool := false
  maxDepth : Nat := 1024
  scalarOk : Nat → Bool
  /-- `parse_number` returns `BIGINT_ERROR` and the token ends properly -/
  big : Nat → Bool
  /-- Bound on the iterations of the string and digit loops -/
  fuel : Nat

/-- `*peek()` at structural index `p`, with the end-of-input dummies. -/
def Doc.tok (c : Doc) (p : Nat) : UInt8 :=
  if c.bounded = true ∧ c.n ≤ p then 0
  else if c.unpadded = true ∧ c.len ≤ c.ix p then 0
  else c.mem (c.ix p)

def digitRun (mem : Mem) (i : Nat) : Nat → Nat
  | 0 => 0
  | k + 1 => if isDigit (mem i) then digitRun mem (i + 1) k + 1 else 0

/-- What a visit leaves: the new `loc`, or `none` on error, and the new `hw`. -/
abbrev Visit := Option Nat × Nat

/-- `visit_string`: length prefix, content, final null byte. -/
def visitString (c : Doc) (i loc hw : Nat) : Visit :=
  let o := unescape c.opts c.mem c.fuel .scan (i + 1) (loc + 4) hw
  match o.stop with
  | none => (none, o.hw)
  | some e => (some (e + 1), max (max o.hw (loc + 4)) (e + 1))

/--
`visit_number`. A big integer is copied to the string buffer when
`number_as_string` is set; `parse_number` reports one only from 19 digits on.
-/
def visitNumber (c : Doc) (i limit loc hw : Nat) : Visit :=
  let sign := if c.mem i = 0x2D then 1 else 0
  let digits := digitRun c.mem (i + sign) (limit - sign)
  if c.scalarOk i then (some loc, hw)
  else if c.numberAsString = true ∧ c.big i = true ∧ 19 ≤ digits then
    (some (loc + 4 + (sign + digits) + 1), max hw (loc + 4 + (sign + digits) + 1))
  else (none, hw)

def isNum (t : UInt8) : Bool := t == 0x2D || isDigit t

/-- First bytes of `true`, `false`, `null`, `NaN`, `Infinity`. -/
def isAtom (t : UInt8) : Bool :=
  t == 0x74 || t == 0x66 || t == 0x6E || t == 0x4E || t == 0x69 || t == 0x49

def isScalar (t : UInt8) : Bool := t == 0x22 || isNum t || isAtom t

/-- `visit_primitive` on the token `t` at offset `i`. -/
def visitPrimitive (c : Doc) (t : UInt8) (i limit loc hw : Nat) : Visit :=
  if t = 0x22 then visitString c i loc hw
  else if isNum t then visitNumber c i limit loc hw
  else if isAtom t && c.scalarOk i then (some loc, hw)
  else (none, hw)

inductive State where
  | objectBegin | objectField | objectContinue
  | arrayBegin | arrayValue | arrayContinue | scopeEnd

structure Walker where
  pos : Nat
  loc : Nat
  hw : Nat
  /-- `is_array`, innermost container first; its length is `depth` -/
  stack : List Bool
  state : State

inductive Step where
  | cont (w : Walker)
  | done (hw : Nat)

/-- Visit the scalar at `w.pos` and go on in state `next`. -/
def scalar (c : Doc) (w : Walker) (next : State) : Step :=
  match visitPrimitive c (c.tok w.pos) (c.ix w.pos) c.fuel w.loc w.hw with
  | (some loc, hw) => .cont { w with pos := w.pos + 1, loc := loc, hw := hw, state := next }
  | (none, hw) => .done hw

/-- Visit the key at `w.pos`. -/
def key (c : Doc) (w : Walker) : Step :=
  if c.tok w.pos = 0x22 then scalar c w .objectField else .done w.hw

/-- Visit the value at `w.pos`; `next` is the state after a scalar or empty container. -/
def value (c : Doc) (w : Walker) (next : State) : Step :=
  if c.tok w.pos = 0x7B then
    if c.tok (w.pos + 1) = 0x7D then .cont { w with pos := w.pos + 2, state := next }
    else .cont { w with pos := w.pos + 1, state := .objectBegin }
  else if c.tok w.pos = 0x5B then
    if c.tok (w.pos + 1) = 0x5D then .cont { w with pos := w.pos + 2, state := next }
    else .cont { w with pos := w.pos + 1, state := .arrayBegin }
  else scalar c w next

def step (c : Doc) (w : Walker) : Step :=
  match w.state with
  | .objectBegin =>
    if c.maxDepth ≤ w.stack.length + 1 then .done w.hw
    else key c { w with stack := false :: w.stack }
  | .objectField =>
    if c.tok w.pos = 0x3A then value c { w with pos := w.pos + 1 } .objectContinue
    else .done w.hw
  | .objectContinue =>
    if c.tok w.pos = 0x2C then key c { w with pos := w.pos + 1 }
    else if c.tok w.pos = 0x7D then .cont { w with pos := w.pos + 1, state := .scopeEnd }
    else .done w.hw
  | .arrayBegin =>
    if c.maxDepth ≤ w.stack.length + 1 then .done w.hw
    else .cont { w with stack := true :: w.stack, state := .arrayValue }
  | .arrayValue => value c w .arrayContinue
  | .arrayContinue =>
    if c.tok w.pos = 0x2C then .cont { w with pos := w.pos + 1, state := .arrayValue }
    else if c.tok w.pos = 0x5D then .cont { w with pos := w.pos + 1, state := .scopeEnd }
    else .done w.hw
  | .scopeEnd =>
    match w.stack with
    | [] => .done w.hw
    | [_] => .done w.hw
    | _ :: true :: rest => .cont { w with stack := true :: rest, state := .arrayContinue }
    | _ :: false :: rest => .cont { w with stack := false :: rest, state := .objectContinue }

def run (c : Doc) : Nat → Walker → Nat
  | 0, w => w.hw
  | f + 1, w =>
    match step c w with
    | .done hw => hw
    | .cont w => run c f w

/--
`walk_document` from structural index `p0`: one past the last byte of the string
buffer that it stores to, after at most `steps` steps.
-/
def walk (c : Doc) (p0 steps : Nat) : Nat :=
  if c.n ≤ p0 then 0
  else
    let t := c.tok p0
    let last := c.mem (c.ix (c.n - 1))
    if c.streaming = false ∧ t = 0x7B ∧ last ≠ 0x7D then 0
    else if c.streaming = false ∧ t = 0x5B ∧ last ≠ 0x5D then 0
    else if t = 0x7B then
      if c.tok (p0 + 1) = 0x7D then 0 else run c steps ⟨p0 + 1, 0, 0, [], .objectBegin⟩
    else if t = 0x5B then
      if c.tok (p0 + 1) = 0x5D then 0 else run c steps ⟨p0 + 1, 0, 0, [], .arrayBegin⟩
    else
      -- visit_root_number works on a copy that stops at the next index
      let limit := min (c.len - c.ix p0) (c.ix (p0 + 1) - c.ix p0)
      (visitPrimitive c t (c.ix p0) limit 0 0).2

end StringBound
