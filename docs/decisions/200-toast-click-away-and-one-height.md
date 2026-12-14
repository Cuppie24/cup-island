# 200: A toast clicked away, and every toast as tall

Status: Accepted (amends 071, 121). The press's look on Windows needs a run.

**Context.** Once read, a toast sat over the card's bottom until its time ran
out (decision 199 even holds it while the pointer is on it), and a click on
its pill did nothing. Toasts also came in two heights: one with a button
("Task deleted · Undo") was a button's height plus padding, and one without
("Copied as Markdown") was only its caption line plus padding, noticeably
shorter.

**Decision.**
- A click on the toast's pill, anywhere but its button, sends it away: it
  fades and slides out as it does when its time is up. It's the host's
  (`kToastDismiss`): the provider isn't told, as nothing was answered. Its
  button works as before.
- It's pressed like a button: held down on it, the whole pill shrinks to
  `toastPressScale` (key `kToastKey`); let go on it, it springs back and goes.
  Moved off it before letting go, it springs back at once and stays, and the
  release does nothing (decision 185).
- `toastHit` (toast.h) says what a click on it is, for the island
  (`hitTest`) and a window (`windowHitTest`) alike.
- Every toast is a button's height (`smallButtonSize`) plus its padding,
  button or not.

**Consequences.** The pill's press is `ToastLayer::press`, a scale about its
middle; `PillRenderer::pressElement` and `ProviderWindow::press` send
`kToastKey` there instead of to an element.
