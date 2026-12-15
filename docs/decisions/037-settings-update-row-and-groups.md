# 037: Settings can install an update; every row is a list row; headings that read

Status: Accepted (headings made quiet, groups on a background: decision 090; one updates row: decision 091)

**Context.** An update could only be installed from Home's Update widget:
Settings' Check for updates found one and said "0.5.1 on Home", sending the
user elsewhere to act on it. Copy logs and Centre island were two text
buttons side by side under rows that all looked and worked alike. And the
group names on Settings' pages ("Dark", "Light", "Anywhere") were captions:
the same small dim text as a row's value, easy to read past.

**Decision.**
- **Update and restart in Settings.** While an update is offered (found by
  Check for updates or by the daily check), a row under Check for updates
  installs it: the same `UpdateProvider::install()` as the Update card's
  button. Its value says the version, "Installing…", or why it failed
  ("Try the update again"). Check for updates now says "0.5.1 available".
  Settings learns of the offer from `UpdateProvider::onStatus`, told on
  every change (offered, installing, failed, withdrawn); the app connects
  the two, so neither provider knows the other.
- **Copy logs and Centre island are list rows**, like every other setting:
  the name, a glyph (Copy, and a new Centre), the whole row clickable,
  reached with the arrows like the rest. Copy logs' name says how the copy
  went, as its button did.
- **Headings stand out.** A new `TextStyle::Heading`: a little larger than
  caption, weight 700, in the title colour (`headingFontSize`,
  `headingFontWeight`). A heading that starts a later group has
  `sectionGap` of space above it (`Row::section`), so groups read as
  groups. Headings line up with the names under them (`Row::inset`: a list
  item's text inset, without its padding or hover). So does everything at
  a list item's edge except a button: a theme's swatch starts where its
  heading does, and the shortcuts page's fixed keys (`inset` rows) where
  the editable one's name does. Only a button at the edge (a to-do's
  checkbox) keeps the smaller `listItemInset`, its round shape nested in the
  row's rounded end.

- **The root page is grouped too**: Appearance (Theme, Display, Centre
  island), General (Start with Windows, Keyboard shortcuts, Copy logs),
  Updates (Check for updates, Update and restart). A group with nothing to
  show has no heading. With every row there (two monitors, an update
  offered) the page is taller than the canvas allows under the tabs, so it
  is one list whose window is the card (`Row::visibleRows`, here
  `listCardVisibleRows`): usually everything shows; otherwise it scrolls,
  and the arrows scroll it to what they land on. To make room, the running
  version is Check for updates' value until a check says something else,
  instead of a line of its own, and `listCardVerticalInset` is 6.
- **Nothing cut short.** A row whose only stretching items are texts (a
  setting's name and its value) gives each its own width and the last the
  rest; short of room, each gives up a share in proportion. The even split
  before cut "Keyboard shortcuts" and "Check for updates" beside an empty
  or short value. The rows also use the card's whole width now
  (`listCardWidth` 340, was 280): narrowing them (decision 030) cost more
  in cut names than it gave in looks.

- **A failed check says why.** "Couldn't check" alone left nothing to act
  on. The check hands back why it got no release (`CheckFailure`,
  `check_failure.h`): Windows' network error (no internet connection, a
  timeout, a failed secure connection, else the code), GitHub's hourly
  limit and when it resets, a proxy or firewall refusing (no rate-limit
  headers), or GitHub's HTTP status. The row says "Couldn't check: <why>"
  in a few words; the content model has no tooltips, so the full error,
  with Windows' own message, stays in the log (General → Copy logs).

**Consequences.** The install row and headings in `tests/settings_tests.cpp`,
the status in `tests/update_tests.cpp`, the gap and inset in
`tests/content_tests.cpp`. The look needs a Windows run.
