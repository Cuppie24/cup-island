# 217: ClearType on panels is off again; a window's button labels at its weight

Status: Accepted (reverts 215's ClearType). Its regular button labels are reverted by 219.

**Context.** In 0.16.28 a window's question drew its title and message as
solid bars in the text's colour: 215's ClearType on an opaque backing went
wrong on the real Composition surface (on the CI's WARP device, drawing to a
plain D2D bitmap, it was fine). The user also saw Cancel and Delete as
pixelated: text buttons' labels are drawn in the island's Body style,
semibold (600), on every window, which 214 had left alone.

**Decision.**
- No layer asks for a text backing (`setTextBacking`): the question's and
  toasts' text is grayscale again, with 216's lighter contrast for dark text.
  The backing code stays in `GraphicsDevice::draw` unused, until it's found
  why it filled the text's box.
- `ElementVisuals::setLabelWeight(token)`: a provider's window draws its
  text buttons' labels at `windowBodyFontWeight` (400). Same size as before,
  so a label measured at 600 only gets narrower, never cut.

**Consequences.** Labels on the island keep 600.
