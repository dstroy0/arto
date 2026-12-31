/-
arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Head
import NoiseCatalog.Stack

/-!
# The index of a shard

A shard holds the crystals of a parent's images, and then the parent's construction set. Each part lies between two
copies of its tag (Stack.lean). `krep_shard_indexed` finds the parts from the head and the tags alone, and the last part
must end the file. This file models that index and the reads that follow it.

- `indexed_put`: the index of a shard gives each part its kind, its count and its place.
- `part_back`: the read of a part gives the bytes that the writer put.
- `indexed_only`: the reader takes no file but those that the writer writes. A shard thus has one byte form alone.
- `stopped_first`: where a shard that lost some of its last bytes has an index, it is the shard of the first parts.
- `longer_parts`: where a shard with bytes after it has an index, those bytes are more parts.
- `places_apart`: the parts lie one after another in the file, and no two share a byte.
- `heads_back`: the head of each crystal reads back from its first 160 bytes, against the base of the shard.

The file is a list of bytes, fewer than 2^64 of them. The model leaves out the reads of the disk that fail, and the room
for the entries.
-/

namespace NoiseCatalog.Shard

open NoiseCatalog.Head
open NoiseCatalog.Stack (Frame le un tag render stack step crc Named)

/-! ## The shard's bytes -/

/-- What `krep_shard_appended` takes: a kind from 1 to 4, and 1 byte at least. -/
def Good (f : Frame) : Prop := 1 ≤ f.kind ∧ f.kind ≤ 4 ∧ 0 < f.body.length ∧ f.body.length < 256 ^ 8

theorem Good.ok {f : Frame} (h : Good f) : f.Ok := ⟨by have := h.2.1; omega, h.2.2.2⟩

/-- A limb of 4 bytes, the low byte first. -/
def limb (v : Nat) : List Nat := [v % 256, v / 256 % 256, v / 65536 % 256, v / 16777216 % 256]

/-- The number of some bytes, the low byte first. -/
def value : List Nat → Nat
  | [] => 0
  | b :: bs => b + 256 * value bs

/-- `krep_shard_begun`: the opening of 16 bytes, the format word 7 and the parent's format. -/
def putOpen (opening : List Nat) (parent : Nat) : List Nat := opening ++ (limb 7 ++ limb parent)

/-- A whole shard: its head of 24 bytes, then its parts. -/
def putShard (opening : List Nat) (parent : Nat) (ps : List Frame) : List Nat := putOpen opening parent ++ stack 24 ps

/-! ## The reader -/

/-- A part as the index gives it. -/
structure Entry where
  kind : Nat
  count : Nat
  place : Nat
deriving DecidableEq, Repr

/-- The part that starts at the place `p`, where its kind and its count are ones that the C takes. -/
def taken (p : Nat) (b : List Nat) : Option (Frame × List Nat) :=
  match step p b with
  | none => none
  | some (f, r) => if 1 ≤ f.kind ∧ f.kind ≤ 4 ∧ 0 < f.body.length then some (f, r) else none

/-- The loop of `krep_shard_walked`: the entries, and the place after the last whole part. The first number bounds its
steps. -/
def walk : Nat → Nat → List Nat → List Entry × Nat
  | 0, p, _ => ([], p)
  | n + 1, p, b =>
    match taken p b with
    | none => ([], p)
    | some (f, r) =>
      let t := walk n (p + (64 + f.body.length)) r
      (⟨f.kind, f.body.length, p + 32⟩ :: t.1, t.2)

/-- The checks of the head: the opening, the format word, and a parent from 1 to 10. -/
def opened (opening file : List Nat) : Option Nat :=
  if file.take 16 = opening ∧ 24 ≤ file.length ∧ value ((file.drop 16).take 4) = 7 ∧
      1 ≤ value ((file.drop 20).take 4) ∧ value ((file.drop 20).take 4) ≤ 10 then
    some (value ((file.drop 20).take 4))
  else none

/-- `krep_shard_indexed`: the parent's format and the entries. A shard has one part at least, and its last part ends the
file. -/
def indexed (opening file : List Nat) : Option (Nat × List Entry) :=
  match opened opening file with
  | none => none
  | some parent =>
    let r := walk file.length 24 (file.drop 24)
    if r.1 ≠ [] ∧ r.2 = file.length then some (parent, r.1) else none

