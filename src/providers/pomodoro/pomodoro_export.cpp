// A task group exported from its menu (decision 197): a question over the
// window with the formats to pick from, then a file (the app's save dialog)
// or the clipboard. What the text is: task_export.h.

#include "providers/pomodoro/pomodoro_provider.h"
#include "providers/pomodoro/task_export.h"

#include <algorithm>
#include <charconv>

namespace cup {
namespace {

// The group a "<prefix><id>" action names; 0 if it isn't that action.
std::uint64_t groupOf(const std::string& action, const char* prefix)
{
    if (action.rfind(prefix, 0) != 0) return 0;
    std::uint64_t id = 0;
    std::from_chars(action.data() + std::char_traits<char>::length(prefix), action.data() + action.size(), id);
    return id;
}

// "3 tasks, 1 done": what's going, at a glance (decision 202).
std::string countOf(const TaskGroup& g)
{
    const auto& items = g.tasks.items();
    std::size_t count = items.size();
    auto solved = static_cast<std::size_t>(std::count_if(items.begin(), items.end(), [](const Todo& t) { return t.done; }));
    std::string text = std::to_string(count) + (count == 1 ? " task" : " tasks");
    return solved ? text + ", " + std::to_string(solved) + " done" : text;
}

} // namespace

bool PomodoroProvider::exportAction(const Action& action)
{
    namespace task = task_action;
    const std::string& id = action.actionId;

    if (std::uint64_t asked = groupOf(id, task::kAskExport)) {
        const TaskGroup* g = tasks_.group(asked);
        if (!g) return true;
        // The last format picked comes up first: one export is usually like the one before.
        std::size_t last = 0;
        std::string saved = host_->load(kExportKey);
        std::from_chars(saved.data(), saved.data() + saved.size(), last);
        // Tidy (decision 202): "Format" over the formats, Copy and Save file side by side, a ✕ in the corner.
        Dialog question{ .title = "Export \u201C" + g->name + "\u201D", .message = countOf(*g), .confirmLabel = "Save file",
                         .confirmAction = task::kExportSave + std::to_string(g->id), .windowId = kWindowId,
                         .chosen = std::min(last, kTaskExports.size() - 1), .secondLabel = "Copy",
                         .secondAction = task::kExportCopy + std::to_string(g->id), .pills = true, .confirmGlyph = Glyph::Download,
                         .secondGlyph = Glyph::Copy, .choicesLabel = "Format" };
        for (TaskExport f : kTaskExports) question.choices.push_back(exportLabel(f));
        host_->ask(std::move(question));
        return true;
    }

    std::uint64_t saving = groupOf(id, task::kExportSave), copying = groupOf(id, task::kExportCopy);
    if (!saving && !copying) return false;
    const TaskGroup* g = tasks_.group(saving ? saving : copying);
    if (!g) return true; // gone meanwhile
    auto index = static_cast<std::size_t>(std::clamp(action.value, 0.0f, static_cast<float>(kTaskExports.size() - 1)));
    TaskExport format = kTaskExports[index];
    host_->save(kExportKey, std::to_string(index));
    std::string text = exportGroup(*g, format);
    std::string name = "“" + g->name + "”";

    if (copying) {
        bool copied = hooks_.copyText && hooks_.copyText(text);
        host_->toast({ .text = copied ? name + " copied as " + exportLabel(format) : std::string("Couldn’t copy to the clipboard"),
                       .kind = copied ? ToastKind::Success : ToastKind::Error, .windowId = kWindowId }); // a ✓ or a ✕ (decision 208)
        return true;
    }
    if (!hooks_.saveFile) return true;
    TaskFile file{ .name = exportFileName(g->name, format), .fileType = exportFileType(format), .extension = exportExtension(format), .text = text };
    // Later, once the dialog's answered: the provider may have stopped meanwhile (the app quitting).
    hooks_.saveFile(std::move(file), [this](TaskFileSaved saved, const std::string& fileName) {
        if (!host_ || saved == TaskFileSaved::Cancelled) return;
        bool ok = saved == TaskFileSaved::Saved;
        host_->toast({ .text = ok ? "Saved " + fileName : std::string("Couldn’t save the file"), .kind = ok ? ToastKind::Success : ToastKind::Error,
                       .windowId = kWindowId });
    });
    return true;
}

} // namespace cup
