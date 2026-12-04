# 190: Service update tries wait longer, and count only real tries

Status: Accepted (amends 076, 081). The service's side is Windows-only code: built on Linux for the protocol only, compiled by CI.

**Context.** A user's file search stayed at 0.16.0 beside app 0.16.4, and
33 minutes after the app's start the island said "File search needs an
update: download the installer". The app's log, with the code, shows three
things going wrong in a row:

- **The app asked while it was itself behind.** 0.16.3 started with 0.16.4
  already offered in Settings, and asked the service to update. The service
  installs only GitHub's latest release, from the app's copy of its installer
  (decision 081): 0.16.3's copy can't have 0.16.4's hash. It answered
  `started`, then dropped the file.
- **That wasted request cost the next one.** The user updated the app three
  minutes later. 0.16.4 asked, inside the service's ten minutes between
  updates, and was answered `busy`. The app counted that as the first of
  its three tries.
- **The two tries left both failed at once**, 11 and 22 minutes later
  (`failed` within 300 ms). The app's log doesn't say why: the answer was
  one word, and the reason went to the service's own log, in SYSTEM's
  profile, which isn't in a user's report. By elimination (the same service
  had read the release and accepted the path at the first request) it
  couldn't read the latest release from `api.github.com`. Most likely
  GitHub's limit of 60 unauthenticated requests an hour per address, which
  this user's app had hit before; not proven.

Three tries in 33 minutes is less than the hour GitHub turns an address
away for, and the prompt it led to asked for a manual download nothing
needed: the old service was answering searches all along.

**Decision.**
- **A `busy` answer isn't a try.** The service didn't look at the request.
  The app looks again after the first wait and asks as if for the first
  time. At most `serviceUpdateTries` busy answers go uncounted, so a service
  that says nothing else is still given up on.
- **The service isn't asked while a newer app is offered**
  (`ServiceHostHooks::appBehind`, from `UpdateProvider::offered`). The
  request can't succeed and uses up the service's ten minutes. The updated
  app asks at its start. Nothing says "stuck" meanwhile: Settings already
  offers the app's update.
- **Each wait is twice the one before**: `serviceUpdateRetryMs` (11 min),
  then 22, 44, 88, up to `serviceUpdateRetryMaxMs` (2 h), and
  `serviceUpdateTries` is 5, not 3. The tries span 2 h 45 min, and the
  prompt comes 4 h 45 min after the first, per start as before. A service
  that really can't update (decision 087's kind) is said later than it was;
  it keeps answering searches meanwhile, so nothing is lost by waiting.
- **The service says why.** Its update answer may carry `why` (this
  answer: "GitHub answered 403 for its latest release", "to 0.16.5") and
  `last` (how the update before it ended: "the app's copy wasn't the latest
  release's installer", "the last installer exited with code 1 without
  replacing this service"). The app already logs the whole answer, so its
  log now has the reason. Older apps ignore the fields; older services
  don't send them. Nothing in them is secret: any pipe client may read them.

**Consequences.**
- The fix reaches a service only after it has updated once more by the old
  rules (or by the app's installer): what an installed service does can't be
  changed from the app. The app's side works at once.
- Not changed, and still the weak points: the service reads the release from
  the rate-limited API, and it reinstalls for every app release even when
  none of its own code changed.