/-- `krep_shard_part_read`. -/
def slice (file : List Nat) (e : Entry) : Frame := ⟨e.kind, (file.drop e.place).take e.count⟩

/-- The entries of some parts from a place on. -/
def entries : Nat → List Frame → List Entry
  | _, [] => []
  | p, f :: s => ⟨f.kind, f.body.length, p + 32⟩ :: entries (p + (64 + f.body.length)) s

/-! ## A part -/

theorem un_lt (bs : List Nat) (h : ∀ b ∈ bs, b < 256) : un bs < 256 ^ bs.length := by
  induction bs with
  | nil => simp [un]
  | cons b bs ih =>
    have h1 := h b (by simp)
    have h2 := ih (fun c hc => h c (by simp [hc]))
    simp only [un, List.length_cons, Nat.pow_succ]
    omega

theorem le_un (bs : List Nat) (h : ∀ b ∈ bs, b < 256) : le bs.length (un bs) = bs := by
  induction bs with
  | nil => rfl
  | cons b bs ih =>
    have h1 := h b (by simp)
    have h2 := ih (fun c hc => h c (by simp [hc]))
    simp only [un, List.length_cons, le]
    rw [show (b + 256 * un bs) % 256 = b by omega, show (b + 256 * un bs) / 256 = un bs by omega, h2]

/-- Eight bytes of a file are the bytes of their number. -/
theorem eight (b : List Nat) (hb : ∀ x ∈ b, x < 256) (n : Nat) (hn : n + 8 ≤ b.length) :
    le 8 (un ((b.drop n).take 8)) = (b.drop n).take 8 ∧ un ((b.drop n).take 8) < 256 ^ 8 := by
  have hl : ((b.drop n).take 8).length = 8 := by rw [List.length_take, List.length_drop]; omega
  have hm : ∀ x ∈ (b.drop n).take 8, x < 256 := fun x hx => hb x (List.mem_of_mem_drop (List.mem_of_mem_take hx))
  have h1 := le_un _ hm
  have h2 := un_lt _ hm
  rw [hl] at h1 h2
  exact ⟨h1, h2⟩

theorem split (b : List Nat) (n m : Nat) : b.drop n = (b.drop n).take m ++ b.drop (n + m) := by
  rw [← List.drop_drop, List.take_append_drop]

/-- The step takes no bytes but those that a push writes. -/
theorem step_only (p : Nat) (b : List Nat) (f : Frame) (r : List Nat) (hb : ∀ x ∈ b, x < 256)
    (h : step p b = some (f, r)) : b = render p f ++ r ∧ f.Ok ∧ p < 256 ^ 8 := by
  unfold step at h
  simp only at h
  split at h
  · simp at h
  · rename_i hl
    split at h
    · rename_i hc
      obtain ⟨hs, hp, hcrc⟩ := hc
      simp only [Option.some.injEq, Prod.mk.injEq] at h
      obtain ⟨rfl, rfl⟩ := h
      have hlen : 64 + un ((b.drop 8).take 8) ≤ b.length := by omega
      generalize hn : un ((b.drop 8).take 8) = n at *
      obtain ⟨a1, a2⟩ := eight b hb 0 (by omega)
      obtain ⟨b1, b2⟩ := eight b hb 8 (by omega)
      obtain ⟨c1, c2⟩ := eight b hb 16 (by omega)
      rw [List.drop_zero] at a1 a2
      rw [hn] at b1 b2
      rw [hp] at c1 c2
      have hbody : ((b.drop 32).take n).length = n := by rw [List.length_take, List.length_drop]; omega
      have ht : b.take 32 = tag p ⟨un (b.take 8), (b.drop 32).take n⟩ := by
        have e0 := split b 0 8
        have e1 := split b 8 8
        have e2 := split b 16 8
        have e3 := split b 24 8
        rw [List.drop_zero] at e0
        have e : b = (b.take 8 ++ ((b.drop 8).take 8 ++ ((b.drop 16).take 8 ++ (b.drop 24).take 8))) ++ b.drop 32 := by
          simp only [List.append_assoc]
          rw [← e3, ← e2, ← e1, List.take_append_drop]
        have l : (b.take 8 ++ ((b.drop 8).take 8 ++ ((b.drop 16).take 8 ++ (b.drop 24).take 8))).length = 32 := by
          simp only [List.length_append, List.length_take, List.length_drop]; omega
        have k : b.take 32 = b.take 8 ++ ((b.drop 8).take 8 ++ ((b.drop 16).take 8 ++ (b.drop 24).take 8)) := by
          conv => lhs; rw [e]
          exact List.take_left' l
        rw [k, tag]
        simp only [hbody]
        rw [a1, b1, c1, hcrc]
      refine ⟨?_, ⟨a2, by simpa only [hbody] using b2⟩, c2⟩
      have d1 : b = b.take 32 ++ b.drop 32 := (List.take_append_drop 32 b).symm
      have d2 := split b 32 n
      have d3 := split b (32 + n) 32
      rw [show 32 + n + 32 = 64 + n by omega, hs] at d3
      rw [render, ← ht, List.append_assoc, List.append_assoc, ← d3, ← d2, ← d1]
    · simp at h

