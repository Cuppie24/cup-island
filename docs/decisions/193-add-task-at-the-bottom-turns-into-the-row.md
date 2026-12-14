# 193: "Add task" at the bottom, turning into the row being written

Status: Accepted (amends 132; 141's lower row is kept). Core tested; the look on Windows needs a run.

**Context.** "+ Add task" sat at the top of a group, and clicked it stayed
there with the row being written opening under it (decision 132). The user
wanted it where a list ends, and the row to take the button's place, so
adding several tasks in a row reads top to bottom with no interruption.

**Decision.**
- "+ Add task" is the last row of a group's card, under its tasks (open,
  then solved).
- Clicked (`task.write.<group>`), the button is replaced by the row being
  written, in the same place, with the keys (`TextInput::autoFocus`).
- Enter adds the task (above the row, at the end of the open ones) and keeps
  the row, emptied and with the keys, at the bottom: the next one can be
  typed at once. Blank Enter adds nothing.
- Left (a click elsewhere, Tab) or Esc: as in 132, what's in it is added if
  it isn't blank (Esc drops it), and the button is back in its place.

**Consequences.** While writing, the group has no "Add task" button; the
row is the only way in, which is where the user's keys already are.
