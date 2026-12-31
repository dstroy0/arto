/-
arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
-/

/-!
# A shard as a stack

A shard, `.ksh`, holds a crystal, its construction set and its noise floor. The construction set is the header that says
how to build the parent again. The noise floor is the stochastic noise alone, since the coder and the catalog of noise
code each deterministic part.

A shard is a head and then a stack of frames, one for each part. Each write to the parent through the mount is one frame
more. A frame is a tag, the body, and the same tag again. A tag has four words of 8 bytes, the low byte first. They are
the kind, the count of the body's bytes, the place of the frame in the file, and the CRC of those three. The theorems
hold for any function in the place of the CRC, and they prove nothing of its strength.

The first tag lets a reader walk the shard from its head. The second lets it find the top from its end. The shard has no
end tag. A body can hold any bytes, a whole shard among them. The place tells a frame of the shard from a frame of a
shard inside it. The theorems hold for a shard of less than 2^64 bytes.

- `top_push`, `shard_pop`: the top of a shard after a push is the frame that the push put. A pop then gives the shard as
  it was before the push, byte for byte. `push_keeps`: a push changes no byte before it.
- `inner_refused`: the reader from the end takes no frame that names another place than its own. A push that stopped
  after a frame of an inner shard thus has no top, and the reader walks from the head.
- `shard_recovered`: by that walk, a shard whose last push stopped at any byte gives every part before that push, and no
  other. `shard_parts`: the walk of a whole shard gives its parts in their order. `shard_injective`: two stacks have two
  files.
- `torn_cut`, `torn_whole`: a push that stopped at any byte reads as torn, and a whole frame does not. A writer cuts the
  bytes that read as torn, and it thus takes off no whole frame.
- `inForce_push`, `inForce_broken`: a construction set counts where each part that it names lies before it. Otherwise the
  one before it stays in force.
- `read_written`, `read_beside`: a read gives the bytes of the last write at its place. At each other place it gives what
  was there before.
- `gap_zero`: a place that a write past the end leaves behind reads as 0.
- `view_pop`: a pop of a write gives the view before it.
- `latest_push`, `arranged_push`: a new construction set on top gives the container a new order, and no part moves.
  `latest_recovered`, `latest_popped`: a push of it that stopped, or a pop of it, leaves the one before in force.
- `folded`: the file folded to one frame of its bytes gives the same view as its writes in their order.
-/

namespace NoiseCatalog.Stack

/-! ## The words of a tag -/

/-- `n` in `k` bytes, the low byte first. -/
def le : Nat → Nat → List Nat
  | 0, _ => []
  | k + 1, n => n % 256 :: le k (n / 256)

/-- The number of the bytes, the low byte first. -/
def un : List Nat → Nat
  | [] => 0
  | b :: r => b + 256 * un r

theorem le_length (k n : Nat) : (le k n).length = k := by
  induction k generalizing n with
  | zero => rfl
  | succ k ih => simp [le, ih]

