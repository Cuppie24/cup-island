// Productivity's window (decision 202): a sidebar that collapses to a rail,
// its heading lifted into the title bar's bottom with the toggle beside it,
// and the timer floating over the other pages while a session is on.

#include "core/hit_test.h"
#include "core/tokens.h"
#include "core/window_float.h"
#include "core/window_layout.h"
#include "core/window_stage.h"
#include "expect.h"
#include "providers/pomodoro/pomodoro_provider.h"
#include "providers/pomodoro/pomodoro_window.h"

#include <cmath>
#include <string>
#include <tuple>

namespace cup::test {
namespace {

namespace act = pomodoro_action;

const Vec2 kSize{ 880, 620 };

OpenWindow productivity(const PomodoroWindowView& view, const std::string& page)
{
    return { .key = { "pomodoro", PomodoroProvider::kWindowId }, .content = pomodoroWindow(view), .page = page };
}

const Placed* sideButton(const WindowScene& s)
{
    for (const Placed& p : s.sidebarItems)
        if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == kWindowSidebar) return &p;
    return nullptr;
}

const Placed* sideText(const WindowScene& s, const std::string& value)
{
    for (const Placed& p : s.sidebarItems)
        if (auto* x = std::get_if<Text>(&p.item); x && x->value == value) return &p;
    return nullptr;
}

bool chromeHasText(const WindowScene& s)
{
    for (const Placed& p : s.chrome)
        if (std::holds_alternative<Text>(p.item)) return true;
    return false;
}

float middle(const Rect& r) { return r.y + r.height / 2; }
Vec2 centre(const Rect& r) { return { r.x + r.width / 2, r.y + r.height / 2 }; }

void sidebarTests()
{
    const Tokens& t = tokens();
    float bar = std::round(t.windowTitleBarHeight);
    float headTop = std::round(bar - t.windowHeadingLift), head = std::round(t.windowHeadingHeight);
    TaskBoard board;
    PomodoroWindowView view{ .tasks = &board };

    // Open: 200 wide, "Productivity" its heading, lifted into the title bar's bottom; the toggle at its right.
    WindowScene open = windowLayout(productivity(view, kPomodoroTimerPage), kSize, 0, Ms{ 0 });
    const Placed* heading = sideText(open, "Productivity");
    const Placed* toggle = sideButton(open);
    expect(!open.rail && open.sidebar && open.sidebar->width == t.windowSidebarWidth && open.nav.size() == 3, "open: the sidebar, a page each");
    expect(heading && std::get<Text>(heading->item).style == TextStyle::WindowTitle && std::abs(middle(heading->frame) - (headTop + head / 2)) < 0.5f,
           "its heading: the window's title, windowHeadingLift up into the title bar's bottom");
    expect(!chromeHasText(open), "no title in the title bar: the heading says it");
    expect(toggle && std::get<Button>(toggle->item).glyph == Glyph::Sidebar && std::get<Button>(toggle->item).iconInk &&
               std::get<Button>(toggle->item).compact &&
               std::abs(middle(toggle->frame) - middle(heading->frame) - t.windowHeadingToggleNudge) < 0.5f &&
               std::abs(toggle->frame.x + toggle->frame.width - (t.windowSidebarWidth - t.windowSidebarInset)) < 0.5f,
           "the toggle: as bright and big as the pages' icons, on the heading's middle (nudged as on the board), at the sidebar's right");
    expect(open.nav[0].frame.y == headTop + head && open.nav[0].page == kPomodoroTasksPage && open.nav[1].page == kPomodoroTimerPage && open.nav[2].page == kPomodoroStatsPage &&
               open.nav.size() == 3,
           "the pages straight under it, tasks first (decision 206); no settings page (decision 213)");
    WindowHit hit = windowHitTest(open, centre(toggle->frame));
    expect(hit.part == WindowPart::Content && hit.hit && hit.hit->action.actionId == kWindowSidebar &&
               hit.hit->action.windowId == PomodoroProvider::kWindowId && hit.hit->action.providerId == "pomodoro",
           "a click on the toggle goes to the provider, from its window");
    expect(windowHitTest(open, { toggle->frame.x + toggle->frame.width / 2, std::max(0.0f, bar - 2) }).part == WindowPart::Content,
           "...even where it reaches into the title bar");

    // Collapsed: a rail of icons, the toggle alone at its top at the same height; still no title anywhere.
    view.collapsed = true;
    WindowScene rail = windowLayout(productivity(view, kPomodoroTimerPage), kSize, 0, Ms{ 0 });
    const Placed* railToggle = sideButton(rail);
    expect(rail.rail && rail.sidebar && rail.sidebar->width == t.windowRailWidth && !sideText(rail, "Productivity") && !chromeHasText(rail),
           "collapsed: windowRailWidth, no heading and no title in the bar");
    expect(railToggle && std::abs(middle(railToggle->frame) - middle(toggle->frame)) < 0.5f &&
               std::abs(centre(railToggle->frame).x - t.windowRailWidth / 2) < 0.5f && rail.nav[0].frame.y == open.nav[0].frame.y,
           "...its toggle centred at the rail's top, where the open one is; the pages where they were");
    // The page under it only moves and widens (decision 206): the same keys holding the same things, so
    // nothing on it is rebuilt and fades in again as the sidebar slides.
    for (const std::string& page : { std::string(kPomodoroTasksPage), std::string(kPomodoroTimerPage) }) {
        view.collapsed = false;
        WindowScene wide = windowLayout(productivity(view, page), kSize, 0, Ms{ 0 });
        view.collapsed = true;
        WindowScene narrow = windowLayout(productivity(view, page), kSize, 0, Ms{ 0 });
        bool same = wide.page.size() == narrow.page.size();
        for (std::size_t i = 0; same && i < wide.page.size(); ++i)
            same = wide.page[i].key == narrow.page[i].key && wide.page[i].item == narrow.page[i].item;
        expect(same, "toggled, the " + page + " page keeps every item: it moves with the pane, nothing replays");
    }
}

// The timer page on a big screen (decision 209): one column in the pane's middle, grown as one, in proportion.
void stageTests()
{
    const Tokens& t = tokens();
    TaskBoard board;
    PomodoroWindowView view{ .tasks = &board };
    auto column = [&](Vec2 size) {
        WindowScene s = windowLayout(productivity(view, kPomodoroTimerPage), size, 0, Ms{ 0 });
        const Placed *ring = nullptr, *steps = nullptr, *play = nullptr, *stop = nullptr, *chip = nullptr;
        for (const Placed& p : s.page) {
            if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == act::kFocusPick) chip = &p;
            if (std::holds_alternative<Dial>(p.item)) ring = &p;
            if (std::holds_alternative<Steps>(p.item)) steps = &p;
            if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == act::kStart) play = &p;
            if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == act::kStop) stop = &p;
        }
        expect(ring && steps && play && stop && chip, "the timer page: its ring, steps, controls and the plan's chips");
        return std::tuple{ s, ring ? *ring : Placed{}, steps ? *steps : Placed{}, play ? *play : Placed{}, stop ? *stop : Placed{}, chip ? *chip : Placed{} };
    };
    auto [small, ring1, steps1, play1, stop1, chip1] = column({ 900, 620 });
    expect(stageScale({ small.pane.width, small.pane.height }) == 1 && ring1.frame.width == std::round(t.windowDialSize) &&
               play1.frame.width == t.windowStagePrimarySize,
           "an ordinary window: the board's sizes");
    auto [big, ring2, steps2, play2, stop2, chip2] = column({ 2560, 1382 }); // a maximized window on a 1440p screen
    float s = stageScale({ big.pane.width, big.pane.height });
    expect(s == t.windowStageMaxScale && ring2.frame.width == std::round(t.windowDialSize * s) &&
               play2.frame.width == std::round(t.windowStagePrimarySize * s) && steps2.frame.height == std::round(steps1.frame.height * s),
           "a big one: the ring, the steps and the controls grown as one, up to windowStageMaxScale");
    expect(chip1.frame.height == std::round(t.pillButtonHeight) && chip2.frame.height == std::round(t.pillButtonHeight * s) &&
               std::get<Button>(chip2.item).scale == s && std::abs(chip2.frame.width - chip1.frame.width * s) <= 4,
           "the plan's chips grow with it too (decision 213)");
    float top = ring2.frame.y, bottom = chip2.frame.y + chip2.frame.height;
    expect(std::abs((top + bottom) / 2 - big.pane.height / 2) < 1.0f && std::abs(ring2.frame.x + ring2.frame.width / 2 - big.pane.width / 2) < 1.0f,
           "...one composition in the pane's middle, not spread down it");
    expect(std::abs(steps2.frame.y - (ring2.frame.y + ring2.frame.height) - std::round(t.windowStageGap * s)) < 0.5f &&
               std::abs(play2.frame.x - (stop2.frame.x + stop2.frame.width) - std::round(t.looseItemSpacing * s)) < 0.5f,
           "...its gaps grown with it: between the rows, between the controls");
}

