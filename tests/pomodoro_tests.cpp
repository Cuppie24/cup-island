// Pomodoro end to end (decision 009): registry + provider + reduce() +
// layout() + hitTest(), with wake-ups driven like the app's timer.

#include "core/toast_stack.h"
#include "core/dialog.h"
#include "core/hit_test.h"
#include "core/item_metrics.h"
#include "core/card_overlays.h"
#include "core/layout.h"
#include "core/tabs.h"
#include "core/tokens.h"
#include "core/tokens_json.h"
#include "core/window_fields.h"
#include "core/window_layout.h"
#include "core/window_keys.h"
#include "core/window_stage.h"
#include "core/window_menu.h"
#include "core/window_page.h"
#include "expect.h"
#include "providers/media/now_playing.h"
#include "providers/pomodoro/pomodoro_provider.h"
#include "providers/provider_registry.h"

#include <algorithm>
#include <cmath>

namespace cup::test {
namespace {

struct Island {
    IslandState state;
    Ms now{ 0 };
    ProviderRegistry registry;

    explicit Island(ProviderRegistry::Store store = {})
        : registry([this](const Event& e, const char*) { state = reduce(state, e, now); }, [this] { return now; }, std::move(store))
    {
    }

    Scene scene() const { return layout(state, now); }
    void send(const Event& e) { state = reduce(state, e, now); }

    // Click the button with this key, like the app does.
    bool press(const std::string& key)
    {
        Scene s = scene();
        for (const Placed& p : s.elements) {
            if (p.key != key) continue;
            auto hit = hitTest(s, { p.frame.x + p.frame.width / 2, p.frame.y + p.frame.height / 2 });
            if (!hit) return false;
            registry.route(hit->action);
            return true;
        }
        return false;
    }

    // The card's expand action (decision 106), as its button would send it: the
    // button is hidden while the window isn't ready (kPomodoroWindowReady).
    bool openWindow()
    {
        registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kOpenWindow, 0 });
        return true;
    }

    // The app's timer: advance to the provider's wake-up and deliver it.
    void wake()
    {
        if (auto at = registry.nextWake()) now = *at;
        registry.wakeDue(now);
        send(Tick{});
    }

    const Activity* focus() const { return findActivity(state, PomodoroProvider::kPanelId); }

    const Dialog* dialog() const { return dialogOver(state, PomodoroProvider::kPanelId); } // over its card

    // Its window (decision 106), and a click in it.
    const OpenWindow* window() const { return findWindow(registry.windows(), { "pomodoro", PomodoroProvider::kWindowId }); }
    void inWindow(const std::string& actionId) { registry.route({ "pomodoro", "", actionId, 0, "", PomodoroProvider::kWindowId }); }
    WindowScene windowScene() const { return windowLayout(*window(), { 1000, 2000 }, 0, now); }
    void showPage(const std::string& page) { registry.windowPageShown({ "pomodoro", PomodoroProvider::kWindowId }, page); } // a sidebar entry clicked
};

// The card (decision 107): a header, the time, the steps, the controls.
const std::string kStart = "expandedCenter/3/0"; // ▶, under the steps
const std::string kPause = "expandedCenter/3/1"; // the running card's controls: stop, ⏸, skip
const std::string kStop = "expandedCenter/3/0";
const std::string kTime = "expandedCenter/1/0";

const Placed* textIn(const WindowScene& scene, const std::string& value)
{
    for (const Placed& p : scene.page)
        if (auto* text = std::get_if<Text>(&p.item); text && text->value == value) return &p;
    return nullptr;
}

const Placed* buttonIn(const WindowScene& scene, const std::string& actionId)
{
    for (const Placed& p : scene.page)
        if (auto* button = std::get_if<Button>(&p.item); button && button->actionId == actionId) return &p;
    return nullptr;
}

const Placed* find(const Scene& scene, const std::string& key)
{
    for (const Placed& p : scene.elements)
        if (p.key == key) return &p;
    return nullptr;
}

// The cards (decision 107): the phase and round over the time, big and
// heavy, centred; the phases as steps under it, then the controls; the
// window's buttons in the header's right end; nothing else.
void cardTests()
{
    const Tokens& t = tokens();
    Island island;
    island.registry.add(std::make_unique<PomodoroProvider>());
    island.registry.start("pomodoro");
    island.send(PillClicked{});
    island.send(CardOpened{ PomodoroProvider::kPanelId });
    Scene dormant = island.scene();
    const Placed* time = find(dormant, kTime);
    const Placed* start = find(dormant, kStart);
    expect(dormant.size.x == t.expandedSize.x, "as wide as every card: no wider timer card any more (decision 106 over 085)");
    expect(time && std::get<Text>(time->item).value == "25:00" && std::get<Text>(time->item).style == TextStyle::Hero, "the planned time, big and heavy");
    expect(time && std::abs(time->frame.x + time->frame.width / 2 - dormant.size.x / 2) < 1, "centred");
    expect(start && std::get<Button>(start->item).primary && std::get<Button>(start->item).actionId == pomodoro_action::kStart, "▶ under it");
    expect(std::none_of(dormant.elements.begin(), dormant.elements.end(), [](const Placed& p) {
               auto* b = std::get_if<Button>(&p.item);
               return b && b->actionId == pomodoro_action::kOpenWindow;
           }) == !kPomodoroWindowReady, "the window's button only once the window is ready");
    expect(std::none_of(dormant.elements.begin(), dormant.elements.end(), [](const Placed& p) {
               auto* b = std::get_if<Button>(&p.item);
               return p.key.rfind("expandedCenter/", 0) == 0 && b && (b->glyph == Glyph::Chart || b->glyph == Glyph::Settings);
           }), "no statistics or settings buttons on the island: the window has them");
    // The header's keys number its trailing (the window's button) before its leading (slot_layout).
    auto header = [](int i) { return "expandedCenter/0/" + std::to_string(i + (kPomodoroWindowReady ? 1 : 0)); };
    const Placed* name = find(dormant, header(1));
    const Placed* dot = find(dormant, header(0));
    expect(dot && name && std::get<Text>(name->item).value == "Focus" && dot->frame.x < name->frame.x && name->frame.y < time->frame.y,
           "the phase's dot and name over the time, at the left");
    for (const Placed& p : dormant.elements)
        expect(!std::holds_alternative<TextInput>(p.item) && !std::holds_alternative<Dial>(p.item),
               "no to-dos or dial on the card: the window has them: " + p.key);

    // Running: the steps say where the session is, a focus long, a break a dot.
    island.press(kStart);
    Scene running = island.scene();
    const Placed* steps = find(running, "expandedCenter/2/0");
    expect(steps && std::get<Steps>(steps->item) == phaseSteps(0) && std::get<Steps>(steps->item).count == phaseCount(), "a step per phase");
    const Steps& phases = std::get<Steps>(steps->item);
    expect(phases.lengths.front() == StepLength::Long && phases.lengths[1] == StepLength::Dot && phases.lengths.back() == StepLength::Short,
           "focus long, a break a dot, the long break short");
    expect(stepWidth(phases, 0) > stepWidth(phases, phaseCount() - 1) && stepWidth(phases, phaseCount() - 1) > stepWidth(phases, 1),
           "...and drawn so");
    const Placed* stop = find(running, kStop);
    const Placed* pause = find(running, kPause);
    const Placed* skip = find(running, "expandedCenter/3/2");
    expect(stop && pause && skip && std::get<Button>(stop->item).glyph == Glyph::Stop && std::get<Button>(pause->item).primary &&
           std::get<Button>(skip->item).glyph == Glyph::Next && stop->frame.x < pause->frame.x && pause->frame.x < skip->frame.x &&
           steps->frame.y < pause->frame.y, "stop, ⏸ (the filled circle) and skip, under the steps");
    const Placed* round = find(running, header(2));
    expect(round && std::get<Text>(round->item).value == "round 1 of " + std::to_string(t.pomodoroRounds), "the round beside the phase");
    for (const Placed& p : running.elements)
        expect(p.frame.y + p.frame.height <= running.size.y - t.expandedPadding + 0.01f, "fits the card: " + p.key);

    // One height with media's card and Home (decision 107): switching tabs doesn't resize the island.
    IslandState media;
    NowPlaying song{ .title = "Song", .artist = "Artist", .timeline = { .duration = Ms{ 200000 }, .playing = true } };
    media = reduce(media, ActivityStarted{ { .id = "media", .content = nowPlayingContent(song) } }, Ms{ 0 });
    media = reduce(media, PillClicked{}, Ms{ 0 });
    float mediaHeight = layout(media, Ms{ 0 }).size.y;
    auto cardHeight = [&](const Scene& s) { return s.size.y - (s.tabs ? tabStripSpace(island.state) : 0); };
    expect(cardHeight(running) == mediaHeight && cardHeight(dormant) == mediaHeight && mediaHeight == t.expandedSize.y,
           "dormant and running, the media card's height (" + std::to_string(int(mediaHeight)) + ")");
    island.send(CardOpened{ PomodoroProvider::kPanelId });

    island.registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kStopConfirmed, 0 });
}

