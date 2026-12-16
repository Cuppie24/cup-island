# 223: A heavier icon stays inside its surface

Status: Accepted (amends 222). The look on Windows needs a run.

**Context.** On 0.16.35 the user: "icons look clear now. some icons are
cropped", with the sidebar's palette cut flat along its top. An icon's
surface is its box, and a glyph's ink can fill it (16 px of ink in a 16 px
box). 222's stroke adds `windowIconEmbolden` of the size on every side, and
its origin is rounded to a whole pixel, up to half a pixel off where the ink
was centred: together the icon reached past the surface's edge.

**Decision.** `paintHeavyIcon` takes the surface's size and measures the
stroked outline (`GetWidenedBounds`). Ink past an edge is moved back in by
whole pixels, so its lines stay on the grid; if a whole pixel would push the
other side out it is centred exactly; and only if the stroked icon is bigger
than the surface is it shrunk to fit (about 2% for a full-box glyph).

**Consequences.** No heavy icon is cut by its box. A glyph that fills its
box is drawn a hair smaller than the font's size.
