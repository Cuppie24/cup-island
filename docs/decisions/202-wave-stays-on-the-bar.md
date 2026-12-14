# 202: A wavy bar's ripples stay on the bar as its knob plays through them

Status: Accepted (supersedes 184's playback rule; amends 167). Windows-only
code: needs a run on Windows.

**Symptom.** On short media (a clip of a few seconds) the wave on media's
bar doesn't wave: it slides along with the knob, as if dragged by it.

**Cause.** Decision 184 hung the ripples from the head: their phase was the
clock alone, in the head's own coordinates, so on the bar they ran at their
own speed (`progressWaveLength` / `progressWavePeriod`, about 19 a second)
*plus the knob's*. On a long track the knob barely moves. On a 5 s clip on a
bar some 340 wide it moves about 68 a second, and the whole line goes with it
at nearly 90: the eye sees the wave carried along, not rippling. 167 had the
opposite trouble: ripples held on the bar stood still against a knob moving
as fast as they run (a track of some 18 s), and the line looked rigid.

**Decision.** The ripples stay on the bar and run along it at their own
speed, whatever the knob does; the knob, played or dragged, goes through
them, and only the straightening into it follows it. Except near that one
speed: when the knob moves within `progressWaveSlip` (0.5) of the ripples'
speed, they take some of its travel, so they run past it at half their
speed, ahead of it if it's slower, behind it if faster. On the bar they then
run at between half and one and a half times their own speed, and they
never stand still against the knob. At the edges of that band the two rules
agree, so a track a little on either side looks the same.
- In core: `knobSpeed` (the bar over the track's time, at its rate) and
  `wavePull` (how much of the head's travel the phase takes: -1 outside the
  band, so the ripples hold their place on the bar). Tested on Linux.
- The phase shown is `Clock + (Pull * head - Shift) / length`, the head the
  fill's live width, read by the expression. `Shift` cancels `Pull * head`
  where the clock starts, so the ripples start from where rising left them,
  and takes up any change of `Pull` (a new rate, another width) or a drag, so
  the phase never jumps.
- A drag moves the head; `Shift` follows so that on the bar the ripples stay
  where they are, as before. While rising, the phase is the rise's alone.
- A seek made in the player jumps the head: outside the band the ripples
  stay where they are on the bar and the straightening jumps with it.
- With reduced motion the ripples don't run: the wave stays still on the bar
  and the knob goes through it (184: still against the knob).

**Consequences.** A long track looks as it did (the knob barely moves
either way). A short clip's wave ripples in place while the knob sweeps
through it; against the knob the ripples now run back out of it. Needs a
Windows run: a 3-5 s clip and a 15-20 s one should ripple in place, a long
song as before, and a drag should still go through ripples that hold still.
