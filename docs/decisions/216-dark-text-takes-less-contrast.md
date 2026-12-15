# 216: Dark text takes less contrast

Status: Accepted (amends 024). Extended to all window text, and the token renamed `windowTextContrast`, by 218.

**Context.** The user: "on dark theme everything looks great". Only a light
theme's windows read pixelated. Grayscale enhanced contrast (`textContrast`
1.5, decision 024) was tuned for the island: light text on dark glass, which
reads thin and needs its edge pixels darkened. Light windows (decision 150)
drew dark text with the same 1.5, and it pushed every edge pixel toward full
ink: dark text on light already reads heavy, and its edges came out hard and
stepped. The windows' theme arrived on Nov 17 (150), with this setting
unchanged since.

**Decision.** `windowTextContrast` (was `darkTextContrast`) (0.5, unitless, live): the grayscale
contrast for text when the theme's `bodyTextColor` is dark (luminance under
128). `GraphicsDevice::draw` picks it per surface from the tokens in force,
so a light window takes it and the island keeps `textContrast`.

**Consequences.** Light-theme text is a little lighter and softer at its
edges. If it reads too thin, raise `windowTextContrast` (was `darkTextContrast`) toward 1 (Windows'
own grayscale default).