theorem taken_put (p : Nat) (f : Frame) (h : Good f) (hp : p < 256 ^ 8) (r : List Nat) :
    taken p (render p f ++ r) = some (f, r) := by
  unfold taken
  rw [Stack.step_render p f h.ok hp r]
  exact ite_eq_left ⟨h.1, h.2.1, h.2.2.1⟩

theorem taken_nil (p : Nat) : taken p [] = none := by
  have h : step p [] = none := by
    unfold step
    exact ite_eq_left (by simp only [List.length_nil]; omega)
  simp [taken, h]

theorem taken_only (p : Nat) (b : List Nat) (f : Frame) (r : List Nat) (hb : ∀ x ∈ b, x < 256)
    (h : taken p b = some (f, r)) : b = render p f ++ r ∧ Good f ∧ p < 256 ^ 8 := by
  unfold taken at h
  split at h
  · simp at h
  · rename_i g q hs
    split at h
    · rename_i hc
      simp only [Option.some.injEq, Prod.mk.injEq] at h
      obtain ⟨rfl, rfl⟩ := h
      obtain ⟨h1, h2, h3⟩ := step_only p b g q hb hs
      exact ⟨h1, ⟨hc.1, hc.2.1, hc.2.2, h2.2⟩, h3⟩
    · simp at h

/-! ## The walk -/

theorem stack_cons (p : Nat) (f : Frame) (s : List Frame) :
    (stack p (f :: s)).length = (64 + f.body.length) + (stack (p + (64 + f.body.length)) s).length := by
  simp [stack, Stack.render_length]

/-- The walk over some parts and the bytes after them, where no part starts at those bytes. -/
theorem walk_put (s : List Frame) (p n : Nat) (rest : List Nat) (hg : ∀ f ∈ s, Good f) (hn : s.length ≤ n)
    (hp : p + (stack p s).length < 256 ^ 8) (hr : taken (p + (stack p s).length) rest = none) :
    walk n p (stack p s ++ rest) = (entries p s, p + (stack p s).length) := by
  induction s generalizing p n with
  | nil =>
    simp only [stack, List.length_nil, Nat.add_zero, List.nil_append] at hr ⊢
    cases n <;> simp [walk, hr, entries]
  | cons f s ih =>
    cases n with
    | zero => simp at hn
    | succ n =>
      have hl := stack_cons p f s
      rw [hl] at hp hr
      rw [show stack p (f :: s) ++ rest = render p f ++ (stack (p + (64 + f.body.length)) s ++ rest) by simp [stack]]
      simp only [walk, taken_put p f (hg f (by simp)) (by omega)]
      rw [ih (p + (64 + f.body.length)) n (fun g hg' => hg g (by simp [hg'])) (by simpa using hn) (by omega)
        (by rw [Nat.add_assoc]; exact hr)]
      simp only [entries, Prod.mk.injEq, true_and]
      rw [hl, Nat.add_assoc]

