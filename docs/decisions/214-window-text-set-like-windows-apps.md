# 214: A window's text is set like Windows' own apps

Status: Superseded by 219: the weights and body size are back; the cause was the edge contrast (218).

**Context.** Window text still looked pixelated after 195 (bold captions) and
212 (bigger captions). The user asked whether apps on Mica all have blurred
text. They don't, and the difference isn't Mica:
- Windows' own Mica apps (Settings, WinUI) also draw text with grayscale
  smoothing: their text lives in Composition surfaces too, so no ClearType.
- They set it at 14 px Regular for body and 12 px Regular for captions,
  semibold only for titles, at Windows' usual grayscale contrast.
- We set window text semibold (600) and titles bold (700) at 12-15 px.
  On a real Windows machine (a CI lab: the app's DirectWrite settings on a
  transparent surface, composited) that reproduces the user's screenshot
  pixel for pixel in size, and the heavy strokes are what read blocky. The
  same settings at Regular weight read clean, close to ClearType.
- `islandScale` resamples nothing: it only scales the sizes (16 × 0.85 =
  13.6 px), which DirectWrite draws at that size directly.

**Decision.** Window text styles take Windows' weights: `windowBodyFontWeight`
and `windowCaptionFontWeight` 400, `windowTitleFontWeight` 600.
`windowBodyFontSize` 16.5, so body text is 14 px at 100% like Windows'.
Captions stay 15 (~12.75 px, the Text cut, 212). The island keeps its
heavier weights: light text on its dark glass reads thinner (024).

(Not chosen yet: ClearType where the background is solid, such as dialogs
and toasts. It needs the colour under the text drawn into the same surface.)

**Consequences.** Window text is lighter and a touch wider; it's measured
with DirectWrite, so rows fit as before. All live in `assets/tokens.json`.
