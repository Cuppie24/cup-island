// Window pages of cards, the rail and the header (decision 117): cards one
// width whatever the window's, so a resize moves them and never resizes one.

#include "core/dialog.h"
#include "core/toast.h"
#include "core/tokens.h"
#include "core/window_keys.h"
#include "core/window_layout.h"
#include "core/window_page.h"
#include "expect.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace cup::test {
namespace {

OpenWindow board()
{
    WindowContent c{ .title = "Board", .rail = true };
    WindowPage first{ .id = "one", .title = "One", .glyph = Glyph::Timer, .titled = false, .header = { row({ Text{ "Header" } }) }, .cards = true };
    for (int i = 0; i < 5; ++i)
        first.sections.push_back({ .title = "Group " + std::to_string(i), .rows = { row({ Text{ "Row " + std::to_string(i) } }) },
                                   .id = "g" + std::to_string(i), .titleEdit = "rename." + std::to_string(i),
                                   .titleTrailing = { Button{ .glyph = Glyph::Delete, .actionId = "delete", .compact = true, .revealOnHover = true } } });
    WindowPage second{ .id = "two", .title = "Two", .glyph = Glyph::Chart };
    WindowPage foot{ .id = "three", .title = "Three", .glyph = Glyph::Settings, .atFoot = true };
    c.pages = { first, second, foot };
    return { .key = { "p", "w" }, .content = c, .page = "one" };
}

const Placed* text(const WindowScene& s, const std::string& value)
{
    for (const Placed& p : s.page)
        if (auto* x = std::get_if<Text>(&p.item); x && x->value == value) return &p;
    return nullptr;
}

void gridTests()
{
    const Tokens& t = tokens();
    float two = 2 * t.windowCardMinWidth + t.windowCardGap;
    expect(cardGrid(two).columns == 2 && cardGrid(two - 1).columns == 1 && cardGrid(two).width == t.windowCardMinWidth,
           "grid: as many cards to a row as fit at windowCardMinWidth");
    expect(cardGrid(two - 1).width == std::floor(two - 1) && cardGrid(two + 100).width == std::floor(t.windowCardMinWidth + 50),
           "grid: the cards share the row's width (decision 120)");
    auto frames = cardFrames({ 2, 100 }, { 50, 80, 30 }, { 10, 20 });
    expect(frames.size() == 3 && frames[1].x == 110 + t.windowCardGap && frames[1].y == 20 && frames[2].x == std::round(10 + (100 + t.windowCardGap) / 2) &&
               frames[2].y == 20 + 80 + t.windowCardGap,
           "grid: row by row, each row as tall as its tallest card; one short of cards centred (decision 123)");
    expect(frames[0].height == 80 && frames[1].height == 80 && frames[2].height == 30,
           "...and each card as tall as its row's tallest: a row's cards end together (decision 140)");
    auto own = cardFrames({ 2, 100 }, { 50, 80, 30 }, { 10, 20 }, { true, false, false });
    expect(own[0].height == 50 && own[0].y == 20 && own[1].height == 80 && own[2].y == 20 + 80 + t.windowCardGap,
           "...but one that keeps its own height (New group, decision 153) isn't stretched; its row is still as tall as its tallest");
}

void boardTests()
{
    const Tokens& t = tokens();
    auto measure = [](const Text& x) { return 8.0f * static_cast<float>(x.value.size()); };
    OpenWindow w = board();
    WindowScene s = windowLayout(w, { 1500, 800 }, 0, Ms{ 0 }, measure);
    expect(s.rail && s.sidebar && s.sidebar->width == t.windowRailWidth && s.nav.size() == 3, "rail: windowRailWidth, an entry per page");
    expect(s.nav[2].frame.y > s.nav[1].frame.y + 100 && s.nav[2].frame.y + s.nav[2].frame.height <= 800, "rail: a page atFoot at its bottom");
    bool title = false;
    for (const Placed& p : s.chrome)
        if (auto* x = std::get_if<Text>(&p.item); x && x->value == "Board") title = true;
    expect(title, "rail: the window's title in its title bar");
    const Placed* header = text(s, "Header");
    const Placed* first = text(s, "Group 0");
    expect(header && s.headerRule && s.headerRule->x == 0 && s.headerRule->width == s.pane.width && s.headerRule->y > header->frame.y &&
               first && first->frame.y > s.headerRule->y && !text(s, "One"),
           "header: across the pane, a line under it, the cards under that; no page title");
    expect(first && std::get<Text>(first->item).editAction == "rename.0" && first->key.rfind("card.g0/", 0) == 0,
           "a card's title inside it, edited in place; its keys named by the section's id");
    const Placed* second = text(s, "Group 1");
    expect(second && second->frame.y == first->frame.y && second->frame.x > first->frame.x, "wide: cards side by side");

    // Each card one background, its rows windowCardPadding inside it (decision 120).
    const Placed* fill = nullptr;
    for (const Placed& p : s.page)
        if (p.key == "card.g0/fill") fill = &p;
    expect(fill && std::holds_alternative<GroupFill>(fill->item) && first->frame.x >= fill->frame.x + t.windowCardPadding &&
               first->frame.y >= fill->frame.y + t.windowCardPadding,
           "a card: one background, its title inside its padding");
    WindowScene wider = windowLayout(w, { 1800, 800 }, 0, Ms{ 0 }, measure);
    const Placed* widerFill = nullptr;
    for (const Placed& p : wider.page)
        if (p.key == "card.g0/fill") widerFill = &p;
    expect(widerFill && widerFill->frame.width > fill->frame.width, "wider: the cards grow with the window");
    expect(std::abs(text(wider, "Group 0")->frame.width - first->frame.width) < 0.01f, "...a card's name hugs its text (decision 123)");
    expect(first->frame.width >= measure(std::get<Text>(first->item)), "...all of it: its edit inset isn't taken from its text (decision 124)");
    // The row under the pointer (decision 120): a card's title row, from its name or the space beside it; nothing in the gap.
    auto inWindow = [&](const Placed& p, float dx) { return Vec2{ p.frame.x + s.pane.x + dx, p.frame.y + s.pane.y - s.scroll + p.frame.height / 2 }; };
    expect(windowRowAt(s, inWindow(*first, 2)) == "card.g0/title", "hover: on a card's name, its title row");
    const Placed* deleteButton = nullptr;
    for (const Placed& p : s.page)
        if (p.key.rfind("card.g0/title/", 0) == 0 && std::holds_alternative<Button>(p.item)) deleteButton = &p;
    expect(deleteButton && windowRowAt(s, inWindow(*first, (deleteButton->frame.x - first->frame.x) - 6)).rfind("card.g0/", 0) == 0,
           "hover: between the name and its delete, still that card's row");
    expect(windowRowAt(s, inWindow(*second, 2)) == "card.g1/title", "hover: the card beside it, its own row");
    // Beside the lone card in the last row (5 cards, 2 to a row), level with its name: no card's row (decision 122).
    const Placed* lone = text(s, "Group 4");
    expect(lone && cardGrid(s.pane.width - 2 * t.windowPagePadding.x).columns == 2 &&
               windowRowAt(s, { s.pane.x + second->frame.x + 10, s.pane.y + lone->frame.y - s.scroll + 2 }).empty(),
           "hover: beside the cards, no row");
    expect(windowRowAt(s, { s.pane.x + 2, s.pane.y + 2 }).empty() || windowRowAt(s, { s.pane.x + 2, s.pane.y + 2 }).rfind("header", 0) == 0,
           "hover: the page's margin, no card's row");
    WindowScene narrow = windowLayout(w, { 500, 800 }, 0, Ms{ 0 }, measure);
    const Placed* a = text(narrow, "Group 0");
    const Placed* b = text(narrow, "Group 1");
    expect(a && b && b->frame.y > a->frame.y && b->frame.x == a->frame.x, "narrow: one column");
}

// A window's toast (decision 121): the registry's, over the page's bottom, gone by itself or when answered.
void toastTests()
{
    const Tokens& t = tokens();
    auto measure = [](const Text& x) { return 8.0f * static_cast<float>(x.value.size()); };
    Windows windows;
    WindowContent content{ .title = "T", .pages = { { .id = "one", .title = "One" } } };
    windows.open.push_back({ .key = { "p", "w" }, .content = content, .page = "one" });
    expect(!showWindowToast(windows, { "p", "nope" }, { .text = "x" }, Ms{ 0 }), "toast: no such window, nothing");
    expect(showWindowToast(windows, { "p", "w" }, { .text = "Task deleted", .actionLabel = "Undo", .actionId = "undo", .windowId = "w" }, Ms{ 1000 }) &&
               windows.open[0].toast->until == Ms{ 1000 } + t.toastDuration && nextWindowToastEnd(windows) == Ms{ 1000 } + t.toastDuration,
           "toast: shown until toastDuration from now");
    WindowScene s = windowLayout(windows.open[0], { 900, 600 }, 0, Ms{ 1000 }, measure);
    expect(s.toast && s.toast->frame.y + s.toast->frame.height <= s.pane.height && std::abs(s.toast->frame.x + s.toast->frame.width / 2 - s.pane.width / 2) < 1,
           "toast: a pill centred over the page's bottom");
    expect(windowDeadline(s) == Ms{ 1000 } + t.toastDuration, "toast: the window's timer wakes when it goes");
    const Placed* button = nullptr;
    for (const Placed& p : s.toast->elements)
        if (std::holds_alternative<Button>(p.item)) button = &p;
    WindowHit hit = button ? windowHitTest(s, { s.pane.x + button->frame.x + 3, s.pane.y + button->frame.y + 3 }) : WindowHit{};
    expect(hit.part == WindowPart::Content && hit.hit->action.actionId == "undo" && hit.hit->action.windowId == "w", "toast: its button, from this window");
    WindowHit onPill = windowHitTest(s, { s.pane.x + s.toast->frame.x + 2, s.pane.y + s.toast->frame.y + s.toast->frame.height / 2 });
    expect(onPill.part == WindowPart::Content && onPill.hit && onPill.hit->action.actionId == kToastDismiss && onPill.hit->key == kToastKey,
           "toast: its pill, off the button, sends it away (decision 200)");
    // Every toast as tall (decision 200): a note alone came out shorter than one with a button.
    Windows plain = windows;
    showWindowToast(plain, { "p", "w" }, { .text = "Copied", .windowId = "w" }, Ms{ 1000 });
    WindowScene alone = windowLayout(plain.open[0], { 900, 600 }, 0, Ms{ 1000 }, measure);
    expect(alone.toast && alone.toast->frame.height == s.toast->frame.height, "toast: as tall without a button as with one");
    expect(closeWindowToast(plain, { "p", "w" }) && !plain.open[0].toast && !closeWindowToast(plain, { "p", "w" }), "toast: clicked away, gone");
    expect(!answerWindowToast(windows, { "p", "w" }, "other") && answerWindowToast(windows, { "p", "w" }, "undo") && !windows.open[0].toast,
           "toast: answered, gone");
    showWindowToast(windows, { "p", "w" }, { .text = "again", .actionLabel = "Undo", .actionId = "undo" }, Ms{ 0 });
    expect(!expireWindowToasts(windows, t.toastDuration - Ms{ 1 }) && expireWindowToasts(windows, t.toastDuration) && !windows.open[0].toast,
           "toast: gone when its time is up");
    // A note alone (decision 201): sooner, and no countdown bar; one with a button has one, its round ends inside the pill's.
    showWindowToast(windows, { "p", "w" }, { .text = "Copied" }, Ms{ 0 });
    WindowScene note = windowLayout(windows.open[0], { 900, 600 }, 0, Ms{ 0 }, measure);
    expect(windows.open[0].toast->duration == t.toastNoteDuration && t.toastNoteDuration < t.toastDuration && note.toast && note.toast->bar.width == 0,
           "toast: a note alone goes after toastNoteDuration, with no bar");
    expect(!expireWindowToasts(windows, t.toastNoteDuration - Ms{ 1 }) && expireWindowToasts(windows, t.toastNoteDuration), "toast: a note goes sooner");
    {
        const Rect& bar = s.toast->bar;
        Vec2 size{ s.toast->frame.width, s.toast->frame.height };
        float r = s.toast->radius - t.dividerThickness, cy = t.dividerThickness + r; // the left end's curve, inside the edge
        float endX = bar.x, endY = bar.y + bar.height / 2;
        float inside = std::hypot(endX - (t.dividerThickness + r), endY - (size.y - cy));
        expect(bar.width > 0 && bar.height == t.toastBarHeight && std::abs(bar.y + bar.height - (size.y - t.dividerThickness)) < 0.01f &&
                   std::abs(bar.x + bar.width / 2 - size.x / 2) < 0.01f && inside <= r + 0.01f && inside >= r - 0.5f,
               "toast: its bar rests on the edge along the bottom, its round ends on the curve of the pill's (decision 201)");
    }
    // The pointer on it holds it (decision 199): no end while held; off it, the time it had left from then.
    showWindowToast(windows, { "p", "w" }, { .text = "held", .actionLabel = "Undo", .actionId = "undo" }, Ms{ 0 });
    expect(windows.open[0].toast->duration == t.toastDuration, "toast: its whole time, for its countdown bar");
    expect(holdWindowToast(windows, { "p", "w" }, true, Ms{ 1000 }) && !holdWindowToast(windows, { "p", "w" }, true, Ms{ 1500 }) &&
               windows.open[0].toast->heldLeft == t.toastDuration - Ms{ 1000 } && !nextWindowToastEnd(windows),
           "toast: held, its clock stopped with the time it had left");
    expect(!expireWindowToasts(windows, Ms{ 60000 }) && windows.open[0].toast, "toast: held, it stays past its time");
    WindowScene heldScene = windowLayout(windows.open[0], { 900, 600 }, 0, Ms{ 60000 }, measure);
    expect(heldScene.toast && heldScene.toast->heldLeft == t.toastDuration - Ms{ 1000 } && !windowDeadline(heldScene), "toast: held, its bar stays and no timer runs");
    expect(holdWindowToast(windows, { "p", "w" }, false, Ms{ 60000 }) && nextWindowToastEnd(windows) == Ms{ 60000 } + t.toastDuration - Ms{ 1000 },
           "toast: let go, the rest of its time from then");
    expect(!expireWindowToasts(windows, Ms{ 59999 } + t.toastDuration - Ms{ 1000 }) && expireWindowToasts(windows, Ms{ 60000 } + t.toastDuration - Ms{ 1000 }),
           "toast: then it goes");

    // A time label that plays: the window's timer wakes for its next second.
    WindowContent timed = content;
    timed.pages[0].header = { row({ TimeLabel{ .timeline = { .duration = Ms{ 60000 }, .playing = true }, .countdown = true } }) };
    OpenWindow ticking{ .key = { "p", "w" }, .content = timed, .page = "one" };
    auto next = windowDeadline(windowLayout(ticking, { 900, 600 }, 0, Ms{ 500 }, measure));
    expect(next && *next > Ms{ 500 } && *next <= Ms{ 1000 }, "a playing time on the page: its next second wakes the window");
    timed.pages[0].header = { row({ TimeLabel{ .timeline = { .duration = Ms{ 60000 } }, .countdown = true } }) };
    ticking.content = timed;
    expect(!windowDeadline(windowLayout(ticking, { 900, 600 }, 0, Ms{ 500 }, measure)), "paused: nothing to wake for");
}

// A window's question (decision 122): a scrim under the title bar, a panel in the middle; only its buttons click.
void dialogTests()
{
    auto measure = [](const Text& x) { return 8.0f * static_cast<float>(x.value.size()); };
    Windows windows;
    WindowContent content{ .title = "T", .pages = { { .id = "one", .title = "One", .sections = { { .rows = { row({ Button{ .actionId = "under", .label = "Under" } }) } } } } } };
    windows.open.push_back({ .key = { "p", "w" }, .content = content, .page = "one" });
    expect(showWindowDialog(windows, { "p", "w" }, { .title = "Delete it?", .message = "Its 2 tasks go with it.", .confirmLabel = "Delete",
                                                     .confirmAction = "gone", .destructive = true, .windowId = "w" }),
           "question: shown over its window");
    WindowScene s = windowLayout(windows.open[0], { 900, 600 }, 0, Ms{ 0 }, measure);
    expect(s.dialog && s.dialog->scrim.y == s.titleBar.height && s.dialog->scrim.height == 600 - s.titleBar.height &&
               std::abs(s.dialog->panel.x + s.dialog->panel.width / 2 - 450) < 1,
           "question: the window dimmed under its title bar, a panel in the middle");
    const Placed *confirm = nullptr, *under = nullptr;
    for (const Placed& p : s.dialog->elements)
        if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == kDialogConfirm) confirm = &p;
    for (const Placed& p : s.page)
        if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == "under") under = &p;
    WindowHit yes = confirm ? windowHitTest(s, { confirm->frame.x + 3, confirm->frame.y + 3 }) : WindowHit{};
    expect(yes.part == WindowPart::Content && yes.hit->action.actionId == kDialogConfirm && yes.hit->action.windowId == "w", "question: its confirm button");
    expect(under && windowHitTest(s, { s.pane.x + under->frame.x + 3, s.pane.y + under->frame.y + 3 }).part == WindowPart::None,
           "question: nothing under it takes a click");
    expect(windowHitTest(s, { 10, 10 }).part == WindowPart::Caption, "question: the title bar still drags");
    expect(answerWindowDialog(windows, { "p", "w" }, DialogAnswer::Confirm) == WindowAnswer{ "gone", 0 } && !windows.open[0].dialog,
           "question: confirmed, its action; gone");
    showWindowDialog(windows, { "p", "w" }, { .title = "Again?", .confirmAction = "gone", .windowId = "w" });
    expect(!answerWindowDialog(windows, { "p", "w" }, DialogAnswer::Cancel) && !windows.open[0].dialog, "question: cancelled, no action; gone");
    showWindowDialog(windows, { "p", "w" }, { .title = "Again?", .confirmAction = "gone", .windowId = "w" });
    expect(!answerWindowDialog(windows, { "p", "w" }, DialogAnswer::Second) && !windows.open[0].dialog,
           "question: no second answer, nothing sent for one (decision 197)");
    showWindowDialog(windows, { "p", "w" }, { .title = "Name it", .confirmAction = "named", .cancelAction = "unmade", .windowId = "w" });
    expect(answerWindowDialog(windows, { "p", "w" }, DialogAnswer::Cancel) == WindowAnswer{ "unmade", 0 } && !windows.open[0].dialog,
           "question: cancelled, its cancelAction if it names one (decision 194)");
    // Choices and a second answer (decision 197): the pick is the host's, sent with either answer.
    Dialog pick{ .title = "Export", .confirmLabel = "Export", .confirmAction = "save", .windowId = "w",
                 .choices = { "A", "B", "C" }, .secondLabel = "Copy", .secondAction = "copy" };
    showWindowDialog(windows, { "p", "w" }, pick);
    expect(!chooseInWindowDialog(windows, { "p", "w" }, 0) && !chooseInWindowDialog(windows, { "p", "w" }, 3),
           "choices: the one lit, or none, changes nothing");
    expect(chooseInWindowDialog(windows, { "p", "w" }, 2) && windows.open[0].dialog && windows.open[0].dialog->chosen == 2,
           "choices: another picked, the question stays");
    expect(answerWindowDialog(windows, { "p", "w" }, DialogAnswer::Second) == WindowAnswer{ "copy", 2 } && !windows.open[0].dialog,
           "choices: the second answer, with the pick");
    showWindowDialog(windows, { "p", "w" }, pick);
    chooseInWindowDialog(windows, { "p", "w" }, 1);
    expect(answerWindowDialog(windows, { "p", "w" }, DialogAnswer::Confirm) == WindowAnswer{ "save", 1 }, "choices: confirmed, with the pick");
    expect(!chooseInWindowDialog(windows, { "p", "w" }, 1), "choices: no question, nothing to pick");
}

