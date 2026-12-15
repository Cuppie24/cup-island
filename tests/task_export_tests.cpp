// A task group exported from its menu (decision 197): the text in each format,
// the file's name, and the question over Pomodoro's window, its choices and
// its two answers, end to end through the registry.

#include "core/dialog.h"
#include "core/tokens.h"
#include "core/window_layout.h"
#include "expect.h"
#include "providers/pomodoro/pomodoro_provider.h"
#include "providers/pomodoro/task_export.h"
#include "providers/provider_registry.h"

#include <cmath>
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
    auto toast = [&] { const OpenWindow* w = findWindow(registry.windows(), key); return w && !w->toasts.empty() ? w->toasts.back().text : std::string(); };
    expect(findWindow(registry.windows(), key), "its window open");
    in(inGroup(1, todo_action::kAdd), 0, "Write\nShip");

    in(std::string(task_action::kAskExport) + "1");
    const Dialog* d = dialog();
    expect(d && d->title == "Export \u201CTasks\u201D" && d->message == "2 tasks" && d->choices == std::vector<std::string>{ "Markdown", "Text", "CSV", "JSON" } &&
               d->chosen == 0 && d->confirmLabel == "Save file" && d->secondLabel == "Copy" && d->pills && d->choicesLabel == "Format",
           "Export: a question with the formats, Markdown first, Copy and Save file as pills (decision 202)");
    // Laid out (decision 202): the title, a ✕ at its end; "Format" over the formats, as wide as the panel's
    // content; then Copy and Save file, equal pills side by side, Save file filled and last.
    auto measure = [](const Text& x) { return 7.0f * static_cast<float>(x.value.size()); };
    WindowScene scene = windowLayout(*findWindow(registry.windows(), key), { 1000, 800 }, 0, now, measure);
    const Placed *title = nullptr, *format = nullptr, *segments = nullptr, *cancel = nullptr, *second = nullptr, *confirm = nullptr;
    const std::vector<Placed> placed = scene.dialog ? scene.dialog->elements : std::vector<Placed>{}; // kept: pointers into it below
    for (const Placed& p : placed) {
        if (std::holds_alternative<Segments>(p.item)) segments = &p;
        if (auto* x = std::get_if<Text>(&p.item); x && x->value == "Format") format = &p;
        if (auto* x = std::get_if<Text>(&p.item); x && x->value == d->title) title = &p;
        if (auto* b = std::get_if<Button>(&p.item)) {
            if (b->actionId == kDialogCancel) cancel = &p;
            if (b->actionId == kDialogSecond) second = &p;
            if (b->actionId == kDialogConfirm) confirm = &p;
        }
    }
    const Rect panel = scene.dialog ? scene.dialog->panel : Rect{};
    float pad = tokens().windowDialogPadding;
    expect(title && cancel && std::get<Button>(cancel->item).glyph == Glyph::Close && std::abs(cancel->frame.y + cancel->frame.height / 2 - (title->frame.y + title->frame.height / 2)) < 1 &&
               cancel->frame.x + cancel->frame.width > panel.x + panel.width - pad - 1,
           "a \u2715 at the title's end, in place of Cancel");
    expect(format && segments && format->frame.y < segments->frame.y && std::abs(segments->frame.x - (panel.x + pad)) < 1 &&
               std::abs(segments->frame.width - (panel.width - 2 * pad)) < 1,
           "\u201CFormat\u201D over the formats, which span the panel");
    expect(second && confirm && std::get<Button>(second->item).pill && !std::get<Button>(second->item).filled && std::get<Button>(confirm->item).filled &&
               std::get<Button>(confirm->item).glyph == Glyph::Download && std::get<Button>(second->item).glyph == Glyph::Copy &&
               segments->frame.y < confirm->frame.y && second->frame.y == confirm->frame.y && second->frame.x < confirm->frame.x &&
               std::abs(second->frame.width - confirm->frame.width) < 1 && std::abs(confirm->frame.height - tokens().pillButtonHeight) < 1 &&
               std::abs(second->frame.x - (panel.x + pad)) < 1 && std::abs(confirm->frame.x + confirm->frame.width - (panel.x + panel.width - pad)) < 1 &&
               std::abs(confirm->cornerRadius - confirm->frame.height / 2) < 0.5f,
           "Copy and Save file: equal pills sharing the row, Save file filled and last");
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
