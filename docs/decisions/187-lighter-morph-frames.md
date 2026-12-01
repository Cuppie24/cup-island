# 187: Less to do on each frame of a morph

Status: Accepted; built, not yet run on Windows (amends 097). The cause of
the stutter is not proven: see "Still open".

**Symptom.** The user, on the frosted glass: the island stutters as it
grows and shrinks; maybe it always did.

**Checked, and not it** (read from the code; nothing here was measured).
- The spring: `core/motion` is tested, its 24 keyframes stay within a few
  pixels of the curve, and Size and Offset start in one commit with one
  timing.
- A morph restarted in flight (decision 008): every scene applied again
  with nothing changed (a tick, a pointer move, a provider's update) leaves
  Size, Offset, the ears, the marks, the badges and the lists alone.
- Hooks answering the click window's moves: the fullscreen watcher skips
  our own process.
- Liquid glass's capture (decision 186): not running on the frosted glass.

**What a morph is, in frames.** The spring is front-loaded on purpose
(decision 080: half the way in ~15% of the time). At 60 Hz the pill opening
into a card is 22 frames, half of its travel in the first 4, its bottom
edge moving 30 to 40 px a frame; closing, 18 frames and about 30 px. One
frame the compositor misses there is a jump of 70 px. So what matters is
everything that happens in those first frames, in Windows' compositor and
in the app.

**Found: the compositor's work per frame.** As the shape changes, every
frame of a morph draws anew, each at a new size: the twin's snapshot
(decision 018), the shadow blurred from it, the glass cut by it (a blend
over Windows' blurred desktop, then the cut: two effect brushes, decision
100), and the twin's layer (decision 097). The layer was sized from the
parent's corner to the twin's far corner, and the parent is as wide as the
monitor (decision 026): for an island in the middle of a 2560 px screen,
some 1600 px wide to hold a 400 px twin.

**Found: the app's work per frame.** The click window follows the morph
with a `SetWindowPos` a frame (decision 001), and Windows answers each with
a mouse move at the same point when the pointer is over it, as it is after
the click that started the morph. Each ran a whole `dispatch`: reduce,
layout, `apply`, a queued pass over every content visual, the timer armed
again. Nothing came of any of them, 60 times a second, on the thread that
is building the new card's content just then.

**Decision.**
- **The twin's layer is the twin's size** (`Blob::placeTwin`): 2 px to
  spare all round, its corner on whole pixels, the twin inside it by the
  rest, so each of its pixels is where it was. If Windows refuses the
  expressions, logged, and the layer is as 097 had it.
- **A repeated move is not the pointer in use** (`onPointerMoved`): hover
  is looked at again (what's under a still pointer may have changed), and
  nothing is dispatched. So it no longer puts off the idle timeout either:
  a card opened under a still pointer counts from its opening, not from
  the end of its morph.

**Still open.** Neither change is known to be the stutter. What would tell,
on Windows, in a minute each:
1. Settings → Glass → Off. Smooth now: it's the glass's effect being
   resized every frame, and the next step is to stop resizing it (a glass
   and a snapshot of one fixed size for the length of a morph, only the
   cut changing).
2. `morphSpringSettle` 4 (tokens.json, live). Smooth now: no frame is
   missed; it's the speed, too few frames for the distance at this
   refresh rate, and a matter of tuning.
3. A Debug build's console during an open: `content took N ms` over ~30
   says the card's content is drawn while the morph is at its fastest.
