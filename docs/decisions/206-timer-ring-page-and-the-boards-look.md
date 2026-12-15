# 206: The timer page is the board's ring, the pill and sidebar copy their boards, and the sidebar slides

Status: Accepted. Layout and the provider tested on Linux; the solid glyphs,
the hero's tracking, the pill's shadow and the sidebar's slide need a run on
Windows.

**Context.** Decision 202 shipped the sidebar and the floating pill, but they
didn't look like their boards on the project canvas (ProdSidebarOpen,
ProdSidebarClosed, ProdFloatPill): outline glyphs where the board has filled
ones, a 44 px ⏸ where the board has three equal 32 px buttons, the time in
the body style, the toggle and the entries spaced differently. The timer page
kept the old header until its design was picked; the pick is board
"1 · Ring" (ProdTimerRing). People also asked for the sidebar's toggle to
animate and for Tasks to come first.

(The column's spacing and its foot room were replaced by decision 209: the page now grows with its window, centred.)

**Decision.**
- **Tasks first.** The pages are Tasks, Timer, Statistics, Settings (at the
  foot), and the window opens on Tasks.
- **The timer page is the board's ring** (`WindowPage::stage`,
  `core/window_stage`): one column, centred across the pane, its rows spread
  evenly down it: a large `Dial` (`windowDialSize` 264 across, its ring
  `windowDialThickness` 8) with the phase over the time (WindowCaption, in
  the accent), the time (WindowHero, 64/800, letters `windowHeroTightening`
  closer) and "Round 1 of 4" under it; the phase steps; then stop, ▶/⏸ and
  skip, `windowStageButtonSize` (40) and `windowStagePrimarySize` (56), the
  row's loose gap (24) apart. `windowStageFoot` (36) is left under the last
  row where the board has its "Tab mark slide" chip, which isn't built, so
  the rest sits where the board has it. Too short a pane: rows are
  `sectionGap` apart and the page scrolls.
- **Solid glyphs** (`Glyph::StopSolid`, `PauseSolid`, `PlaySolid`,
  `NextSolid`): the board's SVG shapes, drawn as Direct2D paths in a 24-unit
  box scaled to the glyph's size, not Segoe Fluent Icons' outlines. Buttons
  may now set their own `size` and `glyphSize`.
- **The pill copies ProdFloatPill**: the time in WindowDigits (17/700, tabular),
  three equal `smallButtonSize` (32) buttons with solid glyphs (13, the
  primary's 14), a faint divider (`windowFloatDividerColor`), its edge
  `windowFloatEdgeColor` and its shadow `windowFloatShadowBlur` (16) wide
  (`ToastLayer::setFloating`).
- **The sidebar copies its boards**: the toggle is a slot of its own
  (`side.toggle`), `windowHeadingToggleNudge` (1) below the heading's middle as
  on the board; an entry's icon is `windowNavPadding` (12) in and its name
  `windowNavGap` (12) after it, each its own slot, so the icons stay put and
  the names fade as it collapses. `core/window_sidebar` holds it now.
- **The sidebar slides** over `windowSidebarDuration` (300 ms) on
  `morphEase`: its items glide (the toggle from the heading's right to the
  rail's middle) and the heading and names fade; the pane and its background
  slide and stretch with it (`slideFrame`, both ends given, decision 008),
  the page laid out for its new width at once and carried by the pane:
  nothing on it glides or fades on its own (gliding, as 202 had it, a card's
  "…" and handle flew across while its background took its new width at
  once, which looked like their animation replaying); the picked
  entry's highlight is one kept shape (`NavPick`) that stretches from one
  width to the other. The pane's frame is set only when it changes, so a
  timer's tick mid-slide doesn't cut it short.

**What doesn't match the boards exactly.**
- Colours and glass are the app theme's (Mica under islandColor,
  windowPaneColor), not the boards' flat #000 and #080808.
- Text is DirectWrite's, so letter shapes and anti-aliasing differ a little
  from the browser's.
- A Composition DropShadow isn't CSS's box-shadow: its blur is a radius, not
  a spread, and its colour is the toast's (0.55 black, not 0.6).
- The board's "Tab mark slide" chip isn't built.

**Consequences.** Each new size is a token. A page's `stage` replaces its
header, title and sections; only the timer has one.
