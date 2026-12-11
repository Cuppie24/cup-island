# Architecture

How the code is organised and why. For *what* the app does, see
[docs/technical-requirements.md](docs/technical-requirements.md) (TR) and
[docs/provider-platform-spec.md](docs/provider-platform-spec.md) (PS).

## The one idea

**A pure core, and a thin Windows shell around it.**

```
 window messages,           ┌──────────── core/ (pure C++) ─────────────┐
 providers, timers  ──────► │ Event ─► reduce() ─► IslandState          │
                            │                       │                   │
                            │                       ▼                   │
                            │                    layout() ─► Scene ─────┼──► platform/ renderer
                            │                    hitTest(Scene, click) ─┼──► provider.onAction
                            │                    nextDeadline() ────────┼──► one-shot timer
                            └───────────────────────────────────────────┘
```

- **`core/` decides.** It holds every rule: which mode the island is in, which
  alert shows, what's ranked first, what size the pill should be. It has no
  Windows headers, no I/O, no threads and no clock reads (time is passed in).
  That means it builds and tests on any OS. Its one piece of global state is
  the active `tokens()`, which only the tokens.json reload writes.
- **`platform/` executes.** It turns window messages into core `Event`s and
  `Scene`s into Composition properties. It never decides *what* to show.
- **`app/` wires.** `main.cpp` owns the state and runs the loop:
  `event → reduce → layout → renderer`.

So "why did X happen?" is always answered in `core/`, by a scenario test.

## Layout

