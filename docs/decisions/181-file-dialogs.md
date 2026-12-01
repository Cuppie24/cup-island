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
  with a search glyph and "Fast search", whose card is the search card:
  files and folders only, nothing before something is typed. A result is
  shown in the dialog (`SearchHooks::giveToDialog`): the dialog opens its
  folder, and a file's name is put in "File name" (`isFileNameField` picks
  the field), the keys there. The folder is opened through the dialog's
  address bar: it's asked to become a field, the path is put in the field
  that appears (`isAddressField`) and Enter is posted to it, a step every
  `pickerRecheck`. Asked three ways in turn until the field is there: a
  click posted to the crumbs' empty end; F4 with the keys on the file list;
  Alt+D. (Alt+D alone, tried first, did nothing on the user's Russian
  Windows: that shortcut is another letter in some languages. The log says
  which way worked.) The dialog itself is never confirmed. Confirming it
  with a file chose the file and closed it before the user had seen what
  went in (as first built); with a folder in "File name" it opens the folder
  in an Open or Save dialog, but a folder picker takes that as its answer
  and closes too (as built third, and found on a real PC). Pasting the path
  alone (as built second) left the dialog showing another folder. An
  old-style dialog has no such bar: it gets the whole path in "File name".
  Its menu (`pickingMenu`, decision 086): Show in
  dialog (a folder: Open folder), Go to its folder, Copy path; nothing that
  starts something else, and no "Remove from history", as the card shows no
  history.
- *Where it is* (`placeByDialog`). Its layer is the canvas's size with the
  island centred in it, so it's moved with the dialog as one piece, by
  moving windows, with no morph to lag behind. It floats inside the dialog:
  a pill round all over, with no flares (`Scene::floating`),
  `pickerFloatGap` above the bottom of the file list (the `SHELLDLL_DefView`
  child's rectangle), which keeps the list's scrollbar in sight. It stands
  there (`standingOn`: its bottom edge fixed), so its card opens upward over
  the list. Its rim goes all the way round in `pickerOutlineColor`, glass or
  not: with no screen edge behind it, a dark island on a dark dialog all but
  vanished. Hanging from the dialog's bottom edge, standing on its top one
  with the shape the other way up (`Scene::standing`, the blob's `shape.Up`)
  and hanging inside from its top were each built first; each depended on
  the room around the dialog and showed every pixel its frame was off by, and
  the user picked the one that's the same everywhere. They remain for a
  dialog whose file list isn't found. The dialog's frame is read once more
  `pickerRecheck` after its last move (a maximize is reported mid-way), less
  the one-pixel border Windows draws inside it.
- *Its own manners.* It can't be lifted. Its card has no top band that
  closes it (`Content::noTopBand`, decision 108): its top is the dialog's
  edge. It fades in and out over `pickerFade`. Search's shortcut, with a
  dialog in front, opens its card instead of the island's, and again closes
  it. Closed with the keys still on it (Esc), the dialog gets them back.

**Consequences.**

- An alert there is its own: "Path copied" shows on the dialog's island.
- By a dialog of an app running as administrator the island is only a
  note, from an island that isn't elevated: a warning glyph and "Not
  for admin apps" (any longer and the pill cut it off), taking no clicks or keys. Windows lets nothing
  through to such a dialog (UIPI): no text, no simulated keys, and Double
  Ctrl isn't heard while it has the keys (a low-level keyboard hook gets
  none of an elevated window's). Copying the path and saying "paste it
  yourself" was built and turned down; so was showing nothing, which looked
  like the island had broken. Which dialog is one is asked of Windows (its
  process's integrity level against ours): a message to such a window is
  dropped without a word and reads as sent. Listary has the same limits.
  Getting past them means a signed `uiAccess` build; not done here. (The
  provider still copies the path and says so if a dialog gives it no "File
  name" field to use.)
- A card taller than the room above the pill is cut off by the screen's
  top, and a press still squashes the island toward its top.
- The outline is light: a light theme's island on a light dialog has only
  its shadow. `pickerOutlineColor` can be set per theme.
- F4 and Alt+D, when the click doesn't do it, are typed for the user: a
  modifier they still hold is let go first.
- The dialog's island is drawn at the main island's monitor's scale: on
  another monitor with another scale it's that much larger or smaller.
- Text goes with a timeout (`pickerSendTimeout`) and Enter is posted, so a
  hung app or the dialog's own box ("can't be found") never holds the island
  (decision 144).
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
