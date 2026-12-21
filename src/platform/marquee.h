#pragma once
#include "core/tokens.h"
#include "platform/win.h"
#include <algorithm>
#include <utility>

namespace cup::platform {

// Windows and WinUI Composition project the same animation API into different namespaces.
template<class Compositor, class Surface>
auto marqueeBrushes(const Compositor& c, const Surface& surface, Vec2 visualSize, float fadeWidth, float travel)
{
    const Tokens& t = tokens();
    auto text = c.CreateSurfaceBrush(surface);
    text.Stretch(decltype(text.Stretch())::None); // natural size, pinned left: the visual is a window onto it
    text.HorizontalAlignmentRatio(0.0f);
    text.VerticalAlignmentRatio(0.0f);

    Ms scroll{ static_cast<long long>(travel / std::max(t.marqueeSpeed, 1.0f) * 1000.0f) };
    Ms total = std::max(Ms{1}, t.marqueePause + scroll);
    float hold = static_cast<float>(t.marqueePause.count()) / static_cast<float>(total.count());
    auto anim = c.CreateVector2KeyFrameAnimation();
    anim.InsertKeyFrame(0.0f, { 0.0f, 0.0f });
    if (hold > 0.0f && hold < 1.0f) anim.InsertKeyFrame(hold, { 0.0f, 0.0f });
    anim.InsertKeyFrame(1.0f, { -travel, 0.0f }, c.CreateLinearEasingFunction());
    anim.Duration(total);
    anim.IterationBehavior(decltype(anim.IterationBehavior())::Forever);
    text.StartAnimation(L"Offset", anim);

    // Soft edges: text dissolves where it enters and leaves instead of being cut.
    float fade = std::clamp(fadeWidth / std::max(visualSize.x, 1.0f), 0.0f, 0.5f);
    auto mask = c.CreateLinearGradientBrush();
    mask.StartPoint({ 0.0f, 0.0f });
    mask.EndPoint({ 1.0f, 0.0f });
    const std::pair<float, std::uint8_t> stops[] = { { 0.0f, 0 }, { fade, 255 }, { 1.0f - fade, 255 }, { 1.0f, 0 } };
    // An opacity mask: only alpha matters, so it's not a colour token.
    for (auto [offset, alpha] : stops)
        mask.ColorStops().Append(c.CreateColorGradientStop(offset, winrt::Windows::UI::Color{ alpha, 255, 255, 255 }));

    return std::pair{text, mask};
}

} // namespace cup::platform
