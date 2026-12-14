# 194: Cancel on a new group's name takes the group back

Status: Accepted (amends 142). Core tested; the look on Windows needs a run.

**Context.** "New group" makes the group at once, then asks its name in a
question over the window (decision 142). Cancelling only closed the
question, so the group stayed as "Group 2". The user expected Cancel to
undo the whole thing.

**Decision.**
- `Dialog::cancelAction` (windows only): sent to the provider when its
  question is cancelled (its Cancel, or Esc). Empty, a cancel sends nothing,
  as before; the island's own card dialog is unchanged.
- Pomodoro's "Name the new group" names `group.discard.<id>`: the new group
  goes again, with no Undo toast, if it's still empty and isn't the only
  group. "Rename group" names none: cancelled, the name stays.

**Not taken.** Asking the name first and making the group only on Save:
the group's card is already on the page behind the question, which shows
where it lands, and the rest of 142 stays as it is.
