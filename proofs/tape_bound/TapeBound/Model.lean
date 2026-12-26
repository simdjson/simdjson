import TapeBound.Basic

/-!
Executable model of the DOM parse path that writes the tape.

Mapping to the C++ sources:
* `stage1` follows the pseudo-structural rule used by the model: a quote
  outside a string opens a string. The SIMD scanner also drops a quote whose
  preceding backslash run has odd length, including outside a string.
  Padding is not scanned: stage 1 replaces bytes past `len` with spaces
  (`src/generic/stage1/buf_block_reader.h`).
* `finishIndexes` appends the two indexes equal to `len` and the following
  `0`, as `json_structural_indexer::finish` does.
* `walk` follows `json_iterator::walk_document` in
  `src/generic/stage2/json_iterator.h`.
* Tape stores follow `tape_builder` and `tape_writer`.
* `parse_number` writes two words before rejecting a dirty trailing byte.

The model counts stored tape words. A skip advances the pointer; the start
word is stored later when the container closes or the document ends.

This is a model. `parsePrimitive` follows the default parser, where
`SIMDJSON_ENABLE_NAN_INF` is 0. The theorem in `Main.lean` bounds this model.
-/

namespace TapeBound

inductive Stage1Error where
  | unclosedString
  | empty
  deriving DecidableEq, Repr

def get (xs : List UInt8) (i : Nat) : UInt8 :=
  xs.getD i 0

/-- Scanner loop. `i` is the index of the head of `rest`. -/
def stage1Go (i : Nat) (rest : List UInt8) (inStr esc prevStart : Bool) (idx : List Nat)
    : List Nat × Option Stage1Error :=
  match rest with
  | [] =>
    if inStr then (idx, some .unclosedString)
    else if idx.isEmpty then (idx, some .empty)
    else (idx, none)
  | c :: cs =>
    if inStr then
      if esc then stage1Go (i + 1) cs true false false idx
      else if isBackslash c then stage1Go (i + 1) cs true true false idx
      else if isQuote c then stage1Go (i + 1) cs false false true idx
      else stage1Go (i + 1) cs true false false idx
    else if isQuote c then
      let idx := if prevStart then idx ++ [i] else idx
      stage1Go (i + 1) cs true false false idx
    else if isWs c then
      stage1Go (i + 1) cs false false true idx
    else if isOp c then
      stage1Go (i + 1) cs false false true (idx ++ [i])
    else
      let idx := if prevStart then idx ++ [i] else idx
      stage1Go (i + 1) cs false false false idx

/-- Structural recursion over the document bytes. -/
def stage1List (xs : List UInt8) : List Nat × Option Stage1Error :=
  stage1Go 0 xs false false true []

def finishIndexes (indexes : List Nat) (len : Nat) : List Nat :=
  indexes ++ [len, len, 0]

def readIndex (xs : List UInt8) (pad : UInt8) (index : Nat) : UInt8 :=
  if index < xs.length then get xs index
  else if index == xs.length then pad
  else if xs.isEmpty then 0
  else get xs 0

def skipDigits : List UInt8 → List UInt8
  | c :: cs => if isDigit c then skipDigits cs else c :: cs
  | [] => []

/-- `parse_number` writes once the integer prefix is acceptable. -/
def numberWrites (raw : List UInt8) : Bool :=
  let raw := match raw with | 0x2D :: rest => rest | _ => raw
  match raw with
  | [] => false
  | c :: cs =>
    if !isDigit c then false
    else if c == 0x30 then
      match cs with
      | d :: _ => !isDigit d
      | [] => true
    else true

def numberOk (raw : List UInt8) : Bool :=
  let raw := match raw with | 0x2D :: rest => rest | _ => raw
  match raw with
  | [] => false
  | c :: cs =>
    if !isDigit c then false
    else
      let rest :=
        if c == 0x30 then
          match cs with
          | d :: _ => if isDigit d then [] else cs
          | [] => cs
        else skipDigits cs
      let rest :=
        match rest with
        | 0x2E :: ds =>
          match ds with
          | d :: _ => if isDigit d then skipDigits ds else [0xFF]
          | [] => [0xFF]
        | _ => rest
      let rest :=
        match rest with
        | e :: es =>
          if e == 0x65 || e == 0x45 then
            let es := match es with | s :: ss => if s == 0x2B || s == 0x2D then ss else es | [] => []
            match es with
            | d :: _ => if isDigit d then skipDigits es else [0xFF]
            | [] => [0xFF]
          else rest
        | [] => rest
      match rest with
      | [] => true
      | c :: _ => isWs c || isOp c

