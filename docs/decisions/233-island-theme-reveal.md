# 233. Reveal the island palette from its theme switch

**Status** Accepted. Amends the theme-switch behaviour in [171](171-recolours-ease-off-the-mark.md).

**Context**

A change from Midnight to Paper used the album fade duration, two seconds by
default. Even perfectly synchronized RGB fades make the light text and dark
background meet at almost the same grey. Some labels also repaint in a single
frame. Both effects make a direct switch hard to read.

**Decision**

Use a circular reveal for a change of island theme. Start at the centre of
the sun or moon button wherever the tab row sits. When the button is absent,
start at the centre of the visible island. The desktop and Settings preview
share the geometry calculation, `islandThemeDurationMs` (480 ms, half the
speed of the 240 ms prototype) and `islandThemeEase` ([0.2, 0, 0.2, 1]).

The desktop draws the outgoing palette once on the existing graphics device.
Windows Composition exposes the live palette inside the circle and cuts the
same area out of the outgoing layer. The cutout keeps old text from showing
through translucent glass. The Settings preview includes an opaque wallpaper,
so it only needs one clip over the previous image and playback strip.
That clip covers the full preview, including the wallpaper, before the old
image is removed. The parent grid rounds the combined layers once. Resizing
retires the old image and clip together.

**Consequences**

A theme switch briefly needs a second set of visuals. A new switch retires
the previous layer. Its completion callback can only clear its own clip.
Reduced motion skips the reveal. Album changes keep their chosen fade speed,
and the Settings window's title-bar reveal keeps its separate timing.