// The window (decision 106): the expand button opens it, or brings it
// forward; its pages have what the card leaves out.
void windowTests()
{
    const Tokens& t = tokens();
    std::string saved, savedTasks, windowSeen, sidebar;
    ProviderRegistry::Store store{
        .load = [&](const std::string&, const std::string& key) {
            return key == PomodoroProvider::kPlanKey ? saved : key == PomodoroProvider::kWindowSeenKey ? windowSeen : "";
        },
        .save = [&](const std::string&, const std::string& key, const std::string& text) {
            if (key == PomodoroProvider::kSidebarKey) sidebar = text;
            if (key == PomodoroProvider::kPlanKey) saved = text;
            if (key == PomodoroProvider::kTodosKey) savedTasks = text;
            if (key == PomodoroProvider::kWindowSeenKey) windowSeen = text;
        },
    };
    // The card's expand button, and whether it has the "new" dot (decision 156).
    auto expandBadge = [](const Scene& s) -> std::optional<bool> {
        for (const Placed& p : s.elements)
            if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == pomodoro_action::kOpenWindow) return b->badge;
        return std::nullopt;
    };
    Island island(store);
    island.registry.add(std::make_unique<PomodoroProvider>());
    island.registry.start("pomodoro");
    island.send(PillClicked{});
    island.send(CardOpened{ PomodoroProvider::kPanelId });
    expect(!island.window(), "no window until asked");
    expect(!kPomodoroWindowReady || expandBadge(island.scene()) == true, "never opened: its expand button has the new dot (decision 156)");
    expect(island.openWindow() && island.window(), "the expand button opens the window");
    expect(!kPomodoroWindowReady || expandBadge(island.scene()) == false, "opened once: the dot is gone");
    expect(windowSeen == "1", "...and stays gone: kept in the store");
    const OpenWindow& w = *island.window();
    expect(w.spec.size == WindowSize::Large && w.spec.resizable && w.spec.maximizable, "it resizes and maximizes (decision 117)");
    expect(w.spec.minSize == std::optional<Vec2>(tokens().pomodoroWindowMinSize) &&
               tokens().pomodoroWindowMinSize.x >= tokens().windowRailWidth + 2 * tokens().windowPagePadding.x + tokens().windowCardMinWidth,
           "...down to its own minimum: one card beside its rail (decision 149)");
    expect(w.content.collapsible && !w.content.rail && w.content.pages.size() == 3 && w.page == kPomodoroTasksPage &&
               w.content.pages[1].id == kPomodoroTimerPage && w.content.pages[2].id == kPomodoroStatsPage,
           "three pages in a sidebar that collapses, open at first: tasks first, then the timer and statistics (decisions 206, 213)");
    std::uint64_t raised = w.raised;
    island.openWindow();
    expect(island.registry.windows().open.size() == 1 && island.window()->raised != raised, "again: the same window, brought forward");
    // Its sidebar's toggle (decision 202): collapsed to a rail and back, kept in the store.
    island.inWindow(kWindowSidebar);
    expect(island.window()->content.rail && sidebar == "rail", "the toggle collapses the sidebar to a rail, kept for next time");
    island.inWindow(kWindowSidebar);
    expect(!island.window()->content.rail && sidebar.empty(), "...and opens it again");

    // The tasks have a page of their own (decision 202): its title, how many to do, a card per group, "New group".
    WindowScene tasks = island.windowScene();
    expect(island.window()->page == kPomodoroTasksPage && textIn(tasks, "Tasks") && textIn(tasks, "Nothing to do in 1 group.") &&
               textIn(tasks, "New group") && !tasks.floating,
           "the tasks page: titled, a summary, the first group, the new group card; dormant, no floating timer");
    // "+ Add task" is a button that stays (decision 132): the whole row its click, no field until it's clicked.
    auto writingField = [](const WindowScene& scene) -> const Placed* {
        for (const Placed& p : scene.page)
            if (std::holds_alternative<TextInput>(p.item)) return &p;
        return nullptr;
    };
    const std::string writeTask = std::string(task_action::kWriteTask) + "1", taskWritten = std::string(task_action::kTaskWritten) + "1";
    const Placed* addTask = buttonIn(tasks, writeTask);
    float addTaskY = addTask ? addTask->frame.y : -1;
    expect(addTask && textIn(tasks, "Add task") && std::get<Button>(addTask->item).glyph == Glyph::Plus && addTask->litByRow && !writingField(tasks),
           "Add task: '+ Add task', a button lit by its row, the whole row its click; no field yet");

    // The timer page (decision 206): the board's ring, the phase steps, then stop, ▶ and skip, centred down the pane.
    island.showPage(kPomodoroTimerPage);
    WindowScene timer = island.windowScene();
    const Placed* ring = nullptr;
    const Placed* steps = nullptr;
    float grown = stageScale({ timer.pane.width, timer.pane.height }); // grown with the window (decision 209)
    for (const Placed& p : timer.page) {
        if (std::holds_alternative<Dial>(p.item)) ring = &p;
        if (std::holds_alternative<Steps>(p.item)) steps = &p;
    }
    expect(ring && std::get<Dial>(ring->item).large && std::get<Dial>(ring->item).heading == "Focus" &&
               std::get<Dial>(ring->item).label == "Round 1 of " + std::to_string(t.pomodoroRounds) &&
               std::get<Dial>(ring->item).timeline.duration == Ms{ 25 * 60000 } &&
               std::abs(ring->frame.width - std::round(t.windowDialSize * grown)) < 0.5f,
           "the ring: the planned focus, its phase over the time and its round under it, windowDialSize across (grown)");
    const Placed* play = buttonIn(timer, pomodoro_action::kStart);
    const Placed* stop = buttonIn(timer, pomodoro_action::kStop);
    const Placed* skip = buttonIn(timer, pomodoro_action::kSkip);
    auto centre = [](const Placed* p) { return p->frame.x + p->frame.width / 2; };
    auto middle = [](const Placed* p) { return p->frame.y + p->frame.height / 2; };
    expect(play && stop && skip && std::get<Button>(play->item).glyph == Glyph::PlaySolid &&
               std::get<Button>(stop->item).glyph == Glyph::StopSolid && std::get<Button>(skip->item).glyph == Glyph::NextSolid &&
               std::abs(play->frame.width - std::round(t.windowStagePrimarySize * grown)) < 0.5f &&
               std::abs(stop->frame.width - std::round(t.windowStageButtonSize * grown)) < 0.5f,
           "the controls: solid stop, ▶ and skip, the middle one larger");
    expect(!std::get<Button>(stop->item).enabled && !std::get<Button>(skip->item).enabled, "dormant: stop and skip dimmed, in their places");
    expect(steps && std::abs(centre(ring) - centre(play)) < 0.5f && std::abs(centre(ring) - centre(steps)) < 0.5f &&
               std::abs(centre(ring) - timer.pane.width / 2) < 1.0f &&
               ring->frame.y < steps->frame.y && steps->frame.y < play->frame.y && std::abs(middle(stop) - middle(play)) < 0.5f,
           "one column, centred: the ring, the steps, the controls on one line");
    expect(!textIn(timer, "New group") && !textIn(timer, "Timer") && !timer.floating, "the timer alone: no tasks, no page title, nothing floating");

    // ▶ in the window starts it; the card on the island follows.
    island.inWindow(pomodoro_action::kStart);
    expect(island.focus() && island.window(), "started from the window");
    timer = island.windowScene();
    expect(buttonIn(timer, pomodoro_action::kStop) && buttonIn(timer, pomodoro_action::kPause) && buttonIn(timer, pomodoro_action::kSkip) &&
           std::get<Button>(buttonIn(timer, pomodoro_action::kStop)->item).enabled &&
           std::get<Button>(buttonIn(timer, pomodoro_action::kPause)->item).glyph == Glyph::PauseSolid, "running: its controls, ⏸ in the middle");
    island.showPage(kPomodoroStatsPage);
    expect(island.windowScene().floating && island.window()->content.floating->page == kPomodoroTimerPage,
           "running, the timer floats over another page (decision 202)");
    island.showPage(kPomodoroTimerPage);

    // Stop asks with the host's question over the window (decision 126): Cancel keeps it, Stop ends it.
    island.inWindow(pomodoro_action::kStop);
    const OpenWindow* stopping = island.window();
    timer = island.windowScene();
    expect(island.focus() && !island.dialog() && stopping->dialog && stopping->dialog->title == "Stop the session?" &&
               stopping->dialog->confirmAction == pomodoro_action::kStopConfirmed && stopping->dialog->destructive && timer.dialog &&
               buttonIn(timer, pomodoro_action::kPause),
           "stop asks first, in a question over the window; the controls stay under it");
    island.inWindow(kDialogCancel);
    expect(island.focus() && !island.window()->dialog, "cancelled: still running");
    island.inWindow(pomodoro_action::kStop);
    island.inWindow(kDialogConfirm);
    expect(!island.focus() && !island.window()->dialog && buttonIn(island.windowScene(), pomodoro_action::kStart),
           "confirmed: stopped, the window dormant");
    // On the card, stop still asks with the island's dialog (decision 020).
    island.press(kStart);
    island.press(kStop);
    expect(island.dialog() && island.dialog()->title == "Stop the session?", "the card's stop: a dialog over the card");
    island.registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kStopConfirmed, 0 });
    island.send(DialogClosed{});

    island.showPage(kPomodoroTasksPage);
    // Tasks (decisions 105, 132, 193): "Add task" turns into a row being written, in its place, with the keys;
    // Enter adds one above it and keeps the row, empty, at the bottom.
    WindowTyping typing;
    island.inWindow(writeTask);
    WindowScene page = island.windowScene();
    const Placed* row = writingField(page);
    expect(row && !buttonIn(page, writeTask) && !textIn(page, "Add task") && std::abs(row->frame.y - addTaskY) < 0.5f &&
               std::get<TextInput>(row->item).actionId == inGroup(1, todo_action::kAdd),
           "clicked, Add task turns into a row being written, in its place");
    expect(focusArrived(typing, page) && typing.draft && typing.draft->actionId == inGroup(1, todo_action::kAdd), "...with the keys at once");
    typeText(typing, page, "Write the report");
    FieldOutcome enter = cup::fieldKey(typing, page, FieldKey::Enter, false, false);
    expect(enter.send && enter.send->windowId == PomodoroProvider::kWindowId && !enter.letGo, "Enter in the row sends the task, keeping the keys");
    if (enter.send) island.registry.route(*enter.send);
    page = island.windowScene();
    const Placed* task = textIn(page, "Write the report");
    expect(task && std::get<Text>(task->item).editAction == inGroup(1, std::string(todo_action::kEdit) + "1"), "added: in its group, edited in place");
    expect(writingField(page) && !focusArrived(typing, page) && typing.draft && typing.draft->text.empty() && !buttonIn(page, writeTask),
           "...and the row stays, emptied, for the next one");
    expect(writingField(page)->frame.y > task->frame.y, "...under the task it added: the last row");
    typeText(typing, page, "Second one");
    enter = cup::fieldKey(typing, page, FieldKey::Enter, false, false);
    if (enter.send) island.registry.route(*enter.send);
    page = island.windowScene();
    const Placed* second = textIn(page, "Second one");
    expect(second && second->frame.y > textIn(page, "Write the report")->frame.y && writingField(page)->frame.y > second->frame.y,
           "a second Enter: added under the first, the row still last");
    island.inWindow(inGroup(1, std::string(todo_action::kDelete) + "2")); // back to the one task the rest of the test expects
    page = island.windowScene();
    // Written, it's drawn as the task it adds (decision 125): a task row's height, a box, no field box.
    WindowScene written = windowLayout(*island.window(), { 1000, 2000 }, 0, island.now, {}, &typing);
    const Placed *addField = writingField(written), *box = buttonIn(written, inGroup(1, std::string(todo_action::kToggle) + "1"));
    const TextInput* shown = addField ? std::get_if<TextInput>(&addField->item) : nullptr;
    expect(shown && shown->focused && shown->focusedIcon == Glyph::Unchecked && addField->litByRow && box &&
               addField->frame.height == box->frame.height && addField->frame.x == box->frame.x && addField->listRow &&
               std::abs(addField->listRow->height - box->listRow->height) < 0.01f,
           "the row being written: a task row's height, its box where a task's is");
    // Left without Enter (a click elsewhere), what's written is added and the row goes (decisions 127, 132).
    typeText(typing, written, "Left without Enter");
    std::optional<Action> left = blurField(typing, written);
    expect(left && left->actionId == taskWritten && left->text == "Left without Enter" && !typing.draft, "leaving the row sends what's in it");
    if (left) island.registry.route(*left);
    page = island.windowScene();
    expect(textIn(page, "Left without Enter") && !writingField(page), "...added, and the button back in its place");
    {
        // "+ Add task" is as tall as a task's row, its + right over the tasks' boxes (decision 224).
        const Placed* plus = buttonIn(page, writeTask);
        const Placed* tick = buttonIn(page, inGroup(1, std::string(todo_action::kToggle) + "1"));
        expect(plus && tick && plus->frame.height == tick->frame.height && plus->frame.x == tick->frame.x && plus->frame.width == tick->frame.width,
               "Add task: a task row's height, its + where their boxes are");
        // ...so clicked, nothing moves (decision 224): the row being written is where the button was, the
        // card as tall, what's under it where it was. In an ordinary window and a maximized one (decision 209).
        for (Vec2 size : { Vec2{ 1000, 2000 }, Vec2{ 2560, 1382 } }) {
            WindowScene before = windowLayout(*island.window(), size, 0, island.now, {}, &typing);
            const Placed *button = buttonIn(before, writeTask), *under = textIn(before, "New group");
            Rect buttonAt = button ? button->frame : Rect{}, underAt = under ? under->frame : Rect{};
            island.inWindow(writeTask);
            WindowScene after = windowLayout(*island.window(), size, 0, island.now, {}, &typing);
            focusArrived(typing, after);
            after = windowLayout(*island.window(), size, 0, island.now, {}, &typing);
            const Placed *field = writingField(after), *still = textIn(after, "New group");
            expect(button && under && field && still && field->frame.y == buttonAt.y && field->frame.height == buttonAt.height &&
                       field->frame.x == buttonAt.x && still->frame == underAt,
                   "Add task clicked: the row where the button was, as tall; nothing under it moved");
            FieldOutcome out = cup::fieldKey(typing, after, FieldKey::Escape, false, false);
            if (out.send) island.registry.route(*out.send);
            WindowScene back = windowLayout(*island.window(), size, 0, island.now, {}, &typing);
            const Placed* again = buttonIn(back, writeTask);
            expect(again && again->frame == buttonAt && textIn(back, "New group") && textIn(back, "New group")->frame == underAt,
                   "...and Esc'd, the button back where it was");
        }
        page = island.windowScene();
    }
    // Left blank, nothing is added and the row goes; Esc drops what's in it.
    island.inWindow(writeTask);
    page = island.windowScene();
    focusArrived(typing, page);
    typeText(typing, page, "   ");
    left = blurField(typing, page);
    if (left) island.registry.route(*left);
    page = island.windowScene();
    expect(left && !writingField(page) && typing.kept.empty() && island.window() && savedTasks.find("[ ]    ") == std::string::npos,
           "left blank: nothing added, nothing kept, the row gone");
    island.inWindow(writeTask);
    page = island.windowScene();
    focusArrived(typing, page);
    typeText(typing, page, "Dropped");
    FieldOutcome esc = cup::fieldKey(typing, page, FieldKey::Escape, false, false);
    if (esc.send) island.registry.route(*esc.send);
    page = island.windowScene();
    expect(esc.letGo && esc.send && esc.send->text.empty() && !writingField(page) && !textIn(page, "Dropped"), "Esc: dropped, the row gone");
    island.inWindow(inGroup(1, std::string(todo_action::kDelete) + "3")); // back to the one task the rest of the test expects
    expect(textIn(page, "1") == nullptr, "no count beside the group's name (decision 121)");
    const Placed* remove = buttonIn(page, inGroup(1, std::string(todo_action::kDelete) + "1"));
    expect(remove && std::get<Button>(remove->item).revealOnHover, "its delete shows on hover");
    // ...and for the keys (decision 225): a stop of its own right after its task's box, its row
    // the one the pointer would name, so it shows while the keys are on the box or on it.
    const Placed* tick = buttonIn(page, inGroup(1, std::string(todo_action::kToggle) + "1"));
    {
        const auto saved = tokens();
        for (float scale : {0.8f, 0.85f, 0.9f, 1.f, 1.0625f, 1.275f}) {
            setTokens(scaleTokens(saved, scale));
            const auto scaled = island.windowScene();
            for (const auto* control : {tick, remove}) {
                const auto* item = buttonIn(scaled, std::get<Button>(control->item).actionId);
                const Rect row = snapToPixels(*item->listRow), button = snapToPixels(item->frame);
                expect(button.y - row.y == row.y + row.height - button.y - button.height,
                       "Productivity: checkbox and delete hover backgrounds have equal top and bottom margins");
            }
        }
        setTokens(saved);
    }
    auto onBox = tick ? findWindowFocus(page, "el:" + tick->key) : std::nullopt;
    auto afterBox = onBox ? stepWindowFocus(page, onBox->id, false) : std::nullopt;
    std::string taskRow = remove->key.substr(0, remove->key.rfind('/'));
    expect(afterBox && afterBox->id == "el:" + remove->key, "Tab from a task's box: its delete");
    expect(afterBox && stepWindowFocus(page, afterBox->id, true) && stepWindowFocus(page, afterBox->id, true)->id == onBox->id, "Shift+Tab: back on the box");
    expect(onBox && windowFocusRow(page, onBox->id) == taskRow && windowFocusRow(page, afterBox->id) == taskRow,
           "the keys on its box or on it: its row is the focused one, so the delete shows");
    expect(windowRowAt(page, { page.pane.x + remove->frame.x + 2, page.pane.y + remove->frame.y - page.scroll + 2 }) == taskRow,
           "...the same row the pointer on it names");
    // Each is a stop of its own shape: the box's ring round the box, the delete's round the delete,
    // not one ring round the row for both; so Right and Left go between them too.
    expect(onBox && afterBox && onBox->pageFrame.width == tick->frame.width && onBox->pageFrame.x == tick->frame.x &&
               afterBox->pageFrame.x == remove->frame.x && afterBox->pageFrame.width == remove->frame.width,
           "a task's checkbox and its delete: each ringed by its own shape");
    auto right = onBox ? moveWindowFocus(page, onBox->id, Arrow::Right) : std::nullopt;
    auto backLeft = afterBox ? moveWindowFocus(page, afterBox->id, Arrow::Left) : std::nullopt;
    expect(right && right->id == afterBox->id && backLeft && backLeft->id == onBox->id, "Right from the box: the delete; Left: back");
    WindowHit ticked = onBox ? activateFocus(page, *onBox) : WindowHit{};
    expect(ticked.hit && ticked.hit->action.actionId == inGroup(1, std::string(todo_action::kToggle) + "1"), "Space on the checkbox ticks the task");
    WindowHit pressed = afterBox ? activateFocus(page, *afterBox) : WindowHit{};
    expect(pressed.hit && pressed.hit->action.actionId == inGroup(1, std::string(todo_action::kDelete) + "1"), "Enter on it deletes the task");
    expect(windowFocusRow(page, "").empty() && windowFocusRow(page, "el:gone/row/0").empty() &&
               (page.nav.empty() || windowFocusRow(page, "nav:" + page.nav.front().page).empty()),
           "no stop, one that's gone, the sidebar's: no row");
    island.inWindow(inGroup(1, std::string(todo_action::kDelete) + "1"));
    page = island.windowScene();
    // Its Undo is the host's toast over the window (decision 121), not a row of the page.
    auto toastSays = [&](const std::string& text) {
        const OpenWindow* w = island.window();
        if (!w || w->toasts.empty() || w->toasts.back().text != text || w->toasts.back().actionId != kPomodoroUndo) return false;
        WindowScene shown = island.windowScene();
        return !shown.toasts.empty() && !textIn(shown, text);
    };
    expect(!textIn(page, "Write the report") && toastSays("Task deleted"), "deleted, with a toast over the window: Undo");
    island.inWindow(kPomodoroUndo);
    page = island.windowScene();
    // An older delete's toast stays, as a note: its Undo went to the newer one (decision 208).
    auto undoToast = [&] { return island.window() && toastWithAction(island.window()->toasts, kPomodoroUndo).has_value(); };
    expect(textIn(page, "Write the report") && !undoToast(), "undone: back, the toast with Undo gone");
    expect(savedTasks == "# Tasks\n[ ] Write the report\n", "kept: the group's name over its tasks");

    // Groups: a new one, named in a question; renamed from its "…" menu; deleted with an Undo; the last one deleted leaves a fresh "Tasks".
    island.inWindow(task_action::kNewGroup);
    page = island.windowScene();
    const Placed* name = textIn(page, "Group 2");
    expect(name && std::get<Text>(name->item).editAction.empty(), "a new group, named after the others; its name plain text (decision 142)");
    // Made, its name is asked at once (decision 142): a question with a field holding "Group 2", the field with the keys, all of it selected.
    const Dialog* naming = island.window()->dialog ? &*island.window()->dialog : nullptr;
    expect(naming && naming->field == std::optional<std::string>("Group 2") && naming->confirmAction == std::string(task_action::kRenameGroup) + "2",
           "a new group asks for its name, in a field");
    WindowTyping keys;
    expect(page.dialog && !dialogTakesKeys(keys, page) && keys.draft && keys.draft->actionId == kDialogField && keys.draft->text == "Group 2" &&
               keys.draft->anchor == 0 && keys.draft->caret == 7,
           "...the field has the keys as it appears, its text selected: typed over");
    typeText(keys, page, "Work");
    std::string typed = dialogFieldText(keys, page);
    expect(typed == "Work" && !keys.draft, "answered: what's in the field, and it lets go");
    island.registry.route({ "pomodoro", "", kDialogConfirm, 0, typed, PomodoroProvider::kWindowId });
    page = island.windowScene();
    expect(textIn(page, "Work") && !textIn(page, "Group 2") && !island.window()->dialog, "confirmed: named");
    // Its "…" (decision 142): a menu of Rename and Delete; Rename asks again, Cancel keeps it.
    const Placed* more = buttonIn(page, std::string(kWindowCardMenu) + "group-2");
    std::optional<Menu> menu = openCardMenu(*island.window(), "group-2");
    expect(more && std::get<Button>(more->item).glyph == Glyph::More && menu && menu->items.size() == 5 && menu->items[0].label == "Rename" &&
               menu->items[1].label == "Export\u2026" && !menu->items[1].enabled &&
               menu->items[2].label == "Delete solved tasks" && !menu->items[2].enabled && menu->items[3].label == "Delete all tasks" &&
               !menu->items[3].enabled && menu->items[4].label == "Delete" && menu->items[4].destructive,
           "a group's \u2026 opens Rename, Export, Delete solved tasks, Delete all tasks and Delete; Export and the clears dim while it's empty");
    std::optional<Action> rename = menuChoice(page, *menu, 0);
    expect(rename && rename->actionId == std::string(task_action::kAskGroupName) + "2" && rename->windowId == PomodoroProvider::kWindowId,
           "Rename chosen: its action, from the window");
    if (rename) island.registry.route(*rename);
    naming = island.window()->dialog ? &*island.window()->dialog : nullptr;
    expect(naming && naming->title == "Rename group" && naming->field == std::optional<std::string>("Work"), "Rename: its name in a question's field");
    island.inWindow(kDialogCancel);
    expect(!island.window()->dialog && textIn(island.windowScene(), "Work"), "cancelled: the name stays");
    // Its menu's Delete solved / all tasks (decision 161): asked over the window; confirmed, only those go.
    auto ticks = [&] {
        std::vector<std::string> found;
        for (const Placed& p : island.windowScene().page)
            if (auto* b = std::get_if<Button>(&p.item); b && b->actionId.rfind(inGroup(1, todo_action::kToggle), 0) == 0) found.push_back(b->actionId);
        return found;
    };
    std::vector<std::string> before = ticks();
    island.registry.route({ "pomodoro", "", inGroup(1, todo_action::kAdd), 0, "Solved one", PomodoroProvider::kWindowId });
    for (const std::string& tick : ticks())
        if (std::find(before.begin(), before.end(), tick) == before.end()) island.inWindow(tick); // the new one's box: ticked
    std::optional<Menu> tasksMenu = openCardMenu(*island.window(), "group-1");
    expect(tasksMenu && tasksMenu->items.size() == 5 && tasksMenu->items[1].enabled && tasksMenu->items[2].enabled && tasksMenu->items[3].enabled,
           "with a solved task: Export and both clears can be chosen");
    island.inWindow(inGroup(1, todo_action::kClearDone));
    const Dialog* clearing = island.window()->dialog ? &*island.window()->dialog : nullptr;
    expect(clearing && clearing->title == "Delete solved tasks in \u201CTasks\u201D?" && clearing->message == "1 solved task will be deleted." &&
               clearing->destructive && textIn(island.windowScene(), "Solved one"),
           "Delete solved tasks asks first, over the window");
    island.inWindow(kDialogConfirm);
    page = island.windowScene();
    expect(!island.window()->dialog && !textIn(page, "Solved one") && textIn(page, "Write the report"), "confirmed: the solved one gone, the open one kept");
    island.inWindow(inGroup(1, todo_action::kClearAll));
    clearing = island.window()->dialog ? &*island.window()->dialog : nullptr;
    expect(clearing && clearing->title == "Delete all tasks in \u201CTasks\u201D?" && clearing->message == "1 task will be deleted.",
           "Delete all tasks asks first");
    island.inWindow(kDialogCancel);
    expect(!island.window()->dialog && textIn(island.windowScene(), "Write the report"), "Cancel: kept");
    // A group with tasks asks first, in a question over the window (decision 122): Cancel keeps it.
    island.inWindow(std::string(task_action::kDeleteGroup) + "1");
    const OpenWindow* asking = island.window();
    expect(asking->dialog && asking->dialog->title == "Delete \u201CTasks\u201D?" && asking->dialog->message == "Its 1 task goes with it." &&
               asking->dialog->destructive && textIn(island.windowScene(), "Write the report"),
           "deleting a group with tasks asks first, its tasks still there");
    WindowScene asked = island.windowScene();
    expect(asked.dialog && windowRowAt(asked, { asked.pane.x + 100, asked.pane.y + 200 }).empty(), "a question over the window: nothing under it lit");
    island.inWindow(kDialogCancel);
    expect(!island.window()->dialog && textIn(island.windowScene(), "Write the report"), "Cancel: kept");
    island.inWindow(std::string(task_action::kDeleteGroup) + "1");
    island.inWindow(kDialogConfirm);
    page = island.windowScene();
    expect(!island.window()->dialog && !textIn(page, "Write the report") && textIn(page, "Work") && toastSays("\u201CTasks\u201D deleted"),
           "Delete: the group and its tasks gone; confirmed, still an Undo toast (decision 205)");
    island.inWindow(kPomodoroUndo);
    page = island.windowScene();
    expect(textIn(page, "Write the report") && textIn(page, "Work") && savedTasks.find("Write the report") != std::string::npos,
           "undone: the group back with its task, saved");
    island.inWindow(std::string(task_action::kDeleteGroup) + "1");
    island.inWindow(kDialogConfirm);
    // An empty group goes at once, with Undo; the last one leaves a fresh "Tasks".
    auto groupNamed = [](const WindowScene& scene, const std::string& name) { // a card's name, not the page's title
        for (const Placed& p : scene.page)
            if (auto* text = std::get_if<Text>(&p.item); text && text->value == name && p.key.rfind("card.", 0) == 0) return true;
        return false;
    };
    island.inWindow(std::string(task_action::kDeleteGroup) + "2");
    page = island.windowScene();
    expect(!island.window()->dialog && groupNamed(page, "Tasks") && !textIn(page, "Work") && toastSays("\u201CWork\u201D deleted"),
           "an empty group: no question, deleted at once with a toast; the last one leaves a fresh Tasks");
    island.inWindow(kPomodoroUndo);
    page = island.windowScene();
    expect(textIn(page, "Work") && !groupNamed(page, "Tasks"), "undone: Work back, the stand-in gone");
    // A new group's name question cancelled (decision 194): no group made after all, and no Undo for it.
    std::string savedBefore = savedTasks;
    island.inWindow(task_action::kNewGroup);
    naming = island.window()->dialog ? &*island.window()->dialog : nullptr;
    std::string made = naming && naming->field ? *naming->field : "";
    expect(naming && naming->title == "Name the new group" && !made.empty() && textIn(island.windowScene(), made), "New group: made, its name asked");
    island.inWindow(kDialogCancel);
    page = island.windowScene();
    expect(!island.window()->dialog && !textIn(page, made) && textIn(page, "Work") && !undoToast() && savedTasks == savedBefore,
           "cancelled: the new group gone again, Work still there, no Undo toast; saved as before");

    // The timer page's chips (decision 213): Focus and Break; each wheel's pick an index, sent from the window.
    island.registry.windowPageShown({ "pomodoro", PomodoroProvider::kWindowId }, kPomodoroTimerPage);
    WindowScene timerPage = island.windowScene();
    const Placed* focusChip = buttonIn(timerPage, pomodoro_action::kFocusPick);
    const Placed* breakChip = buttonIn(timerPage, pomodoro_action::kBreakPick);
    expect(focusChip && breakChip && focusChip->frame.x < breakChip->frame.x && focusChip->frame.y == breakChip->frame.y &&
               std::get<Button>(focusChip->item).value == "25 min",
           "two chips side by side, Focus first");
    island.registry.route({ "pomodoro", "", pomodoro_action::kFocusPick, 6, "", PomodoroProvider::kWindowId }); // the 7th: 35
    island.registry.route({ "pomodoro", "", pomodoro_action::kBreakPick, 3, "", PomodoroProvider::kWindowId });  // the 4th: 4
    timerPage = island.windowScene();
    expect(std::get<Button>(buttonIn(timerPage, pomodoro_action::kFocusPick)->item).value == "35 min" &&
               std::get<Button>(buttonIn(timerPage, pomodoro_action::kBreakPick)->item).value == "4 min",
           "each pick a length");
    Scene onIsland = island.scene();
    const Placed* card = find(onIsland, kTime);
    expect(card && std::get<Text>(card->item).value == "35:00", "the card's time follows");
    expect(loadPlan(saved).focus == Ms{ 35 * 60000 } && loadPlan(saved).rest == Ms{ 4 * 60000 }, "kept in the store");
    island.inWindow(std::string(pomodoro_action::kToggleDayOff) + "6");
    island.registry.windowPageShown({ "pomodoro", PomodoroProvider::kWindowId }, kPomodoroStatsPage);
    expect(std::get<Button>(buttonIn(island.windowScene(), std::string(pomodoro_action::kToggleDayOff) + "6")->item).on == true, "Sunday off, on statistics");
    island.registry.windowPageShown({ "pomodoro", PomodoroProvider::kWindowId }, kPomodoroTimerPage);
    expect(island.press(kStart) && island.registry.nextWake() == Ms{ 35 * 60000 }, "started: focus lasts the planned time");
    expect(!std::get<Button>(buttonIn(island.windowScene(), pomodoro_action::kFocusPick)->item).enabled, "while it runs, the plan is dimmed");
    island.registry.route({ "pomodoro", "", pomodoro_action::kFocusPick, 0, "", PomodoroProvider::kWindowId });
    expect(loadPlan(saved).focus == Ms{ 35 * 60000 }, "...and a pick changes nothing");
    island.wake();
    expect(island.focus() && island.focus()->content.label == "Break" && island.registry.nextWake() == island.now + Ms{ 4 * 60000 },
           "and the break too");
    island.registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kStopConfirmed, 0 });

    // The user closes it: gone; the expand button opens it again on its timer page.
    island.registry.windowClosed({ "pomodoro", PomodoroProvider::kWindowId });
    expect(!island.window(), "closed");
    island.send(CardOpened{ PomodoroProvider::kPanelId });
    expect(island.openWindow() && island.window(), "opened again");

    // Stopping the provider closes it.
    island.registry.stop("pomodoro");
    expect(!island.window(), "stopping the provider closes its window");

    // Restarted: the plan is back.
    Island again(store);
    again.registry.add(std::make_unique<PomodoroProvider>());
    again.registry.start("pomodoro");
    const Panel* panel = findPanel(again.state, PomodoroProvider::kPanelId);
    expect(panel && panel->icon == Glyph::Timer, "after a restart: its panel, with its icon for the page row (decision 165)");
    again.send(PillClicked{});
    again.send(CardOpened{ PomodoroProvider::kPanelId });
    expect(!kPomodoroWindowReady || expandBadge(again.scene()) == false, "after a restart: no dot, the window was opened before");
}

} // namespace

