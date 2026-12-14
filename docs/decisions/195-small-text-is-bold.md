# 195: Small text is bold

Status: Accepted (amends 024). Tokens only; the look on Windows needs a run.

**Context.** Small grey text in the windows looked pixelated: a page's
subtitle ("Which version this is, and newer ones."), "Add task", "New group",
a toast's "Task deleted". Body text beside it ("Task 1") looked fine.
The user's screenshots, read pixel by pixel at 100% scaling, show why:
- Every caption style ends up at about 11 to 12 px on screen
  (`windowCaptionFontSize` 14 and `captionFontSize` 13, times `islandScale`
  0.85). At semibold (600) a vertical stem there is about 1.5 px wide.
- Text is grayscale-antialiased (our surfaces are transparent, so no
  ClearType: decision 024) and placed with sub-pixel precision across the
  line (NATURAL_SYMMETRIC, decision 154). A 1.5 px stem that starts between
  pixels covers two columns at 70% and 85%, and not one at full ink. In
  "Add task" the d's and k's stems are split like that and the t's is not,
  so the line reads uneven and smudged: "pixelated".
- Body text (13.6 px at 600) has stems of about 1.85 px: every stem keeps
  at least one column at full ink wherever it starts, so it reads crisp.

**Decision.** `captionFontWeight` and `windowCaptionFontWeight` go from
600 to 700, Segoe UI Variable's heaviest. That makes a caption's stems about
as wide as body text's, so they keep a full column too. Caption text stays
set apart by its size and its quiet colour (`captionTextColor`), as body and
title already are by size more than weight.
- `captionFontWeight` is the island's caption too (and `ResultDetail`'s):
  the same sizes, so the same flaw, on the island's dark glass as well.
- Both are tokens, live in `assets/tokens.json`: 650 is the step back if
  700 reads too heavy.

(Not chosen: GDI_NATURAL for small text. It snaps stems to whole pixels,
but smooths horizontally only, which is the stair-stepped "s" decision 154
removed. ClearType: needs an opaque surface, and window pages are Mica.
Unhinted outlines: decision 154 found them blurry at these sizes. Lighter
captions: a 1 px stem is either crisp or two 50% columns, worse on average.)

**Consequences.**
- Captions measure a little wider; layouts measure text with DirectWrite,
  so rows still fit and "…" still cuts what doesn't.
- On Windows 10 (decision 015) Segoe UI has a Bold at 700, so the look is
  the same there.
