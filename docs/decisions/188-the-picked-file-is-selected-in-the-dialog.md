# 188: The picked file is selected in the dialog's list

Status: Accepted (adds to 181)

**Context.** A file picked on the dialog's island takes the dialog to its
folder and puts its name in "File name" (decision 181). The list itself
showed nothing selected: the user had the name, but not the row, and asked
for the file to be selected there.

Today's dialog draws its list itself (`DirectUIHWND` inside
`SHELLDLL_DefView`): there's no list control to send `LVM_` messages to,
and the shell's own way in (`IShellView::SelectItem`) needs code inside the
dialog's process.

**Decision.** `platform/file_dialog_select` asks through UI Automation, as
a screen reader would: under the list, the list item whose name is the
file's (case ignored), scrolled into view and selected.

- *Its name as shown.* Where Windows hides extensions, "report.pdf" is
  shown as "report". So: by its whole name first; then by its name less the
  extension, only if exactly one item is shown so. With "a.png" beside
  "a.jpg" neither is picked: the name in "File name" is right, and a wrong
  row lit would say otherwise.
- *On a thread of its own.* It's a call into another process, which may
  hang (decision 144), with UI Automation's timeouts brought down from 20
  seconds to 2. The folder may still be listing: it tries every
  `pickerRecheck` for a moment, then gives up with a line in the log.
- *After the name is in.* Selecting may make the dialog write the item's
  shown name into "File name" itself; either names the same file.

**Consequences.**

- A file far down a long list may not be found: Explorer doesn't always
  offer UI Automation the rows it hasn't drawn. The name is still in.
- An old-style dialog's list answers UI Automation too, but hasn't been tried.
- Links `OleAut32`. Needs a Windows run: nothing here is testable on Linux.