void runPomodoroTests()
{
    cardTests();
    windowTests();
    const Tokens& t = tokens();
    Island island;
    island.registry.add(std::make_unique<PomodoroProvider>());
    island.registry.start("pomodoro");
    expect(island.state.panels.size() == 1 && island.state.panels[0].providerId == "pomodoro", "starting publishes the panel");
    expect(mode(island.state) == Mode::Idle && !island.registry.nextWake(), "dormant: idle, nothing scheduled");

    // Nothing running: the idle pill opens its dormant card (decision 170).
    island.send(PillClicked{});
    expect(island.state.expandedId == PomodoroProvider::kPanelId, "idle click opens its card");

    // Start from the card. A click on its empty space doesn't close it (Content::keepOpen).
    island.send(PillClicked{});
    expect(island.state.expandedId == PomodoroProvider::kPanelId, "dormant card: a click between its controls keeps it open");
    expect(reduce(island.state, Tick{}, island.now + t.expandedIdleTimeout * 10).expandedId == PomodoroProvider::kPanelId,
           "and left alone, it stays (decision 062)");
    expect(island.press(kStart), "the dormant card's start button");
    expect(island.focus() && island.focus()->content.label == "Focus", "start: a focus phase is live");
    expect(island.registry.nextWake() == Ms{ t.pomodoroFocus }, "wakes when focus ends");
    expect(island.state.expandedId == PomodoroProvider::kPanelId, "the live card shows");
    expect(island.openWindow() && island.window(), "its window, for the rest");
    island.send(PillClicked{});
    expect(island.state.expandedId == PomodoroProvider::kPanelId, "running card: a click between its controls keeps it open");
    expect(reduce(island.state, Tick{}, island.now + t.expandedIdleTimeout * 2).expandedId == PomodoroProvider::kPanelId,
           "the running card stays too when left alone");

    // Compact: the countdown in the middle, the ring on the right, no phase name; red for focus.
    island.send(EscapePressed{});
    Scene compact = island.scene();
    const Placed* centre = nullptr;
    const Placed* ring = nullptr;
    for (const Placed& p : compact.elements) {
        if (p.key == "compactCenter/0/0") centre = &p;
        if (p.key == "compactTrailing/0/0") ring = &p;
        if (auto* text = std::get_if<Text>(&p.item)) expect(text->value != "Focus", "compact shows no phase name");
    }
    expect(centre && std::get<Text>(centre->item).value == "25:00", "compact: the countdown in the centre");
    expect(ring && std::get<Progress>(ring->item).shape == ProgressShape::Ring, "compact: the ring on the right");
    Color focusRed = *island.focus()->content.accent;
    expect(ring && ring->accent == focusRed, "the ring takes the phase's accent");

    // How many phases have passed: in the window (decision 106).
    auto stepsShown = [&] {
        if (const OpenWindow* w = island.window())
            for (const WindowPage& page : w->content.pages)
                for (const Row& r : page.stage) // the timer page's (decision 206)
                    for (const Item& item : r.items)
                        if (auto* steps = std::get_if<Steps>(&item)) return *steps;
        return Steps{ -1, -1 };
    };
    expect(stepsShown() == phaseSteps(0) && stepsShown().count == static_cast<int>(2 * t.pomodoroRounds), "the window: a step per phase, none done yet");

    // The card: the time left, ticking, beside the ring filling with the phase.
    island.send(PillClicked{});
    Scene card = island.scene();
    island.send(EscapePressed{});
    const Placed* bigTimer = find(card, kTime);
    const Placed* cardSteps = find(card, "expandedCenter/2/0");
    expect(bigTimer && std::get<Text>(bigTimer->item).value == "25:00" && bigTimer->ticking, "card: the time left, ticking");
    expect(cardSteps && cardSteps->accent == focusRed && cardSteps->frame.y > bigTimer->frame.y, "the steps under it, in the phase's colour");

    // A phase ends: alert, next phase.
    island.send(EscapePressed{});
    island.wake();
    expect(island.focus() && island.focus()->content.label == "Break", "focus over: a break");
    expect(mode(island.state) == Mode::Alert && island.state.alert->content.label == "Break time" &&
           island.state.alert->level == Level::TimeSensitive, "with a time-sensitive alert");
    expect(island.registry.nextWake() == island.now + t.pomodoroBreak, "wakes when the break ends");
    expect(island.focus()->content.accent && *island.focus()->content.accent != focusRed, "a break has its own colour");
    island.now += t.alertDuration;
    island.send(Tick{});
    expect(stepsShown().done == 1, "one phase done");

    // Skip: next phase now, no alert.
    island.now += Ms{ 10000 };
    island.send(Tick{});
    island.registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kSkip, 0 });
    expect(island.focus()->content.label == "Focus" && island.state.alertQueue.empty() && !island.state.alert, "skip: back to focus, quietly");

    // Pause holds the clock; resume picks up where it was.
    island.now += Ms{ 60000 };
    island.registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kPause, 0 });
    expect(!island.registry.nextWake(), "paused: no wake-up");
    expect(!island.focus()->content.compactLeading.empty(), "paused: still the pill's activity");
    island.now += Ms{ 600000 };
    island.registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kPause, 0 });
    expect(island.registry.nextWake() == island.now + t.pomodoroFocus - Ms{ 60000 }, "resumed: the rest of the phase");

    // Natural exit: the rounds run out after the long break.
    std::string lastAlert;
    for (int guard = 0; guard < 20 && island.focus(); ++guard) {
        island.wake();
        if (island.state.alert) lastAlert = island.state.alert->content.label;
        island.now += t.alertDuration;
        island.send(Tick{});
    }
    expect(!island.focus() && lastAlert == "Session done", "the session ends by itself, and says so");
    expect(island.state.panels.size() == 1 && !island.registry.nextWake(), "the panel is dormant again");

    // Manual exit: the stop button on the card, once confirmed (decision 020).
    island.send(PillClicked{});
    island.send(CardOpened{ PomodoroProvider::kPanelId });
    island.press(kStart);
    expect(island.focus() != nullptr, "started again");
    expect(island.press(kStop), "the running card's stop button");
    expect(island.focus() && island.dialog() && island.dialog()->title == "Stop the session?" &&
           island.dialog()->message == "You're in round 1 of " + std::to_string(t.pomodoroRounds) + ". The timer starts over next time." &&
           island.dialog()->destructive, "stop asks first; still running");
    island.send(DialogClosed{}); // Cancel
    expect(island.focus() && !island.dialog(), "cancelled: still running");
    island.press(kStop);
    Dialog asked = *island.dialog();
    island.registry.route({ asked.providerId, asked.activityId, asked.confirmAction, 0 }); // the app: Stop clicked
    island.send(DialogClosed{});
    expect(!island.focus() && !island.registry.nextWake() && cardOnScreen(island.state, PomodoroProvider::kPanelId),
           "confirmed: dormant, its card still open");
    PomodoroProvider::Session longBreak{ .phase = PomodoroProvider::Phase::LongBreak, .round = t.pomodoroRounds };
    expect(stopQuestion(longBreak).message == "You're on the long break. The timer starts over next time.", "on the long break, says so");

    // Ctrl+W (decision 034): only a live activity's card has something to
    // close; on Pomodoro's it asks like the stop button, then stops.
    expect(!shownActivity(island.state), "ctrl+w: the dormant card has no activity to close");
    island.press(kStart);
    auto shown = shownActivity(island.state);
    expect(shown && shown->activityId == PomodoroProvider::kPanelId, "ctrl+w: the running card's activity");
    island.registry.closeRequested(*shown);
    expect(island.focus() && island.dialog() && island.dialog()->title == "Stop the session?", "ctrl+w: asks first; still running");
    asked = *island.dialog();
    island.registry.route({ asked.providerId, asked.activityId, asked.confirmAction, 0 });
    island.send(DialogClosed{});
    expect(!island.focus() && cardOnScreen(island.state, PomodoroProvider::kPanelId), "ctrl+w: confirmed, stopped; its card still open");
    expect(!shownActivity(island.state), "ctrl+w: a dormant card has no activity to close");

    island.press(kStart);
    island.registry.stop("pomodoro");
    expect(island.state.panels.empty() && !island.focus(), "stopping the provider removes the panel and the session");
    expect(mode(island.state) == Mode::Idle, "and closes its card");

    // A restart (decisions 027, 061): the session is saved, and a new run
    // has it back paused, where it was when the app closed.
    std::string saved;
    auto storage = [&] {
        return ProviderRegistry::Store{
            .load = [&](const std::string&, const std::string& key) { return key == PomodoroProvider::kSessionKey ? saved : ""; },
            .save = [&](const std::string&, const std::string& key, const std::string& s) { if (key == PomodoroProvider::kSessionKey) saved = s; } };
    };
    auto run = std::make_unique<Island>(storage());
    run->registry.add(std::make_unique<PomodoroProvider>());
    run->registry.start("pomodoro");
    run->registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kStart, 0 });
    run->now += Ms{ 60000 };
    run->registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kPause, 0 }); // 1 min in, paused
    run.reset(); // the app quits
    auto next = std::make_unique<Island>(storage());
    next->now = Ms{ 500 }; // a new run: the app's own clock started over
    next->registry.add(std::make_unique<PomodoroProvider>());
    next->registry.start("pomodoro");
    const Activity* resumed = next->focus();
    expect(resumed && resumed->content.label == "Focus" && !next->registry.nextWake(), "restarted: the paused session is back, still paused");
    run = std::move(next);
    run->registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kPause, 0 }); // resume: running again
    expect(run->registry.nextWake() == run->now + t.pomodoroFocus - Ms{ 60000 }, "resumed: the same minute left to go");

    // Running when the app quits: back paused at that moment, however long it was closed.
    run->now += Ms{ 120000 };
    run.reset();
    next = std::make_unique<Island>(storage());
    next->registry.add(std::make_unique<PomodoroProvider>());
    next->registry.start("pomodoro");
    expect(next->focus() && next->focus()->content.label == "Focus" && !next->registry.nextWake() && !next->state.alert,
           "quit while running: paused on the same phase, no alert");
    next->registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kPause, 0 });
    expect(next->registry.nextWake() == next->now + t.pomodoroFocus - Ms{ 180000 }, "three minutes in, as when it quit");

    // Stopping forgets it.
    next->registry.route({ "pomodoro", PomodoroProvider::kPanelId, pomodoro_action::kStopConfirmed, 0 });
    expect(saved.empty() && !resumeSession(saved, Ms{ 0 }), "stopped: nothing to resume");
    expect(!resumeSession("garbage", Ms{ 0 }) && !resumeSession("pomodoro2 7 1 0 1000 0", Ms{ 0 }), "unreadable: nothing");
    std::optional<PomodoroSession> old = resumeSession("pomodoro1 1 2 1 1000 60000 5000", Ms{ 7 });
    expect(old && old->phase == PomodoroPhase::Break && old->round == 2 && old->timeline.position == Ms{ 1000 } && !old->timeline.playing &&
           old->timeline.anchoredAt == Ms{ 7 }, "decision 027's line: back paused where it was saved");
    PomodoroSession skips{ .phase = PomodoroPhase::Focus, .round = 3, .timeline = { .position = Ms{ 5 }, .duration = Ms{ 60000 } }, .focusSkipped = 1 };
    std::optional<PomodoroSession> again = resumeSession(saveSession(skips, Ms{ 0 }), Ms{ 0 });
    expect(again && again->focusSkipped == 1 && again->round == 3 && again->timeline.position == Ms{ 5 }, "the skips are kept");
}

} // namespace cup::test
