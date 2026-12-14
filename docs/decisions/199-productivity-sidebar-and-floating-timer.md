# 199: Productivity's sidebar collapses, and the timer floats over its other pages

Status: Accepted. Layout, hits and the provider tested on Linux; the toggle's
glyph, the pill's shadow and slide, and hover need a run on Windows.

**Context.** Productivity (decision 198) put the timer and every task group on
one page beside a rail, with "Productivity" in the title bar. People wanted
the timer and the tasks apart, room for the page when they want it, and the
running timer in sight while they work on another page. The designs are on
the project canvas (boards ProdSidebarOpen, ProdSidebarClosed, ProdFloatPill).

**Decision.**
- **Four pages**: Timer (its time, controls and the phase's bar, as before),
  Tasks (titled, "4 to do in 2 groups.", a card per group), Statistics, and
  Settings at the sidebar's foot. The Timer page keeps today's visuals until
  its own design is picked: it's one function (`timerPage`) to replace.
- **A sidebar that collapses** (`WindowContent::collapsible`): open, 200 wide,
  the window's title is a heading (WindowTitle, 18/700) at its top with a
  toggle at its right; collapsed, the 64-wide rail of icons with the toggle
  alone at its top. The title bar shows no title either way: the heading says
  it, and the rail is icons only. The heading's row is lifted
  `windowHeadingLift` (10) into the title bar's bottom, so the sidebar starts
  higher than Settings'; the pages follow right under it. The toggle is a
  compact button with `iconInk`: the pages' icons' size (18) and colour
  (iconColor), on the heading's middle. It's hit before the title bar, whose
  bottom it reaches into.
- **The provider keeps the state.** `rail` was already the provider's to
  send; the toggle sends `kWindowSidebar` to it, and Pomodoro flips `rail`
  and keeps it in its store (`sidebar`). No new host state, and it survives
  a restart for free.
- **A floating pill** (`WindowContent::floating`, `core/window_float`): on
  every page but the one it names, a pill `windowFloatHeight` (48) tall,
  `windowFloatInset` (20) in from the pane's bottom-right corner, in
  islandHighlightColor: its leading items (a ring, the time), a thin line,
  then its buttons (stop, ⏸/▶ as the primary, skip). It's laid out as a
  `ToastScene` and drawn by a second ToastLayer under the toast, so it has the
  toast's shadow and slides in the same way; with no `until` it has no
  countdown bar. Its buttons act as on a page; a click elsewhere on it shows
  its page (`WindowPart::Page`), like the sidebar entry, which doesn't light
  for it. Nothing on the page under it reacts (`overFloating`), and the page
  scrolls on past it, so it never hides the last row. Pomodoro sends one while
  a session exists, paused too.

**Consequences.** The pill isn't on the keyboard's path (Ctrl+Tab reaches the
Timer page). A toast and the pill can both be up; the toast is centred, the
pill in the corner, and the toast is drawn over it. The window's minimum size
is unchanged: with the sidebar open at that size a group's card is narrower
than `windowCardMinWidth`, which the grid allows.