/-- The walk finds the parts of a push alone, and it ends after them. -/
theorem walk_only (n p : Nat) (b : List Nat) (hb : ∀ x ∈ b, x < 256) :
    ∃ s rest, b = stack p s ++ rest ∧ (∀ f ∈ s, Good f) ∧ walk n p b = (entries p s, p + (stack p s).length) := by
  induction n generalizing p b with
  | zero => exact ⟨[], b, by simp [stack], by simp, by simp [walk, entries, stack]⟩
  | succ n ih =>
    cases ht : taken p b with
    | none => exact ⟨[], b, by simp [stack], by simp, by simp [walk, ht, entries, stack]⟩
    | some t =>
      obtain ⟨f, r⟩ := t
      obtain ⟨h1, h2, _⟩ := taken_only p b f r hb ht
      have hr : ∀ x ∈ r, x < 256 := fun x hx => hb x (by rw [h1]; simp [hx])
      obtain ⟨s, rest, g1, g2, g3⟩ := ih (p + (64 + f.body.length)) r hr
      refine ⟨f :: s, rest, ?_, ?_, ?_⟩
      · rw [stack, List.append_assoc, ← g1]; exact h1
      · intro g hg
        cases List.mem_cons.mp hg with
        | inl e => rw [e]; exact h2
        | inr hg => exact g2 g hg
      · simp only [walk, ht, g3, entries, Prod.mk.injEq, true_and]
        rw [stack_cons, Nat.add_assoc]

/-- Two runs of parts from one place, where the bytes of the first start the bytes of the second. -/
theorem stack_split (s t : List Frame) (p : Nat) (d : List Nat) (hs : ∀ f ∈ s, Good f) (ht : ∀ f ∈ t, Good f)
    (hp : p + (stack p t).length < 256 ^ 8) (h : stack p s ++ d = stack p t) :
    ∃ u, t = s ++ u ∧ d = stack (p + (stack p s).length) u := by
  induction s generalizing p t with
  | nil => exact ⟨t, by simp, by simpa [stack] using h⟩
  | cons f s ih =>
    have hf := hs f (by simp)
    have h1 : taken p (stack p (f :: s) ++ d) = some (f, stack (p + (64 + f.body.length)) s ++ d) := by
      rw [show stack p (f :: s) ++ d = render p f ++ (stack (p + (64 + f.body.length)) s ++ d) by simp [stack]]
      exact taken_put p f hf (by omega) _
    cases t with
    | nil =>
      rw [h] at h1
      simp [taken_nil, stack] at h1
    | cons g t =>
      have hl := stack_cons p g t
      rw [h, stack, taken_put p g (ht g (by simp)) (by omega)] at h1
      simp only [Option.some.injEq, Prod.mk.injEq] at h1
      obtain ⟨rfl, h2⟩ := h1
      obtain ⟨u, u1, u2⟩ := ih t (p + (64 + g.body.length)) (fun x hx => hs x (by simp [hx]))
        (fun x hx => ht x (by simp [hx])) (by omega) h2.symm
      refine ⟨u, by rw [u1]; rfl, ?_⟩
      rw [stack_cons, ← Nat.add_assoc]
      exact u2

/-! ## The head of a shard -/

theorem value_limb (v : Nat) (h : v < 4294967296) : value (limb v) = v := by
  simp only [limb, value]
  omega

theorem limb_value (bs : List Nat) (hl : bs.length = 4) (hb : ∀ b ∈ bs, b < 256) : limb (value bs) = bs := by
  match bs, hl with
  | [a, b, c, d], _ =>
    have ha := hb a (by simp)
    have hb' := hb b (by simp)
    have hc := hb c (by simp)
    have hd := hb d (by simp)
    simp only [limb, value, List.cons.injEq, and_true]
    refine ⟨?_, ?_, ?_, ?_⟩ <;> omega

theorem open_length (opening : List Nat) (parent : Nat) (ho : opening.length = 16) :
    (putOpen opening parent).length = 24 := by
  simp [putOpen, limb, ho]

theorem opened_put (opening rest : List Nat) (parent : Nat) (ho : opening.length = 16) (h1 : 1 ≤ parent)
    (h2 : parent ≤ 10) : opened opening (putOpen opening parent ++ rest) = some parent := by
  have e1 : (putOpen opening parent ++ rest).take 16 = opening := by
    rw [putOpen, List.append_assoc, ← ho, List.take_left]
  have e2 : (putOpen opening parent ++ rest).drop 16 = limb 7 ++ (limb parent ++ rest) := by
    rw [putOpen, List.append_assoc, ← ho, List.drop_left, List.append_assoc]
  have e3 : (putOpen opening parent ++ rest).drop 20 = limb parent ++ rest := by
    rw [show (20 : Nat) = 16 + 4 from rfl, ← List.drop_drop, e2]
    rfl
  have e4 : ((putOpen opening parent ++ rest).drop 16).take 4 = limb 7 := by rw [e2]; rfl
  have e5 : ((putOpen opening parent ++ rest).drop 20).take 4 = limb parent := by rw [e3]; rfl
  have e6 : 24 ≤ (putOpen opening parent ++ rest).length := by
    rw [List.length_append, open_length opening parent ho]
    omega
  unfold opened
  rw [e1, e4, e5, value_limb 7 (by omega), value_limb parent (by omega)]
  exact ite_eq_left ⟨rfl, e6, rfl, h1, h2⟩

