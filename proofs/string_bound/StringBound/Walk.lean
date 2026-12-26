import StringBound.Model

/-!
The bound for the DOM walk, for any structural indexes that satisfy `Indexed`.

The idea: a string of `n` bytes occupies `n + 2` bytes of the document and at
most `n + 5` bytes of the string buffer, and inside a container a structural
character comes before it. So after `j` strings and `t` content bytes the
buffer holds at most `5 * j + t` bytes, while the document offset is at least
`3 * j + t`.
-/

namespace StringBound

/-- What stage 1 guarantees. All tokens lie before `lim`, with `lim ≤ len`. -/
structure Indexed (c : Doc) (lim : Nat) : Prop where
  lim_le : lim ≤ c.len
  lt : ∀ p, p < c.n → c.ix p < lim
  mono : ∀ p, p + 1 < c.n → c.ix p < c.ix (p + 1)
  /-- a string closes before the next token -/
  str : ∀ p, p < c.n → c.mem (c.ix p) = 0x22 →
    ∃ q, Closes c.mem (c.ix p + 1) q ∧ q < lim ∧ (p + 1 < c.n → q < c.ix (p + 1))
  /-- the digits of a number end before the next token -/
  num : ∀ p, p + 1 < c.n → isNum (c.mem (c.ix p)) = true →
    ∃ j, c.ix p < j ∧ j ≤ c.ix (p + 1) ∧ isDigit (c.mem j) = false

/-- The most that the walk may store: `stringCapacity` before rounding. -/
def limit (c : Doc) : Nat := 5 * (c.len / 3) + 64

def isOpen (t : UInt8) : Bool := t == 0x7B || t == 0x5B
def isClose (t : UInt8) : Bool := t == 0x7D || t == 0x5D
/-- `{`, `[`, `:` or `,`: the document goes on after this token -/
def goesOn (t : UInt8) : Bool := isOpen t || t == 0x3A || t == 0x2C
/-- `}`, `]`, `:` or `,`: this token continues a document -/
def continues (t : UInt8) : Bool := isClose t || t == 0x3A || t == 0x2C

/-- The test of `find_next_document_index`: a document starts at index `s`. -/
def Boundary (c : Doc) (s : Nat) : Prop :=
  goesOn (c.tok (s - 1)) = false ∧ continues (c.tok s) = false

def delta (t : UInt8) : Int := if isOpen t then 1 else if isClose t then -1 else 0

/-- Opening minus closing brackets among the `k` tokens from index `p`. -/
def balance (c : Doc) (p : Nat) : Nat → Int
  | 0 => 0
  | k + 1 => balance c p k + delta (c.tok (p + k))

/-- A byte of the batch follows the last token; it ends the token if a number. -/
def Spare (c : Doc) (lim : Nat) : Prop :=
  lim < c.len ∧ (isNum (c.tok (c.n - 1)) = true → isDigit (c.mem lim) = false)

/--
Why a scalar inside a container, if it is the last token, leaves a spare byte
or cannot be reached. Either the last token is not a scalar, or a byte of
the batch follows it, or `find_next_document_index` kept the last document
because a boundary comes before it or because its brackets are balanced.
-/
def Tail (c : Doc) (p0 lim : Nat) : Prop :=
  isScalar (c.tok (c.n - 1)) = false ∨
  Spare c lim ∨
  (∃ s, p0 < s ∧ s < c.n ∧ Boundary c s) ∨
  balance c p0 (c.n - p0) = 0

/-- Which positions each state can be in. `V`: values and keys, `A`: after a
value, `F`: after a key. This is where the end-of-input rules are used. -/
structure Track (c : Doc) (p0 lim : Nat) (V A F : Nat → Prop) : Prop where
  scalar : ∀ p, V p → isScalar (c.tok p) = true →
    p < c.n ∧ A (p + 1) ∧ (p + 1 < c.n ∨ Tail c p0 lim)
  key : ∀ p, V p → c.tok p = 0x22 → F (p + 1)
  opens : ∀ p, V p → isOpen (c.tok p) = true → V (p + 1)
  empty : ∀ p, V p → isOpen (c.tok p) = true → isClose (c.tok (p + 1)) = true → A (p + 2)
  comma : ∀ p, A p → c.tok p = 0x2C → V (p + 1)
  close : ∀ p, A p → isClose (c.tok p) = true → A (p + 1)
  colon : ∀ p, F p → c.tok p = 0x3A → V (p + 1)

