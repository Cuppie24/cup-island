# 207: Copy logs says how it went in a toast

Status: Accepted (amends 022). Core tested; the look on Windows needs a run.

**Context.** Copy logs confirmed by renaming its own row to "Logs copied"
(or "Couldn't copy logs") for `logsNoteMs`, then back. A row that changes its
name under the pointer reads like a different setting, and the window already
has a way to say something short: its toast (decisions 121, 204).

**Decision.**
- The row always says "Copy logs". A click shows a note over the Settings
  window: "Logs copied", or "Couldn’t copy logs" if the clipboard refused.
  A note has no button, so it goes after `toastNoteDuration` (2.5 s) with no
  bar (decision 204), like the task export's "copied" note.
- The window's toast is centred under the rows in the big centred window
  (decision 201: the pane is the page's width), not under the sidebar.
- `logsNoteMs` and Settings' wake-up are gone: nothing to reset.
