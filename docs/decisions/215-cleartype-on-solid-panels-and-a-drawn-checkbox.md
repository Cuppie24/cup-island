# 215: ClearType on solid panels; a task's box drawn on whole pixels

Status: Accepted; its ClearType half reverted by 217 (it drew text as solid bars). The checkbox stays.

**Context.** After 214 (window text at Windows' own weights) the user still
saw a window's question ("Delete "Tasks"?") as pixelated, and a task's box
with its left and top sides thicker than its right and bottom.
- Text: on a Windows runner, the app's own text settings drawn as the app
  draws them (transparent surface, composited) match the user's screenshots;
  the same text with ClearType matches the other apps on their screen. Our
  surfaces are transparent, so text is grayscale (024). ClearType needs
  opaque pixels under the text.
- The box is Segoe Fluent Icons' Checkbox glyph at 18 × 0.85 = 15.3 px, off
  the font's 4 px grid (211): its one-pixel sides land across two pixels,
  dark on one side and split on the other.

**Decision.**
- `GraphicsDevice::draw(…, backing)`: given an opaque colour, the surface is
  filled with it and its text drawn with ClearType and the user's own
  ClearType settings (gamma, contrast, level, pixel layout), as Windows'
  apps draw theirs.
- `ElementVisuals::setTextBacking(token)`: a layer whose text all sits on
  one opaque colour asks for it. A window's question (its panel,
  `islandHighlightColor`) and toasts (their pill, the same) do. Only `Text`
  items: a button's surface sits over its own hover shape, which a filled
  surface would hide.
- A page's text stays grayscale: it sits on Mica and on see-through fills,
  so the colour under it isn't known.
- A task's box (`Glyph::Unchecked`, `Checked`) is drawn as a rounded square
  with a one-pixel stroke on whole pixels, and its tick as two lines, instead
  of the font's glyph.

**Consequences.** A theme change fades the pill's colour while the text's
backing changes at once: a moment's edge around the text, then it matches.
