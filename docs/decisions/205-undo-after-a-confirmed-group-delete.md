# 205: A confirmed group delete has an Undo too

Status: Accepted (amends 122, 161's note on it). Core tested; the look on Windows needs a run.

**Context.** Deleting a group with tasks asks first (decision 122). Once
confirmed, it was gone for good: only an empty group's delete had the Undo
toast. A wrong click on the question's Delete lost every task in the group.

**Decision.**
- The question stays. Confirmed, the group goes and the same toast as an
  empty group's shows over the window ("“Work” deleted · Undo", 5 s with its
  bar, decision 204).
- Undo puts the group back where it was, with its tasks in order and their
  ticks as they were (`TaskBoard::restoreGroup`; the whole group is kept in
  `deleted_` until the next change).
- Unchanged: Delete solved / all tasks (decision 161) still has no Undo, and
  a cancelled new group (decision 194) still goes with no toast.

**Not taken.** Dropping the question now that there's an Undo: asked for an
Undo after the question, not instead of it.
