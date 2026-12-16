# 220: One-colour text is painted in its own shade, not white

Status: Accepted (amends 102; explains 195, 212, 214, 216-219). The look on Windows needs a run.

**Context.** Since 102, a one-colour text or glyph is painted white into its
surface and coloured by a brush through a mask, so a recolour fades. But
DirectWrite shapes a glyph's edge pixels for the colour it draws (its gamma
and contrast correction): white text gets fuller edges, right on a dark
background. A light theme tints those pixels dark, and its text came out
14-20% heavier than dark text should be: filled counters, hard edges,
"pixelated", worse with weight. Measured on Windows (branch `text-lab`), ink
per line, light theme, title 700 / body 600 / caption 600:

| | white, tinted (was) | own shade | Chromium |
|---|---|---|---|
| title | 237k | 204k | 210k |
| body | 219k | 183k | 182k |
| caption | 147k | 130k | 126k |

Grayscale contrast does nothing to white text (0.5 and 1.5 render the same
pixels), so 216 and 218 changed nothing on these surfaces; only the lighter
weights of 214 and 217 hid it, and 219 brought it back. The earlier lab
renders drew dark ink directly, so they never showed the app's own path.
Dark themes were right all along: their ink is white.

**Decision.** `ElementVisuals::paint` paints a one-colour item in its ink's
own RGB, opaque; the mask brush still takes only the alpha, so 102's fade is
unchanged. When a recolour flips the ink between dark and light (a theme
change), `fadeInk` repaints. `windowTextContrast` (218) now does act on a
light theme's text.

**Consequences.** Light-theme text matches what Chromium and Windows' own
apps draw at the same weight. A recolour within the same shade (hover) keeps
its pixels: the edge difference there is too small to see.
