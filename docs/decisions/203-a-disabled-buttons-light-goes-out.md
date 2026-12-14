# 203: A disabled button's light goes out

Status: Accepted; built, not yet run on Windows (amends 165, 175)

**Context.** A disabled control on the glass (media's skips with nowhere to
go, ▶ with nothing to play, the lyrics toggle for a song without lyrics)
dimmed only its glyph, to `buttonDisabledColor`. Its shiny edge, the
hairline that makes a control read as a pressable piece of glass, stayed
lit, so at a glance it looked as ready as the enabled ones beside it. The
user compared options on a design canvas and picked "the light goes out".

**Decision.** A disabled button has no shiny edge: `buttonShines` is
false for it, whatever its fill or ring (`core/liquid_glass.h`). Its glass
stays as it is and its glyph stays at `buttonDisabledColor` (30%). The
edge isn't removed, only faded to nothing, so it fades back in when the
button is enabled again (a skip that becomes possible). Hover and press
were already off for it: `hitTest` skips a disabled button, and only a hit
lights or squashes.

**Consequences.** Every button drawn by `ElementVisuals` follows: the
island's media controls, the toasts' buttons, and a window's buttons and pills (decision 202).
No new token: the edge is on or off. Tested in `tests/motion_tests.cpp`.