theorem opened_only (opening file : List Nat) (parent : Nat) (hf : ∀ b ∈ file, b < 256)
    (h : opened opening file = some parent) :
    file = putOpen opening parent ++ file.drop 24 ∧ opening.length = 16 ∧ 1 ≤ parent ∧ parent ≤ 10 := by
  unfold opened at h
  split at h
  · rename_i hc
    obtain ⟨h1, h2, h3, h4, h5⟩ := hc
    simp only [Option.some.injEq] at h
    have hb : ∀ a, ∀ b ∈ (file.drop a).take 4, b < 256 :=
      fun a b hb => hf b (List.mem_of_mem_drop (List.mem_of_mem_take hb))
    have l1 : ((file.drop 16).take 4).length = 4 := by rw [List.length_take, List.length_drop]; omega
    have l2 : ((file.drop 20).take 4).length = 4 := by rw [List.length_take, List.length_drop]; omega
    have v1 := limb_value _ l1 (hb 16)
    have v2 := limb_value _ l2 (hb 20)
    rw [h3] at v1
    rw [h] at v2 h4 h5
    refine ⟨?_, ?_, h4, h5⟩
    · unfold putOpen
      rw [v1, v2, ← h1, List.append_assoc, List.append_assoc]
      have s1 : (file.drop 20).take 4 ++ file.drop 24 = file.drop 20 := by
        rw [show (24 : Nat) = 20 + 4 from rfl, ← List.drop_drop, List.take_append_drop]
      have s2 : (file.drop 16).take 4 ++ file.drop 20 = file.drop 16 := by
        rw [show (20 : Nat) = 16 + 4 from rfl, ← List.drop_drop, List.take_append_drop]
      rw [s1, s2, List.take_append_drop]
    · rw [← h1, List.length_take]
      omega
  · simp at h

/-! ## The whole shard -/

theorem drop_open (opening rest : List Nat) (parent : Nat) (ho : opening.length = 16) :
    (putOpen opening parent ++ rest).drop 24 = rest := by
  rw [← open_length opening parent ho, List.drop_left]

theorem shard_length (opening : List Nat) (parent : Nat) (ps : List Frame) (ho : opening.length = 16) :
    (putShard opening parent ps).length = 24 + (stack 24 ps).length := by
  rw [putShard, List.length_append, open_length opening parent ho]

theorem entries_nil (p : Nat) (s : List Frame) : entries p s = [] ↔ s = [] := by
  cases s <;> simp [entries]

/-- The index of a shard gives its parent and an entry for each part. -/
theorem indexed_put (opening : List Nat) (parent : Nat) (ps : List Frame) (ho : opening.length = 16)
    (h1 : 1 ≤ parent) (h2 : parent ≤ 10) (hg : ∀ p ∈ ps, Good p) (h0 : ps ≠ [])
    (hb : (putShard opening parent ps).length < 256 ^ 8) :
    indexed opening (putShard opening parent ps) = some (parent, entries 24 ps) := by
  have hl := shard_length opening parent ps ho
  have hf := Stack.frames_bound 24 ps
  have hw := walk_put ps 24 (putShard opening parent ps).length [] hg (by omega) (by omega) (taken_nil _)
  rw [List.append_nil] at hw
  have hd : (putShard opening parent ps).drop 24 = stack 24 ps := drop_open opening _ parent ho
  have hop : opened opening (putShard opening parent ps) = some parent := opened_put opening _ parent ho h1 h2
  unfold indexed
  simp only [hop, hd, hw]
  exact ite_eq_left ⟨fun h => h0 ((entries_nil 24 ps).mp h), hl.symm⟩

