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
more. A frame is a tag, the body, and the same tag again. A tag is the kind and the count of the body's bytes, 8 bytes
each, the low byte first.

The first tag lets a reader walk the shard from its head. The second lets it find the top from its end. The shard has no
end tag.

- `top_push`, `pop_push`: the top of a file after a push is the frame that the push put. A pop then gives the file as it
  was before the push, byte for byte.
- `push_keeps`: a push changes no byte before it.
- `recovered`: a file whose last push stopped at any byte gives every frame before that push, and no other.
- `walked`: the walk of a whole file gives its frames in their order. `file_injective`: two stacks have two files.
- `read_written`, `read_beside`: a read gives the bytes of the last write at its place. At each other place it gives what
  was there before.
- `gap_zero`: a place that a write past the end leaves behind reads as 0.
- `view_pop`: a pop of a write gives the view before it.
- `shard_recovered`, `shard_pop`, `shard_injective`: the same for a shard with its head, which no push and no pop
  changes.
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

def tag (f : Frame) : List Nat := le 8 f.kind ++ le 8 f.body.length

theorem tag_length (f : Frame) : (tag f).length = 16 := by simp [tag, le_length]

def render (f : Frame) : List Nat := tag f ++ (f.body ++ tag f)

theorem render_length (f : Frame) : (render f).length = 32 + f.body.length := by
  simp [render, tag_length]; omega

/-- The bytes of a stack, its bottom first. -/
def file (s : List Frame) : List Nat := s.flatMap render

/-- A push appends the frame. -/
def push (b : List Nat) (f : Frame) : List Nat := b ++ render f

theorem file_push (s : List Frame) (f : Frame) : file (s ++ [f]) = push (file s) f := by
  simp [file, push]

/-- A push changes no byte before it. -/
theorem push_keeps (b : List Nat) (f : Frame) : (push b f).take b.length = b := by
  simp [push]

/-! ## The walk from the start -/

/-- The first frame of the bytes and the bytes after it. None where no whole frame starts there. -/
def step (b : List Nat) : Option (Frame × List Nat) :=
  let n := un ((b.drop 8).take 8)
  if b.length < 32 + n then none
  else if (b.drop (16 + n)).take 16 = b.take 16 then
    some (⟨un (b.take 8), (b.drop 16).take n⟩, b.drop (32 + n))
  else none

theorem count_read (f : Frame) (h : f.Ok) (r : List Nat) : un (((tag f ++ r).drop 8).take 8) = f.body.length := by
  have : ((tag f ++ r).drop 8).take 8 = le 8 f.body.length := by
    rw [tag, List.append_assoc, List.drop_left' (le_length 8 _), List.take_left' (le_length 8 _)]
  rw [this, un_le 8 _ h.2]

