# 191: Frame ticks can't flood the UI thread; the log says when its queue stops

Status: Proposed. Windows-only code: needs a build and a wake on Windows.
Follows 060, 144 and 187, the earlier freezes after a wake. The cause given here
fits the log, but nothing in the log proves it: see "Not known".

**Symptom.** 0.16.3, two monitors. The screen went off (14:31) and came back
(14:37:26). The island was redrawn (`screen back, drawn again`), first on
the left monitor and then put back on the right one. From then on it was frozen.
The user clicked it ten times at 14:47:58 and then quit from the tray, which worked at
once. The restarted island was fine.

**What the log shows.** Before the screen went off, each `media: new track`
from the media reader (thread 14656) was followed by the UI thread
(14448) acting on it: `Compact -> Alert (media)`, `cover colours`,
`lyrics: ...`. This went on while the screen was off. After it came back
on, the reader logged three new tracks and a pause, and the UI thread
never acted on any of them. Clicks still changed the state
(`Compact -> Expanded (click)`), and the card that opened still showed the
track from before the wake. The watchdog logged no `HANG`. So the thread was
still reading its window messages (clicks, timers, the watchdog's posted
ping), but nothing that goes through its DispatcherQueue ran:
- providers' posted work (`postToUi`), which is how media reaches the island;
- the content built after each change (`PillRenderer::apply`, decision 012);
- very likely Composition's own commits, which ride on that queue too.
The same picture as 187's report: the state followed clicks, but what was
on screen didn't.

**A likely cause.** The tick thread (decision 001) waits for each frame and
posts the UI thread a `WM_APP_COMPOSITOR_TICK` for every frame of a morph.
On Windows 11 it waits on the compositor clock, and nothing stopped it from
spinning if that wait returned at once. The Windows 10 path (`DwmFlush`)
already guarded against that. If the clock stops waiting while the displays come
and go, the thread posts ticks as fast as it can, and each tick costs the
UI thread a `SetWindowPos`. A thread's posted-message queue holds 10,000
messages. Once it's full, every `PostMessage` to the thread fails, including the
one the DispatcherQueue uses to wake itself. A queue whose wake-up was
lost may never run again, while input and timers (which aren't posted
messages) still come. This is only an inference: Windows' queue isn't
documented to that depth.

**Decision.**
- **One tick at a time.** The tick thread posts a tick only once the UI
  thread has taken the last one (`g_tickPosted`). Busy, the thread skips
  frames. `tickMorph` goes by the time, so the morph ends on time anyway.
  A failed post is logged and backed off.
- **No spin on either clock.** A wait that returns within 1 ms is followed
  by 4 ms of sleep, on the compositor clock as on `DwmFlush`. The log says
  `frame clock: returned at once (<code>)`, at most once a minute.
- **The queue is watched.** Each watchdog ping (posted, every 5 s or more)
  also queues a probe on the UI thread's DispatcherQueue. If the last probe
  still hasn't run at the next ping, the log says `the UI thread's queue has
  stopped running its work`, once, and `runs its work again` if it recovers.

**Not known.** Whether the clock really ran wild here, or whether something else
stopped the queue. Next time, the log will tell them apart:
- `frame clock: returned at once` near the wake means the clock spun. With
  this change it can no longer fill the queue.
- `the UI thread's queue has stopped running its work` without it means
  the cause is elsewhere. That line marks the moment the queue stopped. If
  it keeps happening, the next step is a recovery: restart the island at
  that line, which is what the user does by hand today.

**How to check it.** Play music, let the screen go off (or sleep the PC),
and bring it back, with two monitors if you have them. Change tracks and
click the island: it animates, and the new track shows with an alert. The
log has no `queue has stopped` line.