/-- A file with an index is the shard of some parts, and the entries are theirs. -/
theorem indexed_only (opening file : List Nat) (parent : Nat) (es : List Entry) (hf : ∀ b ∈ file, b < 256)
    (h : indexed opening file = some (parent, es)) :
    ∃ ps, file = putShard opening parent ps ∧ opening.length = 16 ∧ 1 ≤ parent ∧ parent ≤ 10 ∧
      (∀ p ∈ ps, Good p) ∧ ps ≠ [] ∧ es = entries 24 ps := by
  unfold indexed at h
  cases ho : opened opening file with
  | none => simp [ho] at h
  | some q =>
    simp only [ho] at h
    obtain ⟨s, rest, g1, g2, g3⟩ :=
      walk_only file.length 24 (file.drop 24) (fun b hb => hf b (List.mem_of_mem_drop hb))
    rw [g3] at h
    split at h
    · rename_i hc
      obtain ⟨hne, he⟩ := hc
      simp only [Option.some.injEq, Prod.mk.injEq] at h
      obtain ⟨rfl, rfl⟩ := h
      obtain ⟨o1, o2, o3, o4⟩ := opened_only opening file q hf ho
      have hl := congrArg List.length g1
      have hl' := congrArg List.length o1
      simp only [List.length_append, List.length_drop, open_length opening q o2] at hl hl'
      have hr : rest = [] := List.length_eq_zero_iff.mp (by simp only at he; omega)
      refine ⟨s, ?_, o2, o3, o4, g2, fun e => hne ((entries_nil 24 s).mpr e), rfl⟩
      rw [putShard]
      rw [hr, List.append_nil] at g1
      rw [← g1]
      exact o1
    · simp at h

/-- A shard that lost some of its last bytes has an index only where the loss ends between two parts. It is then the shard
of the first parts. -/
theorem stopped_first (opening : List Nat) (parent q n : Nat) (ps : List Frame) (es : List Entry)
    (ho : opening.length = 16) (hg : ∀ p ∈ ps, Good p) (hb : (putShard opening parent ps).length < 256 ^ 8)
    (hy : ∀ b ∈ putShard opening parent ps, b < 256)
    (h : indexed opening ((putShard opening parent ps).take n) = some (q, es)) :
    ∃ qs us, ps = qs ++ us ∧ es = entries 24 qs := by
  obtain ⟨qs, h1, _, _, _, h5, _, h7⟩ :=
    indexed_only opening _ q es (fun b hb => hy b (List.mem_of_mem_take hb)) h
  have e := List.take_append_drop n (putShard opening parent ps)
  rw [h1] at e
  have d := congrArg (List.drop 24) e
  rw [putShard, List.append_assoc, drop_open opening _ q ho, putShard, drop_open opening _ parent ho] at d
  have hl := shard_length opening parent ps ho
  obtain ⟨us, u1, _⟩ := stack_split qs ps 24 _ h5 hg (by omega) d
  exact ⟨qs, us, u1, h7⟩

/-- Bytes after a shard keep an index only where they are more parts. -/
theorem longer_parts (opening more : List Nat) (parent q : Nat) (ps : List Frame) (es : List Entry)
    (ho : opening.length = 16) (hg : ∀ p ∈ ps, Good p) (hb : (putShard opening parent ps ++ more).length < 256 ^ 8)
    (hy : ∀ b ∈ putShard opening parent ps ++ more, b < 256)
    (h : indexed opening (putShard opening parent ps ++ more) = some (q, es)) :
    ∃ us, more = stack (putShard opening parent ps).length us ∧ es = entries 24 (ps ++ us) := by
  obtain ⟨qs, h1, _, _, _, h5, _, h7⟩ := indexed_only opening _ q es hy h
  have hl := shard_length opening q qs ho
  rw [h1] at hb
  have d := congrArg (List.drop 24) h1
  rw [putShard, List.append_assoc, drop_open opening _ parent ho, putShard, drop_open opening _ q ho] at d
  obtain ⟨us, u1, u2⟩ := stack_split ps qs 24 more hg h5 (by omega) d
  exact ⟨us, by rw [shard_length opening parent ps ho]; exact u2, by rw [h7, u1]⟩

/-! ## The reads of the parts -/

