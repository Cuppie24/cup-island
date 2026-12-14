# 196: A right-click on a card's header opens its menu at the pointer

Status: Accepted (amends 142).

**Context.** A window card with a menu (a Pomodoro task group) opens it from
the "…" at its title row's end (decision 142). People right-click the group's
header expecting the same menu, as they do on a row on the island (decision
086), and nothing happened.

**Decision.** The right button let go over a card's header (from the card's
top to its title row's bottom, its whole width: the band that also picks the
card up, decision 143) opens that card's menu at the pointer:
- Its top-left at the pointer, so it opens below it. Where there isn't room
  below in the pane, it opens above, its bottom-left at the pointer. Where
  there's room neither way, on the side with more, kept in the pane.
- To the pointer's left where there's no room to the right (as the island's).
- It grows from the pointer, and keeps its spot on the card as the page
  scrolls (the point is kept in page coordinates, `Menu::at`).
- A right-click anywhere else closes an open menu; under a question, or
  while a card or row is held or carried, it does nothing.
- On the way up, not down, as Windows' own context menus.

**Consequences.** `cardHeader()` is the one definition of a header, shared by
the drag grip and the right-click. The "…" still opens the menu under itself,
right edges together; the keys work the same in either.
