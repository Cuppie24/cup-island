# 197: A task group exported from its menu, as a file or onto the clipboard

Status: Accepted (amends 122, 142).

**Context.** People keep Pomodoro's tasks in groups (decision 117) and want
them elsewhere: a note, a spreadsheet, a chat. Nothing let a group leave the
app. The window's question (decision 122) had one answer and no way to pick
anything but text in a field (decision 142).

**Decision.** A group's "…" menu (and its right-click, decision 196) has
**Export…** after Rename, dim while the group has no tasks. It asks over the
window: "Export “Work”", how many tasks and how many are solved, a Segments
control with the formats, then Cancel, **Copy to clipboard** and **Export**.
- Formats, all with the group's name and each task's solved state, in the
  order the card shows them: **Markdown** (a heading and a `- [ ]` / `- [x]`
  checklist, as GitHub, Obsidian and Notion read one), **Text** (☐ / ☑),
  **CSV** (`Group,Task,Done`, RFC 4180; written with a byte order mark, so
  Excel reads it as UTF-8), **JSON** (`group`, `tasks: [{ text, done }]`).
- The last format used comes up first next time (store key `exportformat`).
- Export opens Windows' Save As over the window, the group's name as the
  file's (less what Windows won't have in one). Saved or not saved, a toast
  says so; cancelled, nothing. Copy to clipboard puts the text there and a
  toast says which format.
- The question's choices and second answer are the host's, for any
  provider: `Dialog::choices` / `chosen` and `secondLabel` / `secondAction`.
  The pick stays in the host (a click sends `dialog.choice.<n>`, never to the
  provider; ← and → move it when the question has no field); whichever answer
  is chosen carries it as `Action::value`. Enter is still the confirm button.

**Consequences.** What the text is, is pure (`task_export.h`) and tested on
Linux; the clipboard and the dialog come in as `PomodoroHooks`. The dialog
runs its own message loop, so the app posts it to run after the click is
handled, never inside it. Our own Save As doesn't get the file dialog's
island (decision 181): that ignores the app's own windows.
