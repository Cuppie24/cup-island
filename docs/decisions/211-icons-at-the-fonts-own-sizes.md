# 211: Icons are drawn at the icon font's own sizes, on whole pixels

Status: Accepted. Needs a run on Windows to see.

**Context.** The Productivity sidebar's icons (Tasks, Timer, Statistics) and
its toggle looked pixelated, most of all dark on a light theme. Icons are
Segoe Fluent Icons glyphs, drawn at `iconSize` after `islandScale` and the
display scale: 18 × 0.85 = 15.3 px at 100%. The font is drawn on a 4 px grid
(16, 20, 24...). Between those sizes its one-pixel strokes fall across two
pixel rows, and grayscale antialiasing (decision 154) turns them into steps.
The glyph's origin was fractional too, as were the sidebar's icon boxes
since decision 206 gave each icon a box of its own.

**Decision.**
- A font icon is drawn at the nearest multiple of 4 (15.3 → 16, 19.1 → 20,
  23 → 24), or the largest one that fits its box. The exceptions are the
  emoji, sizes under 12, and `precise` glyphs centred on a button's circle,
  which keep their exact size and place.
- Its origin is rounded to whole pixels.
- The sidebar's icon boxes, entries' names and toggle sit on whole pixels.

**Amended (0.16.25).** Snapping every icon made the island's own smaller
(20 × 0.85 = 17 px became 16). Now only Productivity's sidebar asks for it:
its page icons (`Icon::designSize`) and its toggle (`Button::iconInk`).
Every other icon is drawn at its own size again, only its origin rounded to
whole pixels.

**Consequences.** Only the sidebar's icons change size, by under 2 px
toward their design size. Solid glyphs (decision 206) are paths and are left
as they are.
