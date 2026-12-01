# 186: Liquid glass's capture switches after the morph has started

Status: Accepted; built, not yet run on Windows (amends 172)

**Symptom.** The user: the animation stopped feeling smooth lately. Read
from the code, not measured: nothing in the morph itself (the spring, its
keyframes, the window that follows it) had changed in those weeks. What had
been added to `PillRenderer::apply` was liquid glass.

**Cause.** Decision 172 starts the capture when a card opens and stops it
when it closes ("set-up, once per opening"). `apply()` did that itself,
right after setting the pill's new Size: `SetWindowDisplayAffinity`, a
capture item, a frame pool and `StartCapture` to open, their closing to
collapse. Those wait on another process (decision 174 found Windows running
our messages meanwhile), and Composition commits the new Size only once the
handler returns. So with Liquid picked, every open and every close began
with that wait before its first frame: the lag on mouse-up that decision
012 moved the content build out of `apply()` for.

**Decision.**
- **`apply()` no longer switches the capture.** It still fades the frosted
  glass back at once on a collapse (`showLiquid(false)`: a fade, no wait).
  `activateLiquid()` runs in the queued call that builds the content, after
  it: the morph is under way by then, and content is what's seen first;
  liquid glass crossfades in when its first picture is up, as before.
- A glass setting changing (`syncLiquid`) still switches at once: no morph
  is waiting on it.
- **`apply()` says when it was slow**: `scene took N ms to apply: its morph
  starts that late`, past 8 ms, beside `content took N ms`. Whatever holds
  a morph back next is then in a user's log.

**Consequences.** On a collapse the capture runs a few milliseconds longer
(until the queued call), under the fade. Opened and closed within one queue
turn, it isn't switched at all. With Frosted or no glass nothing changes
but the log line. Not covered: while a card is open on liquid glass, each
new picture of the desktop is still drawn from the UI thread, and the
capture's own cost during the opening morph is as it was; if the morph
still stutters there, the next step is starting the capture only once the
morph has settled. Needs a Windows run with Liquid picked: opening and
closing a card should start as promptly as on Frosted, and the log should
have no `scene took` lines.