def atomOk (raw : List UInt8) (atom : List UInt8) (root : Bool) : Bool :=
  if raw.length < atom.length then false
  else if raw.take atom.length != atom then false
  else
    let rest := raw.drop atom.length
    if rest.isEmpty then true
    else if root then rest.all isWs
    else
      match rest with
      | c :: _ => isWs c || isOp c
      | [] => true

def span (xs : List UInt8) (start stop : Nat) : List UInt8 :=
  (xs.drop start).take (stop - start)

inductive State where
  | objectBegin | objectField | objectContinue
  | arrayBegin | arrayValue | arrayContinue | scopeEnd
  deriving DecidableEq, Repr

structure Tape where
  ptr : Nat := 0
  stored : Nat := 0
  deriving Repr

def Tape.skip (t : Tape) : Tape := { t with ptr := t.ptr + 1 }
def Tape.store (t : Tape) (index : Nat) : Tape :=
  { t with stored := Nat.max t.stored (index + 1) }
def Tape.append (t : Tape) : Tape :=
  let t := t.store t.ptr
  { t with ptr := t.ptr + 1 }
def Tape.append2 (t : Tape) : Tape := t.append.append

structure Walker where
  input : List UInt8
  pad : UInt8
  indexes : List Nat
  nreal : Nat
  pos : Nat
  tape : Tape
  depth : Nat
  maxDepth : Nat
  isArray : List Bool
  startAt : List Nat
  state : State

def listGetNat (xs : List Nat) (i : Nat) : Nat := xs.getD i 0
def listGetBool (xs : List Bool) (i : Nat) : Bool := xs.getD i false

def setAt {α} (xs : List α) (i : Nat) (v : α) : List α :=
  match xs, i with
  | [], _ => []
  | _ :: rest, 0 => v :: rest
  | x :: rest, i + 1 => x :: setAt rest i v

def Walker.peek (w : Walker) : UInt8 :=
  match w.indexes.drop w.pos with
  | idx :: _ => readIndex w.input w.pad idx
  | [] => 0

def Walker.advance (w : Walker) : Walker × UInt8 :=
  ( { w with pos := w.pos + 1 }, w.peek )

def Walker.lastStructural (w : Walker) : UInt8 :=
  if w.nreal == 0 then 0
  else readIndex w.input w.pad (listGetNat w.indexes (w.nreal - 1))

def nextIndex (w : Walker) : Nat :=
  match w.indexes.drop w.pos with
  | idx :: _ => idx
  | [] => w.input.length

def primitiveRaw (w : Walker) (root : Bool) : List UInt8 :=
  let start := if w.pos == 0 then 0 else listGetNat w.indexes (w.pos - 1)
  let raw0 := span w.input start (nextIndex w)
  if root then raw0 ++ [0x20, 0x20, 0x20, 0x20] else raw0

def parsePrimitive (w : Walker) (b : UInt8) (root : Bool) : Walker × Bool :=
  let raw := primitiveRaw w root
  if b == 0x22 then
    ({ w with tape := w.tape.append }, true)
  else if b == 0x2D || isDigit b then
    if !numberWrites raw then (w, false)
    else
      let w := { w with tape := w.tape.append2 }
      (w, numberOk raw)
  else if b == 0x74 then
    if atomOk raw [0x74, 0x72, 0x75, 0x65] root then ({ w with tape := w.tape.append }, true)
    else (w, false)
  else if b == 0x66 then
    if atomOk raw [0x66, 0x61, 0x6C, 0x73, 0x65] root then ({ w with tape := w.tape.append }, true)
    else (w, false)
  else if b == 0x6E then
    if atomOk raw [0x6E, 0x75, 0x6C, 0x6C] root then ({ w with tape := w.tape.append }, true)
    else (w, false)
  else (w, false)

def documentEnd (w : Walker) : Nat :=
  (w.tape.append.store 0).stored

inductive StepResult where
  | cont (w : Walker)
  | done (stored : Nat)

