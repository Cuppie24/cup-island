# 189: A skip from the card doesn't alert

Status: Accepted (amends 005)

**Context.** A track change in the same app alerts (decision 005). The skip
buttons are on the card only, so a skip from the island always happens with
the card open, and an open card holds alerts back (PS §3.3). The alert for
the skipped-to track therefore came up only when the card closed: a
notification for a song the user had just picked, and had watched arrive.

**Decision.**
- **A track that comes within `mediaSkipQuietMs` (5 s) of the card's ⏮ or ⏭
  shows without an alert** (`MediaPresenter::skipAsked`). The card updates
  as before.
- **A time, not "the next change":** fast skips are several changes, an app
  can send a title before its artist (two changes for one track), and a ⏮
  that only restarts the song brings none, which must not quiet the track
  that comes by itself minutes later.
- **Only the session skipped in:** switching apps with ⇄ forgets the skip.
- **An earlier alert still waiting is brought up to date**, not left: a
  track that changed by itself while the card was open has its alert queued,
  and a skip after it posts a `refreshOnly` alert (decision 056), so what
  shows when the card closes is the song playing, never one that's gone.
  There is no way for a provider to withdraw an alert, and this case didn't
  seem worth one.

**Consequences.** A track changed from the app itself, a media key or by
the playlist alerts as before: the island can't tell those apart, and
there the alert is the only sign of the change. The demo player
(`demo_media_provider`) still alerts on its skips: they are its only track
changes, and the way to see a track alert without a real player. Tested
in `tests/media_tests.cpp`.
