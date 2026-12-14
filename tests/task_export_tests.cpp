// A task group exported from its menu (decision 197): the text in each format,
// the file's name, and the question over Pomodoro's window, its choices and
// its two answers, end to end through the registry.

#include "core/dialog.h"
#include "core/window_layout.h"
#include "expect.h"
#include "providers/pomodoro/pomodoro_provider.h"
#include "providers/pomodoro/task_export.h"
#include "providers/provider_registry.h"

#include <string>

namespace cup::test {
namespace {

TaskGroup sample()
{
    TaskBoard board;
    board.apply(inGroup(1, todo_action::kAdd), "Write, then \"test\"\nShip");
    board.apply(inGroup(1, std::string(todo_action::kToggle) + "2"), "");
    board.apply(std::string(task_action::kRenameGroup) + "1", "Work");
    return board.groups()[0];
}

void formatTests()
{
    TaskGroup g = sample();
    expect(exportGroup(g, TaskExport::Markdown) == "# Work\n\n- [ ] Write, then \"test\"\n- [x] Ship\n", "Markdown: a heading and a checklist");
    expect(exportGroup(g, TaskExport::Text) == "Work\n\n☐ Write, then \"test\"\n☑ Ship\n", "Text: the name, then a box per task");
    expect(exportGroup(g, TaskExport::Csv) == "Group,Task,Done\r\nWork,\"Write, then \"\"test\"\"\",no\r\nWork,Ship,yes\r\n",
           "CSV: a header, a row per task, quoted where it must be");
    expect(exportGroup(g, TaskExport::Json) ==
               "{\n  \"group\": \"Work\",\n  \"tasks\": [\n    { \"text\": \"Write, then \\\"test\\\"\", \"done\": false },\n"
               "    { \"text\": \"Ship\", \"done\": true }\n  ]\n}\n",
           "JSON: the group and its tasks, quotes escaped");
    TaskGroup empty{ .id = 3, .name = "Back\\slash" };
    expect(exportGroup(empty, TaskExport::Json) == "{\n  \"group\": \"Back\\\\slash\",\n  \"tasks\": []\n}\n" &&
               exportGroup(empty, TaskExport::Markdown) == "# Back\\slash\n",
           "no tasks: just the group");
    expect(exportFileName("Work", TaskExport::Markdown) == "Work.md" && exportFileName("a/b: c?", TaskExport::Csv) == "ab c.csv" &&
               exportFileName(" .. ", TaskExport::Json) == "Tasks.json" && exportFileName("Notes.", TaskExport::Text) == "Notes.txt",
           "file names: what Windows won't have left out, never empty");
}

// The menu's Export, the question, a choice picked, and each answer.
void questionTests()
{
    std::string copied, savedFormat;
    std::optional<TaskFile> asked;
    std::function<void(TaskFileSaved, const std::string&)> finish;
    PomodoroHooks hooks{
        .copyText = [&](const std::string& text) { copied = text; return true; },
        .saveFile = [&](TaskFile file, std::function<void(TaskFileSaved, const std::string&)> done) { asked = file; finish = done; },
    };
    ProviderRegistry::Store store{
        .load = [&](const std::string&, const std::string& key) { return key == PomodoroProvider::kExportKey ? savedFormat : std::string(); },
        .save = [&](const std::string&, const std::string& key, const std::string& text) { if (key == PomodoroProvider::kExportKey) savedFormat = text; },
    };
    IslandState state;
    Ms now{ 0 };
    ProviderRegistry registry([&](const Event& e, const char*) { state = reduce(state, e, now); }, [&] { return now; }, store);
    registry.add(std::make_unique<PomodoroProvider>(false, hooks));
    registry.start("pomodoro");
    state = reduce(state, PillClicked{}, now);
    state = reduce(state, CardOpened{ PomodoroProvider::kPanelId }, now);
    registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kOpenWindow, 0 });
    const WindowKey key{ "pomodoro", PomodoroProvider::kWindowId };
    auto in = [&](const std::string& id, float value = 0, const std::string& text = "") { registry.route({ "pomodoro", "", id, value, text, key.windowId }); };
    auto dialog = [&]() -> const Dialog* { const OpenWindow* w = findWindow(registry.windows(), key); return w && w->dialog ? &*w->dialog : nullptr; };
    auto toast = [&] { const OpenWindow* w = findWindow(registry.windows(), key); return w && w->toast ? w->toast->text : std::string(); };
    expect(findWindow(registry.windows(), key), "its window open");
    in(inGroup(1, todo_action::kAdd), 0, "Write\nShip");

