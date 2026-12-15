# 212: The timer page's time rolls, as the island's does

Status: Superseded by 219 (sizes back to 14 and its weights restored); window toasts stay in WindowCaption.

**Context.** The island's timer card rolls its digits: a changed one drops
out below as the new one falls in from above (RollingText, decision 107).
The timer page's ring (decision 206) painted its time onto the dial's
surface with the heading and label, so it changed in place with no motion.
That was an oversight in 206: it took the dial's existing drawing path
instead of the component the app already had for a ticking time.

**Decision.**
- A large Dial's time is a RollingText of its own, laid over the dial where
  paintDial leaves room for it (`dialTimeFrame`). The dial's surface keeps
  only the heading and label.
- Its text (`dialTime`) is WindowHero, its colon quiet, set as tight as
  before (`windowHeroTightening`, now applied to the characters' places
  too), and grown with the page by `Text::scale` (decision 209). The text's
  font size is multiplied rather than the visual stretched, so it stays
  sharp.
- `Text::scale` is set by the host only. Core never lays text out with it.

**Consequences.** A dial grown or shrunk by a resize builds its rolling time
afresh, in place (rescaledOnly, decision 209).
