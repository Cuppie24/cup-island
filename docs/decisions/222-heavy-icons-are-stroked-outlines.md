# 222: A heavier icon is its outline, stroked

Status: Accepted (amends 221). The look on Windows needs a run.

**Context.** 221 made a window's icons heavier by drawing the glyph four
more times, a fraction of a pixel to each side. The user, on 0.16.34: "now
icons are pixelated". Rendered on Windows (branch `text-lab`): every copy
adds its own antialiased edge, the edges pile up toward full ink, and curves
come out stepped; at 0.02 the lines also reached two to three pixels and
closed the icons' details (the bin's bars, the palette's dots).

**Decision.** `paintHeavyIcon` (platform/icon_outline): the glyph's outline
from the font (`GetGlyphRunOutline`), filled and stroked once, the stroke
2 x `windowIconEmbolden` x the icon's size, so a line still grows by
`windowIconEmbolden` of the size on each side. Geometry is antialiased once,
both ways. `windowIconEmbolden` goes from 0.02 to 0.01 (0.16 px a side at
16 px): the weight that kept details open in the lab. If the outline can't
be had, the glyph is drawn as text, at the font's weight.

**Consequences.** A window's icons are a little heavier than the font's,
with smooth curves. The checkbox (`windowCheckboxStroke`) is unchanged.
