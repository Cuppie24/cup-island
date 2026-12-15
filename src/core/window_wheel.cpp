#include "core/window_wheel.h"

#include "core/chip.h"
#include "core/tokens.h"

#include <algorithm>
#include <cmath>

namespace cup {
namespace {

// The chip with this action on the shown page: its button and frame (page coordinates).
const Placed* chipNamed(const WindowScene& s, const std::string& action)
{
    for (const Placed& p : s.page)
        if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == action && b->wheel && b->enabled && !b->wheel->options.empty()) return &p;
    return nullptr;
}

std::optional<Action> sendPick(const WindowScene& s, const WheelScene& w, std::size_t index)
{
    if (index >= w.options.size() || index == w.picked) return std::nullopt;
    return Action{ .providerId = s.providerId, .actionId = w.actionId, .value = static_cast<float>(index), .windowId = s.windowId };
}

} // namespace

std::optional<std::string> wheelChipOf(const WindowScene& s, const std::string& actionId)
{
    if (actionId.empty() || !chipNamed(s, actionId)) return std::nullopt;
    return actionId;
}

std::optional<WheelScene> placeWheel(const WindowScene& s, const std::string& chipAction)
{
    const Placed* chip = chipNamed(s, chipAction);
    if (!chip || s.dialog) return std::nullopt;
    const Button& b = std::get<Button>(chip->item);
    const Tokens& t = tokens();
    float k = b.scale > 0 ? b.scale : 1.0f;
    // The chip in window coordinates.
    Rect at{ chip->frame.x + s.pane.x, chip->frame.y + s.pane.y - s.scroll, chip->frame.width, chip->frame.height };
    float rows = static_cast<float>(std::max<std::size_t>(1, t.wheelRows));
    float rowHeight = std::round(t.wheelRowHeight * k), pad = std::round(t.wheelPadding * k), gap = std::round(t.wheelGap * k);
    Vec2 size{ std::round(t.wheelWidth * k), rows * rowHeight + 2 * pad };
    // Above its chip, as the board has it; below where the pane has no room above.
    bool above = at.y - gap - size.y >= s.pane.y || at.y - s.pane.y >= s.pane.y + s.pane.height - (at.y + at.height);
    float y = above ? at.y - gap - size.y : at.y + at.height + gap;
    float x = std::round(at.x + (at.width - size.x) / 2);
    x = std::clamp(x, s.pane.x, std::max(s.pane.x, s.pane.x + s.pane.width - size.x));
    y = std::clamp(y, s.pane.y, std::max(s.pane.y, s.pane.y + s.pane.height - size.y));
    WheelScene w;
    w.actionId = chipAction;
    w.frame = { x, std::round(y), size.x, size.y };
    w.radius = std::round(t.wheelRadius * k);
    w.from = { at.x + at.width / 2, above ? at.y : at.y + at.height };
    float bandHeight = std::round(t.wheelBandHeight * k);
    float middle = w.frame.y + w.frame.height / 2;
    w.band = { w.frame.x + pad, std::round(middle - bandHeight / 2), size.x - 2 * pad, bandHeight };
    w.rowHeight = rowHeight;
    w.options = b.wheel->options;
    w.unit = b.wheel->unit;
    w.picked = std::min(b.wheel->picked, w.options.size() - 1);
    w.scale = k;
    return w;
}

std::optional<Action> wheelStep(const WindowScene& s, const WheelScene& w, int steps)
{
    if (w.options.empty() || steps == 0) return std::nullopt;
    long long to = std::clamp(static_cast<long long>(w.picked) + steps, 0LL, static_cast<long long>(w.options.size()) - 1);
    return sendPick(s, w, static_cast<std::size_t>(to));
}

std::optional<Action> wheelPick(const WindowScene& s, const WheelScene& w, std::size_t index) { return sendPick(s, w, index); }

std::optional<std::size_t> wheelOptionAt(const WheelScene& w, Vec2 point)
{
    if (!w.frame.contains(point) || w.rowHeight <= 0) return std::nullopt;
    float middle = w.band.y + w.band.height / 2;
    long long i = static_cast<long long>(w.picked) + static_cast<long long>(std::lround((point.y - middle) / w.rowHeight));
    if (i < 0 || i >= static_cast<long long>(w.options.size())) return std::nullopt;
    return static_cast<std::size_t>(i);
}

int wheelSteps(float notches, float& rest)
{
    rest -= notches; // away from the user: back up the column, to shorter options
    int steps = static_cast<int>(rest); // towards zero: a part step waits for the rest of it
    rest -= static_cast<float>(steps);
    return steps;
}

} // namespace cup
