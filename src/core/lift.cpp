#include "core/lift.h"

#include "core/split.h"
#include "core/tokens.h"

#include <algorithm>
#include <cmath>

namespace cup {

void pressIsland(IslandState& s, float pointerY)
{
    if (!canLift(mode(s)) || s.bubbleDrag || s.lift) return;
    s.pressedHandle = hideAtRest(s) && !s.peek;
    if (s.pressedHandle) s.handleDue.reset(); // the hover timer must not open a pill under a held pointer
    s.pressedExpanded = isExpanded(s);
    s.islandPressed = true;
    s.grabY = pointerY - islandTop(s);
    s.pullBase = 0;
    s.pressDrag = {};
}

void dragIsland(IslandState& s, Vec2 drag)
{
    if (!s.islandPressed) return;
    s.pressDrag = drag;
    if (!s.lift && std::hypot(drag.x, drag.y) >= tokens().liftStartDistance) {
        Mode m = mode(s);
        s.lift = placementOf(s, m).pillX + pillWidth(s, m) / 2;
    }
    if (!s.lift) return;
    float pull = s.pullBase + drag.y;
    if (s.detached) s.detached = pull > std::min(tokens().liftAttach, tokens().liftDetach);
    else s.detached = pull >= tokens().liftDetach;
}

void releaseIsland(IslandState& s)
{
    if (s.lift) {
        Mode m = canLift(mode(s)) ? mode(s) : restingMode(s);
        float x = liftedCentre(s), width = screenWidthOf(s);
        s.spot = spotForDrop(x, footprintOf(s, m), width);
        // A detached drop is already aligned to a legal landing position.
        if (s.detached && width > 0 && x != width / 2) {
            Spot free{ Dock::Free, x / width };
            Placement at = placeAt(free, footprintOf(s, m), width);
            if (!at.flushLeft && !at.flushRight) s.spot = free;
        }
        s.lift.reset();
    }
    s.islandPressed = false;
    s.pressedHandle = false;
    s.detached = false;
    s.pressDrag = {};
}

void carryIsland(IslandState& s, const IslandCarried& event)
{
    s.screenWidth = event.screenWidth;
    s.screenHeight = event.height;
    if (!s.lift) return;
    s.lift = event.pointerX;
    s.pullBase = event.pointerY - s.grabY - islandTop(s);
    dragIsland(s, {});
}

void settleLift(IslandState& s)
{
    if (s.islandPressed && (!canLift(mode(s)) || isExpanded(s) != s.pressedExpanded)) releaseIsland(s);
}

bool canLift(Mode mode)
{
    return mode == Mode::Expanded || mode == Mode::Idle || mode == Mode::Compact || mode == Mode::Split || mode == Mode::Alert;
}

bool isLifted(const IslandState& s) { return s.lift.has_value(); }

float screenWidthOf(const IslandState& s) { return s.screenWidth > 0 ? s.screenWidth : tokens().canvas.x; }

Vec2 modeSize(Mode mode)
{
    const Tokens& t = tokens();
    switch (mode) {
    case Mode::Idle: return t.idleSize;
    case Mode::Compact: return t.compactSize;
    case Mode::Split: return t.compactSize;
    case Mode::Alert: return t.alertSize;
    case Mode::Expanded: return t.expandedSize;
    case Mode::Receptive: return t.receptiveSize;
    case Mode::Hidden: return t.hiddenSize;
    }
    return t.idleSize;
}

float pillWidth(const IslandState& s, Mode mode)
{
    const Tokens& t = tokens();
    if (mode == Mode::Expanded) {
        if (const Content* c = cardContent(s, s.expandedId)) {
            if (c->card == CardLayout::Search) return std::min(t.searchCardWidth, t.canvas.x);
            if (c->wideCard) return std::min(t.wideCardWidth, t.canvas.x);
        }
    }
    bool pill = mode == Mode::Compact || mode == Mode::Split;
    if (pill && !s.activities.empty() && s.activities[0].content.widePill)
        return std::min(std::max(t.widePillWidth, t.compactSize.x), t.canvas.x); // never narrower than the pill, nor wider than the canvas
    return modeSize(mode).x;
}

Footprint footprintOf(const IslandState& s, Mode mode)
{
    const Tokens& t = tokens();
    return { pillWidth(s, mode), mode == Mode::Split ? splitGap(floatsOnDesktop(s)) + t.bubbleSize : 0 };
}

Placement placementOf(const IslandState& s, Mode mode, std::optional<float> width)
{
    Footprint footprint = footprintOf(s, mode);
    if (width) footprint.pillWidth = *width;
    return placeAt(s.spot, footprint, screenWidthOf(s));
}

float liftedCentre(const IslandState& s)
{
    float base = s.lift.value_or(0);
    float width = screenWidthOf(s);
    Footprint footprint = footprintOf(s, mode(s));
    float x = clampLifted(base + s.pressDrag.x, footprint.pillWidth, width);
    if (!s.detached || width <= 0) return x;
    // Reserve space for the flares and returning bubble during the drag,
    // so even a release at the side travels straight up.
    Placement at = placeAt({ Dock::Free, x / width }, footprint, width);
    return at.flushLeft || at.flushRight ? at.pillX + footprint.pillWidth / 2 : x;
}

} // namespace cup
