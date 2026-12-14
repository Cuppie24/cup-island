#pragma once
// A task group exported (decision 197), pure: its name and tasks, solved or
// not, as text in one of a few formats, for a file or the clipboard. What's
// in each, and what a file of it is called, is decided here; writing the file
// and the clipboard is the app's.

#include "providers/pomodoro/task_board.h"

#include <array>
#include <string>

namespace cup {

// In the order the export question shows them; its choice's index is one of these.
enum class TaskExport { Markdown, Text, Csv, Json };
inline constexpr std::array<TaskExport, 4> kTaskExports{ TaskExport::Markdown, TaskExport::Text, TaskExport::Csv, TaskExport::Json };

const char* exportLabel(TaskExport format);     // "Markdown": its choice in the question
const char* exportExtension(TaskExport format); // "md", without the dot
const char* exportFileType(TaskExport format);  // "Markdown file": the save dialog's file type

// The group as text, its tasks in the order its card shows them, each with whether it's solved:
// Markdown: "# <name>", then "- [ ] task" / "- [x] task" (a checklist, as GitHub and Obsidian read one).
// Text: the name, then "☐ task" / "☑ task". CSV: "Group,Task,Done" rows (RFC 4180, CRLF).
// JSON: { "group": name, "tasks": [ { "text", "done" } ] }. Every one ends with a line break.
std::string exportGroup(const TaskGroup& group, TaskExport format);

// A file name for it: the group's name, less what Windows won't have in one, and the extension ("Work.md").
std::string exportFileName(const std::string& groupName, TaskExport format);

} // namespace cup
