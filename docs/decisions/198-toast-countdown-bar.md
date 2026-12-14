# 198: A toast's countdown bar, held by the pointer

Status: Accepted (amends 071, 121). The look on Windows needs a run.

**Context.** A toast ("Task deleted · Undo") goes by itself after
`toastDuration` (decisions 071, 121), with no sign of how long it has left.
Reaching for Undo, the user could see it slide away under the pointer.

**Decision.**
- A bar `toastBarHeight` (2 px) tall runs along the pill's bottom, cut by the
  pill's round ends as its edge is. It is full when the toast comes and shrinks
  from the right, linearly, to nothing as it goes, in `captionTextColor`.
- The pointer on the toast holds it: its clock stops with the time it had left
  (`Toast::heldLeft`) and the bar stops where it is, in `buttonColor`. When
  the pointer leaves, that time runs on from then (`until` moves on); it does
  not start over. While held there is no deadline (`toastEnd` is none), so no
  timer runs for it.
- Only a pointer that has moved onto it holds it, the same as for hover: a toast
  coming up under a pointer at rest still counts down (decision 087).
- The rule is core's (`toast.h`: `startToast`, `holdToast`, `toastEnd`): the
  island's card through `ToastHeld`, a window's through
  `ProviderRegistry::holdWindowToast`. The platform only says whether the
  pointer is on it, and draws `ToastScene::until/duration/heldLeft`.

**Consequences.** Composition doesn't report where the bar is (decision 008),
so each change sets its scale from the fraction core's numbers give, then
starts one keyframe animation from there to 0 over the time left. A
re-layout with the same `until` and `heldLeft` leaves it running.
`ToastScene` carries the timing, so a scene changes when the toast is held or
let go.
