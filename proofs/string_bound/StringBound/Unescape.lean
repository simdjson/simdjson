/-!
Model of `parse_string` and `parse_wobbly_string`
(`src/generic/stage2/stringparsing.h`), and the bound on what they write.

Memory is a total function: the bytes past the document are arbitrary.
The model does not record the bytes written, only `hw`, the high-water mark:
one past the last offset of the string buffer that was stored to.
-/

namespace StringBound

abbrev Mem := Nat → UInt8

def isDigit (c : UInt8) : Bool := 0x30 ≤ c && c ≤ 0x39

def hexVal (c : UInt8) : Option Nat :=
  if 0x30 ≤ c && c ≤ 0x39 then some (c.toNat - 0x30)
  else if 0x41 ≤ c && c ≤ 0x46 then some (c.toNat - 0x37)
  else if 0x61 ≤ c && c ≤ 0x66 then some (c.toNat - 0x57)
  else none

/-- `hex_to_u32_nocheck`; `none` stands for a value above 0x10FFFF. -/
def hex4 (mem : Mem) (i : Nat) : Option Nat :=
  match hexVal (mem i), hexVal (mem (i + 1)), hexVal (mem (i + 2)), hexVal (mem (i + 3)) with
  | some a, some b, some c, some d => some (((a * 16 + b) * 16 + c) * 16 + d)
  | _, _, _, _ => none

/-- `codepoint_to_utf8`: the number of bytes written. -/
def utf8Len (cp : Nat) : Nat :=
  if cp ≤ 0x7F then 1 else if cp ≤ 0x7FF then 2 else if cp ≤ 0xFFFF then 3 else 4

structure Opts where
  /-- `backslash_and_quote::BYTES_PROCESSED`: each scan stores this many bytes. -/
  chunk : Nat
  /-- `allow_replacement` -/
  replace : Bool := false
  /-- `handle_unicode_codepoint_wobbly` instead of `handle_unicode_codepoint` -/
  wobbly : Bool := false
  /-- Whether adjacent `\u` escapes are decoded without scanning again. -/
  adjacentUnicode : Bool := true
  /-- Whether adjacent simple escapes are decoded without scanning again. -/
  adjacentSimple : Bool := true

/-- `handle_unicode_codepoint`: bytes read and bytes written, or an error. -/
def unicodeEscape (o : Opts) (mem : Mem) (s : Nat) : Option (Nat × Nat) :=
  match hex4 mem (s + 2) with
  | none => none
  | some cp =>
    -- A surrogate that is not part of a pair.
    let lone := if o.wobbly || o.replace then some (6, 3) else none
    if 0xD800 ≤ cp ∧ cp < 0xDC00 then
      if mem (s + 6) = 0x5C ∧ mem (s + 7) = 0x75 then
        match hex4 mem (s + 8) with
        | some lo => if 0xDC00 ≤ lo ∧ lo < 0xE000 then some (12, 4) else lone
        | none => lone
      else lone
    else if 0xDC00 ≤ cp ∧ cp < 0xE000 then lone
    else some (6, utf8Len cp)

/-- The characters accepted by `escape_map`. -/
def simpleEscape (c : UInt8) : Bool :=
  c == 0x22 || c == 0x2F || c == 0x5C || c == 0x62 || c == 0x66 || c == 0x6E
    || c == 0x72 || c == 0x74

/-- Distance to the first quote or backslash among the next `k` bytes, or `k`. -/
def special (mem : Mem) (s : Nat) : Nat → Nat
  | 0 => 0
  | k + 1 => if mem s = 0x22 ∨ mem s = 0x5C then 0 else special mem (s + 1) k + 1

inductive Mode where
  | scan | simple | unicode

structure Out where
  /-- The end of the unescaped string, or `none` (`nullptr`). -/
  stop : Option Nat
  hw : Nat

def afterSimple (o : Opts) (mem : Mem) (s : Nat) : Mode :=
  if o.adjacentSimple = true ∧ mem s = 0x5C ∧ mem (s + 1) ≠ 0x75 then .simple else .scan

def afterUnicode (o : Opts) (mem : Mem) (s : Nat) : Mode :=
  if o.adjacentUnicode = true ∧ mem s = 0x5C ∧ mem (s + 1) = 0x75 then .unicode else .scan

