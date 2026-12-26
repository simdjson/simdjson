import StringBound.Stage1

/-!
The string buffer is always sufficient. The theorems compare the model's
high-water mark with `stringCapacity`, the allocation of `document::allocate`
and of `ondemand::parser::allocate`.
-/

namespace StringBound

/-! ### DOM, a single document -/

/--
`structural_indexes` after `json_structural_indexer::finish`: the indexes, the
sentinels `len`, `len` and `0`, then whatever the buffer held before.
-/
def withSentinels (l : List Nat) (len : Nat) (stale : Nat → Nat) (p : Nat) : Nat :=
  if p < l.length then l.getD p 0
  else if p = l.length ∨ p = l.length + 1 then len
  else if p = l.length + 2 then 0
  else stale p

/-- The settings of a parse that the bound does not depend on. -/
structure Settings where
  opts : Opts
  unpadded : Bool
  numberAsString : Bool
  maxDepth : Nat
  scalarOk : Nat → Bool
  big : Nat → Bool
  fuel : Nat
  stale : Nat → Nat

def docOf (st : Settings) (mem : Mem) (len : Nat) (l : List Nat) : Doc where
  mem := mem
  len := len
  n := l.length
  ix := withSentinels l len st.stale
  opts := st.opts
  unpadded := st.unpadded
  numberAsString := st.numberAsString
  maxDepth := st.maxDepth
  scalarOk := st.scalarOk
  big := st.big
  fuel := st.fuel

/--
`dom_parser_implementation::parse`: one past the last byte of the string buffer
that is stored to. Stage 2 does not run after a stage 1 error. The other stage 1
errors are not modeled: the bound also holds for the documents they reject.
-/
def domParse (st : Settings) (mem : Mem) (len steps : Nat) : Nat :=
  let r := scan mem len 0 false false false
  if r.2 then 0 else walk (docOf st mem len r.1) 0 steps

