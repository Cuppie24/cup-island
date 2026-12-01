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
  Which end it's at is which side of the middle of the way the pointer is
  on: over it, the island goes there; back over it, it comes back
  (`dragStartDistance` either side of the line changes nothing). First the
  way back was measured from where the pointer had crossed, so a pointer
  just past the middle had as far again to go to undo it. Rubber-banding with a snap, in the words of
  other systems; "sticky dragging" names it as well.
- *Why not follow the mouse up and down.* Between the two ends the pill
  would sit in the middle of the list, covering rows whichever way: only
  the ends are places to be. Leaning says there's another one.
- *By the cursor's place on the screen*, not the point in the island: the
  island's own windows move with the drag. An open card isn't dragged. The
  note by an elevated app's dialog is: it covers rows as well.
- *What's kept.* Where it was left sideways: the next dialog's starts
  there, and the next run's (`file-dialog-island/shift` in the store,
  decision 028). Not which end: every dialog starts with it at the bottom.
  (Both kept, as first built, and then neither, the user turned down in
  turn: the top is for getting out of the way of this dialog's last rows;
  left or right is where they like it.)
- *The outline* (decision 181) is glass's only: solid, the island has no
  rim there, as anywhere (decision 169).

- *What moves how.* The island's layer is a window: it's moved at once,
  as one piece with the dialog, and sideways with the pointer. Up and down
  nothing is moved as a window. The layer takes in both of the island's
  places and a card's height from each (`DialogPlace::height`), and the
  island's place in it is a line (`DialogPlace::line`) it hangs from or
  stands on: leaning and changing ends change the line, the scene is laid
  out again, and the renderer animates it there like any morph, over
  `pickerLean`, `pickerSettle` (let go) or `pickerMove` (to the other end:
  a spring that does more of its moving early, `pickerMoveSnap`, so it's
  seen to set off the moment the pointer crosses the middle).
  First built the other way, the windows stepped along on a timer: that
  isn't in step with the screen, so it stuttered, and at the change of ends
  the island showed for a frame where it wasn't (its place in the layer and
  the layer's place on the screen changed in different frames).

**Consequences.**

- Rules tested in `tests/file_dialog_tests.cpp`. The pointer handling and
  the look of the glide need a Windows run.
