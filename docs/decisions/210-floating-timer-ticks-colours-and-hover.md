# 210: The floating timer ticks on every page, takes the phase's colour, and lights on hover

Status: Accepted. Ticking and colour tested on Linux; the hover's tint and
shadow need a run on Windows.

**Context.** On a page with nothing live of its own (Tasks, Settings), the
floating timer's time stood still: the window woke only for the page's
ticking items (`windowDeadline`), and the pill isn't on the page. Its ring
was the system blue, not the phase's red or green as on the timer page and
the island's card. And nothing showed that a click on the pill opens the
timer.

**Decision.**
- **It ticks.** `windowDeadline` counts the floating pill's elements too, so
  the window wakes for its next second whatever page is shown.
- **The phase's colour.** The pill's ring (anything on it without an accent
  of its own) takes the window's accent, as the page's items do: red in
  focus, green on a break.
- **Hover: a tint and a lift.** With the pointer on the pill's body
  (`overFloatingBody`: not one of its buttons, and not under a toast or a
  question), the pill is tinted `hoverColor` and its shadow widens from
  `windowFloatShadowBlur` (16) to `windowFloatHoverShadowBlur` (24), both
  over `hoverFadeDuration`. The tint is what's seen: a pill already casting
  a shadow barely shows a wider one alone, but the lift adds a little depth.
  Its buttons keep their own hover; over one, the pill doesn't light, so
  the two never show at once.

**Consequences.** `ToastLayer::setLifted` is the floating timer's only; toasts
don't use it.