/-- Each part comes back from its entry. -/
theorem slices_back (file : List Nat) (s : List Frame) (p : Nat) (h : file.drop p = stack p s) :
    (entries p s).map (slice file) = s := by
  induction s generalizing p with
  | nil => rfl
  | cons f s ih =>
    have e : file.drop p = tag p f ++ (f.body ++ (tag p f ++ stack (p + (64 + f.body.length)) s)) := by
      rw [h]; simp [stack, render]
    have hbody : file.drop (p + 32) = f.body ++ (tag p f ++ stack (p + (64 + f.body.length)) s) := by
      rw [← List.drop_drop, e, List.drop_left' (Stack.tag_length p f)]
    have hnext : file.drop (p + (64 + f.body.length)) = stack (p + (64 + f.body.length)) s := by
      rw [← List.drop_drop, h, stack, List.drop_left' (Stack.render_length p f)]
    simp only [entries, List.map_cons, ih _ hnext, slice, hbody, List.take_left]

/-- The reads of a shard's entries give the parts that the writer put. -/
theorem part_back (opening : List Nat) (parent : Nat) (ps : List Frame) (ho : opening.length = 16) :
    (entries 24 ps).map (slice (putShard opening parent ps)) = ps :=
  slices_back _ ps 24 (drop_open opening _ parent ho)

/-- Entries one after another, the first from a place on. A tag of 32 bytes lies on each side of a part. -/
def Apart : Nat → Nat → List Entry → Prop
  | p, e, [] => p = e
  | p, e, x :: xs => x.place = p + 32 ∧ 0 < x.count ∧ Apart (x.place + x.count + 32) e xs

theorem entries_apart (s : List Frame) (p : Nat) (hg : ∀ f ∈ s, Good f) :
    Apart p (p + (stack p s).length) (entries p s) := by
  induction s generalizing p with
  | nil => simp [entries, Apart, stack]
  | cons f s ih =>
    have h := ih (p + (64 + f.body.length)) (fun g hg' => hg g (by simp [hg']))
    refine ⟨rfl, (hg f (by simp)).2.2.1, ?_⟩
    rw [stack_cons, ← Nat.add_assoc]
    simpa only [show p + 32 + f.body.length + 32 = p + (64 + f.body.length) by omega] using h

/-- The parts of a file with an index lie apart, past the head, and the last one ends the file. No sum of a place and a
count passes the size of the file, and so none passes 64 bits. -/
theorem places_apart (opening file : List Nat) (parent : Nat) (es : List Entry) (hf : ∀ b ∈ file, b < 256)
    (h : indexed opening file = some (parent, es)) : Apart 24 file.length es := by
  obtain ⟨ps, h1, h2, _, _, h5, _, h7⟩ := indexed_only opening file parent es hf h
  rw [h1, h7, shard_length opening parent ps h2]
  exact entries_apart ps 24 h5

/-! ## The heads of the crystals -/

/-- `krep_shard_part_head` and `krep_shard_base` read 160 bytes at most of a crystal. -/
def headOf (base crystal : List Nat) : Option (List Nat) := (parsed base (crystal.take 160)).map Prod.fst

theorem head_window (head base body : List Nat) (hh : head.length = 15) (hb : base.length = 15)
    (hw : ∀ w ∈ head, w < word) : headOf base (putHead head base ++ body) = some head := by
  unfold headOf
  rw [List.take_append, List.take_of_length_le (head_most head base hh), parsed_put head base _ hh hb hw]
  rfl

/-- `krep_shard_base`: the head of the first crystal against all 0, and all 0 where the shard has no crystal. -/
def baseOf (file : List Nat) (es : List Entry) : Option (List Nat) :=
  match es.find? (fun e => e.kind == 1) with
  | none => some none15
  | some e => headOf none15 (slice file e).body

/-- A crystal of a shard: its head against a base, then its body. -/
def crystal (base : List Nat) (c : List Nat × List Nat) : Frame := ⟨1, putHead c.1 base ++ c.2⟩

/-- The parts of a shard of crystals. The first goes against all 0, and each other one against the first's head. -/
def crystals (c : List Nat × List Nat) (cs : List (List Nat × List Nat)) (set : Frame) : List Frame :=
  crystal none15 c :: (cs.map (crystal c.1) ++ [set])