/--
The loop of `parse_string`, reading at `s` and writing at `d`. The first
argument bounds the number of iterations; the theorems hold for every value.
-/
def unescape (o : Opts) (mem : Mem) : Nat → Mode → Nat → Nat → Nat → Out
  | 0, _, _, _, hw => ⟨none, hw⟩
  | f + 1, .scan, s, d, hw =>
    -- copy_and_find stores a whole chunk, wherever the string ends
    let hw := max hw (d + o.chunk)
    let k := special mem s o.chunk
    if k = o.chunk then unescape o mem f .scan (s + k) (d + k) hw
    else if mem (s + k) = 0x22 then ⟨some (d + k), hw⟩
    else if mem (s + k + 1) = 0x75 then unescape o mem f .unicode (s + k) (d + k) hw
    else unescape o mem f .simple (s + k) (d + k) hw
  | f + 1, .simple, s, d, hw =>
    if simpleEscape (mem (s + 1)) then
      unescape o mem f (afterSimple o mem (s + 2)) (s + 2) (d + 1) (max hw (d + 1))
    else ⟨none, hw⟩
  | f + 1, .unicode, s, d, hw =>
    match unicodeEscape o mem s with
    | none => ⟨none, hw⟩
    | some (r, w) =>
      unescape o mem f (afterUnicode o mem (s + r)) (s + r) (d + w) (max hw (d + w))

/-- Reading from the unescaped position `s`, the first unescaped quote is at `q`. -/
inductive Closes (mem : Mem) : Nat → Nat → Prop where
  | quote {s} : mem s = 0x22 → Closes mem s s
  | escape {s q} : mem s = 0x5C → Closes mem (s + 2) q → Closes mem s q
  | plain {s q} : mem s ≠ 0x22 → mem s ≠ 0x5C → Closes mem (s + 1) q → Closes mem s q

theorem Closes.le {mem : Mem} {s q : Nat} (h : Closes mem s q) : s ≤ q := by
  induction h <;> omega

theorem Closes.at_quote {mem : Mem} {s q : Nat} (h : Closes mem s q) : mem q = 0x22 := by
  induction h <;> assumption

theorem Closes.after_escape {mem : Mem} {s q : Nat} (h : Closes mem s q)
    (hs : mem s = 0x5C) : Closes mem (s + 2) q := by
  cases h with
  | quote h => rw [hs] at h; exact absurd h (by decide)
  | escape _ h => exact h
  | plain _ h _ => exact absurd hs h

theorem Closes.after_plain {mem : Mem} {s q : Nat} (h : Closes mem s q)
    (h1 : mem s ≠ 0x22) (h2 : mem s ≠ 0x5C) : Closes mem (s + 1) q := by
  cases h with
  | quote h => exact absurd h h1
  | escape h _ => exact absurd h h2
  | plain _ _ h => exact h

theorem hexVal_plain {c : UInt8} {v : Nat} (h : hexVal c = some v) :
    c ≠ 0x22 ∧ c ≠ 0x5C := by
  constructor <;> (intro hc; subst hc; simp [hexVal] at h)

theorem hex4_plain {mem : Mem} {i v : Nat} (h : hex4 mem i = some v) :
    ∀ j, j < 4 → mem (i + j) ≠ 0x22 ∧ mem (i + j) ≠ 0x5C := by
  unfold hex4 at h
  split at h
  · rename_i a b c d ha hb hc hd
    intro j hj
    have : j = 0 ∨ j = 1 ∨ j = 2 ∨ j = 3 := by omega
    rcases this with rfl | rfl | rfl | rfl
    · exact hexVal_plain ha
    · exact hexVal_plain hb
    · exact hexVal_plain hc
    · exact hexVal_plain hd
  · cases h

theorem Closes.after_hex4 {mem : Mem} {s q v : Nat} (h : Closes mem s q)
    (hx : hex4 mem s = some v) : Closes mem (s + 4) q := by
  have p := hex4_plain hx
  have h1 := h.after_plain (p 0 (by omega)).1 (p 0 (by omega)).2
  have h2 := h1.after_plain (p 1 (by omega)).1 (p 1 (by omega)).2
  have h3 := h2.after_plain (p 2 (by omega)).1 (p 2 (by omega)).2
  exact h3.after_plain (p 3 (by omega)).1 (p 3 (by omega)).2

theorem utf8Len_le (cp : Nat) : utf8Len cp ≤ 4 := by
  unfold utf8Len; repeat' split
  all_goals omega

/-- A `\u` escape never writes more bytes than it reads, and stays in the string. -/
theorem unicodeEscape_ok {o : Opts} {mem : Mem} {s q r w : Nat} (h : Closes mem s q)
    (hs : mem s = 0x5C) (hr : unicodeEscape o mem s = some (r, w)) :
    w ≤ r ∧ Closes mem (s + r) q := by
  unfold unicodeEscape at hr
  split at hr
  · cases hr
  · rename_i cp hcp
    have h6 : Closes mem (s + 6) q := (h.after_escape hs).after_hex4 hcp
    have lone : ∀ {r w : Nat},
        (if (o.wobbly || o.replace) = true then some (6, 3) else none) = some (r, w) →
        w ≤ r ∧ Closes mem (s + r) q := by
      intro r w hl
      split at hl
      · cases hl; exact ⟨by omega, h6⟩
      · cases hl
    simp only at hr
    split at hr
    · split at hr
      · rename_i hbs
        split at hr
        · rename_i lo hlo
          split at hr
          · cases hr
            exact ⟨by omega, (h6.after_escape hbs.1).after_hex4 hlo⟩
          · exact lone hr
        · exact lone hr
      · exact lone hr
    · split at hr
      · exact lone hr
      · cases hr
        exact ⟨by have := utf8Len_le cp; omega, h6⟩