```
src/core/       pure logic: island.h (state machine), alert_queue.h, content.h (what providers show), layout.h, dialog.h + toast.h (a card's question and note, decisions 020, 071)
                (+ slot_layout.h), split.h, tabs.h (the page row: providers' icons, panels' buttons; decisions 165, 170), hit_test.h, provider.h (Provider/Host API), commands.h (providers' commands: who published what, when one may run, decision 160),
                lift.h + placement.h (moving the island along the top edge, decision 026, and onto another monitor, decision 178),
                keyboard.h (arrow, Tab and digit focus, decisions 031, 033) + shortcuts.h (the shortcut table, decision 031)
                + double_tap.h (Double Ctrl, decision 079),
                badges.h (where notification dots go, decision 038),
                cover_palette.h + island_tint.h (the island in the playing cover's colours, decision 051; as glass, Midnight with a glow from below, decision 090),
                tokens.h (+ tokens_json.h, json_reader.h), easing.h, motion.h (the morph's spring, fling, stagger, decision 080),
                open_windows.h (providers' own windows: which are open, when one may open, decision 104) + window_content.h (what's in one)
                + window_placement.h (where one opens) + window_layout.h (one laid out: title bar, sidebar or rail, page; what a click means)
                + window_page.h (a page: its header, title, sections or cards side by side, decision 117) + window_keys.h (the keyboard in one)
                + window_fields.h (typing in one's fields, decision 105)
                menu.h (a row's context menu: when it opens, its keys, where it goes, decision 086)
                groups.h (grouped rows: a quiet label, one background, a name over its description, decision 090)
                keycaps.h (Keys drawn as key caps, decision 092), segments.h (a few options picked in place, decision 093)
                file_dialog.h (a file dialog in front: which window is one, where the island of its own is in it, decision 181; dragged about it, decision 186)
                display_settle.h (display changes acted on once they settle, and never under a fullscreen app; the screen back, drawn again: decision 187)
                stat_items.h (measurement tiles: a reading with its level, devices' batteries) + stat_parts.h (where their parts go, decision 174)
src/platform/   Win32 + C++/WinRT + Composition: render (monitor-wide)/interaction layers, pill_renderer (two blobs:
                pill + Split bubble, and the liquid_bridge between them;
                blob_backdrop: what's under a blob, its shadow and glass, decision 089; liquid_glass + liquid_capture + liquid_shader: liquid glass, a captured picture of the desktop bent by a shader, decision 165; its shapes in core/liquid_glass), glass (Windows 11's blurred backdrop, decision 089), provider_window (a provider's window, decision 104), figures (tabular digits centred on their line, decision 094), element_visuals (one visual
                per content item) + stat_painting (measurement tiles painted whole) + stat_glyphs (the few glyphs drawn as lines, decision 174) + rolling_text (a big time's digits rolling as they change, decision 107) + dropping_text (the line being sung dropping in, decision 180), top_glow (the top band lit, decision 108), graphics_device (D2D/DirectWrite), tray_icon (right-click → Exit), hotkeys (system-wide shortcuts) + tap_hook (double-tap shortcuts, decision 079), badge_dots (notification dots), autostart (Start with Windows, set from Settings), log (the log file), watchdog (hang/crash dumps), stay_on_top, file_dialog_watcher (another app's Open / Save dialog in front, and giving it a path, decision 181) + file_dialog_select (the file selected in its list, through UI Automation, decision 188)
src/providers/  data sources + provider_registry. demo/ (fake player), media/ (now-playing content,
                MediaPresenter rules, SMTC provider for real Windows media: its smtc_reader reads sessions on a thread of its own, decision 144;
                app_volume, the playing app's volume, likewise, decision 180), lyrics/ (the line being sung: LRC text, what to ask LRCLIB, one lookup per song, pure; lrclib_fetch asks, decision 180),
                pomodoro/ (the first panel: a timer card, the rest in its window, decision 106; tasks in groups, task_board, decision 117), statistics/ (the machine's vital signs: a card of tiles, a pill of the readings picked in Settings, the reading's contract and what is asked of the reader when, formatting, and what Windows' counters, adapters and device tree mean (stats_counters, stats_network, stats_bluetooth), all pure, decisions 171, 174; stats_reader reads what a request asks on a thread of its own from stats_sources*, Windows-only like system_statistics_provider, which joins the two, decision 173), search/ (the search card: apps, Settings, files; decisions 077, 079), service_host (Cup Island's service: setup, updates and providers' calls, decisions 076, 078), system/ (Home's theme and Settings widgets:
                app themes, windows' own theme (decision 150), the monitor the island was dragged to (decision 178), Start with Windows, Copy logs), update/ (updates from GitHub
                Releases, offered in Settings with an accent dot, decision 152: versions and offers, pure; installing asks again and takes the latest, decision 172; github.cpp fetches and installs, decision 036)
src/indexer/    the file index's logic (decision 075), pure: USN records from raw bytes, the index by MFT record,
                journal changes and resume-or-rescan, queries and ranking, the snapshot file, the pipe's
                JSON-RPC protocol, folder access caching. The island doesn't link it (yet)
src/service/    CupIslandIndex.exe, the file index service (Windows, decision 075): one VolumeWatcher thread per
                drive (scan or snapshot, then the journal), PipeServer (folder checks as each client), SelfUpdate
                (its own installer from GitHub, decision 076), --install/--stop/--uninstall for its installer;
                index_client, the pipe's client, shared by cupindex.exe (its terminal tool) and the app
src/app/        main.cpp: wiring only; surface.h: the island as a surface, its scene, renderer and pointer; provider_windows.cpp: providers' windows on screen (decision 104), window_typing.cpp: typing in them (decision 105); live_tokens.cpp: tokens.json load/reload; keyboard_input.cpp: keyboard focus,
                Enter/Space, system-wide shortcuts and recording new keys (decisions 031, 032); menu_input.cpp: a row's menu under the pointer and keys (decision 086); file_picker.cpp: the file dialog's own island kept by the dialog (decision 181; main.cpp builds it, and works on either island through `At`)
assets/         tokens.json: the live-tunable sizes, timings and curves; the app icon (cup_island.rc/.ico)
installer/      Inno Setup script for the Windows installer (decision 011); its version comes from build.ps1
.github/        workflows/release.yml: the Release button (build, test, tag, publish); build.yml: every PR built and tested on Windows (decision 036)
tests/          unit tests + scenarios/*.scenario (state rules in plain text)
docs/           specs (TR, PS) and decisions/ (why things are the way they are)
```

Dependency direction is one-way: `app → platform → core`, `providers → core`.
Pure provider logic builds on any OS (`cup_providers` library), as does
the file index's (`cup_indexer`, depends on nothing). WinRT-backed
parts (`providers/media/smtc_*`, the statistics reader) are Windows-only files next to it, compiled
into the app.
Nothing includes "upward". `core/` never includes `platform/`.

## Data flow, concretely

1. Something happens: a click, a timer, a provider update. The platform turns
   it into a core `Event` (`PillClicked`, `AlertPosted`, `Tick`, …).
