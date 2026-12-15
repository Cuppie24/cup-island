// A chip's wheel in a window (decision 213): the timer page's Focus and Break chips, the wheel
// over them, what a turn, a key and a click send, and the chips' own parts.

#include "core/chip.h"
#include "core/tokens.h"
#include "core/window_layout.h"
#include "core/window_wheel.h"
#include "expect.h"
#include "providers/pomodoro/pomodoro_provider.h"
#include "providers/pomodoro/pomodoro_window.h"

#include <cmath>
#include <string>

namespace cup::test {
namespace {

namespace act = pomodoro_action;

WindowScene timerPage(const PomodoroWindowView& view, Vec2 size = { 880, 620 })
{
    OpenWindow w{ .key = { "pomodoro", PomodoroProvider::kWindowId }, .content = pomodoroWindow(view), .page = kPomodoroTimerPage };
    return windowLayout(w, size, 0, Ms{ 0 });
}

const Placed* chipIn(const WindowScene& s, const std::string& action)
{
    for (const Placed& p : s.page)
        if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == action) return &p;
    return nullptr;
}

Rect inWindow(const WindowScene& s, Rect r) { return { r.x + s.pane.x, r.y + s.pane.y - s.scroll, r.width, r.height }; }

void chipTests()
{
    const Tokens& t = tokens();
    Button chip{ .actionId = "x", .label = "Focus", .pill = true, .dot = Color{ 255, 99, 71 }, .value = "5 min",
                 .wheel = Wheel{ .options = { "5", "25", "120" }, .picked = 0, .unit = "min" } };
    expect(isChip(chip) && !isChip(Button{ .label = "Clear", .pill = true }), "a pill with a dot or a value is a chip");
    ChipParts p = chipParts(chip, {});
    expect(p.dotX == t.chipPadding && p.dot == t.chipDotSize && p.labelX == p.dotX + p.dot + t.chipGap &&
               p.valueX == p.labelX + p.labelWidth + t.chipGap && p.width == p.valueX + p.valueWidth + t.chipPadding,
           "its dot, its name and its value, chipGap apart, chipPadding in from its ends");
    ChipParts widest = chipParts(Button{ .label = "Focus", .pill = true, .dot = Color{}, .value = "120 min" }, {});
    expect(p.valueWidth == widest.valueWidth, "as wide as its widest option: picking another doesn't resize it");
    chip.scale = 2;
    ChipParts big = chipParts(chip, {});
    expect(big.dot == 2 * t.chipDotSize && big.label.scale == 2 && std::abs(big.width - 2 * p.width) <= 4, "grown with its page: twice everything");
    expect(chipValueOf(*chip.wheel, 1) == "25 min" && chipValueOf(*chip.wheel, 9).empty(), "an option with its unit");
}

void wheelTests()
{
    const Tokens& t = tokens();
    TaskBoard board;
    PomodoroWindowView view{ .tasks = &board };
    WindowScene s = timerPage(view);
    const Placed* focus = chipIn(s, act::kFocusPick);
    expect(focus != nullptr, "the Focus chip");
    if (!focus) return;
    expect(wheelChipOf(s, act::kFocusPick) == std::optional<std::string>(act::kFocusPick) && !wheelChipOf(s, act::kStart),
           "a click on it opens its wheel; on ▶, no wheel");

    std::optional<WheelScene> w = placeWheel(s, act::kFocusPick);
    expect(w.has_value(), "placed");
    if (!w) return;
    Rect chip = inWindow(s, focus->frame);
    expect(w->frame.width == t.wheelWidth && w->frame.height == t.wheelRows * t.wheelRowHeight + 2 * t.wheelPadding &&
               w->frame.y + w->frame.height == chip.y - t.wheelGap && std::abs(w->frame.x + w->frame.width / 2 - (chip.x + chip.width / 2)) < 1,
           "over its chip, wheelGap above it, centred on it");
    expect(w->from.y == chip.y && std::abs(w->band.y + w->band.height / 2 - (w->frame.y + w->frame.height / 2)) < 1 && w->band.height == t.wheelBandHeight,
           "it grows from the chip's top; the band across its middle");
    expect(w->options[w->picked] == "25" && w->unit == "min", "resting on 25 min");

    auto step = wheelStep(s, *w, 2);
    expect(step && step->actionId == act::kFocusPick && step->value == static_cast<float>(w->picked + 2) && step->windowId == PomodoroProvider::kWindowId,
           "two steps on: the chip's action with the index, from the window");
    expect(wheelStep(s, *w, -100) && wheelStep(s, *w, -100)->value == 0, "past the first: the first");
    WheelScene atEnd = *w;
    atEnd.picked = atEnd.options.size() - 1;
    expect(!wheelStep(s, atEnd, 1) && !wheelStep(s, *w, 0), "at the end, or no step: nothing sent");

    float middle = w->band.y + w->band.height / 2;
    Vec2 inBand{ w->band.x + 10, middle }, below{ w->band.x + 10, middle + w->rowHeight };
    expect(wheelOptionAt(*w, inBand) == std::optional<std::size_t>(w->picked) && wheelOptionAt(*w, below) == std::optional<std::size_t>(w->picked + 1) &&
               !wheelOptionAt(*w, { w->frame.x - 5, middle }),
           "the option under the pointer: the band's, the next one under it; outside, none");
    expect(wheelPick(s, *w, w->picked + 1)->value == static_cast<float>(w->picked + 1) && !wheelPick(s, *w, w->picked), "a click on another picks it");

    float rest = 0;
    expect(wheelSteps(-1, rest) == 1 && wheelSteps(1, rest) == -1, "a notch towards the user: on; away: back");
    expect(wheelSteps(-0.4f, rest) == 0 && wheelSteps(-0.4f, rest) == 0 && wheelSteps(-0.4f, rest) == 1, "a touchpad's fine turns add up to a step");

    // Running: the chips are dim; the wheel can't open, and an open one closes.
    PomodoroSession running{ .timeline = { .duration = Ms{ 1500000 }, .playing = true } };
    WindowScene live = timerPage({ .session = running, .tasks = &board });
    expect(!wheelChipOf(live, act::kFocusPick) && !placeWheel(live, act::kFocusPick), "running: no wheel");

    // A big window: the wheel grows with its chip.
    WindowScene big = timerPage(view, { 2560, 1382 });
    std::optional<WheelScene> grown = placeWheel(big, act::kFocusPick);
    expect(grown && grown->scale > 1 && grown->frame.width == std::round(t.wheelWidth * grown->scale) &&
               grown->rowHeight == std::round(t.wheelRowHeight * grown->scale),
           "on a big screen: grown with its chip");
}

} // namespace

void runWindowWheelTests()
{
    chipTests();
    wheelTests();
}

} // namespace cup::test