theorem special_le (mem : Mem) (k : Nat) : ∀ s, special mem s k ≤ k := by
  induction k with
  | zero => intro s; simp [special]
  | succ k ih =>
    intro s; unfold special
    split
    · omega
    · have := ih (s + 1); omega

theorem Closes.after_special {mem : Mem} (k : Nat) :
    ∀ {s q : Nat}, Closes mem s q → Closes mem (s + special mem s k) q := by
  induction k with
  | zero => intro s q h; simpa [special] using h
  | succ k ih =>
    intro s q h; unfold special
    split
    · simpa using h
    · rename_i hn
      have h1 := h.after_plain (fun e => hn (Or.inl e)) (fun e => hn (Or.inr e))
      have := ih h1
      have e : s + (special mem (s + 1) k + 1) = s + 1 + special mem (s + 1) k := by omega
      rw [e]; exact this

theorem special_hit {mem : Mem} (k : Nat) :
    ∀ {s : Nat}, special mem s k ≠ k →
      mem (s + special mem s k) = 0x22 ∨ mem (s + special mem s k) = 0x5C := by
  induction k with
  | zero => intro s h; simp [special] at h
  | succ k ih =>
    intro s h; unfold special at h ⊢
    split
    · rename_i hc; simpa using hc
    · rename_i hc
      simp only [hc, if_false] at h
      have := ih (s := s + 1) (by omega)
      have e : s + (special mem (s + 1) k + 1) = s + 1 + special mem (s + 1) k := by omega
      rw [e]; exact this

/--
A string whose closing quote is `q - s` bytes away is unescaped into at most
`q - s` bytes, and no store goes past `chunk` bytes after that.
`b` is any bound on `d + (q - s)`.
-/
theorem unescape_le (o : Opts) (mem : Mem) (q b : Nat) (f : Nat) :
    ∀ (m : Mode) (s d hw : Nat), Closes mem s q → d + (q - s) ≤ b → hw ≤ b + o.chunk →
      (∀ _ : m = .simple, mem s = 0x5C) → (∀ _ : m = .unicode, mem s = 0x5C) →
      (unescape o mem f m s d hw).hw ≤ b + o.chunk ∧
      ∀ e, (unescape o mem f m s d hw).stop = some e → e ≤ b := by
  induction f with
  | zero => intro m s d hw _ _ hh _ _; simp [unescape, hh]
  | succ f ih =>
    intro m s d hw hc hd hh hsi hun
    have hle := hc.le
    cases m with
    | scan =>
      have hk := hc.after_special o.chunk
      have hkle := hk.le
      have hh' : max hw (d + o.chunk) ≤ b + o.chunk := by omega
      simp only [unescape]
      split
      · exact ih _ _ _ _ hk (by omega) hh' (by intro h; cases h) (by intro h; cases h)
      · rename_i hne
        split
        · refine ⟨hh', ?_⟩
          intro e he; cases he; omega
        · rename_i hq
          have hbs := (special_hit o.chunk hne).resolve_left hq
          split
          · exact ih _ _ _ _ hk (by omega) hh' (fun _ => hbs) (fun _ => hbs)
          · exact ih _ _ _ _ hk (by omega) hh' (fun _ => hbs) (fun _ => hbs)
    | simple =>
      have h2 := hc.after_escape (hsi rfl)
      have h2le := h2.le
      simp only [unescape]
      split
      · refine ih _ _ _ _ h2 (by omega) (by omega) ?_ ?_
        · intro h; unfold afterSimple at h; split at h
          · rename_i hx; exact hx.2.1
          · cases h
        · intro h; unfold afterSimple at h; split at h <;> cases h
      · exact ⟨hh, by intro e he; cases he⟩
    | unicode =>
      simp only [unescape]
      split
      · exact ⟨hh, by intro e he; cases he⟩
      · rename_i r w hr
        have hu := unicodeEscape_ok hc (hun rfl) hr
        have hule := hu.2.le
        refine ih _ _ _ _ hu.2 (by omega) (by omega) ?_ ?_
        · intro h; unfold afterUnicode at h; split at h <;> cases h
        · intro h; unfold afterUnicode at h; split at h
          · rename_i hx; exact hx.2.1
          · cases h

end StringBound
