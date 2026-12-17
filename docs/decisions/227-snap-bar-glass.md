# 227. Soften glass changes during a window drag

Status: Accepted

**Context.** Dragging a window through the render layer can make the pill's
blur flash, even far to its left or right. Turning off the Windows 11
top-edge Snap bar stopped it in the reported case. The compositor supplies
the host backdrop and the app cannot read its pixels back. The exact
interaction between the Snap overlay and the backdrop remains unverified.

**Decision.** On Windows 11 22H2 or later, check the master arrangement
switch and Explorer's EnableSnapBar at the start of a system move or resize.
With glass and both switches on, sample bounds during the gesture. Wait for
a move with unchanged dimensions overlapping the render layer to avoid
tinting on a resize. Once triggered, keep the tint until release or cancel.

Composition fades an extra 32% of the remaining transparency into the
island's current colour over 120 ms. After release, hold for 100 ms and
ease back over 250 ms. The ordinary tint stays live underneath, so changing
transparency or a cover mid-drag still gives the right colour on release.

**Consequences.** No Windows preference changes, additional screen capture
or idle polling. A drag across the render area can tint the island even if
Snap never appears. A brief flash may still precede the first movement
sample. On Windows, compare dragging across the top centre and both
corners with the Snap bar on and off, resizing, cancelling with Escape,
and starting a second drag during the fade. Check the pill and split
bubble restore their previous transparency.
