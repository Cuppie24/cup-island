#pragma once

#include "core/content.h"
#include <algorithm>
#include <cmath>

namespace cup::platform {

inline constexpr Ms themeRevealDuration{420};

// WinUI and the timer use distinct Composition APIs with the same geometry.
template<class Visual>
auto revealTheme(const Visual& visual, Vec2 centre, Vec2 size)
{
    auto c = visual.Compositor();
    auto circle = c.CreateEllipseGeometry();
    const float r = std::hypot(std::max(centre.x, size.x - centre.x), std::max(centre.y, size.y - centre.y)) + 1;
    circle.Center({centre.x, centre.y});
    circle.Radius({r, r});
    auto clip = c.CreateGeometricClip(circle);
    auto grow = c.CreateVector2KeyFrameAnimation();
    grow.Duration(themeRevealDuration);
    grow.InsertKeyFrame(0, {0, 0});
    grow.InsertKeyFrame(1, {r, r}, c.CreateCubicBezierEasingFunction({.22f, .65f}, {.28f, 1}));
    visual.Clip(clip);
    circle.StartAnimation(L"Radius", grow);
    return clip;
}

} // namespace cup::platform
