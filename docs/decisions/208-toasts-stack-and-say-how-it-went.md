# 208: Toasts stack, and say whether it worked

Status: Accepted (amends 071, 121, 199, 200). The motion on Windows needs a run.

**Context.** One toast at a time: a new one took the old one's place at once,
so two quick deletes or a delete then a "Copied" lost the first note before
it could be read. And a toast that said something worked looked just like one
that said it failed.

**Decision.**
- **A stack.** A card and a window each keep a stack of toasts, oldest first
  (`CardOverlays::toasts`, `OpenWindow::toasts`; `toast_stack.h`). A new one
  comes in at the bottom, where a single toast sits, and pushes the others up,
  `toastStackGap` apart. Past `toastStackMax` (3) the oldest goes.
- **Each on its own clock.** Undo toasts keep `toastDuration` and their bar;
  notes keep `toastNoteDuration` (decision 204). Hover holds only the one under
  the pointer (decision 199), and a click on a pill sends only that one away
  (decision 200). Each toast has an id (`Toast::id`, from `lastToastId`), its
  pill's key is `toast/<id>`, and its items' keys start with it.
  `ToastClosed` and `ToastHeld` name the id.
- **One Undo.** A provider's Undo undoes its last action. When a new toast
  carries the same action as an older one in the stack, the older one loses its
  button and goes on as a note, ending no later than a note would from then.
  Otherwise its Undo would undo the newer thing.
- **Motion.** Only the bottom toast slides past the card's edge as it comes and
  goes (`ToastScene::slide`; the others' is 0). One above it that goes fades in
  place. The rest glide to their new places, both ends given (decision 008),
  over `toastSlideDuration` (`ToastLayer::glideFrom`, a container of its own
  between the frame and the sliding layer). A `ToastStack` keeps one
  `ToastLayer` per id, and drops a gone one's visuals once it has faded.
- **Whether it worked.** `Toast::kind`: `Success` puts a ✓
  (`Glyph::Success`, CompletedSolid) in `successColor` before the text, `Error`
  a ✕ (`Glyph::Failure`, StatusErrorFull) in `dangerColor`, `Neutral` nothing.
  An icon's colour is `Icon::tone`. Light themes have a darker green. The pill
  is as tall as any (decision 200). Copy logs, Copy to clipboard and Export
  set it; "Task deleted · Undo" is neutral.

**Consequences.** `Scene::toasts` and `WindowScene::toasts` replace the single
toast. The floating timer still uses one `ToastLayer` of its own.