theorem kind_read (f : Frame) (h : f.Ok) (r : List Nat) : un ((tag f ++ r).take 8) = f.kind := by
  have : (tag f ++ r).take 8 = le 8 f.kind := by
    rw [tag, List.append_assoc, List.take_left' (le_length 8 _)]
  rw [this, un_le 8 _ h.1]

theorem step_render (f : Frame) (h : f.Ok) (r : List Nat) : step (render f ++ r) = some (f, r) := by
  have e : render f ++ r = tag f ++ (f.body ++ (tag f ++ r)) := by simp [render]
  have hl : (render f ++ r).length = 32 + f.body.length + r.length := by
    rw [List.length_append, render_length]
  have hn : un (((render f ++ r).drop 8).take 8) = f.body.length := by rw [e]; exact count_read f h _
  have hk : un ((render f ++ r).take 8) = f.kind := by rw [e]; exact kind_read f h _
  have hb : ((render f ++ r).drop 16).take f.body.length = f.body := by
    rw [e, List.drop_left' (tag_length f), List.take_left' rfl]
  have ht : (render f ++ r).take 16 = tag f := by rw [e, List.take_left' (tag_length f)]
  have hs : ((render f ++ r).drop (16 + f.body.length)).take 16 = tag f := by
    rw [e, ← List.drop_drop, List.drop_left' (tag_length f), List.drop_left' rfl, List.take_left' (tag_length f)]
  have hr : (render f ++ r).drop (32 + f.body.length) = r := List.drop_left' (render_length f)
  unfold step
  simp only [hn, hk, hb, ht, hs, hr, hl]
  rw [ite_eq_right (by omega)]
  simp

/-- A frame cut at any byte before its end is no frame. -/
theorem step_torn (f : Frame) (h : f.Ok) (m : Nat) (hm : m < (render f).length) : step ((render f).take m) = none := by
  rw [render_length] at hm
  have hl : ((render f).take m).length = m := by rw [List.length_take, render_length]; omega
  unfold step
  by_cases hs : m < 32
  · rw [ite_eq_left (by rw [hl]; omega)]
  · have hn : un ((((render f).take m).drop 8).take 8) = f.body.length := by
      have : (((render f).take m).drop 8).take 8 = ((render f).drop 8).take 8 := by
        rw [List.drop_take, List.take_take, Nat.min_eq_left (by omega)]
      rw [this]; exact count_read f h _
    simp only [hn, hl]
    rw [ite_eq_left (by omega)]

/-- The frames from the start of the bytes, until no whole frame starts. `fuel` bounds the steps. -/
def walk : Nat → List Nat → List Frame
  | 0, _ => []
  | fuel + 1, b =>
    match step b with
    | none => []
    | some (f, r) => f :: walk fuel r

theorem walk_stop (fuel : Nat) (b : List Nat) (h : step b = none) : walk fuel b = [] := by
  cases fuel <;> simp [walk, h]

theorem walk_file (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (t : List Nat) (ht : step t = none) (fuel : Nat)
    (hf : s.length ≤ fuel) : walk fuel (file s ++ t) = s := by
  induction s generalizing fuel with
  | nil => simpa [file] using walk_stop fuel t ht
  | cons f s ih =>
    cases fuel with
    | zero => simp at hf
    | succ fuel =>
      have e : file (f :: s) ++ t = render f ++ (file s ++ t) := by simp [file]
      rw [e, walk, step_render f (hs f (by simp))]
      simp only
      rw [ih (fun g hg => hs g (by simp [hg])) fuel (by simpa using hf)]

theorem frames_bound (s : List Frame) : s.length ≤ (file s).length := by
  induction s with
  | nil => simp
  | cons f s ih =>
    have : (file (f :: s)).length = (render f).length + (file s).length := by simp [file]
    rw [this, render_length]
    simp only [List.length_cons]
    omega

/-- The frames of the bytes. A file has fewer frames than bytes, and so its count of bytes is fuel enough. -/
def frames (b : List Nat) : List Frame := walk b.length b

theorem walked (s : List Frame) (hs : ∀ f ∈ s, f.Ok) : frames (file s) = s := by
  have := walk_file s hs [] (by simp [step]) (file s).length (frames_bound s)
  simpa [frames] using this

/-- A push that stopped at any byte leaves every frame before it, and no part of its own. -/
theorem recovered (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (f : Frame) (hf : f.Ok) (m : Nat)
    (hm : m < (render f).length) : frames (file s ++ (render f).take m) = s := by
  apply walk_file s hs _ (step_torn f hf m hm)
  rw [List.length_append]
  exact Nat.le_trans (frames_bound s) (Nat.le_add_right _ _)

theorem file_injective (s t : List Frame) (hs : ∀ f ∈ s, f.Ok) (ht : ∀ f ∈ t, f.Ok) (h : file s = file t) : s = t := by
  rw [← walked s hs, ← walked t ht, h]

/-! ## The top, from the end -/

/-- The top frame of the bytes and the bytes under it, from the last tag alone. -/
def top (b : List Nat) : Option (Frame × List Nat) :=
  let n := un ((b.drop (b.length - 8)))
  if b.length < 32 + n then none
  else
    match step (b.drop (b.length - (32 + n))) with
    | some (f, []) => some (f, b.take (b.length - (32 + n)))
    | _ => none

theorem top_push (b : List Nat) (f : Frame) (h : f.Ok) : top (push b f) = some (f, b) := by
  have hl : (push b f).length = b.length + (32 + f.body.length) := by
    simp [push, render_length]
  have hn : un ((push b f).drop ((push b f).length - 8)) = f.body.length := by
    have e : push b f = (b ++ (tag f ++ (f.body ++ le 8 f.kind))) ++ le 8 f.body.length := by
      simp [push, render, tag]
    have : (push b f).drop ((push b f).length - 8) = le 8 f.body.length := by
      rw [hl, e]
      apply List.drop_left'
      simp [tag_length, le_length]; omega
    rw [this, un_le 8 _ h.2]
  have hd : (push b f).drop ((push b f).length - (32 + f.body.length)) = render f := by
    rw [hl, Nat.add_sub_cancel]; exact List.drop_left' rfl
  have ht : (push b f).take ((push b f).length - (32 + f.body.length)) = b := by
    rw [hl, Nat.add_sub_cancel]; exact push_keeps b f
  have hs : step (render f) = some (f, []) := by simpa using step_render f h []
  unfold top
  simp only [hn, hd, ht, hs]
  rw [ite_eq_right (by rw [hl]; omega)]

/-- A pop cuts the top frame off. A file with no whole frame at its end stays. -/
def pop (b : List Nat) : List Nat :=
  match top b with
  | some (_, r) => r
  | none => b

theorem pop_push (b : List Nat) (f : Frame) (h : f.Ok) : pop (push b f) = b := by simp [pop, top_push b f h]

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
def shard (head : List Nat) (s : List Frame) : List Nat := head ++ file s

/-- The parts of a shard whose head has `n` bytes. -/
def parts (n : Nat) (b : List Nat) : List Frame := frames (b.drop n)

theorem shard_push (head : List Nat) (s : List Frame) (f : Frame) :
    shard head (s ++ [f]) = push (shard head s) f := by simp [shard, file_push, push]

theorem shard_parts (head : List Nat) (s : List Frame) (hs : ∀ f ∈ s, f.Ok) :
    parts head.length (shard head s) = s := by simp [parts, shard, walked s hs]

/-- A push onto a shard that stopped at any byte leaves every part before it. -/
theorem shard_recovered (head : List Nat) (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (f : Frame) (hf : f.Ok) (m : Nat)
    (hm : m < (render f).length) : parts head.length (shard head s ++ (render f).take m) = s := by
  have : (shard head s ++ (render f).take m).drop head.length = file s ++ (render f).take m := by
    rw [shard, List.append_assoc]; exact List.drop_left' rfl
  rw [parts, this, recovered s hs f hf m hm]

/-- A pop gives the shard before the push, its head too. -/
theorem shard_pop (head : List Nat) (s : List Frame) (f : Frame) (hf : f.Ok) :
    pop (shard head (s ++ [f])) = shard head s := by rw [shard_push, pop_push _ f hf]

theorem shard_injective (head : List Nat) (s t : List Frame) (hs : ∀ f ∈ s, f.Ok) (ht : ∀ f ∈ t, f.Ok)
    (h : shard head s = shard head t) : s = t :=
  file_injective s t hs ht (List.append_cancel_left h)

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
theorem latest_recovered (head : List Nat) (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (f : Frame) (hf : f.Ok) (m : Nat)
    (hm : m < (render f).length) : latest (parts head.length (shard head s ++ (render f).take m)) = latest s := by
  rw [shard_recovered head s hs f hf m hm]

/-- A pop of the new construction set puts the one before it in force again. -/
theorem latest_popped (head : List Nat) (s : List Frame) (hs : ∀ f ∈ s, f.Ok) (f : Frame) (hf : f.Ok) :
    latest (parts head.length (pop (shard head (s ++ [f])))) = latest s := by
  rw [shard_pop head s f hf, shard_parts head s hs]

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