theorem un_le (k n : Nat) (h : n < 256 ^ k) : un (le k n) = n := by
  induction k generalizing n with
  | zero => simp at h; simp [le, un, h]
  | succ k ih =>
    have h' : n / 256 < 256 ^ k := by
      apply Nat.div_lt_of_lt_mul
      rw [Nat.pow_succ, Nat.mul_comm] at h
      exact h
    simp only [le, un, ih _ h']
    omega

/-! ## Frames and files -/

structure Frame where
  kind : Nat
  body : List Nat
deriving DecidableEq

/-- A frame whose words fit the 8 bytes of a tag. -/
def Frame.Ok (f : Frame) : Prop := f.kind < 256 ^ 8 ∧ f.body.length < 256 ^ 8

/-- The CRC of the kind, the count and the place. The theorems use nothing of it. -/
opaque crc : Nat → Nat → Nat → Nat

/-- The tag of a frame that starts at place `p` of its file. -/
def tag (p : Nat) (f : Frame) : List Nat :=
  le 8 f.kind ++ (le 8 f.body.length ++ (le 8 p ++ le 8 (crc f.kind f.body.length p)))

theorem tag_length (p : Nat) (f : Frame) : (tag p f).length = 32 := by simp [tag, le_length]

def render (p : Nat) (f : Frame) : List Nat := tag p f ++ (f.body ++ tag p f)

theorem render_length (p : Nat) (f : Frame) : (render p f).length = 64 + f.body.length := by
  simp [render, tag_length]; omega

/-- The bytes of a stack that starts at place `p`, its bottom first. -/
def stack : Nat → List Frame → List Nat
  | _, [] => []
  | p, f :: s => render p f ++ stack (p + (64 + f.body.length)) s

theorem stack_append (p : Nat) (s r : List Frame) :
    stack p (s ++ r) = stack p s ++ stack (p + (stack p s).length) r := by
  induction s generalizing p with
  | nil => simp [stack]
  | cons f s ih =>
    simp only [List.cons_append, stack, ih, List.append_assoc, List.length_append, render_length]
    rw [show p + (64 + f.body.length + (stack (p + (64 + f.body.length)) s).length)
      = p + (64 + f.body.length) + (stack (p + (64 + f.body.length)) s).length by omega]

/-- A push appends the frame, with the place that it starts at. -/
def push (b : List Nat) (f : Frame) : List Nat := b ++ render b.length f

/-- A push changes no byte before it. -/
theorem push_keeps (b : List Nat) (f : Frame) : (push b f).take b.length = b := by
  simp [push]

/-! ## The walk from the head -/

/-- The bytes start with a whole tag of the place `p`: its last word holds the CRC of the three before it. -/
def Named (p : Nat) (b : List Nat) : Prop :=
  un ((b.drop 16).take 8) = p ∧ (b.drop 24).take 8 = le 8 (crc (un (b.take 8)) (un ((b.drop 8).take 8)) p)

instance (p : Nat) (b : List Nat) : Decidable (Named p b) := by unfold Named; infer_instance

/-- The frame that starts the bytes, at place `p` of the file, and the bytes after it. None where no whole frame of that
place starts there. -/
def step (p : Nat) (b : List Nat) : Option (Frame × List Nat) :=
  let n := un ((b.drop 8).take 8)
  if b.length < 64 + n then none
  else if (b.drop (32 + n)).take 32 = b.take 32 ∧ Named p b then
    some (⟨un (b.take 8), (b.drop 32).take n⟩, b.drop (64 + n))
  else none

theorem kind_read (p : Nat) (f : Frame) (h : f.Ok) (r : List Nat) : un ((tag p f ++ r).take 8) = f.kind := by
  rw [tag, List.append_assoc, List.take_left' (le_length 8 _), un_le 8 _ h.1]

theorem count_read (p : Nat) (f : Frame) (h : f.Ok) (r : List Nat) :
    un (((tag p f ++ r).drop 8).take 8) = f.body.length := by
  rw [tag, List.append_assoc, List.drop_left' (le_length 8 _), List.append_assoc, List.take_left' (le_length 8 _),
    un_le 8 _ h.2]

theorem place_read (p : Nat) (f : Frame) (hp : p < 256 ^ 8) (r : List Nat) :
    un (((tag p f ++ r).drop 16).take 8) = p := by
  have e : tag p f ++ r =
      (le 8 f.kind ++ le 8 f.body.length) ++ (le 8 p ++ (le 8 (crc f.kind f.body.length p) ++ r)) := by simp [tag]
  rw [e, List.drop_left' (by simp [le_length]), List.take_left' (le_length 8 _), un_le 8 _ hp]

theorem crc_read (p : Nat) (f : Frame) (r : List Nat) :
    ((tag p f ++ r).drop 24).take 8 = le 8 (crc f.kind f.body.length p) := by
  have e : tag p f ++ r =
      (le 8 f.kind ++ (le 8 f.body.length ++ le 8 p)) ++ (le 8 (crc f.kind f.body.length p) ++ r) := by simp [tag]
  rw [e, List.drop_left' (by simp [le_length]), List.take_left' (le_length 8 _)]

/-- The tag of the place `q` is a tag of the place `p` where the two are one place, and nowhere else. -/
theorem named_tag (p q : Nat) (f : Frame) (h : f.Ok) (hq : q < 256 ^ 8) (r : List Nat) :
    Named p (tag q f ++ r) ↔ q = p := by
  unfold Named
  rw [place_read q f hq, crc_read, kind_read q f h, count_read q f h]
  constructor
  · exact fun t => t.1
  · rintro rfl; exact ⟨rfl, rfl⟩

/-- A frame written for place `q` reads at place `p` where the two are one place, and nowhere else. -/
theorem step_render_at (p q : Nat) (f : Frame) (h : f.Ok) (hq : q < 256 ^ 8) (r : List Nat) :
    step p (render q f ++ r) = if q = p then some (f, r) else none := by
  have e : render q f ++ r = tag q f ++ (f.body ++ (tag q f ++ r)) := by simp [render]
  have hl : (render q f ++ r).length = 64 + f.body.length + r.length := by
    rw [List.length_append, render_length]
  have hn : un (((render q f ++ r).drop 8).take 8) = f.body.length := by rw [e]; exact count_read q f h _
  have hk : un ((render q f ++ r).take 8) = f.kind := by rw [e]; exact kind_read q f h _
  have hw : Named p (render q f ++ r) ↔ q = p := by rw [e]; exact named_tag p q f h hq _
  have hb : ((render q f ++ r).drop 32).take f.body.length = f.body := by
    rw [e, List.drop_left' (tag_length q f), List.take_left' rfl]
  have ht : (render q f ++ r).take 32 = tag q f := by rw [e, List.take_left' (tag_length q f)]
  have hs : ((render q f ++ r).drop (32 + f.body.length)).take 32 = tag q f := by
    rw [e, ← List.drop_drop, List.drop_left' (tag_length q f), List.drop_left' rfl, List.take_left' (tag_length q f)]
  have hr : (render q f ++ r).drop (64 + f.body.length) = r := List.drop_left' (render_length q f)
  unfold step
  simp only [hn, hk, hw, hb, ht, hs, hr, hl]
  rw [ite_eq_right (by omega)]
  simp

theorem step_render (p : Nat) (f : Frame) (h : f.Ok) (hp : p < 256 ^ 8) (r : List Nat) :
    step p (render p f ++ r) = some (f, r) := by simp [step_render_at p p f h hp r]

/-- A frame cut at any byte before its end is no frame. -/
theorem step_torn (p : Nat) (f : Frame) (h : f.Ok) (m : Nat) (hm : m < (render p f).length) :
    step p ((render p f).take m) = none := by
  rw [render_length] at hm
  have hl : ((render p f).take m).length = m := by rw [List.length_take, render_length]; omega
  unfold step
  by_cases hs : m < 64
  · rw [ite_eq_left (by rw [hl]; omega)]
  · have hn : un ((((render p f).take m).drop 8).take 8) = f.body.length := by
      have : (((render p f).take m).drop 8).take 8 = ((render p f).drop 8).take 8 := by
        rw [List.drop_take, List.take_take, Nat.min_eq_left (by omega)]
      rw [this]; exact count_read p f h _
    simp only [hn, hl]
    rw [ite_eq_left (by omega)]

/-- The bytes from place `p` to the end of the file are those of a push that stopped. They are fewer than a tag, or their
first tag is whole and its frame reaches past the end. -/
def Torn (p : Nat) (b : List Nat) : Prop :=
  b ≠ [] ∧ (b.length < 32 ∨ (Named p b ∧ b.length < 64 + un ((b.drop 8).take 8)))

/-- A push that stopped after any of its bytes reads as torn. -/
theorem torn_cut (p : Nat) (f : Frame) (h : f.Ok) (hp : p < 256 ^ 8) (m : Nat) (h0 : 0 < m)
    (hm : m < (render p f).length) : Torn p ((render p f).take m) := by
  have hl : ((render p f).take m).length = m := by rw [List.length_take]; omega
  refine ⟨fun hn => by rw [hn] at hl; simp at hl; omega, ?_⟩
  rw [hl]
  by_cases hs : m < 32
  · exact Or.inl hs
  · right
    have e : (render p f).take m = tag p f ++ (f.body ++ tag p f).take (m - 32) := by
      rw [render, List.take_append, tag_length, List.take_of_length_le (by rw [tag_length]; omega)]
    rw [render_length] at hm
    rw [e]
    exact ⟨(named_tag p p f h hp _).2 rfl, by rw [count_read p f h]; exact hm⟩

/-- Bytes that start with a whole frame are not torn. -/
theorem torn_whole (p : Nat) (f : Frame) (b r : List Nat) (h : step p b = some (f, r)) : ¬ Torn p b := by
  unfold step at h
  rintro ⟨_, hs⟩
  by_cases hl : b.length < 64 + un ((b.drop 8).take 8)
  · simp [hl] at h
  · omega

/-- The frames from place `p`, until no whole frame starts. `fuel` bounds the steps. -/
def walk : Nat → Nat → List Nat → List Frame
  | 0, _, _ => []
  | fuel + 1, p, b =>
    match step p b with
    | none => []
    | some (f, r) => f :: walk fuel (p + (64 + f.body.length)) r

theorem walk_stop (fuel p : Nat) (b : List Nat) (h : step p b = none) : walk fuel p b = [] := by
  cases fuel <;> simp [walk, h]

theorem walk_stack (s : List Frame) (p : Nat) (hs : ∀ f ∈ s, f.Ok) (hp : p + (stack p s).length < 256 ^ 8)
    (r : List Nat) (hr : step (p + (stack p s).length) r = none) (fuel : Nat) (hf : s.length ≤ fuel) :
    walk fuel p (stack p s ++ r) = s := by
  induction s generalizing fuel p with
  | nil => simpa [stack] using walk_stop fuel p r (by simpa [stack] using hr)
  | cons f s ih =>
    cases fuel with
    | zero => simp at hf
    | succ fuel =>
      have hl : (stack p (f :: s)).length = (64 + f.body.length) + (stack (p + (64 + f.body.length)) s).length := by
        simp [stack, render_length]
      rw [hl] at hp hr
      have e : stack p (f :: s) ++ r = render p f ++ (stack (p + (64 + f.body.length)) s ++ r) := by simp [stack]
      rw [e, walk, step_render p f (hs f (by simp)) (by omega)]
      simp only
      rw [ih (p + (64 + f.body.length)) (fun g hg => hs g (by simp [hg])) (by omega)
        (by rw [Nat.add_assoc]; exact hr) fuel (by simpa using hf)]

theorem frames_bound (p : Nat) (s : List Frame) : s.length ≤ (stack p s).length := by
  induction s generalizing p with
  | nil => simp
  | cons f s ih =>
    have := ih (p + (64 + f.body.length))
    simp only [stack, List.length_append, render_length, List.length_cons]
    omega

/-! ## The top, from the end -/

/-- The top frame of the bytes and the bytes under it, from the last tag alone. The place in the tag must be the place
where the frame starts. -/
def top (b : List Nat) : Option (Frame × List Nat) :=
  let n := un ((b.drop (b.length - 24)).take 8)
  if b.length < 64 + n then none
  else
    match step (b.length - (64 + n)) (b.drop (b.length - (64 + n))) with
    | some (f, []) => some (f, b.take (b.length - (64 + n)))
    | _ => none

/-- What the reader from the end finds after a frame of the place `q`. -/
theorem top_render_at (b : List Nat) (q : Nat) (f : Frame) (h : f.Ok) (hq : q < 256 ^ 8) :
    top (b ++ render q f) = if q = b.length then some (f, b) else none := by
  have hl : (b ++ render q f).length = b.length + (64 + f.body.length) := by
    simp [render_length]
  have hn : un (((b ++ render q f).drop ((b ++ render q f).length - 24)).take 8) = f.body.length := by
    have e : b ++ render q f = (b ++ (tag q f ++ (f.body ++ le 8 f.kind))) ++
        (le 8 f.body.length ++ (le 8 q ++ le 8 (crc f.kind f.body.length q))) := by
      simp [render, tag]
    have : (b ++ render q f).drop ((b ++ render q f).length - 24) =
        le 8 f.body.length ++ (le 8 q ++ le 8 (crc f.kind f.body.length q)) := by
      rw [hl, e]
      apply List.drop_left'
      simp [tag_length, le_length]; omega
    rw [this, List.take_left' (le_length 8 _), un_le 8 _ h.2]
  have hp : (b ++ render q f).length - (64 + f.body.length) = b.length := by rw [hl, Nat.add_sub_cancel]
  have hd : (b ++ render q f).drop b.length = render q f := List.drop_left' rfl
  have ht : (b ++ render q f).take b.length = b := List.take_left' rfl
  have hs := step_render_at b.length q f h hq []
  rw [List.append_nil] at hs
  have hg : ¬ (b ++ render q f).length < 64 + f.body.length := by rw [hl]; omega
  unfold top
  by_cases hqb : q = b.length
  · rw [ite_eq_left hqb] at hs ⊢
    simp only [hn, hp, hd, ht, hs]
    rw [ite_eq_right hg]
  · rw [ite_eq_right hqb] at hs ⊢
    simp only [hn, hp, hd, hs]
    rw [ite_eq_right hg]

theorem top_push (b : List Nat) (f : Frame) (h : f.Ok) (hb : b.length < 256 ^ 8) : top (push b f) = some (f, b) := by
  rw [push, top_render_at b b.length f h hb, ite_eq_left rfl]

/-- A frame of an inner shard at the end of the bytes is not the top: its place is a place of the inner file. `under` is
the bytes of the outer file before that frame. -/
theorem inner_refused (under : List Nat) (q : Nat) (f : Frame) (h : f.Ok) (hq : q < 256 ^ 8) (hne : q ≠ under.length) :
    top (under ++ render q f) = none := by
  rw [top_render_at under q f h hq, ite_eq_right hne]

/-- A pop cuts the top frame off. A file with no whole frame at its end stays. -/
def pop (b : List Nat) : List Nat :=
  match top b with
  | some (_, r) => r
  | none => b

theorem pop_push (b : List Nat) (f : Frame) (h : f.Ok) (hb : b.length < 256 ^ 8) : pop (push b f) = b := by
  unfold pop
  rw [top_push b f h hb]

/-! ## The shard -/

/-- The kinds of a shard's parts. -/
inductive Part where
  | crystal
  | construction
  | noiseFloor
  | change
deriving DecidableEq

/-- The word of a part's kind in its tag. The first two are the kinds that ksh.h names. -/
def Part.word : Part → Nat
  | .crystal => 1
  | .construction => 2
  | .noiseFloor => 3
  | .change => 4

theorem word_injective (a b : Part) (h : a.word = b.word) : a = b := by
  cases a <;> cases b <;> simp_all [Part.word]

theorem word_fits (a : Part) : a.word < 256 ^ 8 := by cases a <;> simp [Part.word]

/-- The bytes of a shard: its head, then its stack. -/
def shard (head : List Nat) (s : List Frame) : List Nat := head ++ stack head.length s

/-- The parts of a shard whose head has `n` bytes, by the walk from the head. A shard has fewer parts than bytes. -/
def parts (n : Nat) (b : List Nat) : List Frame := walk b.length n (b.drop n)

theorem shard_length (head : List Nat) (s : List Frame) :
    (shard head s).length = head.length + (stack head.length s).length := by simp [shard]

theorem shard_push (head : List Nat) (s : List Frame) (f : Frame) :
    shard head (s ++ [f]) = push (shard head s) f := by
  simp [shard, push, stack_append, stack]

theorem parts_beside (head : List Nat) (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (hb : (shard head s).length < 256 ^ 8)
    (r : List Nat) (hr : step (shard head s).length r = none) : parts head.length (shard head s ++ r) = s := by
  have hd : (shard head s ++ r).drop head.length = stack head.length s ++ r := by
    rw [shard, List.append_assoc]; exact List.drop_left' rfl
  rw [shard_length] at hb hr
  rw [parts, hd]
  apply walk_stack s head.length hs hb r hr
  have := frames_bound head.length s
  simp only [List.length_append, shard_length]
  omega

theorem shard_parts (head : List Nat) (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (hb : (shard head s).length < 256 ^ 8) :
    parts head.length (shard head s) = s := by
  simpa using parts_beside head s hs hb [] (by simp [step])

/-- A push onto a shard that stopped at any byte leaves every part before it, by the walk from the head. -/
theorem shard_recovered (head : List Nat) (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (hb : (shard head s).length < 256 ^ 8)
    (f : Frame) (hf : f.Ok) (m : Nat) (hm : m < (render (shard head s).length f).length) :
    parts head.length (shard head s ++ (render (shard head s).length f).take m) = s :=
  parts_beside head s hs hb _ (step_torn _ f hf m hm)

/-- A pop gives the shard before the push, its head too. -/
theorem shard_pop (head : List Nat) (s : List Frame) (hb : (shard head s).length < 256 ^ 8) (f : Frame) (hf : f.Ok) :
    pop (shard head (s ++ [f])) = shard head s := by rw [shard_push, pop_push _ f hf hb]

theorem shard_injective (head : List Nat) (s r : List Frame) (hs : ∀ f ∈ s, f.Ok) (hr : ∀ f ∈ r, f.Ok)
    (hb : (shard head s).length < 256 ^ 8) (h : shard head s = shard head r) : s = r := by
  rw [← shard_parts head s hs hb, ← shard_parts head r hr (h ▸ hb), h]

/-! ## The construction set on top

The construction set names the parts of the container by their numbers, in the order that builds the parent. The last
construction set of the stack holds. A new order is thus a push of one part, and no crystal moves. -/

/-- The construction set that holds: the last of the stack. -/
def latest (s : List Frame) : Option Frame := s.reverse.find? fun f => f.kind = Part.construction.word

/-- The parts that `order` names, in its order. -/
def arranged (s : List Frame) (order : List Nat) : List Frame := order.filterMap fun i => s[i]?

theorem latest_push (s : List Frame) (f : Frame) (h : f.kind = Part.construction.word) : latest (s ++ [f]) = some f := by
  simp [latest, h]

theorem latest_beside (s : List Frame) (f : Frame) (h : f.kind ≠ Part.construction.word) :
    latest (s ++ [f]) = latest s := by simp [latest, h]

/-- A push moves no part that an order names. -/
theorem arranged_push (s t : List Frame) (order : List Nat) (h : ∀ i ∈ order, i < s.length) :
    arranged (s ++ t) order = arranged s order := by
  induction order with
  | nil => rfl
  | cons i r ih =>
    have hi : (s ++ t)[i]? = s[i]? := List.getElem?_append_left (h i (by simp))
    simp only [arranged, List.filterMap_cons, hi] at ih ⊢
    rw [ih fun j hj => h j (by simp [hj])]

/-- A push of a new construction set that stopped at any byte leaves the one before it in force. -/
theorem latest_recovered (head : List Nat) (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (hb : (shard head s).length < 256 ^ 8)
    (f : Frame) (hf : f.Ok) (m : Nat) (hm : m < (render (shard head s).length f).length) :
    latest (parts head.length (shard head s ++ (render (shard head s).length f).take m)) = latest s := by
  rw [shard_recovered head s hs hb f hf m hm]

/-- A pop of the new construction set puts the one before it in force again. -/
theorem latest_popped (head : List Nat) (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (hb : (shard head s).length < 256 ^ 8)
    (f : Frame) (hf : f.Ok) : latest (parts head.length (pop (shard head (s ++ [f])))) = latest s := by
  rw [shard_pop head s hb f hf, shard_parts head s hs hb]

/-- The construction set that the reader takes from the parts after the first `n`, where `now` names the set before them. A set
counts where each part that it names lies before it. `names` gives the numbers of the parts that a set names. -/
def inForce (names : Frame → List Nat) : Nat → Option Frame → List Frame → Option Frame
  | _, now, [] => now
  | n, now, f :: r =>
    inForce names (n + 1) (if f.kind = Part.construction.word ∧ ∀ i ∈ names f, i < n then some f else now) r

theorem inForce_push (names : Frame → List Nat) (s : List Frame) (n : Nat) (now : Option Frame) (f : Frame) :
    inForce names n now (s ++ [f]) =
      if f.kind = Part.construction.word ∧ ∀ i ∈ names f, i < n + s.length then some f else inForce names n now s := by
  induction s generalizing n now with
  | nil => simp [inForce]
  | cons g s ih =>
    simp only [List.cons_append, inForce, ih, List.length_cons]
    rw [show n + 1 + s.length = n + (s.length + 1) by omega]

/-- A construction set that names a part the shard does not have leaves the one before it in force. -/
theorem inForce_broken (names : Frame → List Nat) (s : List Frame) (now : Option Frame) (f : Frame) (i : Nat)
    (hi : i ∈ names f) (hm : s.length ≤ i) : inForce names 0 now (s ++ [f]) = inForce names 0 now s := by
  rw [inForce_push, ite_eq_right]
  rintro ⟨_, h⟩
  have := h i hi
  omega

/-! ## Reads and writes of the parent -/

/-- What a reader of a parent's file sees: its size, and the byte at each place. -/
structure View where
  size : Nat
  byte : Nat → Nat

/-- A view whose places past its size are 0. -/
def View.Clean (v : View) : Prop := ∀ i, v.size ≤ i → v.byte i = 0

/-- One change to a file, the body of a frame of a write. -/
inductive Change where
  | write (place : Nat) (bytes : List Nat)
  | resize (size : Nat)

def View.change (v : View) : Change → View
  | .write place bytes =>
    ⟨if bytes = [] then v.size else max v.size (place + bytes.length),
     fun i => if place ≤ i ∧ i < place + bytes.length then bytes.getD (i - place) 0 else v.byte i⟩
  | .resize size => ⟨size, fun i => if i < size then v.byte i else 0⟩

/-- The view after the changes, the oldest first. -/
def View.after (v : View) (changes : List Change) : View := changes.foldl View.change v

/-- The `count` bytes from `place`. -/
def View.read (v : View) (place count : Nat) : List Nat := (List.range count).map fun k => v.byte (place + k)

theorem read_written (v : View) (place : Nat) (bytes : List Nat) :
    (v.change (.write place bytes)).read place bytes.length = bytes := by
  apply List.ext_getElem
  · simp [View.read]
  · intro k h₁ h₂
    simp [View.read, View.change, h₂]

theorem read_beside (v : View) (place : Nat) (bytes : List Nat) (i : Nat)
    (h : i < place ∨ place + bytes.length ≤ i) : (v.change (.write place bytes)).byte i = v.byte i := by
  simp only [View.change]
  rw [ite_eq_right (by omega)]

theorem change_clean (v : View) (h : v.Clean) (c : Change) : (v.change c).Clean := by
  intro i hi
  cases c with
  | write place bytes =>
    simp only [View.change] at hi ⊢
    by_cases hb : bytes = []
    · subst hb; simp at hi ⊢; exact h i hi
    · rw [ite_eq_right hb] at hi
      rw [ite_eq_right (by omega)]
      exact h i (by omega)
  | resize size =>
    simp only [View.change] at hi ⊢
    rw [ite_eq_right (by omega)]

theorem after_clean (v : View) (h : v.Clean) (changes : List Change) : (v.after changes).Clean := by
  induction changes generalizing v with
  | nil => exact h
  | cons c r ih => exact ih _ (change_clean v h c)

/-- A place that a write past the end leaves behind reads as 0. -/
theorem gap_zero (v : View) (h : v.Clean) (place : Nat) (bytes : List Nat) (i : Nat) (h₁ : v.size ≤ i)
    (h₂ : i < place) : (v.change (.write place bytes)).byte i = 0 := by
  rw [read_beside v place bytes i (Or.inl h₂)]
  exact h i h₁

theorem after_push (v : View) (changes : List Change) (c : Change) :
    v.after (changes ++ [c]) = (v.after changes).change c := by simp [View.after]

/-- A pop of the last change gives the view before it. -/
theorem view_pop (v : View) (changes : List Change) (c : Change) :
    v.after (changes ++ [c]).dropLast = v.after changes := by simp

/-- A view as one run of its bytes. -/
def View.whole (v : View) : List Nat := v.read 0 v.size

def ofBytes (bytes : List Nat) : View := ⟨bytes.length, fun i => bytes.getD i 0⟩

/-- The changes folded into one run of bytes give the same view as the changes in their order. -/
theorem folded (v : View) (h : v.Clean) (changes : List Change) :
    ofBytes (v.after changes).whole = v.after changes := by
  have hc := after_clean v h changes
  generalize v.after changes = w at hc
  cases w with
  | mk size byte =>
    simp only [ofBytes, View.whole, View.read, List.length_map, List.length_range, View.mk.injEq, true_and]
    funext i
    by_cases hi : i < size
    · simp [List.getD_eq_getElem?_getD, hi]
    · simp only [View.Clean] at hc
      simp [List.getD_eq_getElem?_getD, hi, hc i (by omega)]

end NoiseCatalog.Stack
