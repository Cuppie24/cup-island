# 184: A wavy bar's ripples run past its knob at their own speed

Status: Superseded by 202 for playback (the ripples stay on the bar again, run past the knob only near its speed). Windows-only code: needs a run on Windows.

**Symptom.** On a long track the wave on media's bar ripples into the knob.
On a short one (a voice message, a clip) it doesn't: the wave keeps its
shape and slides along with the knob, and looks like a still line.

**Cause.** Decision 167 kept the ripples where they are *on the bar*: the
phase shown was the clock less the head's distance from where the wave
rose. That was for a drag, so the wave isn't pulled along with the pointer.
But playback moves the head too, and against the knob the ripples ran at
their own speed (`progressWaveLength` / `progressWavePeriod`, 28 in 1.5 s,
about 19 a second) *less the knob's*. On a long track the knob barely
moves, so nothing showed. On a bar some 340 wide, the knob moves as fast
as the ripples on a track of about 18 s: the ripples stand still against it.
Shorter, they run backwards; at 30 s they crawl at less than half speed.

**Decision.** Only the pointer's moves keep the ripples in place on the
bar; playback's carry them along.
- The phase shown is the clock less `Shift`: how far the pointer has moved
  the head since the wave rose (a drag, a click on the bar, a drag
  cancelled back to playback's place), not the head's live position. So
  against the knob the ripples always run at their own speed, whatever the
  track's length or the playback rate, and while dragged they still stay
  put on the bar.
- `ElementVisuals::scrub` works out each move from where the head was:
  playback's place on the first move, the pointer's after that, and tells
  the wave (`dragWave`). It's set beside the fill's size, in the same frame.
- A drag while the wave is still rising isn't counted: rising, its phase is
  the rise's alone, so it goes with the head, and a shift kept from then
  would jolt it as the rise ends. (Under 167 it did.)
- The head jumping without the pointer (a seek made in the player, the
  app's own report after a seek) takes the line with it, as playback does.

**Consequences.** Nothing changes on a long track. On a short one the
ripples cross the bar faster than they did, by the knob's own speed, so
they run into it as on any other track. With reduced motion the wave stays
still against the knob instead of on the bar. The phase is no longer an
expression of the fill: the wave reads the fill only to hang its line from
the head. Needs a Windows run: a track of 10-20 s should ripple like a long
one, and a drag should still go through ripples that hold their place.
