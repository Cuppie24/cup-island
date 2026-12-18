# 228. Interactive Settings in the provider window

**Status** Superseded by 230. Amends 104, 201 and 226.

**Context** The approved page uses CSS transitions, sampled island motion,
a local audio player, SVG outlines and a wallpaper lens. The native provider
layout has no equivalents for several of these controls.

**Decision** Host the page in a WebView2 child of the Settings window. The
host still owns its title bar, placement, preferences, keyboard registrations,
update checks and the decision to enable screen capture. The sidebar theme
button and the title-bar button in other windows share one preference.
Windows have solid backgrounds. The glass controls affect the island.

Load the runtime only when opening Settings. Use resources in the executable
under a single synthetic origin. Block navigation, popups and external
resources. Accept only named provider commands and validated values. Release
links go through the existing host browser action. The demo player and
wallpaper belong to the page. The preview never captures the desktop.

**Consequences** Windows builds fetch the pinned WebView2 SDK. A missing
runtime, failed process or missing first render after five seconds falls
back to the existing native list. Minimizing pauses playback. Closing the
window closes the controller. The bundled recordings add about 4.6 MB.