2. `reduce(state, event, now)` returns the new `IslandState`.
3. `layout(state, now, measure)` returns a `Scene`: target size and offset, plus every
   content item with its frame (time labels already formatted for `now`).
   `measure` is the platform's text width (DirectWrite), for the few places
   that centre text of unknown width; core has no fonts.
4. The renderer sets those targets. **Implicit Composition animations** do the
   actual morph (TR §5), and the interaction layer follows it (decision 001).
   Geometry is set at once; new content is built in a queued call right after,
   so drawing it never delays the morph's first frame (decision 012).
5. `nextDeadline(state)`, `sceneDeadline(scene)` and the registry's
   `nextWake()` say when the next timed change happens (an alert or activity
   expires, Expanded times out, a visible time label's second or the idle
   clock's minute ticks over, a provider asked to be woken). The app arms
   **one one-shot timer** for the earliest. Nothing else runs, so an idle
   island costs one wake-up a minute, for its clock (TR §8, decision 009).
6. A click is first checked with `hitTest(scene, point)`. A button or seekable
   progress bar becomes an `Action` routed to its provider; anything else is a
   plain `PillClicked`.

## Providers

A provider (`core/provider.h`) publishes activities and alerts through a
`Host`, and receives `Action`s for its buttons. It never touches the window or
the renderer. `ProviderRegistry` gives each provider its own Host, which
stamps the provider id on everything it posts, and routes actions back.
Content is declarative (`core/content.h`, decision 004): slots of rows of
items (text, image, icon, button, progress, time label, waveform, swatch, lyrics, measurement tiles). Layout and
drawing are the host's job, so every provider looks native.

A provider can also publish **panels** (decision 009): always-available
entries not ranked into the pill. A panel with a card has its icon in the
page row's list, running or not (`Panel::icon`); one with `Panel::rowButton`
is a button at the row's end instead (Settings, the theme switch, Search;
decisions 113, 165). There is no Home (decision 170): the idle pill opens
the first page's card. Starting
an activity with a panel's id makes it live; ending it makes it dormant again.
A provider can publish **commands** (decision 160): things it does from
anywhere ("Open the Pomodoro timer"), each the action of one of its own
buttons. The registry keeps them (`core/commands.h`); a provider granted
`commands` (Search) lists them and runs one for the user, right after the
user acted on it, and the owner gets its own action and may open its window.
Neither knows the other.

Providers that change on a schedule ask `Host::wakeAt` and get `onWake()`.
A control that opens under the pointer hears of it through `onHover` (decision 180): a hint, never needed.
Ctrl+W on an activity's card calls `onCloseRequested()`: the provider ends
it, asks first, or ignores it (the default; decision 034).
Keyboard navigation is the host's: providers never see keys or move
focus. Focus follows the layout's reading order, and where the host
can't tell, a provider gives a hint (`Content::backAction`), not a key
handler (decision 035).
What a provider keeps between runs goes through `Host::load/save` (decision
028): text under its own keys, in its own format; never its own files.
A provider never starts or reaches a process itself (decision 078): Cup
Island's service is called through `Host::callService("<module>.<method>")`,
only for modules the registry granted it (`ProviderRegistry::grant`), and
carried by ServiceHost.
A provider can also have **windows** of its own (decision 104): Settings, a
timer's full view. It describes one as pages of sections of the same rows
(`core/window_content.h`) and calls `Host::openWindow` / `updateWindow` /
`closeWindow`; the host draws it as an ordinary window and sends its clicks
to `onAction` with `Action::windowId` set. Its fields type as a card's do (decision 105). Windows aren't the island's state:
the registry keeps them (`core/open_windows.h`). A window opens only just
after the user acted on its provider, so nothing pops up or takes the keys by itself.
Lists (`Row::list`, decision 029) are scrolled, reordered and edited by the
host; the provider publishes every row and gets the result as actions.
A row can have a context menu (`Row::menu`, decision 086): the provider lists
its items and their shortcuts; the host ends the row in a ›, opens it (a
right-click, Right, the ›), places it and runs its keys and shortcuts.
Text fields are edited by the host like any text box, caret and selection in
core (`core/text_edit`, decision 043). A live field (`TextInput::changeAction`,
decision 079) reports every edit, not just Enter; a card that is its field
(`Content::fieldFirst`) has it focused whenever it's shown, and closes with
one Esc. A provider may close its own card when it's done (`Host::closeCard`).
`providers/pomodoro/` is the reference panel, and the reference for a card with a window of its own (decision 106).

