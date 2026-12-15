#include "core/window_float.h"

#include "core/item_metrics.h"
#include "core/tokens.h"
#include "core/window_page.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace cup {

ToastScene placeWindowFloat(const WindowFloat& pill, Vec2 pane, const Source& source, Ms now, const MeasureText& measure)
{
    const Tokens& t = tokens();
    float h = std::round(t.windowFloatHeight), ring = std::round(t.windowFloatRingSize), button = t.smallButtonSize;
    std::vector<Placed> out;
    float x = std::round(t.windowFloatPaddingStart);
    // Each item in a frame of its own: the pill is a few fixed things, not a row to share out.
    auto place = [&](const std::string& name, const Item& item, float width, float side) {
        Slot slot = windowStyled({ row({ item }, Align::Center) }); // its time a step up, as the page's (decision 112)
        float w = std::round(fixedWidthOf(slot.front().items.front(), side, measure).value_or(width));
        Rect frame{ x, std::round((h - side) / 2), w, side };
        placeSlot({ name, &slot, frame, true }, source, side / 2, now, out, measure);
        x += w;
    };
    for (std::size_t i = 0; i < pill.leading.size(); ++i) {
        if (i > 0) x += t.windowFloatGap;
        bool square = isRing(pill.leading[i]);
        place("float.lead" + std::to_string(i), pill.leading[i], ring, square ? ring : h);
    }
    if (!pill.buttons.empty()) {
        // A thin line between what it shows and what it does.
        if (!pill.leading.empty()) {
            float margin = t.windowFloatGap + t.windowFloatDividerMargin; // the design's gap, and a little more round the line
            x += margin;
            float line = std::round(t.windowFloatDividerHeight);
            Placed divider{ .key = "float.line/0/0", .item = Divider{ .faint = true } };
            divider.frame = divider.hitFrame = { x, std::round((h - line) / 2), std::max(1.0f, t.dividerThickness), line };
            divider.providerId = source.providerId;
            out.push_back(divider);
            x += divider.frame.width + margin;
        }
        for (std::size_t i = 0; i < pill.buttons.size(); ++i) {
            if (i > 0) x += t.windowFloatButtonGap;
            place("float.button" + std::to_string(i), pill.buttons[i], button, button);
        }
    }
    float w = x + std::round(t.windowFloatPaddingEnd), inset = std::round(t.windowFloatInset);
    Vec2 at{ std::round(pane.x - inset - w), std::round(pane.y - inset - h) };
    for (Placed& p : out) { // its own coordinates to the pane's
        p.frame.x += at.x, p.frame.y += at.y;
        p.hitFrame.x += at.x, p.hitFrame.y += at.y;
    }
    // Never timed: no countdown bar along its bottom, as a toast has (decision 198).
    return ToastScene{ .frame = { at.x, at.y, w, h }, .radius = h / 2, .slide = pane.y - at.y, .elements = std::move(out) };
}

bool isFloatKey(const std::string& key) { return key.rfind("float.", 0) == 0; }

} // namespace cup