    in(std::string(task_action::kAskExport) + "1");
    const Dialog* d = dialog();
    expect(d && d->title == "Export “Tasks”" && d->message == "2 tasks." && d->choices == std::vector<std::string>{ "Markdown", "Text", "CSV", "JSON" } &&
               d->chosen == 0 && d->confirmLabel == "Export" && d->secondLabel == "Copy to clipboard",
           "Export: a question with the formats, Markdown first, Export and Copy to clipboard");
    // Laid out: the formats as one Segments control, Cancel, Copy to clipboard and Export, in that order.
    auto measure = [](const Text& x) { return 7.0f * static_cast<float>(x.value.size()); };
    WindowScene scene = windowLayout(*findWindow(registry.windows(), key), { 1000, 800 }, 0, now, measure);
    const Placed *segments = nullptr, *cancel = nullptr, *second = nullptr, *confirm = nullptr;
    for (const Placed& p : scene.dialog ? scene.dialog->elements : std::vector<Placed>{}) {
        if (std::holds_alternative<Segments>(p.item)) segments = &p;
        if (auto* b = std::get_if<Button>(&p.item)) {
            if (b->actionId == kDialogCancel) cancel = &p;
            if (b->actionId == kDialogSecond) second = &p;
            if (b->actionId == kDialogConfirm) confirm = &p;
        }
    }
    expect(segments && cancel && second && confirm && segments->frame.y < confirm->frame.y && cancel->frame.x < second->frame.x &&
               second->frame.x < confirm->frame.x && confirm->frame.x + confirm->frame.width <= scene.dialog->panel.x + scene.dialog->panel.width,
           "laid out: the formats over Cancel, Copy to clipboard and Export, inside the panel");
    WindowHit csv = segments ? windowHitTest(scene, { segments->frame.x + segments->frame.width * 5 / 8, segments->frame.y + segments->frame.height / 2 })
                             : WindowHit{};
    expect(csv.part == WindowPart::Content && csv.hit && csv.hit->action.actionId == std::string(kDialogChoice) + "2", "a click on CSV picks it");
    if (csv.hit) registry.route(csv.hit->action);
    expect(dialog() && dialog()->chosen == 2, "picked: the question stays, CSV lit");

    in(kDialogSecond);
    expect(!dialog() && copied == "Group,Task,Done\r\nTasks,Write,no\r\nTasks,Ship,no\r\n" && toast() == "“Tasks” copied as CSV" && savedFormat == "2",
           "Copy to clipboard: the group as CSV on the clipboard, a toast says so, CSV remembered");

    in(std::string(task_action::kAskExport) + "1");
    expect(dialog() && dialog()->chosen == 2, "asked again: the last format picked comes up first");
    in(std::string(kDialogChoice) + "0");
    in(kDialogConfirm);
    expect(!dialog() && asked && asked->name == "Tasks.md" && asked->extension == "md" && asked->fileType == "Markdown file" &&
               asked->text == "# Tasks\n\n- [ ] Write\n- [ ] Ship\n",
           "Export: the save dialog asked for Tasks.md, with the Markdown in it");
    if (finish) finish(TaskFileSaved::Saved, "Tasks.md");
    expect(toast() == "Saved Tasks.md", "saved: a toast names the file");
    in(std::string(task_action::kAskExport) + "1");
    in(kDialogCancel);
    expect(!dialog(), "Cancel: gone, nothing sent");
    registry.stop("pomodoro");
    if (finish) finish(TaskFileSaved::Failed, ""); // answered after the app stopped it: nothing happens
}

} // namespace

void runTaskExportTests()
{
    formatTests();
    questionTests();
}

} // namespace cup::test
