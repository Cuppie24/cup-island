# 187: Display changes are acted on once they settle; the screen back, the island is drawn again

Status: Accepted. Followed by 191: a likely cause of the frozen picture (the UI thread's queue stopped), and a log line for it. Rules tested on Linux (`core/display_settle`); the timer,
the power messages and the redraw need a Windows run. What froze the picture
in the report below is not proven: see "Not known".

**Context.** A user's log, one session (0.16.0):

- 13:43. VALORANT went into exclusive fullscreen and the island hid. For the
  next 106 s the log has `island on MAG 275QF X32 (100%)` 380 times, 150 to
  450 ms apart: Windows sent `WM_DISPLAYCHANGE` over and over, and each one
  re-listed the monitors three times, moved both windows and dispatched
  twice. The watchdog logged `HANG` twice (`stuck for about 20 s`, then
  `90 s`) while that thread kept logging: most likely because its ping is
  a posted message and `WM_DISPLAYCHANGE` a sent one, and sent ones go
  first, so with a next one always waiting the ping wasn't reached. Once
  the name came back as `Display 1`: the monitor was read in the middle of
  a mode change.
- 15:02. With the screen off, the monitor went away: the island moved to
  Windows' stand-in display (`Display 1 (150%)`), rescaled and redrew.
- 15:50:12. The monitor came back (`display scale 100%`); everything was
  rescaled and redrawn again, 108 s before `screen on` at 15:52:00. Nothing
  was done when the screen did come on.
- 16:09. The user found the island not responding. The log shows it alive:
  every click changed its state (`Compact -> Expanded (click)`), on the UI
  thread, with no error, no `graphics device lost`, no `came from a
  background thread`. Only the picture didn't follow. Exit from the tray
  worked at once, and the restarted island was fine.

So two things were wrong for certain: a display change was acted on in
full, at once, however many came; and nothing looked at the island again
when the screen came back, though all of it had last been placed and drawn
for a screen that was off, or wasn't there.

**Decision.**
- `WM_DISPLAYCHANGE` is only noted (`core/display_settle.h`). The island is
  put back on its monitor once, when no change has come for
  `displaySettleMs` (500: the burst's gaps were under that). The timer is
  the app's third one-shot (`TimerId::Displays`); timer messages come last,
  so a burst costs a timer re-armed per change and the loop stays free.
  Read after the burst, the monitor is also read whole, not mid-change.
- Hidden for a fullscreen app, nothing is acted on at all: the change waits
  until the island shows again, then settles. The island's windows are not
  moved or resized under a game in exclusive fullscreen. (Whether moving
  them fed the burst isn't known; left alone, they can't.)
- The screen back on after being off, or the PC awake
  (`InteractionCallbacks::onScreenBack`), counts as a display change, and
  when it settles everything is also drawn again: the island raised, its
  animations re-attached, its content dropped and rebuilt
  (`PillRenderer::refreshAnimations(everything)`), both islands. The same
  work a new display scale already does, so nothing new runs.
- The log says more: `island on <monitor> (<scale>), <size> at <origin>`,
  and after a wake `screen back, drawn again: the layer is ...; the island's
  window ...`, read back from Windows with "not visible" / "not topmost"
  when so. A window moved or hidden behind the app's back then shows.
- `WM_DPICHANGED` is still acted on at once: it comes once per change, and
  a lifted island carried to another monitor relies on it (decision 178).

**Not known.** Why the picture stopped following. The storm and the monitor
going and coming both happened before it was noticed, and nothing was
clicked in between, so the log can't say which did it, or whether the
picture was frozen, blank or somewhere else. If it happens again with this
in: the `screen back` line says where the windows are, and whether clicks
after it still change state says whether the redraw reached the screen.
The two hang dumps of 13:43 (`cup-island-hang-20261201-1343*.dmp`) hold the
UI thread's stack inside the burst.

**Consequences.** After a resolution or monitor change the island is where
it was for half a second, then moves. `tests/display_settle_tests.cpp`: one
placing for a burst of 380, nothing while hidden, a wake redraws.
