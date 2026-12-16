# 224: "Add task" is as tall as a task's row

Status: Accepted (supersedes 141; amends 193). Core tested; the look on Windows needs a run.

**Context.** "+ Add task" was a lower row than a task's (decision 141:
`Button::low`, 24 against 32), from when it sat at the top of every group.
Since decision 193 it's the last row and turns into the row being written
in its place, which is a task's height: every click made the card 8 px
taller and pushed everything under it down, and back again on Esc. The
user asked for no jump.

**Decision.** "+ Add task" is an ordinary compact button, `smallButtonSize`
tall like a task's box, in a row as tall as a task's. Turning into the row
being written and back changes no frame but its own content. `Button::low`
and `lowButtonHeight` are gone: nothing else used them.

**Consequences.** Each group's card is 8 px taller than under 141. The
tests lay the page out before the click, while writing and after Esc, in
an ordinary window and a maximized one (decision 209), and check the row
and what's under the card stay where they were.