theorem docOf_indexed {st : Settings} {mem : Mem} {len : Nat} {l : List Nat}
    (h : Good mem len 0 l) : Indexed (docOf st mem len l) len := by
  have g := good_get h
  have e : ∀ p, p < l.length → (docOf st mem len l).ix p = l.getD p 0 := by
    intro p hp; simp only [docOf, withSentinels, hp, if_true]
  refine ⟨Nat.le_refl _, ?_, ?_, ?_, ?_⟩
  · intro p hp; rw [e p hp]; exact (g p hp).1
  · intro p hp; rw [e p (by simp only [docOf] at hp; omega), e _ hp]
    exact (g p (by simp only [docOf] at hp; omega)).2.1 hp
  · intro p hp hq
    rw [e p hp] at hq ⊢
    obtain ⟨q, a1, a2, a3⟩ := (g p hp).2.2.1 hq
    exact ⟨q, a1, a2, fun hl => by rw [e _ hl]; exact a3 hl⟩
  · intro p hp hn
    have hp' : p < l.length := by simp only [docOf] at hp; omega
    rw [e p hp'] at hn ⊢
    rw [e _ hp]
    exact (g p hp').2.2.2 hp hn

theorem not_close {t : UInt8} (h : isScalar t = true ∨ isOpen t = true ∨ t = 0x2C ∨ t = 0x3A) :
    isClose t = false := by
  rcases h with h | h | rfl | rfl
  · have := (scalar_facts h).2.2
    simp only [continues, Bool.or_eq_false_iff] at this
    exact this.1.1
  · simp only [isOpen, Bool.or_eq_true, beq_iff_eq] at h
    rcases h with rfl | rfl <;> decide
  · decide
  · decide

/--
A document that starts with a bracket and whose last token closes one. Past the
last token the walk reads the byte after the document twice, then the first
byte of the document, and never reaches the stale indexes.
-/
theorem regular_track {c : Doc} {lim : Nat} (h : Indexed c lim) (hb : c.bounded = false)
    (h0 : c.ix c.n = c.len) (h1 : c.ix (c.n + 1) = c.len) (h2 : c.ix (c.n + 2) = 0)
    (hopen : isOpen (c.tok 0) = true) (hn : 0 < c.n)
    (hfirst : isOp (c.mem 0) = true → c.ix 0 = 0)
    (hlast : isClose (c.mem (c.ix (c.n - 1))) = true) :
    Track c 0 lim
      (fun p => p < c.n ∨ (p = c.n + 1 ∧ c.tok p = 0x2C))
      (fun p => p ≤ c.n ∨ (p = c.n + 1 ∧ isClose (c.tok p) = true) ∨ p = c.n + 2)
      (fun p => p < c.n) := by
  have e1 : c.tok (c.n + 1) = c.tok c.n := by simp only [Doc.tok, hb, h0, h1]; simp
  have hpos : 0 < c.len := by have := h.lt 0 hn; have := h.lim_le; omega
  have e2 : c.tok (c.n + 2) = c.mem 0 := by
    simp only [Doc.tok, hb, h2]; simp; intro _ hl; omega
  -- a token that is not a closing bracket is not the last one
  have inner : ∀ p, p < c.n → isClose (c.tok p) = false → p + 1 < c.n := by
    intro p hp hc
    by_cases e : p = c.n - 1
    · rw [tok_real h hp, e, hlast] at hc; cases hc
    · omega
  -- the first byte cannot continue the document
  have first : isClose (c.mem 0) = false ∧ c.mem 0 ≠ 0x2C := by
    have key : isOp (c.mem 0) = true → isOpen (c.mem 0) = true := by
      intro ho; have := hfirst ho
      rw [tok_real h hn, this] at hopen; exact hopen
    constructor
    · cases e : isClose (c.mem 0)
      · rfl
      · have := not_close (Or.inr (Or.inl (key (by simp [isOp, e]))))
        rw [this] at e; cases e
    · intro e
      have := key (by simp [isOp, e])
      rw [e] at this; exact absurd this (by decide)
  refine ⟨?_, ?_, ?_, ?_, ?_, ?_, ?_⟩
  · rintro p (hp | ⟨_, hp⟩) hs
    · have := inner p hp (not_close (Or.inl hs))
      exact ⟨hp, Or.inl (by omega), Or.inl this⟩
    · rw [hp] at hs; exact absurd hs (by decide)
  · rintro p (hp | ⟨_, hp⟩) hs
    · exact inner p hp (by rw [hs]; decide)
    · rw [hp] at hs; exact absurd hs (by decide)
  · rintro p (hp | ⟨_, hp⟩) hs
    · exact Or.inl (inner p hp (not_close (Or.inr (Or.inl hs))))
    · rw [hp] at hs; exact absurd hs (by decide)
  · rintro p (hp | ⟨_, hp⟩) hs _
    · have := inner p hp (not_close (Or.inr (Or.inl hs))); exact Or.inl (by omega)
    · rw [hp] at hs; exact absurd hs (by decide)
  · rintro p (hp | ⟨_, hp⟩ | hp) hs
    · by_cases e : p = c.n
      · subst e; exact Or.inr ⟨rfl, by rw [e1]; exact hs⟩
      · exact Or.inl (inner p (by omega) (by rw [hs]; decide))
    · rw [hs] at hp; exact absurd hp (by decide)
    · subst hp; rw [e2] at hs; exact absurd hs first.2
  · rintro p (hp | ⟨rfl, _⟩ | hp) hs
    · by_cases e : p = c.n
      · subst e; exact Or.inr (Or.inl ⟨rfl, by rw [e1]; exact hs⟩)
      · exact Or.inl (by omega)
    · exact Or.inr (Or.inr rfl)
    · subst hp; rw [e2, first.1] at hs; cases hs
  · intro p hp hs
    exact Or.inl (inner p hp (by rw [hs]; decide))

/--
**DOM.** For every input, valid or not, whatever the bytes after it, `parse`
never stores past the string buffer of a document with `len ≤ capacity`.

`3 ≤ capacity` always holds: `dom::parser::ensure_capacity` allocates for at
least `MINIMAL_DOCUMENT_CAPACITY` (32) bytes. `chunk ≤ 64` holds in every kernel.
-/
theorem dom_string_buffer_sufficient (st : Settings) (hchunk : st.opts.chunk ≤ 64)
    (mem : Mem) (len capacity steps : Nat) (hcap : len ≤ capacity) (h3 : 3 ≤ capacity) :
    domParse st mem len steps ≤ stringCapacity capacity := by
  unfold domParse
  simp only
  split
  · omega
  · rename_i hu
    have hu : (scan mem len 0 false false false).2 = false := by simpa using hu
    have good := ((scan_good mem len len 0 false false false (by omega) (by simp) hu).2 rfl).1
    have hfirst : isOp (mem 0) = true → 0 < len →
        (scan mem len 0 false false false).1.getD 0 0 = 0 := by
      intro ho hl
      obtain ⟨k, rfl⟩ : ∃ k, len = k + 1 := ⟨len - 1, by omega⟩
      exact (scan_first mem k ho).1
    generalize (scan mem len 0 false false false).1 = l at *
    have hix := docOf_indexed (st := st) good
    by_cases hn : 0 < l.length
    · by_cases ho : isOpen ((docOf st mem len l).tok 0) = true ∧
          isClose (mem ((docOf st mem len l).ix (l.length - 1))) = true
      · have hlen : 0 < len := by have := (good_get good 0 hn).1; omega
        have tr := regular_track hix rfl
          (by simp [docOf, withSentinels]) (by simp [docOf, withSentinels]; intro; omega)
          (by simp [docOf, withSentinels]) ho.1 hn
          (by intro hop; simp only [docOf, withSentinels, hn, if_true]; exact hfirst hop hlen) ho.2
        refine walk_ok hix hchunk tr ?_ hcap h3 steps
        intro _ _
        refine Or.inl ?_
        have : ¬ (docOf st mem len l).n = 1 := by
          intro e
          have e' : l.length - 1 = 0 := by simp only [docOf] at e; omega
          have hc := ho.2
          rw [e'] at hc
          have ho1 := ho.1
          rw [tok_real hix hn] at ho1
          rw [show mem ((docOf st mem len l).ix 0) =
            (docOf st mem len l).mem ((docOf st mem len l).ix 0) from rfl,
            not_close (Or.inr (Or.inl ho1))] at hc
          cases hc
        have : 0 < (docOf st mem len l).n := hn
        omega
      · -- not a container, or rejected by the check on the last token
        have tr : Track (docOf st mem len l) 0 len (fun _ => False) (fun _ => False)
            (fun _ => False) :=
          ⟨fun _ h => h.elim, fun _ h => h.elim, fun _ h => h.elim, fun _ h => h.elim,
            fun _ h => h.elim, fun _ h => h.elim, fun _ h => h.elim⟩
        exact walk_ok hix hchunk tr (fun a b => ho ⟨a, b rfl⟩) hcap h3 steps
    · unfold walk
      rw [if_pos (by simp only [docOf]; omega)]
      omega

/-! ### DOM, a document of a stream -/

/--
How a batch of `document_stream` ends. Either stage 2 is bounded to the batch
(`_bounded_batch`), or `set_bounded_batch` saw that the token after the batch
cannot continue a document and that the last token does not ask for more.
-/
def BatchEnd (c : Doc) : Prop :=
  c.bounded = true ∨
  (continues (c.tok c.n) = false ∧ goesOn (c.tok (c.n - 1)) = false)

theorem stream_track {c : Doc} {p0 lim : Nat} (he : BatchEnd c)
    (ht : Tail c p0 lim) :
    ∃ V A F : Nat → Prop, Track c p0 lim V A F ∧
      (p0 < c.n → isOpen (c.tok p0) = true → V (p0 + 1)) := by
  rcases he with hb | ⟨hn, hl⟩
  · -- every token past the batch reads as 0
    have past : ∀ p, c.tok p ≠ 0 → p < c.n := by
      intro p hp
      apply Classical.byContradiction; intro h
      exact hp (by unfold Doc.tok; rw [if_pos ⟨hb, by omega⟩])
    refine ⟨fun _ => True, fun _ => True, fun _ => True, ⟨?_, ?_, ?_, ?_, ?_, ?_, ?_⟩, ?_⟩
    · intro p _ hs
      refine ⟨past p ?_, trivial, Or.inr ht⟩
      intro e; rw [e] at hs; exact absurd hs (by decide)
    all_goals intros; trivial
  · have inner : ∀ p, p < c.n → goesOn (c.tok p) = true → p + 1 < c.n := by
      intro p hp hg
      by_cases e : p = c.n - 1
      · rw [e, hl] at hg; cases hg
      · omega
    have stop : ∀ p, p ≤ c.n → continues (c.tok p) = true → p < c.n := by
      intro p hp hc
      by_cases e : p = c.n
      · rw [e, hn] at hc; cases hc
      · omega
    refine ⟨fun p => p < c.n, fun p => p ≤ c.n, fun p => p ≤ c.n,
      ⟨?_, ?_, ?_, ?_, ?_, ?_, ?_⟩, ?_⟩
    · intro p hp _; exact ⟨hp, hp, Or.inr ht⟩
    · intro p hp _; exact hp
    · intro p hp ho; exact inner p hp (by simp [goesOn, ho])
    · intro p hp ho _; have := inner p hp (by simp [goesOn, ho]); show p + 2 ≤ c.n; omega
    · intro p hp hc
      exact inner p (stop p hp (by rw [hc]; decide)) (by rw [hc]; decide)
    · intro p hp hc; exact stop p hp (by simp [continues, hc])
    · intro p hp hc
      exact inner p (stop p hp (by rw [hc]; decide)) (by rw [hc]; decide)
    · intro hp ho; exact inner p0 hp (by simp [goesOn, ho])

/--
**DOM streams.** Each document of a batch of `document_stream` starts again at
the beginning of the string buffer and stays inside it, for any structural
indexes that satisfy `Indexed`, `BatchEnd` and `Tail`. See the README for why
each batch format satisfies them.
-/
theorem stream_string_buffer_sufficient (c : Doc) (lim : Nat) (h : Indexed c lim)
    (hchunk : c.opts.chunk ≤ 64) (p0 : Nat) (he : BatchEnd c) (ht : Tail c p0 lim)
    (capacity steps : Nat) (hcap : c.len ≤ capacity) (h3 : 3 ≤ capacity) :
    walk c p0 steps ≤ stringCapacity capacity := by
  obtain ⟨V, A, F, tr, hv⟩ := stream_track he ht
  by_cases hp : p0 < c.n
  · exact walk_ok h hchunk tr (fun ho _ => hv hp ho) hcap h3 steps
  · unfold walk
    rw [if_pos (by omega)]
    omega

/-! ### On-Demand -/

/-- One call that unescapes the string between offsets `start` and `quote`. -/
structure Read where
  start : Nat
  quote : Nat
  opts : Opts
  fuel : Nat

/-- `json_iterator::unescape` with `_string_buf_loc = loc`. -/
def Read.exec (r : Read) (mem : Mem) (loc : Nat) : Out :=
  unescape r.opts mem r.fuel .scan r.start loc 0

/-- `_string_buf_loc` after the reads whose result is kept. An error leaves it alone. -/
def locAfter (mem : Mem) : Nat → List Read → Nat
  | loc, [] => loc
  | loc, r :: rs => locAfter mem ((r.exec mem loc).stop.getD loc) rs

/-- Distinct strings of the document, in document order. -/
def InOrder (mem : Mem) (len : Nat) : Nat → List Read → Prop
  | _, [] => True
  | lo, r :: rs => lo < r.start ∧ Closes mem r.start r.quote ∧ r.quote < len ∧
      InOrder mem len (r.quote + 1) rs

def total : List Read → Nat
  | [] => 0
  | r :: rs => (r.quote - r.start) + total rs

theorem total_perm {l l' : List Read} (h : l.Perm l') : total l = total l' := by
  induction h with
  | nil => rfl
  | cons _ _ ih => simp [total, ih]
  | swap => simp only [total]; omega
  | trans _ _ i1 i2 => rw [i1, i2]

theorem InOrder.total_le {mem : Mem} {len : Nat} :
    ∀ {l : List Read} {lo : Nat}, InOrder mem len lo l → l ≠ [] → lo + total l + 2 ≤ len := by
  intro l
  induction l with
  | nil => intro lo _ h; exact absurd rfl h
  | cons r rs ih =>
    intro lo h _
    obtain ⟨h1, h2, h3, h4⟩ := h
    have := h2.le
    simp only [total]
    cases rs with
    | nil => simp only [total]; omega
    | cons r' rs' => have := ih h4 (by simp); omega

theorem InOrder.closes {mem : Mem} {len : Nat} :
    ∀ {l : List Read} {lo : Nat}, InOrder mem len lo l → ∀ r ∈ l, Closes mem r.start r.quote := by
  intro l
  induction l with
  | nil => intro _ _ r hr; cases hr
  | cons x xs ih =>
    intro lo h r hr
    cases hr with
    | head => exact h.2.1
    | tail _ hr => exact ih h.2.2.2 r hr

theorem Read.exec_le {mem : Mem} {r : Read} (h : Closes mem r.start r.quote) (loc : Nat) :
    (r.exec mem loc).hw ≤ loc + (r.quote - r.start) + r.opts.chunk ∧
    (r.exec mem loc).stop.getD loc ≤ loc + (r.quote - r.start) := by
  have := unescape_le r.opts mem r.quote (loc + (r.quote - r.start)) r.fuel .scan r.start loc 0 h
    (Nat.le_refl _) (by omega) (by intro h; cases h) (by intro h; cases h)
  refine ⟨this.1, ?_⟩
  unfold Read.exec
  cases e : (unescape r.opts mem r.fuel .scan r.start loc 0).stop with
  | none => simp
  | some x => simpa using this.2 x e

theorem locAfter_le {mem : Mem} : ∀ {l : List Read} {loc : Nat},
    (∀ r ∈ l, Closes mem r.start r.quote) → locAfter mem loc l ≤ loc + total l := by
  intro l
  induction l with
  | nil => intro loc _; simp [locAfter, total]
  | cons r rs ih =>
    intro loc h
    have h1 := (Read.exec_le (h r (by simp)) loc).2
    have h2 := ih (loc := (r.exec mem loc).stop.getD loc) (fun x hx => h x (by simp [hx]))
    simp only [locAfter, total]
    omega

/--
**On-Demand.** The strings of a document are read in any order, each at most
once: `kept` are the earlier reads whose result is still in the buffer and `r`
is the current one. Reading `r` never stores past the string buffer.
Reads that give their space back do not appear in `kept`.
-/
theorem ondemand_string_buffer_sufficient (mem : Mem) (len capacity : Nat)
    (kept : List Read) (r : Read) (strings : List Read)
    (horder : InOrder mem len 0 strings) (hperm : (r :: kept).Perm strings)
    (hchunk : r.opts.chunk ≤ 64) (hcap : len ≤ capacity) :
    (r.exec mem (locAfter mem 0 kept)).hw ≤ stringCapacity capacity := by
  have hc : ∀ x ∈ r :: kept, Closes mem x.start x.quote :=
    fun x hx => horder.closes x (hperm.mem_iff.mp hx)
  have h1 := (Read.exec_le (hc r (by simp)) (locAfter mem 0 kept)).1
  have h2 := locAfter_le (loc := 0) (fun x hx => hc x (by simp [hx]) : ∀ x ∈ kept, _)
  have hne : strings ≠ [] := by
    intro e; subst e; exact absurd hperm.length_eq (by simp)
  have h3 := horder.total_le hne
  rw [← total_perm hperm] at h3
  simp only [total] at h3
  unfold stringCapacity
  omega

/-! ### Arithmetic of the allocation -/

/--
`document::allocate` rejects a rounded tape above `PTRDIFF_MAX / 8` words. On a
32-bit system the capacities that remain do not overflow the string capacity.
-/
theorem string_capacity_fits_32_bits (capacity : Nat)
    (h : (capacity + 5 + 63) / 64 * 64 ≤ (2 ^ 31 - 1) / 8) :
    5 * (capacity / 3) + 64 + 63 < 2 ^ 32 := by
  omega

#print axioms dom_string_buffer_sufficient
#print axioms stream_string_buffer_sufficient
#print axioms ondemand_string_buffer_sufficient

end StringBound
