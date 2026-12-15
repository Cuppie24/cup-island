# 218: A window's text without the island's edge contrast

Status: Accepted (amends 024 and 216). The look on Windows needs a run.

**Context.** The island's grayscale enhanced contrast (`textContrast` 1.5,
decision 024) was tuned for light text on its dark glass. 216 gave dark text
(a light theme's) a softer 0.5, picked by the theme's body colour, so dark
windows still drew with 1.5. The user: "then revert it for windows".

**Decision.** `windowTextContrast` (0.5, unitless, live; was
`darkTextContrast`) for all of a provider's window text, either theme:
`GraphicsDevice::draw(..., windowText)`, set by `ElementVisuals::setWindowText`
on a window's sidebar, page, footer, chrome, question, floating timer and card
menu, by a window's `ToastStack` (not shiny, so not the island's) on each
toast, and by the wheel. The island keeps `textContrast`; dark text anywhere
still takes `windowTextContrast` (216). 215's unused ClearType backing is
removed.

**Consequences.** A dark window's light text is a little lighter at its
edges. If it reads thin, raise `windowTextContrast` toward 1 (Windows' own
grayscale default).
