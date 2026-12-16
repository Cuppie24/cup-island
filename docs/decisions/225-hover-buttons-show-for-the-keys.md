# 225: Buttons shown on hover show for the keyboard too

Status: Accepted. Core tested; the look on Windows needs a run.

**Context.** A row's secondary button (`Button::revealOnHover`, decision
020: a task's delete) is hidden until the pointer is on its row. It was
always a stop for the keys (decisions 031, 104), but in a provider's window
nothing told the drawing where the keys were: Tab landed on the delete and
drew a focus ring round nothing. On the island it already worked, because
focus lights what hover lights (decision 031: the hover point is the
focused stop's while the keyboard leads). The user asked that every such
button appear on Tab focus and be pressable with the keyboard alone.

**Decision.** A row's buttons shown on hover also show while the keyboard's
stop is anywhere in that row.

- `windowFocusRow` (core, `window_keys.h`) names the page's row a stop is
  in, the same name `windowRowAt` gives the pointer; none for the sidebar,
  the footer or a stop that's gone.
- `ElementVisuals::setFocusedRow` keeps it beside the hovered row: a button
  is revealed if its row is either. The two are separate, so the pointer
  resting on another row doesn't hide what the keys are on, and the reverse.
- The window sets it wherever it draws the focus ring (`showFocus`), so it
  follows Tab, the arrows, a page change, and goes with the ring on a click.
- The order is unchanged: reading order, so a task's box, then its delete,
  then the next task. Enter or Space presses it; the ring (decision 033) is
  the focus indicator.

**What stays for the pointer only.** A card's drag line
(`Button::revealWithSlot`, decision 129) carries a card by dragging; it has
no press, so it's no stop and doesn't show for the keys. Everything else in
a window (a card's "…", the title bar, the sidebar) is always shown.

**Consequences.** The tests Tab from a task's box to its delete and back,
check both stops name the task's row, and press the delete with Enter; on
the island's to-do list, that the delete's stop lights its own row.
