# 209: The timer page grows with its window, as one composition in its middle

Status: Accepted. Layout tested on Linux; the scaled drawing (text, ring,
steps) needs a run on Windows.

**Context.** Decision 206 copied board "1 · Ring" at its own sizes and spread
its rows down the pane. Maximized on a 1440p screen, the 264 px ring sat at
the top, the steps floated mid-page and the controls far below, with most of
the window empty.

**Decision.**
- **One composition.** The ring, the steps and the controls are a column
  `windowStageGap` (32) apart, centred in the pane both ways. The board's
  room for its "Tab mark slide" chip is gone (`windowStageFoot`): with
  nothing there, it only pushed the column off centre. A pane too short for
  the column puts it at the top padding, and the page scrolls.
- **It grows as one.** `stageScale` is how many times
  `windowStageReference` (560 × 480) fits in the pane less its padding, in
  eighths, from 1 up to `windowStageMaxScale` (2). An ordinary window keeps
  the board's sizes. The ring, its text, the steps, the buttons and their
  glyphs, the gap between the controls and the gaps between the rows are all
  multiplied by it, so the board's proportions hold. Maximized at
  2560 × 1382, it's 2: a 528 px ring.
- **Items carry their scale.** `Dial::scale` and `Steps::scale` (a button
  already has `size` and `glyphSize`), and `Row::gap` for the controls'
  spacing. They're drawn at their 1× layout under a Direct2D scale
  transform, so the text stays vector-sharp and in proportion, and the
  ring's stroke is `windowDialThickness` times the scale.
- **Steps, not every pixel.** Snapping to eighths means a resize drag passes
  through a few sizes, not hundreds. A change of scale alone rebuilds an item
  in place, as a resize does, without fading it in again
  (`rescaledOnly`, element_visuals).

**Consequences.** Only the timer page has a stage, so nothing else changes.
The reference room and the cap are tokens and can be tuned live in
tokens.json.
