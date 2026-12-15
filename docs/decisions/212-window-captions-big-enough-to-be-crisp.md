# 212: A window's captions are big enough to be crisp

Status: Superseded by 219 (sizes back to 14 and its weights restored); window toasts stay in WindowCaption.

**Context.** Decision 195 made captions bold (700) so their ~1.5 px stems
wouldn't split across two grey pixels. On a Full HD monitor at 100% the
user still called a dialog's message pixelated ("Reset statistics?"). Its
pixels show why bold didn't help: at ~11.9 px (`windowCaptionFontSize` 14
× `islandScale` 0.85) the x-height is 6 pixel rows, and bold strokes fill
the counters of "a", "e", "s" into blobs. Grayscale antialiasing (no
ClearType on transparent surfaces, 024) has too few pixels to draw a
letter that small cleanly, at any weight. Window body text (~13.6 px,
600) reads crisp to the user.

**Decision.**
- `windowCaptionFontSize` 14 → 15: ~12.75 px at 100%, past the 12.5 px
  line where Segoe UI Variable's Text cut takes over from Small (024), with
  a 7-row x-height. Caption stays a step under body (16) and quiet in
  colour. Pages' subtitles, settings' values, a dialog's message,
  "Add task" and "New group" all take it.
- Weights back to 600 (`captionFontWeight`, `windowCaptionFontWeight`):
  bold at this size was the blobs.
- A window's toasts use `WindowCaption`, not the island's `Caption`
  (~11 px): `placeToasts(…, style)`.
- The island's own captions are as they were before 195.

(Not chosen: ClearType. It needs an opaque surface under the text, and a
window's text sits on Mica, cards and hover fills drawn on other visuals.)

**Consequences.** Captions in windows are a little wider; text is measured
with DirectWrite, so rows wrap or cut with "…" as before. Live in
`assets/tokens.json`: 14.5 is the step back.
