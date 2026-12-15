#include "core/chip.h"

#include "core/slot_layout.h"
#include "core/tokens.h"

#include <algorithm>
#include <cmath>

namespace cup {
namespace {

float scaleOf(const Button& b) { return b.scale > 0 ? b.scale : 1.0f; }

// Measured at its style's size, then grown: the same on Linux's estimate and DirectWrite's.
float widthOf(Text text, float scale, const MeasureText& measure)
{
    text.scale = 1;
    return std::ceil((measure ? measure(text) : estimateTextWidth(text)) * scale);
}

} // namespace

bool isChip(const Button& button) { return button.pill && (button.dot.has_value() || !button.value.empty()); }

std::string chipValueOf(const Wheel& wheel, std::size_t i)
{
    if (i >= wheel.options.size()) return {};
    return wheel.unit.empty() ? wheel.options[i] : wheel.options[i] + " " + wheel.unit;
}

ChipParts chipParts(const Button& button, const MeasureText& measure)
{
    const Tokens& t = tokens();
    float s = scaleOf(button);
    ChipParts p;
    p.label = Text{ .value = button.label, .style = TextStyle::WindowCaption, .scale = s };
    p.value = Text{ .value = button.value, .style = TextStyle::WindowCaption, .scale = s };
    float x = std::round(t.chipPadding * s);
    if (button.dot) {
        p.dot = std::round(t.chipDotSize * s);
        p.dotX = x;
        x += p.dot + std::round(t.chipGap * s);
    }
    if (!button.label.empty()) {
        p.labelX = x;
        p.labelWidth = widthOf(p.label, s, measure);
        x += p.labelWidth + std::round(t.chipGap * s);
    }
    // As wide as the widest it can show, so picking another doesn't resize it under the wheel.
    float widest = button.value.empty() ? 0.0f : widthOf(p.value, s, measure);
    if (button.wheel)
        for (std::size_t i = 0; i < button.wheel->options.size(); ++i)
            widest = std::max(widest, widthOf(Text{ .value = chipValueOf(*button.wheel, i), .style = TextStyle::WindowCaption }, s, measure));
    p.valueX = x;
    p.valueWidth = widest;
    x += widest;
    if (widest == 0 && !button.label.empty()) x -= std::round(t.chipGap * s); // nothing after the label
    p.width = x + std::round(t.chipPadding * s);
    return p;
}

} // namespace cup