/-- The base of a shard is its first crystal's head. The head of each crystal then reads back from its entry. -/
theorem heads_back (opening : List Nat) (parent : Nat) (c : List Nat × List Nat) (cs : List (List Nat × List Nat))
    (set : Frame) (ho : opening.length = 16) (hh : ∀ x ∈ c :: cs, x.1.length = 15 ∧ ∀ w ∈ x.1, w < word) :
    baseOf (putShard opening parent (crystals c cs set)) (entries 24 (crystals c cs set)) = some c.1 ∧
      ∀ i (hi : i < cs.length), ∃ e, (entries 24 (crystals c cs set))[i + 1]? = some e ∧
        headOf c.1 (slice (putShard opening parent (crystals c cs set)) e).body = some cs[i].1 := by
  have hb := part_back opening parent (crystals c cs set) ho
  have h0 := hh c (by simp)
  generalize hfile : putShard opening parent (crystals c cs set) = file at hb ⊢
  constructor
  · have h1 := congrArg List.head? hb
    simp only [crystals, entries, List.map_cons, List.head?_cons, Option.some.injEq] at h1
    unfold baseOf
    simp only [crystals, entries, List.find?_cons, crystal, beq_self_eq_true]
    exact (congrArg (fun p => headOf none15 p.body) h1).trans (head_window c.1 none15 c.2 h0.1 (by decide) h0.2)
  · intro i hi
    have hx := hh cs[i] (by simp)
    have h1 := congrArg (fun l => l[i + 1]?) hb
    simp only [List.getElem?_map] at h1
    have h2 : (crystals c cs set)[i + 1]? = some (crystal c.1 cs[i]) := by
      simp [crystals, List.getElem?_append_left, hi]
    rw [h2] at h1
    cases he : (entries 24 (crystals c cs set))[i + 1]? with
    | none => simp [he] at h1
    | some e =>
      simp only [he, Option.map_some, Option.some.injEq] at h1
      refine ⟨e, rfl, ?_⟩
      rw [h1]
      exact head_window cs[i].1 c.1 cs[i].2 hx.1 h0.1 hx.2

/-! ## Rows for the check on the C -/

/-- An opening of 16 bytes for the rows. -/
def zeros : List Nat := List.replicate 16 0

/-- A shard of two parts, of 3 bytes and of 1. -/
def two : List Nat := putShard zeros 10 [⟨1, [7, 8, 9]⟩, ⟨2, [5]⟩]

/-- The bytes of the row. The check computes each CRC with the C of crc.h. -/
theorem two_row : two = zeros ++ [7, 0, 0, 0, 10, 0, 0, 0] ++
    ([1, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0] ++ le 8 (crc 1 3 24)) ++ [7, 8, 9] ++
    ([1, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0] ++ le 8 (crc 1 3 24)) ++
    ([2, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 91, 0, 0, 0, 0, 0, 0, 0] ++ le 8 (crc 2 1 91)) ++ [5] ++
    ([2, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 91, 0, 0, 0, 0, 0, 0, 0] ++ le 8 (crc 2 1 91)) := by
  simp [two, putShard, putOpen, limb, zeros, stack, render, tag, le]

theorem two_index : indexed zeros two = some (10, [⟨1, 3, 56⟩, ⟨2, 1, 123⟩]) := by
  have hl : two.length = 156 := by simp [two_row, zeros, Stack.le_length]
  have h := indexed_put zeros 10 [⟨1, [7, 8, 9]⟩, ⟨2, [5]⟩] (by decide) (by omega) (by omega)
    (by intro p hp; simp only [List.mem_cons, List.not_mem_nil, or_false] at hp
        rcases hp with rfl | rfl <;> simp [Good]) (by simp) (by rw [← two, hl]; omega)
  exact h

/-- A file with an index has parts that the writer takes. A shard of no part, a kind of 0 or of 5, a part of 0 bytes, a
parent of 11 and a format of 6 are thus all refused. -/
theorem refused_none (opening : List Nat) (parent : Nat) (ho : opening.length = 16) :
    indexed opening (putShard opening parent []) = none := by
  unfold indexed
  cases opened opening (putShard opening parent []) with
  | none => rfl
  | some q =>
    have hd : (putShard opening parent []).drop 24 = [] := by
      rw [putShard, drop_open opening _ parent ho]; rfl
    have hw : ∀ n, walk n 24 [] = ([], 24) := by intro n; cases n <;> simp [walk, taken_nil]
    simp [hd, hw]

end NoiseCatalog.Shard
