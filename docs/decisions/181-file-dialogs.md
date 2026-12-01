# 181: A file dialog has an island of its own, which picks its file

Status: Accepted

**Context.** Choosing a file in Windows' Open or Save dialog means walking
folders, while the island's search already finds any file in a few letters.
The user asked for the island to come to the dialog: a pill under it, whose
pick goes to the dialog, with a menu that fits.

Windows has no event for "a file dialog opened". Both kinds (today's, and the
old-style one) are a top-level dialog, class `#32770`, with Explorer's file
view inside (`DUIViewWndClassName`, `SHELLDLL_DefView`); message boxes, Print
and Font are `#32770` without it. Apps that draw their own picker can't be
told apart from any other window.

Two builds came first, and both were turned down on a real PC:

1. *The island itself moved under the dialog.* Music, alerts and the timer
   don't belong under a dialog.
2. *A hand-drawn pill window, and the island lent to the dialog while its
   card was open* (made invisible, jumped there, shown in the pill's place).
   It flickered whichever way the jump was hidden, came back half way when
   the dialog was dragged, and the pill, drawn apart from the renderer, was
   a black shape a pixel off the dialog. One island can't be in two places.

**Decision.** The dialog gets a second island.

- *Noticing.* `platform/file_dialog_watcher` hooks foreground changes and
  asks `core/file_dialog.h: isFileDialog` about the window in front, by class
  names. An old-style dialog builds its view after it shows, so a bare
  `#32770` is looked at once more, `pickerRecheck` later. While one is in
  front, two more hooks on its thread alone say when it moves or closes.
  The app's own windows in front change nothing (the island's card has the
  keys while the dialog waits); another app's window in front ends it.
- *A second island.* Core was always able to: its state, rules and layout
  are values and pure functions. The dialog's island has its own
  `IslandState`, scene, `PillRenderer`, render layer (with its own
  Compositor), interaction window (`platform/interaction_layer` makes two)
  and `ProviderRegistry`. The app's handlers work on "the island" through
  main.cpp's globals, so the second one stands in their place: `At` swaps
  the two sets for a scope, and each island's window callbacks and its
  registry's dispatch open one. With no dialog in front nothing is swapped,
  so the island runs exactly the code it ran before. One timer serves both.
- *Its one activity.* A second `SearchProvider` (`SearchHooks::forDialog`)
  in that registry, kept in memory only. It's an activity there: a pill
  with a search glyph and "Find a file", whose card is the search card:
  files and folders only, nothing before something is typed. A result is
  shown in the dialog (`SearchHooks::giveToDialog`): the dialog opens its
  folder, and a file's name is put in "File name" (`isFileNameField` picks
  the field), the keys there. The folder is opened the way a person does it:
  its path in "File name", confirmed, which a file dialog answers by going
  there and staying open; the name follows `pickerRecheck` later, as going
  there empties the field. A file is never confirmed for the user: that
  chooses it and closes the dialog before they've seen what went in (as
  first built), and pasting the path alone (as built next) left the dialog
  showing another folder. Its menu (`pickingMenu`, decision 086): Show in
  dialog (a folder: Open folder), Go to its folder, Copy path; nothing that
  starts something else, and no "Remove from history", as the card shows no
  history.
- *Where it hangs* (`placeByDialog`). Its layer is the canvas's size with
  the island centred along its top, so it's moved with the dialog as one
  piece, by moving windows, with no morph to lag behind. It hangs from the
  dialog's bottom edge, and its card, with less than `pickerCardRoom` there,
  moves up over the dialog's lower part. With no room for the pill under the
  dialog it stands on the dialog's top edge instead: the layer's bottom is
  the dialog's top, its scenes are laid out standing (`standingOn`: the
  bottom edge fixed, so the card grows upward from where the pill is), and
  the shape is the other way up, flat and flared along its bottom
  (`Scene::standing`, the blob's `shape.Up`), so it flows into the dialog.
  What's in it is laid out as ever. A dialog as tall as the screen has no
  side to give, so the island floats inside it: a pill round all over, with
  no flares (`Scene::floating`), `pickerFloatGap` above the bottom of the
  file list (the `SHELLDLL_DefView` child's rectangle), which keeps the
  list's scrollbar in sight, and standing, so its card opens upward over the
  list. Hung from the dialog's top over the title bar, as tried first, it
  showed every pixel the frame was off by. The dialog's frame is read once
  more `pickerRecheck` after its last move: a maximize is reported mid-way.
  It's taken less the one-pixel border Windows draws inside it, so no line
  shows between the dialog and its island.
- *Its own manners.* It can't be lifted. Its card has no top band that
  closes it (`Content::noTopBand`, decision 108): its top is the dialog's
  edge. It fades in and out over `pickerFade`. Search's shortcut, with a
  dialog in front, opens its card instead of the island's, and again closes
  it. Closed with the keys still on it (Esc), the dialog gets them back.

**Consequences.**

- An alert there is its own: "Path copied" shows on the dialog's island.
- A dialog of an app running as administrator doesn't take the path from an
  island that isn't: Windows blocks the message, simulated keys too (UIPI).
  The clipboard is shared, so the path is copied instead, the dialog comes
  in front and its island says "Path copied / Paste it into the File name
  box". Focus is wherever the user left it in the dialog. Double Ctrl isn't
  heard there either: Windows gives a low-level keyboard hook none of an
  elevated window's keys. Listary has the same limits. Getting past them
  means a signed `uiAccess` build; not done here.
- Standing, a card taller than the room over the dialog is cut off by the
  screen's top, and a press still squashes the island toward its top.
- The dialog's island is drawn at the main island's monitor's scale: on
  another monitor with another scale it's that much larger or smaller.
- The text goes with a timeout (`pickerSendTimeout`) and the confirm is
  posted, so a hung app or the dialog's own box ("can't be found") never
  holds the island (decision 144).
- A folder that takes longer than `pickerRecheck` to open may empty the
  field after the name went in.
- `At` is a trade: a second island for a few dozen lines, against globals
  that mean "whichever island is being worked on". Anything new that must
  be the main island's alone says so (`g_seat == Seat::Island`, or
  `At island(Seat::Island)`).
- Rules tested in `tests/file_dialog_tests.cpp`,
  `tests/search_picking_tests.cpp` and `tests/scenarios/top_band.scenario`.
  The watcher, the second island's windows and the dialog taking a path
  need a Windows run.
