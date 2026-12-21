#pragma once

#include "core/content.h"
#include <algorithm>
#include <cmath>

namespace cup::platform {

inline constexpr Ms themeRevealDuration{420};

// WinUI and the timer use distinct Composition APIs with the same geometry.
template<class Visual>
auto revealCircle(const Visual& visual, Vec2 centre, float r, Ms duration, Vec2 c1, Vec2 c2)
{
    auto c = visual.Compositor();
    auto circle = c.CreateEllipseGeometry();
    circle.Center({centre.x, centre.y});
    circle.Radius({r, r});
    auto clip = c.CreateGeometricClip(circle);
    auto grow = c.CreateVector2KeyFrameAnimation();
    grow.Duration(duration);
    grow.InsertKeyFrame(0, {0, 0});
    grow.InsertKeyFrame(1, {r, r}, c.CreateCubicBezierEasingFunction({c1.x, c1.y}, {c2.x, c2.y}));
    visual.Clip(clip);
    circle.StartAnimation(L"Radius", grow);
    return clip;
}

template<class Visual>
auto revealTheme(const Visual& visual, Vec2 centre, Vec2 size)
{
    const float r = std::hypot(std::max(centre.x, size.x - centre.x), std::max(centre.y, size.y - centre.y)) + 1;
    return revealCircle(visual, centre, r, themeRevealDuration, {.22f, .65f}, {.28f, 1});
}

} // namespace cup::platform
