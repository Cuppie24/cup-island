# 221: A window's icons and checkboxes are heavier

Status: Accepted; how an icon is made heavier was replaced by 222.

**Context.** With a window's labels semibold again (219), the user: "Icons
have less weight than their labels. The same with checkboxes." Every icon is
a Segoe Fluent Icons glyph, and that font has one weight: a one-pixel line at
16 px. Two accidents used to hide it: icons and the checkbox glyph sat off
the pixel grid, their lines smeared to about two pixels, until 211 and 215
made them crisp. Offered the choice, the user picked heavier icons over
regular labels.

**Decision.**
- `windowIconEmbolden` (0.02, unitless, live): a window's font icon is drawn
  again that share of its size (0.3 px at 16) to the left, right, top and
  bottom, so its lines grow by that much either way. Not under 12 px (the
  title bar's glyphs), not emoji, not the drawn solid shapes (206).
- `windowCheckboxStroke` (1.5, unitless, live): the drawn checkbox's border
  in pixels at 16 px, its tick 1.25 times that.
- `setIconWeight` in element_painting carries both for the glyphs painted
  next; `ElementVisuals::paint` sets it from `setWindowText` (218), so the
  island's icons keep the font's own weight.

**Consequences.** Sidebar icons, task checkboxes, plus, chevrons, delete,
"..." and Settings' row buttons read nearer their labels. Tune both tokens
live; 0 and 1 give the font's own.