Providers decide *what* goes where (items, rows, order, alignment, which
card preset and text style); the host decides *how it looks* (every size,
font and colour, from tokens.json). See decision 014.

Writing one: implement `Provider`, build `Content` in a pure function (see
`providers/media/now_playing.cpp`), test it through `ProviderRegistry` like
`tests/provider_tests.cpp`, and register it in `app/main.cpp`. WinRT event
handlers run on background threads; marshal to the UI thread before calling
the Host. Calls into another process (WinRT sessions, COM servers) can hang:
keep them off the UI thread too (decision 144). `providers/media/smtc_media_provider.cpp` is the reference
example: thin WinRT reading, with every decision in a pure presenter (decision 005).

## Rules that keep it readable

- **Windows 10 1809+ and Windows 11, both first-class (decision 015).** Any
  API newer than 1809 is looked up at runtime (by name, never ordinal) and
  has a fallback. One static import of a Windows 11 function stops the exe
  from starting on Windows 10 at all.
- **Plain C++20:** `struct` + free functions, `enum class`, `std::variant`,
  `std::optional`. Use a class only when it owns platform handles
  (`PillRenderer`). The only interfaces are `Provider` and `Host`.
- **No template tricks, no macros, no custom smart pointers.**
- **No names `windows.h` defines as macros** (`small`, `near`, `far`,
  `hyper`, `interface`, `IN`, `OUT`, `OPTIONAL`…), even in core: core is
  included after it on Windows, and Linux builds won't catch it.
  The SDK also declares some global types (`Chord`): in `app/main.cpp`,
  which has `using namespace cup`, write such core types as `cup::Chord`.
- **`winrt::` / Win32 types stay in `platform/` and `app/`.** Providers
  translate at the edge.
- **One concept per file, ~300 lines max.** Headers are the table of contents:
  short, with a one-line comment per declaration.
- **Comments say *why*, briefly**, and point at specs (`// TR §9.1`) or
  decisions (`docs/decisions/001-…`). Long reasoning goes in a decision record.
- **All tuning lives in `assets/tokens.json`.** Sizes, timings, easing curves
  and limits. Edit it while the app runs and saving applies it live (see
  "Tuning" below). `core/tokens.h` declares the same fields with fallback defaults.
- **Snapshots are Soft (decision 133).** A visual tree drawn into a
  `CompositionVisualSurface` has no parent to inherit a border mode from,
  so its edges come out aliased. Set `BorderMode(Soft)` on its root.
- **Threads:** everything runs on the UI thread. The only exception is the
  compositor-tick thread, which just posts a message. Future providers post
  events to the UI thread; core has no locks.

## Tuning (live)

1. Run the app (`.\build.ps1 -Debug -Run`: only Debug builds have the console) and open `assets/tokens.json` in any editor.
2. Change a value and save. The island picks it up immediately, and the
   console prints `tokens.json reloaded`.
3. If the file has a mistake (typo'd name, wrong shape, negative duration,
   syntax error), the console lists each problem with its line number and the
   previous values stay active. Nothing is half-applied.

Durations are in milliseconds and named `…Ms`. Sizes are `[width, height]`,
in logical pixels: the app multiplies every length by the display's scale
and by `islandScale`, the one knob for the island's overall size (decision
017). At 150% with `islandScale` 0.85, a 380 card is 485 physical pixels.
Font weights (`…FontWeight`, 100..900) and `textContrast` are not scaled;
decision 024 says what each text token does and which way to turn it, and
decision 154 how small text is smoothed.
Colours are `[r, g, b]` or `[r, g, b, alpha]` (0..255, alpha 0..1, like CSS `rgba()`).
Curves are `[x1, y1, x2, y2]`, the same as CSS `cubic-bezier()`, so you can
paste from cubic-bezier.com. A new `canvasSize` (or `islandScale`) resizes the render layer. Watching
is event-driven (`FindFirstChangeNotification`), so it costs nothing between saves.

Adding a token: add the field to `Tokens` in `core/tokens.h`, add one line to
the field table in `core/tokens_json.cpp`, then add it to `assets/tokens.json`
(the tests fail if the file has unknown names).