void floatingTests()
{
    const Tokens& t = tokens();
    TaskBoard board;
    PomodoroSession session{ .timeline = { .position = Ms{ 6 * 60000 }, .duration = Ms{ 25 * 60000 }, .playing = true } };
    PomodoroWindowView view{ .session = session, .tasks = &board };
    auto measure = [](const Text& x) { return 9.0f * static_cast<float>(x.value.size()); };

    WindowScene timer = windowLayout(productivity(view, kPomodoroTimerPage), kSize, 0, Ms{ 0 }, measure);
    expect(!timer.floating, "on the timer's own page, nothing floats");
    WindowScene tasks = windowLayout(productivity(view, kPomodoroTasksPage), kSize, 0, Ms{ 0 }, measure);
    expect(tasks.floating && tasks.floatPage == kPomodoroTimerPage, "on another page, the timer floats");
    const ToastScene& pill = *tasks.floating;
    expect(pill.frame.height == t.windowFloatHeight && pill.radius == t.windowFloatHeight / 2 &&
               std::abs(pill.frame.x + pill.frame.width - (tasks.pane.width - t.windowFloatInset)) < 0.5f &&
               std::abs(pill.frame.y + pill.frame.height - (tasks.pane.height - t.windowFloatInset)) < 0.5f && pill.until == Ms{ 0 },
           "a pill windowFloatHeight tall, windowFloatInset in from the pane's bottom-right corner; no countdown bar");
    const Placed *ring = nullptr, *time = nullptr, *line = nullptr;
    std::vector<const Placed*> buttons;
    for (const Placed& p : pill.elements) {
        expect(isFloatKey(p.key) && pill.frame.contains(centre(p.frame)), "inside it, a floating key: " + p.key);
        if (std::holds_alternative<Progress>(p.item)) ring = &p;
        if (std::holds_alternative<Text>(p.item)) time = &p;
        if (std::holds_alternative<Divider>(p.item)) line = &p;
        if (std::holds_alternative<Button>(p.item)) buttons.push_back(&p);
    }
    expect(ring && ring->frame.width == t.windowFloatRingSize && time && std::get<Text>(time->item).value == "19:00" && line &&
               line->frame.height == t.windowFloatDividerHeight && ring->frame.x < time->frame.x && time->frame.x < line->frame.x,
           "a ring, the time left, a thin line");
    // Decision 210: the pill ticks on a page with nothing live of its own, and its ring is the phase's colour.
    std::optional<Ms> wake = windowDeadline(tasks);
    expect(time->ticking && wake && *wake > Ms{ 0 } && *wake <= Ms{ 1000 }, "its time ticks: the window wakes for its next second");
    expect(ring->accent && *ring->accent == t.pomodoroFocusColor, "its ring in the phase's colour, focus red, as the timer page's");
    expect(buttons.size() == 3 && std::get<Button>(buttons[0]->item).actionId == act::kStop && std::get<Button>(buttons[1]->item).primary &&
               std::get<Button>(buttons[1]->item).glyph == Glyph::PauseSolid && std::get<Button>(buttons[2]->item).actionId == act::kSkip &&
               line->frame.x < buttons[0]->frame.x && buttons[0]->frame.x < buttons[1]->frame.x && buttons[1]->frame.x < buttons[2]->frame.x,
           "then stop, ⏸ (the primary) and skip");
    // As the board draws it (decision 206): the time in WindowDigits, three equal buttons, the glyphs solid.
    expect(std::get<Text>(time->item).style == TextStyle::WindowDigits && !std::get<Button>(buttons[1]->item).compact &&
               buttons[0]->frame.width == buttons[1]->frame.width && buttons[1]->frame.width == buttons[2]->frame.width &&
               std::get<Button>(buttons[0]->item).glyph == Glyph::StopSolid && std::get<Button>(buttons[2]->item).glyph == Glyph::NextSolid &&
               std::get<Divider>(line->item).faint,
           "the board's pill: heavy digits, solid glyphs on equal buttons, a faint line");
    auto inWindow = [&](Vec2 inPane) { return Vec2{ inPane.x + tasks.pane.x, inPane.y + tasks.pane.y }; };
    WindowHit pause = windowHitTest(tasks, inWindow(centre(buttons[1]->frame)));
    expect(pause.part == WindowPart::Content && pause.hit->action.actionId == act::kPause && pause.hit->action.windowId == PomodoroProvider::kWindowId,
           "its buttons act, from the window");
    WindowHit body = windowHitTest(tasks, inWindow(centre(time->frame)));
    expect(body.part == WindowPart::Page && body.page == kPomodoroTimerPage && windowRowAt(tasks, inWindow(centre(time->frame))).empty(),
           "a click on it elsewhere opens the timer's page; nothing under it lights");
    // Decision 210: the pill's body lights as a whole, its buttons on their own.
    expect(overFloatingBody(tasks, inWindow(centre(time->frame))) && !overFloatingBody(tasks, inWindow(centre(buttons[1]->frame))) &&
               !overFloatingBody(tasks, inWindow({ pill.frame.x - 20, pill.frame.y })),
           "its body is hovered as a whole; not over its buttons, not beside it");
    WindowScene settings = windowLayout(productivity(view, kPomodoroStatsPage), kSize, 0, Ms{ 0 }, measure);
    expect(settings.floating && settings.floating->frame == pill.frame, "on every other page, in the same place");

    PomodoroSession paused = session;
    paused.timeline.playing = false;
    WindowScene stopped = windowLayout(productivity({ .session = paused, .tasks = &board }, kPomodoroTasksPage), kSize, 0, Ms{ 0 }, measure);
    bool play = false;
    for (const Placed& p : stopped.floating->elements)
        if (auto* b = std::get_if<Button>(&p.item); b && b->primary && b->glyph == Glyph::PlaySolid) play = true;
    expect(play, "paused, it stays, with ▶");
    WindowScene dormant = windowLayout(productivity({ .tasks = &board }, kPomodoroTasksPage), kSize, 0, Ms{ 0 }, measure);
    expect(!dormant.floating, "no session: nothing floats");
}

} // namespace

void runProductivityWindowTests()
{
    sidebarTests();
    stageTests();
    floatingTests();
}

} // namespace cup::test
