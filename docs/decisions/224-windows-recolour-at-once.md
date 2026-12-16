# 224: A window recolours at once

Status: Accepted (amends 150). Needs a run on Windows to see.

**Context.** The user: "on theme change the text color changes with delay.
so at the moment the window is already white but text is white too so
nothing is visible". A window's background follows a theme switch at once
(Mica through DWM, its fill a new brush; decision 150), but its text, icons
and controls are brushes that fade over `recolorDuration` (decisions 051,
102), the island's 0.8 to 4 s. In between, the old theme's ink sat on the
new theme's background.

**Decision.** `refreshWindows` refreshes each window with
`Tokens::recolorFor` set to 0 for that call, so every fade a window's
refresh starts (ink, fills, tracks, toasts, menus) lands at once, with the
background. The island's own recolour keeps its time.

**Consequences.** A window's theme change is one step, both ways. A change
of accent in a window is at once too.