def step (w : Walker) : StepResult :=
  match w.state with
  | .objectBegin =>
    let depth := w.depth + 1
    if depth ≥ w.maxDepth then .done w.tape.stored
    else
      let w := { w with
        depth := depth
        isArray := setAt w.isArray depth false
        startAt := setAt w.startAt depth w.tape.ptr
        tape := w.tape.skip }
      let (w, key) := w.advance
      if key != 0x22 then .done w.tape.stored
      else
        let (w, ok) := parsePrimitive w key false
        if ok then .cont { w with state := .objectField } else .done w.tape.stored
  | .objectField =>
    let (w, colon) := w.advance
    if colon != 0x3A then .done w.tape.stored
    else
      let (w, v) := w.advance
      if v == 0x7B && w.peek == 0x7D then
        let (w, _) := w.advance
        .cont { w with tape := w.tape.append.append, state := .objectContinue }
      else if v == 0x5B && w.peek == 0x5D then
        let (w, _) := w.advance
        .cont { w with tape := w.tape.append.append, state := .objectContinue }
      else if v == 0x7B then .cont { w with state := .objectBegin }
      else if v == 0x5B then .cont { w with state := .arrayBegin }
      else
        let (w, ok) := parsePrimitive w v false
        if ok then .cont { w with state := .objectContinue } else .done w.tape.stored
  | .objectContinue =>
    let (w, c) := w.advance
    if c == 0x2C then
      let (w, key) := w.advance
      if key != 0x22 then .done w.tape.stored
      else
        let (w, ok) := parsePrimitive w key false
        if ok then .cont { w with state := .objectField } else .done w.tape.stored
    else if c == 0x7D then
      let tape := w.tape.append.store (listGetNat w.startAt w.depth)
      .cont { w with tape := tape, state := .scopeEnd }
    else .done w.tape.stored
  | .arrayBegin =>
    let depth := w.depth + 1
    if depth ≥ w.maxDepth then .done w.tape.stored
    else
      .cont { w with
        depth := depth
        isArray := setAt w.isArray depth true
        startAt := setAt w.startAt depth w.tape.ptr
        tape := w.tape.skip
        state := .arrayValue }
  | .arrayValue =>
    let (w, v) := w.advance
    if v == 0x7B && w.peek == 0x7D then
      let (w, _) := w.advance
      .cont { w with tape := w.tape.append.append, state := .arrayContinue }
    else if v == 0x5B && w.peek == 0x5D then
      let (w, _) := w.advance
      .cont { w with tape := w.tape.append.append, state := .arrayContinue }
    else if v == 0x7B then .cont { w with state := .objectBegin }
    else if v == 0x5B then .cont { w with state := .arrayBegin }
    else
      let (w, ok) := parsePrimitive w v false
      if ok then .cont { w with state := .arrayContinue } else .done w.tape.stored
  | .arrayContinue =>
    let (w, c) := w.advance
    if c == 0x2C then .cont { w with state := .arrayValue }
    else if c == 0x5D then
      let tape := w.tape.append.store (listGetNat w.startAt w.depth)
      .cont { w with tape := tape, state := .scopeEnd }
    else .done w.tape.stored
  | .scopeEnd =>
    let depth := w.depth - 1
    let w := { w with depth := depth }
    if depth == 0 then .done (documentEnd w)
    else if listGetBool w.isArray depth then .cont { w with state := .arrayContinue }
    else .cont { w with state := .objectContinue }

def runWalk (w : Walker) : Nat → Nat
  | 0 => w.tape.stored
  | fuel + 1 =>
    match step w with
    | .done stored => stored
    | .cont w' => runWalk w' fuel

def tapeWordsList (input : List UInt8) (pad : UInt8) (maxDepth : Nat := 1024) : Nat :=
  let (indexes0, err) := stage1List input
  match err with
  | some _ => 0
  | none =>
    let indexes := finishIndexes indexes0 input.length
    let nreal := indexes0.length
    let w0 : Walker := {
      input := input
      pad := pad
      indexes := indexes
      nreal := nreal
      pos := 0
      tape := {}
      depth := 0
      maxDepth := maxDepth
      isArray := List.replicate (maxDepth + 2) false
      startAt := List.replicate (maxDepth + 2) 0
      state := .arrayBegin
    }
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
        if ok then documentEnd w else w.tape.stored

def tapeWords (input : Array UInt8) (pad : UInt8) (maxDepth : Nat := 1024) : Nat :=
  tapeWordsList input.toList pad maxDepth

def bytesOf (s : String) : Array UInt8 :=
  s.toUTF8.toList.toArray

end TapeBound
