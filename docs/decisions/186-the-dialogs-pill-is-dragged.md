# 186: The file dialog's pill is dragged about its dialog

Status: Accepted (amends 181)

**Context.** The dialog's island floats inside the dialog, over the bottom
of the file list (decision 181). There it can cover the last rows, the very
ones wanted. The user asked to be able to move it: sideways, or to the top
of the list, with the vertical drag not following the mouse but only showing
that it can go, until the mouse has gone half the way. They also asked for
its outline to go when glass is off: a file dialog is never as dark as the
island, and the line looked stuck on.

**Decision.**

- *A spot of the user's* (`core/file_dialog.h: DialogSpot`): how far from
  the dialog's middle, and which end of the file list. `placeByDialog` puts
  the island there: at the bottom standing, its card opening upward; at the
  top hanging, its card opening down. Kept inside the dialog sideways.
- *The drag* (`dragSpot`). The resting pill is pressed and carried; past
  `dragStartDistance` it's a drag and the release is no click. Sideways it
  follows the pointer. Up or down it only leans toward the list's other
  end, up to `pickerPullMax`, the further the more: a hint, not a move.
  Carried half the way there, it's there at once, and the way back is
  measured from that point. Rubber-banding with a snap, in the words of
  other systems; "sticky dragging" names it as well.
- *Why not follow the mouse up and down.* Between the two ends the pill
  would sit in the middle of the list, covering rows whichever way: only
  the ends are places to be. Leaning says there's another one.
- *By the cursor's place on the screen*, not the point in the island: the
  island's own windows move with the drag. An open card isn't dragged. The
  note by an elevated app's dialog is: it covers rows as well.
- *For that dialog only.* Each dialog starts with the pill at the bottom,
  in the middle (kept from dialog to dialog, as first built, the user turned
  down): it's moved out of the way of something, and the next dialog's
  something is elsewhere.
- *The outline* (decision 181) is glass's only: solid, the island has no
  rim there, as anywhere (decision 169).

**Consequences.**

- Changing ends is a glide over `pickerMove`: the island is at its new end
  at once (standing becomes hanging in one step, unseen: the pill is the
  same round shape either way), pulled back by the whole way it came
  (`SpotDrag::travel`), and that pull is eased out (`easedOut`), its windows
  moved a step at a time. The first build jumped, which read as too fast.
- Let go while leaning, it eases back upright over `pickerSettle`
  (`easedOut`), its windows moved a step at a time: the first build
  jumped, and with the lean made stronger at the user's asking
  (`pickerPullMax` 14 to 40), the jump showed.
- Rules tested in `tests/file_dialog_tests.cpp`. The pointer handling needs
  a Windows run.