// Tab on a page of cards (decisions 035, 117): the header, then card by card, each card's
// stops in its own reading order, never jumping to the card beside it; no drag line is a stop.
void tabOrderTests()
{
    auto measure = [](const Text& x) { return 8.0f * static_cast<float>(x.value.size()); };
    WindowPage page{ .id = "one", .title = "One", .titled = false, .header = { row({ Button{ .actionId = "start", .label = "Start" } }) }, .cards = true };
    for (int g = 0; g < 3; ++g) {
        std::string gid = std::to_string(g);
        WindowSection card{ .title = "Group " + gid, .id = "g" + gid, .moveAction = "move." + gid };
        card.menu = { MenuItem{ .label = "Delete", .actionId = "delete." + gid } };
        for (int r = 0; r < 2; ++r)
            card.rows.push_back(Row{ .items = { Button{ .glyph = Glyph::Unchecked, .actionId = "tick." + gid + "." + std::to_string(r), .compact = true },
                                                Text{ "Task" } },
                                     .moveAction = "row." + gid, .id = "t" + std::to_string(r) });
        page.sections.push_back(card);
    }
    WindowContent c{ .title = "Board", .pages = { page } };
    WindowScene s = windowLayout({ .key = { "p", "w" }, .content = c, .page = "one" }, { 1900, 800 }, 0, Ms{ 0 }, measure);
    std::vector<std::string> order;
    for (const WindowFocus& f : windowFocusables(s)) order.push_back(f.id);
    auto actionOf = [&](const std::string& id) -> std::string {
        for (const Placed& p : s.page)
            if ("el:" + p.key == id)
                if (auto* b = std::get_if<Button>(&p.item)) return b->actionId;
        return "";
    };
    std::vector<std::string> actions;
    for (const std::string& id : order) actions.push_back(actionOf(id));
    std::vector<std::string> expected{ "start" };
    for (int g = 0; g < 3; ++g) {
        std::string gid = std::to_string(g);
        expected.insert(expected.end(), { std::string(kWindowCardMenu) + "g" + gid, "tick." + gid + ".0", "tick." + gid + ".1" });
    }
    expect(text(s, "Group 0") && text(s, "Group 2") && text(s, "Group 0")->frame.y == text(s, "Group 2")->frame.y,
           "tab order: the three cards side by side");
    expect(actions == expected, "tab order: the header, then each card's title and tasks, card after card");
    expect(std::none_of(actions.begin(), actions.end(), [](const std::string& a) { return a == kWindowDragHandle; }),
           "tab order: a card's drag line is no stop");
    auto last = stepWindowFocus(s, "", true);
    auto fromLastTask = stepWindowFocus(s, order[3], false);
    expect(last && actionOf(last->id) == "tick.2.1" && fromLastTask && actionOf(fromLastTask->id) == std::string(kWindowCardMenu) + "g1",
           "tab order: Shift+Tab from nothing, the last card's last task; Tab from a card's last task, the next card's title");
}

} // namespace

void runWindowCardTests()
{
    gridTests();
    boardTests();
    toastTests();
    dialogTests();
    tabOrderTests();
}

} // namespace cup::test
