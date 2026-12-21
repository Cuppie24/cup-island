// The foreground and its backing cross the same moving edge. Fading two
// brushes from opposite ends of the grey scale would erase the text halfway.
#include "platform/pill_renderer.h"
#include "platform/geometry_source.h"
#include "platform/watchdog.h"

#include <cmath>
#include <memory>
#include <numbers>

namespace cup::platform {
namespace {

// As in WindowColours, substitute tokens only while painting. No dispatch
// or queued work can observe this temporary copy.
struct PaintPalette {
    Tokens saved = tokens();
    explicit PaintPalette(Tokens palette, bool snapshot)
    {
        palette.recolorFor = Ms{0};
        if (snapshot) {
            palette.contentFadeDuration = palette.reducedMotionDuration = palette.morphDuration = Ms{1};
            palette.reducedMotion = true;
        }
        setTokens(palette);
    }
    ~PaintPalette() { setTokens(saved); }
};

// Complementary paths matter for glass. Leaving the old opaque island
// behind the new translucent one would show the old text through the blur.
// Matching vertex counts at both endpoints let Composition interpolate them.
wuc::CompositionPath boundary(ID2D1Factory* factory, Vec2 centre, float radius, float extent, bool outside)
{
    winrt::com_ptr<ID2D1PathGeometry> path;
    winrt::check_hresult(factory->CreatePathGeometry(path.put()));
    winrt::com_ptr<ID2D1GeometrySink> sink;
    winrt::check_hresult(path->Open(sink.put()));
    sink->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
    if (outside) {
        // The desktop root spans the entire monitor, including positions
        // far beyond the nominal canvas width.
        sink->BeginFigure({centre.x - extent, centre.y - extent}, D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine({centre.x + extent, centre.y - extent});
        sink->AddLine({centre.x + extent, centre.y + extent});
        sink->AddLine({centre.x - extent, centre.y + extent});
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    }
    constexpr int segments = 160;
    sink->BeginFigure({centre.x + radius, centre.y}, D2D1_FIGURE_BEGIN_FILLED);
    for (int i = 1; i < segments; ++i) {
        float angle = i * (2 * std::numbers::pi_v<float> / segments);
        sink->AddLine({centre.x + radius * std::cos(angle), centre.y + radius * std::sin(angle)});
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    winrt::check_hresult(sink->Close());
    return wuc::CompositionPath(winrt::make<GeometrySource>(path.as<ID2D1Geometry>()));
}

} // namespace

void PillRenderer::cancelReveal()
{
    if (!outgoing_) return;
    if (auto parent = outgoing_.Parent()) parent.Children().Remove(outgoing_);
    outgoing_ = nullptr;
    live_.Clip(nullptr);
}

void PillRenderer::changeTheme(const Scene& scene)
{
    cancelReveal();
    if (!tokens().reducedMotion && tokens().islandThemeDuration.count() > 0 && window_ && IsWindowVisible(window_) &&
        !scene.lifted && !scene.handle && scene.size.x > 0 && scene.size.y > 0) {
        guardedTask("Island theme reveal", [&] { revealPalette(scene); });
    }
    // Set all the live colours in one commit, including on reduced motion
    // or if the compositor could not prepare the outgoing layer.
    {
        PaintPalette instant(tokens(), false);
        refreshAnimations();
    }
    applied_ = tokens();
}

void PillRenderer::revealPalette(const Scene& scene)
{
    revealBounds_ = interactiveBounds(scene);
    auto reveal = islandThemeReveal(revealBounds_, scene.tabs ? &*scene.tabs : nullptr, scene.offset, tokens().flareRadius + 1);
    auto old = compositor_.CreateContainerVisual();
    old.RelativeSizeAdjustment({1, 1});
    {
        // Reuse the device and the last painted content. Never start a second
        // capture, subscribe to input or enqueue a callback on this renderer.
        PaintPalette outgoing(applied_, true);
        auto previous = std::make_unique<PillRenderer>();
        previous->compositor_ = compositor_;
        previous->buildLayers(device_, old, scene);
        previous->placeLayers(scene, SceneMotion{.morph = Motion{Ms{1}}});
        // A switch can beat the first low-priority content callback.
        previous->pendingContent_ = shownContent_ ? *shownContent_ : scene;
        previous->applyContent();
    }

    const auto ease = tokens().islandThemeEase;
    auto curve = compositor_.CreateCubicBezierEasingFunction(toFloat2(ease.c1), toFloat2(ease.c2));
    const float extent = reveal.radius + tokens().canvas.y;
    auto makeClip = [&](bool outside) {
        auto first = boundary(device_.d2dFactory(), reveal.centre, .01f, extent, outside);
        auto last = boundary(device_.d2dFactory(), reveal.centre, reveal.radius, extent, outside);
        auto geometry = compositor_.CreatePathGeometry(first);
        auto grow = compositor_.CreatePathKeyFrameAnimation();
        grow.Duration(tokens().islandThemeDuration);
        grow.InsertKeyFrame(0, first);
        grow.InsertKeyFrame(1, last, curve);
        geometry.StartAnimation(L"Path", grow);
        return compositor_.CreateGeometricClip(geometry);
    };
    auto batch = compositor_.CreateScopedBatch(wuc::CompositionBatchTypes::Animation);
    auto clip = makeClip(false);
    old.Clip(makeClip(true));
    batch.Completed([live = live_, old, clip](auto&&, auto&&) {
        if (auto parent = old.Parent()) parent.Children().Remove(old);
        if (live.Clip() == clip) live.Clip(nullptr);
    });
    batch.End();
    live_.Parent().Children().InsertBelow(old, live_);
    outgoing_ = old;
    live_.Clip(clip);
}

} // namespace cup::platform
