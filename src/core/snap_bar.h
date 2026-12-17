#pragma once

#include "core/geometry.h"
#include "core/tokens.h"

#include <algorithm>
#include <optional>

namespace cup {

// Windows 11 22H2 introduced the top-edge Snap bar. Explorer leaves its
// preference absent on a fresh profile, where the bar is enabled.
inline bool snapBarEnabled(int build, bool arranging, std::optional<bool> bar)
{
    return build >= 22621 && arranging && bar.value_or(true);
}

// Move and resize share the same Windows events. Wait for translation
// without a size change, including after dragging a maximised window free.
inline bool snapDragOver(Rect before, Rect now, Rect layer)
{
    return before.width == now.width && before.height == now.height &&
           (before.x != now.x || before.y != now.y) &&
           now.x < layer.x + layer.width && now.x + now.width > layer.x &&
           now.y < layer.y + layer.height && now.y + now.height > layer.y;
}

struct SnapTint {
    float opacity;
    Ms delay, duration;
};

inline SnapTint snapTint(const Tokens& t, bool dragging)
{
    if (dragging && t.glass)
        return { std::clamp(t.glassSnapOpacity, 0.0f, 1.0f), Ms{ 0 }, t.reducedMotion ? t.reducedMotionDuration : t.glassSnapIn };
    return { 0, t.glassSnapHold, t.reducedMotion ? t.reducedMotionDuration : t.glassSnapOut };
}

} // namespace cup
