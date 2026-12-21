# 226: Island theme and App theme

Status: Accepted (amends 104, 150). Core and Settings tested; the look needs a Windows run.

**Context.** Appearance had one list for both the island and the windows:
Theme, Window theme, Glass, Music colours. The windows' look hung on the
island's: "Window theme" could be "Like the island", "Glass for windows" was
a switch on the island's Glass page that only worked while the island's
glass was on, and both shared one Transparency. The user: "instead of
combining island and windows themes in one menu separate them into island
theme and app theme. both of them has glass, theme etc."; and, for the
windows, "add modern dark ... right now there's only pitch black midnight".

**Decision.**
- **Settings**: Appearance has two headed groups. **Island theme**: Theme,
  Glass (off, frosted, liquid; transparency), Music colours. **App theme**:
  Theme (System | Manual, the themes listed while it's Manual), Glass (a
  switch and its own transparency). Each row opens a page as before; the
  pages are titled "Island theme", "Island glass", "App theme", "App glass".
- **Neither follows the other.** "Like the island" is gone from the app
  theme, and the windows' glass no longer needs the island's. Music colours
  are the island's only: windows never take a cover's colours now.
- **Stored** under `appglass` and `apptransparency`, beside the island's
  `glass` and `transparency`; `windowtheme` is `system` or `manual`.
- **What was saved carries over**, once, at the first start: no `appglass`
  yet is on where `glass` and `glasswindows` both were; no `apptransparency`
  is the island's; `windowtheme` empty or `island` is `manual` at the theme
  once picked for windows, else at the island's theme. All saved at once, so
  the island's next change isn't theirs. `glasswindows` is only read.
- **Drawing**: `live_tokens` always keeps the windows' own set: the file's,
  the app theme's colours (the island's theme while System finds none), the
  windows' glass and transparency, no cover colours and not the island's
  morph time. As glass, a window is still Mica (decision 155) under its fill,
  and solid in a light theme, as the island is.
- **Graphite**, a second neutral dark theme: `[32, 32, 32]`, the grey of
  Windows 11's own dark apps, under Midnight's inks. In the one list of
  themes, so the island can take it too, and listed first (the user: "it
  should come first"). So it's what System picks for the windows in dark
  mode. The island's default stays Midnight: with nothing saved, or a saved
  theme that's gone, the island takes the theme that is the colours as
  written, wherever it's listed, so an island never picked for stays black.
  Current Settings omits Graphite from island theme choices. The palette
  still resolves for app windows and previously saved island picks.
- "App glass" is announced as new (decision 048) under its own id, `appglass`.

**Consequences.** `tests/window_theme_tests.cpp`, `tests/settings_new_tests.cpp`.
A window recolours at once and the island keeps its fade (decisions 224,
102): unchanged. Someone whose windows followed the island's theme now
changes two rows to change both. Tune Graphite in `assets/tokens.json`
(live): `islandColor`, `islandHighlightColor`, `glassLuminosityColor`.