/-- The string buffer holds `loc` bytes when the next token is at index `pos`. -/
def Acc (c : Doc) (pos loc spare : Nat) : Prop :=
  ∃ j t e, loc ≤ 5 * j + t ∧ 3 * j + t + spare ≤ e ∧ ∀ p, pos ≤ p → p < c.n → e ≤ c.ix p

theorem ix_mono {c : Doc} {lim : Nat} (h : Indexed c lim) {p : Nat} :
    ∀ {q : Nat}, p < q → q < c.n → c.ix p < c.ix q := by
  intro q
  induction q with
  | zero => intro h; omega
  | succ q ih =>
    intro hp hq
    have h1 := h.mono q hq
    by_cases e : p = q
    · subst e; exact h1
    · have := ih (by omega) (by omega); omega

theorem Acc.skip {c : Doc} {lim pos loc : Nat} (h : Indexed c lim) (a : Acc c pos loc 0) :
    Acc c (pos + 1) loc 1 := by
  obtain ⟨j, t, e, h1, h2, h3⟩ := a
  refine ⟨j, t, e + 1, h1, by omega, ?_⟩
  intro p hp hn
  have := ix_mono h (p := pos) (q := p) (by omega) hn
  have := h3 pos (by omega) (by omega)
  omega

theorem Acc.weaken {c : Doc} {pos pos' loc s s' : Nat} (a : Acc c pos loc s) (hp : pos ≤ pos')
    (hs : s' ≤ s) : Acc c pos' loc s' := by
  obtain ⟨j, t, e, h1, h2, h3⟩ := a
  exact ⟨j, t, e, h1, by omega, fun p hp' hn => h3 p (by omega) hn⟩

theorem tok_real {c : Doc} {lim p : Nat} (h : Indexed c lim) (hp : p < c.n) :
    c.tok p = c.mem (c.ix p) := by
  have h1 := h.lt p hp
  have h2 := h.lim_le
  unfold Doc.tok
  rw [if_neg (by omega), if_neg (by omega)]

theorem digitRun_le {mem : Mem} {j : Nat} (hj : isDigit (mem j) = false) (k : Nat) :
    ∀ {i : Nat}, i ≤ j → i + digitRun mem i k ≤ j := by
  induction k with
  | zero => intro i h; simpa [digitRun] using h
  | succ k ih =>
    intro i h
    unfold digitRun
    split
    · rename_i hd
      have : i ≠ j := by intro e; subst e; rw [hj] at hd; cases hd
      have := ih (i := i + 1) (by omega)
      omega
    · simpa using h

theorem digitRun_le_fuel (mem : Mem) (k : Nat) : ∀ i, digitRun mem i k ≤ k := by
  induction k with
  | zero => intro i; simp [digitRun]
  | succ k ih =>
    intro i; unfold digitRun
    split
    · have := ih (i + 1); omega
    · omega

/-- A scalar inside a container, with at least one byte of the document after it. -/
theorem visit_ok {c : Doc} {lim p loc hw : Nat} (h : Indexed c lim) (hchunk : c.opts.chunk ≤ 64)
    (hp : p < c.n) (room : p + 1 < c.n ∨ Spare c lim)
    (a : Acc c p loc 1) (hhw : hw ≤ limit c) :
    (visitPrimitive c (c.tok p) (c.ix p) c.fuel loc hw).2 ≤ limit c ∧
    ∀ loc', (visitPrimitive c (c.tok p) (c.ix p) c.fuel loc hw).1 = some loc' →
      Acc c (p + 1) loc' 0 := by
  have hlt := h.lt p hp
  have hlim := h.lim_le
  have keep : Acc c (p + 1) loc 0 := a.weaken (by omega) (by omega)
  have a' := a
  obtain ⟨j, t, e, h1, h2, h3⟩ := a
  have he := h3 p (Nat.le_refl p) hp
  have later : ∀ r, p + 1 ≤ r → r < c.n → c.ix (p + 1) ≤ c.ix r := by
    intro r hr hrn
    by_cases er : r = p + 1
    · subst er; exact Nat.le_refl _
    · exact Nat.le_of_lt (ix_mono h (by omega) hrn)
  rw [tok_real h hp]
  unfold visitPrimitive
  split
  · -- a string
    rename_i hq
    obtain ⟨q, hc, hqlim, hqnext⟩ := h.str p hp hq
    have hle := hc.le
    have hqlen : q + 1 < c.len := by
      rcases room with r | r
      · have := h.lt (p + 1) r; have := hqnext r; omega
      · have := r.1; omega
    have hb : loc + 4 + (q - (c.ix p + 1)) + c.opts.chunk ≤ limit c := by
      unfold limit; omega
    have ho := unescape_le c.opts c.mem q (limit c - c.opts.chunk) c.fuel .scan (c.ix p + 1)
      (loc + 4) hw hc (by omega) (by omega) (by intro h; cases h) (by intro h; cases h)
    have ho' := unescape_le c.opts c.mem q (loc + 4 + (q - (c.ix p + 1))) c.fuel .scan (c.ix p + 1)
      (loc + 4) 0 hc (by omega) (by omega) (by intro h; cases h) (by intro h; cases h)
    -- the end of the string does not depend on `hw`
    have stop_eq : ∀ (f : Nat) (m : Mode) (s d x y : Nat),
        (unescape c.opts c.mem f m s d x).stop = (unescape c.opts c.mem f m s d y).stop := by
      intro f
      induction f with
      | zero => intros; rfl
      | succ f ih =>
        intro m s d x y
        cases m <;> simp only [unescape]
        · split
          · exact ih ..
          · split
            · rfl
            · split <;> exact ih ..
        · split
          · exact ih ..
          · rfl
        · split
          · rfl
          · exact ih ..
    unfold visitString
    simp only
    split
    · exact ⟨by have := ho.1; simp only; omega, by intro _ h; cases h⟩
    · rename_i e' he'
      rw [stop_eq _ _ _ _ hw 0] at he'
      have hend := ho'.2 e' he'
      refine ⟨?_, ?_⟩
      · have := ho.1
        simp only
        unfold limit at *
        omega
      · intro loc' hl
        simp only [Option.some.injEq] at hl
        subst hl
        refine ⟨j + 1, t + (q - (c.ix p + 1)), q + 1, by omega, by omega, ?_⟩
        intro r hr hrn
        have := later r hr hrn
        have := hqnext (by omega)
        omega
  · split
    · -- a number
      rename_i hn
      obtain ⟨m, hm1, hm2, hm3, hm4⟩ : ∃ m, c.ix p < m ∧ isDigit (c.mem m) = false ∧
          m < c.len ∧ (p + 1 < c.n → m ≤ c.ix (p + 1)) := by
        by_cases r : p + 1 < c.n
        · obtain ⟨m, a1, a2, a3⟩ := h.num p r hn
          have := h.lt (p + 1) r
          exact ⟨m, a1, a3, by omega, fun _ => a2⟩
        · have r' := room.resolve_left r
          have el : c.n - 1 = p := by omega
          have hd := r'.2 (by rw [el, tok_real h hp]; exact hn)
          exact ⟨lim, hlt, hd, r'.1, fun x => absurd x r⟩
      unfold visitNumber
      simp only
      have hsign : (if c.mem (c.ix p) = 0x2D then 1 else 0) ≤ 1 := by split <;> omega
      generalize (if c.mem (c.ix p) = 0x2D then 1 else 0) = sign at *
      split
      · exact ⟨hhw, by intro _ hl; cases hl; exact keep⟩
      · split
        · rename_i hbig
          obtain ⟨_, _, h19⟩ := hbig
          have hrun := digitRun_le hm2 (c.fuel - sign) (i := c.ix p + sign) (by omega)
          generalize digitRun c.mem (c.ix p + sign) (c.fuel - sign) = digits at *
          refine ⟨by simp only; unfold limit at *; omega, ?_⟩
          intro loc' hl
          simp only [Option.some.injEq] at hl
          subst hl
          refine ⟨j + 3, t + (sign + digits) - 10, m, by omega, by omega, ?_⟩
          intro r hr hrn
          have := later r hr hrn
          have := hm4 (by omega)
          omega
        · exact ⟨hhw, by intro _ h; cases h⟩
    · split
      · exact ⟨hhw, by intro _ hl; cases hl; exact keep⟩
      · exact ⟨hhw, by intro _ h; cases h⟩

/-- The tokens from `p0` to `pos` have the given balance and no boundary. -/
def Hist (c : Doc) (p0 pos : Nat) (m : Int) : Prop :=
  ∃ k, pos = p0 + k ∧ 1 ≤ k ∧ balance c p0 k = m ∧ ∀ s, p0 < s → s < pos → ¬ Boundary c s

theorem Hist.next {c : Doc} {p0 pos : Nat} {m : Int} (h : Hist c p0 pos m)
    (hb : ¬ Boundary c pos) : Hist c p0 (pos + 1) (m + delta (c.tok pos)) := by
  obtain ⟨k, h1, h2, h3, h4⟩ := h
  refine ⟨k + 1, by omega, by omega, ?_, ?_⟩
  · simp only [balance, h3, ← h1]
  · intro s hs hs'
    by_cases e : s = pos
    · subst e; exact hb
    · exact h4 s hs (by omega)

theorem scalar_facts {t : UInt8} (h : isScalar t = true) :
    delta t = 0 ∧ goesOn t = false ∧ continues t = false := by
  have key : ∀ t : UInt8, isOpen t = true ∨ isClose t = true ∨ t = 0x3A ∨ t = 0x2C →
      isScalar t = false := by
    intro t ht
    simp only [isOpen, isClose, Bool.or_eq_true, beq_iff_eq] at ht
    rcases ht with (rfl | rfl) | (rfl | rfl) | rfl | rfl <;> decide
  have h1 : isOpen t = false := by
    cases e : isOpen t
    · rfl
    · rw [key t (Or.inl e)] at h; cases h
  have h2 : isClose t = false := by
    cases e : isClose t
    · rfl
    · rw [key t (Or.inr (Or.inl e))] at h; cases h
  have h3 : t ≠ 0x3A := fun e => by rw [key t (Or.inr (Or.inr (Or.inl e)))] at h; cases h
  have h4 : t ≠ 0x2C := fun e => by rw [key t (Or.inr (Or.inr (Or.inr e)))] at h; cases h
  simp [delta, goesOn, continues, h1, h2, h3, h4]

/-- A scalar inside a container is not the last token, or a byte follows it. -/
theorem room_of_tail {c : Doc} {p0 p lim d : Nat} (hh : Hist c p0 p (d + 1 : Nat))
    (hprev : goesOn (c.tok (p - 1)) = true) (hsc : isScalar (c.tok p) = true) (hp : p < c.n)
    (ht : p + 1 < c.n ∨ Tail c p0 lim) :
    p + 1 < c.n ∨ Spare c lim := by
  have hs := (scalar_facts hsc).1
  rcases ht with ht | hl | ht | ⟨s, hs1, hs2, hs3⟩ | hb
  · exact Or.inl ht
  · by_cases e : p = c.n - 1
    · rw [← e, hsc] at hl; cases hl
    · exact Or.inl (by omega)
  · exact Or.inr ht
  · by_cases e : p + 1 < c.n
    · exact Or.inl e
    · exfalso
      obtain ⟨k, _, _, _, h4⟩ := hh
      by_cases e' : s = p
      · subst e'; rw [hs3.1] at hprev; cases hprev
      · exact h4 s hs1 (by omega) hs3
  · by_cases e : p + 1 < c.n
    · exact Or.inl e
    · exfalso
      obtain ⟨k, h1, h2, h3, _⟩ := hh
      have e' : c.n - p0 = k + 1 := by omega
      rw [e'] at hb
      simp only [balance, h3, ← h1, hs] at hb
      omega

theorem visit_not_scalar {c : Doc} {t : UInt8} {i k loc hw : Nat} (h : isScalar t = false) :
    visitPrimitive c t i k loc hw = (none, hw) := by
  simp only [isScalar, Bool.or_eq_false_iff, beq_eq_false_iff_ne] at h
  unfold visitPrimitive
  simp [h.1.1, h.1.2, h.2]

/-- Before a value or a key, at depth `d + 1`. -/
structure AtValue (c : Doc) (p0 : Nat) (V : Nat → Prop) (d : Nat) (w : Walker) : Prop where
  hw : w.hw ≤ limit c
  acc : Acc c w.pos w.loc 1
  hist : Hist c p0 w.pos (d + 1 : Nat)
  prev : goesOn (c.tok (w.pos - 1)) = true
  track : V w.pos

/-- The invariant of the walk. -/
def Inv (c : Doc) (p0 : Nat) (V A F : Nat → Prop) (w : Walker) : Prop :=
  match w.state with
  | .objectBegin | .arrayBegin => AtValue c p0 V w.stack.length w
  | .arrayValue => ∃ d, w.stack.length = d + 1 ∧ AtValue c p0 V d w
  | .objectField => w.hw ≤ limit c ∧ Acc c w.pos w.loc 0 ∧ F w.pos ∧
      ∃ d : Nat, w.stack.length = d + 1 ∧ Hist c p0 w.pos (d + 1 : Nat)
  | .objectContinue | .arrayContinue => w.hw ≤ limit c ∧ Acc c w.pos w.loc 0 ∧ A w.pos ∧
      ∃ d : Nat, w.stack.length = d + 1 ∧ Hist c p0 w.pos (d + 1 : Nat)
  | .scopeEnd => w.hw ≤ limit c ∧ Acc c w.pos w.loc 0 ∧ A w.pos ∧
      ∃ d : Nat, w.stack.length = d + 1 ∧ Hist c p0 w.pos (d : Nat)

def StepOk (c : Doc) (p0 : Nat) (V A F : Nat → Prop) : Step → Prop
  | .cont w => Inv c p0 V A F w
  | .done hw => hw ≤ limit c

variable {c : Doc} {p0 lim : Nat} {V A F : Nat → Prop}

theorem not_boundary_prev {s : Nat} (h : goesOn (c.tok (s - 1)) = true) : ¬ Boundary c s := by
  intro b; rw [b.1] at h; cases h

theorem not_boundary_here {s : Nat} (h : continues (c.tok s) = true) : ¬ Boundary c s := by
  intro b; rw [b.2] at h; cases h

theorem scalar_ok (h : Indexed c lim) (hchunk : c.opts.chunk ≤ 64) (tr : Track c p0 lim V A F)
    {d : Nat} {w : Walker} (hd : w.stack.length = d + 1) (a : AtValue c p0 V d w)
    {next : State}
    (hnext : next = .objectContinue ∨ next = .arrayContinue ∨
      (next = .objectField ∧ c.tok w.pos = 0x22)) :
    StepOk c p0 V A F (scalar c w next) := by
  unfold scalar
  cases hs : isScalar (c.tok w.pos)
  · rw [visit_not_scalar hs]; exact a.hw
  · obtain ⟨hp, hA, ht⟩ := tr.scalar _ a.track hs
    have hf := scalar_facts hs
    have room := room_of_tail a.hist a.prev hs hp ht
    have v := visit_ok h hchunk hp room a.acc a.hw
    split
    · rename_i loc hw e
      rw [e] at v
      have hacc := v.2 loc rfl
      have hh := a.hist.next (not_boundary_prev a.prev)
      rw [hf.1, Int.add_zero] at hh
      rcases hnext with rfl | rfl | ⟨rfl, hq⟩
      · exact ⟨v.1, hacc, hA, d, hd, hh⟩
      · exact ⟨v.1, hacc, hA, d, hd, hh⟩
      · exact ⟨v.1, hacc, tr.key _ a.track hq, d, hd, hh⟩
    · rename_i hw e
      rw [e] at v
      exact v.1

theorem key_ok (h : Indexed c lim) (hchunk : c.opts.chunk ≤ 64) (tr : Track c p0 lim V A F)
    {d : Nat} {w : Walker} (hd : w.stack.length = d + 1) (a : AtValue c p0 V d w) :
    StepOk c p0 V A F (key c w) := by
  unfold key
  split
  · rename_i hq
    exact scalar_ok h hchunk tr hd a (Or.inr (Or.inr ⟨rfl, hq⟩))
  · exact a.hw

theorem AtValue.enter (h : Indexed c lim) (tr : Track c p0 lim V A F) {d : Nat} {w : Walker}
    (a : AtValue c p0 V d w) (ho : isOpen (c.tok w.pos) = true) (st : State) :
    AtValue c p0 V (d + 1) { w with pos := w.pos + 1, state := st } := by
  have hh := a.hist.next (not_boundary_prev a.prev)
  have e : delta (c.tok w.pos) = 1 := by simp [delta, ho]
  rw [e] at hh
  refine ⟨a.hw, (a.acc.weaken (Nat.le_refl _) (by omega)).skip h, ?_, ?_, tr.opens _ a.track ho⟩
  · have e' : ((d + 1 + 1 : Nat) : Int) = ((d + 1 : Nat) : Int) + 1 := by omega
    rw [e']; exact hh
  · simp [goesOn, ho]

theorem AtValue.empty (tr : Track c p0 lim V A F) {d : Nat} {w : Walker}
    (a : AtValue c p0 V d w) (ho : isOpen (c.tok w.pos) = true)
    (hc : isClose (c.tok (w.pos + 1)) = true) :
    Acc c (w.pos + 2) w.loc 0 ∧ A (w.pos + 2) ∧ Hist c p0 (w.pos + 2) (d + 1 : Nat) := by
  have hh := (a.hist.next (not_boundary_prev a.prev)).next
    (not_boundary_here (by simp [continues, hc]))
  have e : delta (c.tok w.pos) = 1 := by simp [delta, ho]
  have hno : isOpen (c.tok (w.pos + 1)) = false := by
    simp only [isClose, Bool.or_eq_true, beq_iff_eq] at hc
    rcases hc with hc | hc <;> rw [hc] <;> decide
  have e' : delta (c.tok (w.pos + 1)) = -1 := by simp [delta, hno, hc]
  rw [e, e'] at hh
  refine ⟨a.acc.weaken (by omega) (by omega), tr.empty _ a.track ho hc, ?_⟩
  have e2 : ((d + 1 : Nat) : Int) + 1 + -1 = ((d + 1 : Nat) : Int) := by omega
  rw [e2] at hh
  exact hh

theorem value_ok (h : Indexed c lim) (hchunk : c.opts.chunk ≤ 64) (tr : Track c p0 lim V A F)
    {d : Nat} {w : Walker} (hd : w.stack.length = d + 1) (a : AtValue c p0 V d w)
    {next : State} (hnext : next = .objectContinue ∨ next = .arrayContinue) :
    StepOk c p0 V A F (value c w next) := by
  unfold value
  split
  · rename_i ht
    have ho : isOpen (c.tok w.pos) = true := by rw [ht]; decide
    split
    · rename_i hc
      have r := a.empty tr ho (by rw [hc]; decide)
      rcases hnext with rfl | rfl <;> exact ⟨a.hw, r.1, r.2.1, d, hd, r.2.2⟩
    · have := a.enter h tr ho .objectBegin
      rw [← hd] at this
      exact this
  · split
    · rename_i ht
      have ho : isOpen (c.tok w.pos) = true := by rw [ht]; decide
      split
      · rename_i hc
        have r := a.empty tr ho (by rw [hc]; decide)
        rcases hnext with rfl | rfl <;> exact ⟨a.hw, r.1, r.2.1, d, hd, r.2.2⟩
      · have := a.enter h tr ho .arrayBegin
        rw [← hd] at this
        exact this
    · refine scalar_ok h hchunk tr hd a ?_
      rcases hnext with h | h
      · exact Or.inl h
      · exact Or.inr (Or.inl h)

/-- After `,` or `:`, which has balance zero, comes a value or a key. -/
theorem after_separator (h : Indexed c lim) {d : Nat} {w : Walker} (st : State)
    (hhw : w.hw ≤ limit c) (hacc : Acc c w.pos w.loc 0) (hh : Hist c p0 w.pos (d + 1 : Nat))
    (ht : c.tok w.pos = 0x2C ∨ c.tok w.pos = 0x3A) (hv : V (w.pos + 1)) :
    AtValue c p0 V d { w with pos := w.pos + 1, state := st } := by
  have hc : continues (c.tok w.pos) = true := by rcases ht with e | e <;> rw [e] <;> decide
  have hg : goesOn (c.tok w.pos) = true := by rcases ht with e | e <;> rw [e] <;> decide
  have hd : delta (c.tok w.pos) = 0 := by rcases ht with e | e <;> rw [e] <;> decide
  have hh' := hh.next (not_boundary_here hc)
  rw [hd, Int.add_zero] at hh'
  exact ⟨hhw, hacc.skip h, hh', by simpa using hg, hv⟩

theorem after_close (tr : Track c p0 lim V A F) {d : Nat} {w : Walker}
    (hhw : w.hw ≤ limit c) (hacc : Acc c w.pos w.loc 0) (hA : A w.pos)
    (hd : w.stack.length = d + 1) (hh : Hist c p0 w.pos (d + 1 : Nat))
    (hc : isClose (c.tok w.pos) = true) :
    Inv c p0 V A F { w with pos := w.pos + 1, state := .scopeEnd } := by
  have hh' := hh.next (not_boundary_here (by simp [continues, hc]))
  have hno : isOpen (c.tok w.pos) = false := by
    simp only [isClose, Bool.or_eq_true, beq_iff_eq] at hc
    rcases hc with hc | hc <;> rw [hc] <;> decide
  have e : delta (c.tok w.pos) = -1 := by simp [delta, hno, hc]
  have e2 : ((d + 1 : Nat) : Int) + -1 = (d : Int) := by omega
  rw [e, e2] at hh'
  exact ⟨hhw, hacc.weaken (Nat.le_succ _) (Nat.le_refl _), tr.close _ hA hc, d, hd, hh'⟩

theorem step_ok (h : Indexed c lim) (hchunk : c.opts.chunk ≤ 64) (tr : Track c p0 lim V A F)
    {w : Walker} (hi : Inv c p0 V A F w) : StepOk c p0 V A F (step c w) := by
  obtain ⟨pos, loc, hw, stack, state⟩ := w
  cases state <;> simp only [step]
  case objectBegin =>
    split
    · exact hi.hw
    · exact key_ok h hchunk tr (d := stack.length) (by simp)
        ⟨hi.hw, hi.acc, hi.hist, hi.prev, hi.track⟩
  case arrayBegin =>
    split
    · exact hi.hw
    · exact ⟨stack.length, by simp, hi.hw, hi.acc, hi.hist, hi.prev, hi.track⟩
  case arrayValue =>
    obtain ⟨d, hd, a⟩ := hi
    exact value_ok h hchunk tr hd a (Or.inr rfl)
  case objectField =>
    obtain ⟨h1, h2, h3, d, hd, h4⟩ := hi
    split
    · rename_i ht
      refine value_ok h hchunk tr (d := d) ?_
        (after_separator h .objectField h1 h2 h4 (Or.inr ht) (tr.colon _ h3 ht)) (Or.inl rfl)
      exact hd
    · exact h1
  case objectContinue =>
    obtain ⟨h1, h2, h3, d, hd, h4⟩ := hi
    split
    · rename_i ht
      refine key_ok h hchunk tr (d := d) ?_
        (after_separator h .objectContinue h1 h2 h4 (Or.inl ht) (tr.comma _ h3 ht))
      exact hd
    · split
      · rename_i ht
        exact after_close tr h1 h2 h3 hd h4 (by simp only; rw [ht]; decide)
      · exact h1
  case arrayContinue =>
    obtain ⟨h1, h2, h3, d, hd, h4⟩ := hi
    split
    · rename_i ht
      exact ⟨d, hd, after_separator h .arrayValue h1 h2 h4 (Or.inl ht) (tr.comma _ h3 ht)⟩
    · split
      · rename_i ht
        exact after_close tr h1 h2 h3 hd h4 (by simp only; rw [ht]; decide)
      · exact h1
  case scopeEnd =>
    obtain ⟨h1, h2, h3, d, hd, h4⟩ := hi
    match stack, hd with
    | [], hd => exact h1
    | [_], _ => exact h1
    | _ :: true :: rest, hd =>
      simp only [List.length_cons] at hd
      obtain rfl : d = rest.length + 1 := by omega
      exact ⟨h1, h2, h3, rest.length, by simp, h4⟩
    | _ :: false :: rest, hd =>
      simp only [List.length_cons] at hd
      obtain rfl : d = rest.length + 1 := by omega
      exact ⟨h1, h2, h3, rest.length, by simp, h4⟩

theorem run_ok (h : Indexed c lim) (hchunk : c.opts.chunk ≤ 64) (tr : Track c p0 lim V A F)
    (f : Nat) : ∀ {w : Walker}, Inv c p0 V A F w → run c f w ≤ limit c := by
  induction f with
  | zero =>
    intro w hi
    obtain ⟨pos, loc, hw, stack, state⟩ := w
    cases state <;> simp only [run]
    case objectBegin => exact hi.hw
    case arrayBegin => exact hi.hw
    case arrayValue => obtain ⟨_, _, a⟩ := hi; exact a.hw
    all_goals exact hi.1
  | succ f ih =>
    intro w hi
    have hs := step_ok h hchunk tr hi
    simp only [run]
    split
    · rename_i e; rw [e] at hs; exact hs
    · rename_i e; rw [e] at hs; exact ih hs

/-- The state after the opening bracket of the document. -/
theorem start_ok (h : Indexed c lim) (ho : isOpen (c.tok p0) = true)
    (hv : V (p0 + 1)) (st : State) : AtValue c p0 V 0 ⟨p0 + 1, 0, 0, [], st⟩ := by
  refine ⟨by simp, ⟨0, 0, 1, by simp, by omega, ?_⟩, ⟨1, rfl, by omega, ?_, ?_⟩, ?_, hv⟩
  · intro p h1 h2
    have := ix_mono h (p := p0) (q := p) (by simp only at h1; omega) h2
    omega
  · simp [balance, delta, ho]
  · intro s h1 h2; simp only at h2; omega
  · simp [goesOn, ho]

/-- Room for a document that is a single string: this needs `3 ≤ cap`. -/
theorem capacity_root {cap : Nat} (h3 : 3 ≤ cap) : cap + 66 ≤ stringCapacity cap := by
  unfold stringCapacity
  by_cases h : cap < 6
  · have : cap = 3 ∨ cap = 4 ∨ cap = 5 := by omega
    rcases this with rfl | rfl | rfl <;> decide
  · omega

theorem root_ok (h : Indexed c lim) (hchunk : c.opts.chunk ≤ 64) (hp : p0 < c.n) {cap k : Nat}
    (hk : k ≤ c.len - c.ix p0) (hcap : c.len ≤ cap) (h3 : 3 ≤ cap) :
    (visitPrimitive c (c.tok p0) (c.ix p0) k 0 0).2 ≤ stringCapacity cap := by
  have hlim := h.lim_le
  have hroot := capacity_root h3
  rw [tok_real h hp]
  unfold visitPrimitive
  split
  · rename_i hq
    obtain ⟨q, hc, hqlim, _⟩ := h.str p0 hp hq
    have hle := hc.le
    have ho := unescape_le c.opts c.mem q (4 + (q - (c.ix p0 + 1))) c.fuel .scan (c.ix p0 + 1)
      (0 + 4) 0 hc (by omega) (by omega) (by intro h; cases h) (by intro h; cases h)
    unfold visitString
    have h1 := ho.1
    simp only
    split
    · simp only; omega
    · rename_i e he
      have := ho.2 e he
      simp only; omega
  · split
    · unfold visitNumber
      simp only
      have hsign : (if c.mem (c.ix p0) = 0x2D then 1 else 0) ≤ 1 := by split <;> omega
      generalize (if c.mem (c.ix p0) = 0x2D then 1 else 0) = sign at *
      have := digitRun_le_fuel c.mem (k - sign) (c.ix p0 + sign)
      split
      · simp
      · split
        · simp only; omega
        · simp
    · split <;> simp

theorem limit_le_capacity {cap : Nat} (hcap : c.len ≤ cap) : limit c ≤ stringCapacity cap := by
  unfold limit stringCapacity; omega

/-- The walk stays in the string buffer, given `Track`. -/
theorem walk_ok (h : Indexed c lim) (hchunk : c.opts.chunk ≤ 64) (tr : Track c p0 lim V A F)
    (hv : isOpen (c.tok p0) = true →
      (c.streaming = false → isClose (c.mem (c.ix (c.n - 1))) = true) → V (p0 + 1))
    {cap : Nat} (hcap : c.len ≤ cap) (h3 : 3 ≤ cap) (steps : Nat) :
    walk c p0 steps ≤ stringCapacity cap := by
  have hl := limit_le_capacity (c := c) hcap
  unfold walk
  simp only
  split
  · omega
  rename_i hn
  have hp : p0 < c.n := by omega
  split
  · omega
  rename_i hobj
  split
  · omega
  rename_i harr
  split
  · rename_i ht
    split
    · omega
    · have ho : isOpen (c.tok p0) = true := by rw [ht]; decide
      have hlast : c.streaming = false → isClose (c.mem (c.ix (c.n - 1))) = true := by
        intro hs
        have : c.mem (c.ix (c.n - 1)) = 0x7D := by
          apply Classical.byContradiction; intro hx; exact hobj ⟨hs, ht, hx⟩
        rw [this]; decide
      have := run_ok h hchunk tr steps
        (w := ⟨p0 + 1, 0, 0, [], .objectBegin⟩) (start_ok h ho (hv ho hlast) _)
      omega
  split
  · rename_i ht
    split
    · omega
    · have ho : isOpen (c.tok p0) = true := by rw [ht]; decide
      have hlast : c.streaming = false → isClose (c.mem (c.ix (c.n - 1))) = true := by
        intro hs
        have : c.mem (c.ix (c.n - 1)) = 0x5D := by
          apply Classical.byContradiction; intro hx; exact harr ⟨hs, ht, hx⟩
        rw [this]; decide
      have := run_ok h hchunk tr steps
        (w := ⟨p0 + 1, 0, 0, [], .arrayBegin⟩) (start_ok h ho (hv ho hlast) _)
      omega
  · exact root_ok h hchunk hp (by omega) hcap h3

end StringBound