Themes (decision 022) are the one nested object in tokens.json: `"themes"`
maps a name to the colour tokens it changes. The picked theme's colours go
over the file's, so `tokens()` is always what's on screen.

## Testing

- **State rules → `tests/scenarios/*.scenario`.** One line per step, with the
  expected mode after it. Readable as a spec and runnable anywhere. The
  format is documented at the top of `tests/scenario_runner.cpp`.
- **Pure helpers → `tests/unit_tests.cpp`, `content_tests.cpp` (layout, hit-testing), `list_card_tests.cpp` (Settings' List card), `group_tests.cpp` (grouped rows), `badge_tests.cpp` (notification dots),
  `page_row_tests.cpp` (the page row's buttons, the idle clock), `item_tests.cpp` (ring, steps, accent), `tokens_tests.cpp`,
  `provider_tests.cpp` and `pomodoro_tests.cpp` (registry + provider through the real loop), `command_tests.cpp` (providers' commands through the registry), `search_command_tests.cpp` (commands among Search's results), `file_dialog_tests.cpp` and `search_picking_tests.cpp` (a file dialog in front, Search picking its file; decision 181), `pomodoro_stats_tests.cpp` (statistics, days off),
  `media_tests.cpp` (media presenter), `lyrics_tests.cpp` (lyrics and the app's volume on media's card), `stat_item_tests.cpp` (the measurement tiles, the Columns card), `statistics_tests.cpp` (statistics: formatting, picks, the pill's line, requests; `statistics_card_tests.cpp` its card and pill as content, `statistics_provider_tests.cpp` its schedule, ranking and Settings page; `statistics_reader_tests.cpp` the reader's pure parts; `statistics_fixture.h` their reading), `keyboard_tests.cpp` (arrow-key focus, shortcuts), `system_tests.cpp` (theme presenter), `settings_tests.cpp` and `shortcut_settings_tests.cpp` (Settings, its shortcuts page; `panel_host.h` is their Host), `todo_tests.cpp` (the to-do list end to end, on a fixture card: `todo_card_fixture.h`), `cover_tests.cpp` (the cover's colours on the island), `update_tests.cpp` (versions, offers, the updater's checks and install), `window_tests.cpp` (where a window opens; the registry between providers and their windows), `window_field_tests.cpp` (typing in a window, decision 105), `display_settle_tests.cpp` (a burst of display changes, a wake; decision 187).**
  A tiny `expect()`, no framework.
- **Platform code** is verified by running the app (no automated tests yet).

## Status

| Area | State |
| --- | --- |
| State machine: all PS §3 modes, alert queue/pre-emption/coalescing, hidden rules | done, tested |
| Renderer: pill morph per mode, press feedback, content items (text, swimming text, art, icons, buttons, progress, waveform) | done |
| Content hover (buttons, progress knob), drag-to-seek, nested radii (decisions 002, 006) | done; platform side untested on a real build yet |
| Renderer: Split bubble with liquid neck, drag-to-swap (decision 007) | done; rules tested, visuals need Windows |
| Display scaling: tokens in logical pixels, scaled per the primary display, live on a scale change (decision 017) | done; scaling tested, Windows side needs a run |
| Island shadow: a DropShadow under the pill and the bubble, masked by a live snapshot of each (decision 018) | done; needs a Windows run to judge |
| Dialogs over a card, scrolling lists, buttons shown on hover (decision 020) | done; rules tested, Windows side needs a run |
| Pomodoro session survives a restart, back paused where it was (decisions 027, 061) | done; tested |
| Pomodoro statistics: finished today, best day, days in a row with days off, focus time; days off on the timer's own settings page (decision 061); its card doesn't close when left alone (decision 062); a calmer card: numbers open the statistics (decision 063); primary / secondary buttons, tables (`Row::even`), dividers, more padding (decision 064); the dial: the time in a ring (decision 065); a statistics button, one ring size, round hovers, groups apart (decision 066); corner click zones, room above the dial, centred page titles (decision 067); bright digits among quiet words (decisions 068, 069); the corners in their own row (decision 069); pages keep the card's size, narrow rows, room between groups (decision 070) |
| To-dos: a collapsed Done row, unticked ones back in place, deleted with an Undo toast; carried rows stay under the pointer while scrolling; Reset statistics; no press squash where an empty click does nothing; a wider island (decision 071) | done; rules tested, drawing needs Windows | done; rules tested, the gear and page need a Windows run |
| Providers' store: `Host::load/save/wallClock`, a file per key, legacy files moved in (decision 028) | done; tested |
| Host lists: smooth scrolling, keep-in-view, drag to reorder, edit in place (decision 029) | done; rules tested, compositor side needs a Windows run |
| Renderer: alert pulse, receptive drop zones, matched geometry | not yet |
| Fullscreen detection (TR §9.2): borderless + exclusive, per monitor, maximized windows excluded | done; rules tested (`core/fullscreen`), hooks need Windows |
| Real input for drag (OLE drop target) | not yet; the D key simulates it |
| Provider API (PS §7 Tier 1), registry, demo music player | done, tested |
| Switching activities (decision 007): bubble click, drag-to-swap, Expanded tabs, sticky pick | done; rules tested, tab visuals need Windows |
| Real media provider (SMTC, TR §6): art, controls, seek, multi-app switch, paused media stays (decision 099), its card stays open when left alone (decision 177), read through the watched session object, never a stale second one (decision 181), a "Changing" session shown as playing (decision 182), ▶ asking to play and ⏸ to pause (decision 183) | done; rules tested, WinRT part needs Windows |
| Lyrics from LRCLIB, the line being sung over media's bar, dropping in; the playing app's volume beside the song's name (decision 180) | rules tested; the request, the volume calls and the animation need a Windows run |
| File index logic (decision 075): USN records, the index, journal changes, queries, snapshots, pipe protocol | done, tested |
| File index service + cupindex (decision 075, milestone 3) | runs on a real PC: both drives indexed, searches answered as the user |
| File search installed with the app, self-updating (decision 076, milestone 4): its own admin installer, carried by the app's; set up at the end of setup or at the app's first start; updates from GitHub through the service, asked up to five times over hours and never while the app itself is behind (decision 190) | rules tested; --install/--uninstall and the update request run under Wine; installers and a real update need a Windows run; the search panel not yet |
| Search card (decisions 077, 079): apps, providers' commands (decision 160), Settings pages, Control Panel, files; live field; Double Ctrl; launch history | rules tested; the hook, the shell folders, launching and the look need a Windows run |
| Providers reach the service only through the host, by granted module (decision 078) | done; tested |
| Providers' windows (decision 104, replacing 081's floating cards): the Host API, `WindowContent`, which are open, when one may open, placement, layout; Settings in a window | core, registry, layout and Settings tested; the Windows window compiles in CI, needs a Windows run (resizing above all). Keyboard navigation and glass for windows (decision 104) tested in core; the look needs a run. Fluid layout (084) is proposed |
| Providers' commands (decision 160): `Host::publishCommands`, listing and running them by grant, the gesture passed to the owner; Settings, the theme switch and Pomodoro's window as the first | host side and Search's rows tested; running one from Search needs a Windows run |
| Text fields in windows (decision 105): focus, typing, Enter, live fields, edit in place, kept text, clipboard | core tested; the Windows side compiles in CI, needs a run |
| Hover waits for a real pointer move after a card opens or a key is pressed (decision 087) | done; needs a Windows run |
| Row context menus (decision 086): search's results (Open, Run as administrator, Reveal, Terminal, Copy, Copy path, Remove from history, App settings, Uninstall, Properties), each with a shortcut; right-click, Right or the › | rules tested; drawing, input and the Windows hooks compile in CI, need a Windows run |
| By a file dialog (decision 181): an island of its own hangs from the dialog, with a second Search that picks a file and gives it to the dialog; the app works on two islands (`At`) | rules tested; the watcher, the second island's windows and the dialog taking a path compile in CI, need a Windows run |
| Plugin pipe (PS §8 Tier 2) | not yet |
| Activity expiry (`expiresAt`) | done, tested |
| Rate limits, stale activities (PS §4, §6.3) | not yet |
| Live-tunable tokens (`assets/tokens.json`, reload on save) | done; parser tested |
| Panels, idle clock, provider wake-ups (decision 009) | done; rules tested, visuals need Windows |
| No Home (decision 170): every card from the page row; the idle pill and Ctrl+Q open the default page | done; rules tested, the Windows side needs a run |
| The page row: a constant list of providers' icons, the shown one lit; Search in the left corner, the theme switch by Settings' (decisions 165, 170) | done; rules tested, the look needs a Windows run |
| Theme toggle | presenter tested; the Windows reader needs Windows |
| Statistics (decisions 171, 174): a card of tiles (CPU, GPU, memory, disk, network, Bluetooth batteries); a pill of up to two readings picked on Settings' Statistics page, an activity under every other; read only while shown, or only what's picked | content model, layout, provider and Settings tested; the drawing needs a Windows build and a look; the reader (decision 173) follows the new contract, its rules tested, the reading itself (GPU temperature above all) needs a Windows run, and 042's test with Bluetooth music |
| Pomodoro (first panel): focus rounds, breaks, pause/skip/stop, ring, phase dots | done, tested |
| Pomodoro's window (decision 106): the card a timer at media's size with an expand button; the timer, today, to-dos, statistics and settings in a window, questions asked in place | core and provider tested; the window on Windows needs a run |
| Progress ring, Steps, accent colour (decision 010) | done; rules tested, drawing needs Windows |
| Text input (typing, paste) and Pomodoro's to-do list (decision 016) | done; rules tested, typing and drawing need Windows |
| Release: no-console exe, static C++ runtime, tray icon with Exit, Inno Setup installer (decision 011) | done; needs a Windows build to verify |
| MSIX, code signing, StartupTask (TR §9, §10) | not yet |
| Log file, Copy logs (in Settings), hang/crash minidumps, exit without deadlock (decision 013) | done; button rules tested, the rest needs Windows |
| Settings, app themes (dark and light) from tokens.json, saved per user (decision 022) | done; rules tested, visuals need Windows |
| The island in the playing cover's colours, in the theme's recipe; the theme back when paused (decision 051); on/off in Settings (decision 052) | done; rules and contrast tested, the look and fade need Windows |
| Settings as a list: a Theme page of choices (Display's gone, decision 178), Start with Windows on by default, stays open on a near miss (decision 030) | done; rules tested, visuals need Windows |
| Keyboard: arrows move focus on cards, Enter/Space click (decision 031) | done; navigation tested, key handling needs Windows |
| Keyboard: Tab/Shift+Tab, Home/End, Ctrl+Tab switches pages, Esc closes (decision 170), a focus ring (decision 033) | done; navigation and Esc tested, keys and ring need Windows |
| Ctrl+W asks the activity's provider to close it: Pomodoro confirms, media ignores (decision 034) | done; tested, the key needs Windows |
| System-wide shortcuts (Ctrl+Q: the island; Ctrl+Alt+Q: the activity's card, decision 050), off while a fullscreen app hides the island, rebindable in Settings, a change aborted on any conflict (decision 032) | done; rules tested, registration needs Windows |
| Releases from a workflow, version from the tag, updates from GitHub Releases: daily check, widget + alert, SHA-256-checked silent install (decision 036) | rules tested; the workflow and the Windows side need a run |
| Settings: Update and restart under Check for updates, every action a list row, headings that stand out (decision 037) | done; rules tested, visuals need Windows |
| Notification badges: a dot on a page-row icon or button with something new; Settings' gear and its Update row when an update waits (decision 038) | done; placement tested, drawing needs Windows |
| An update offer survives a restart (decision 039); Bluetooth removed (decision 042) | rules tested |
| Grouped rows (decision 090): a quiet label over rows on one background, each a name over its description; every Settings page uses them. One updates row that turns into Update and restart (decision 091). Key caps on the shortcuts page (decision 092). Segments: Tab row and Colour fade picked in place (decision 093) | done; layout tested, the look needs a Windows run |
| Mandatory releases: the Release workflow's checkbox; installed by itself at the next start, with an alert, 3 tries at most (decision 041) | rules tested; the workflow's first mandatory run confirms it |
| The island dragged to another monitor: lifted and carried past its monitor's edge, it's on the one under the pointer, remembered (decision 178) | rules tested; the Windows side compiles in CI, needs a run on two monitors |
| Display changes acted on once they settle, not under a fullscreen app; the island put back and drawn again when the screen comes back (decision 187) | rules tested; the Windows side needs a run: a game in exclusive fullscreen, a sleep, a monitor switched off and on |
