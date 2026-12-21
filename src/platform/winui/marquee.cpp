#include "platform/winui/graphite.h"
#include "platform/element_painting.h"
#include "platform/marquee.h"
#include "platform/watchdog.h"
#include <winrt/Microsoft.Graphics.DirectX.h>
#include <winrt/Microsoft.UI.Composition.Interop.h>
#include <cmath>

namespace cup::platform::graphite {
namespace {
namespace dx = winrt::Microsoft::Graphics::DirectX;

mc::SpriteVisual makeTitle(const mc::Compositor& compositor, GraphicsDevice& device, const settings::Mark& mark)
{
    const auto& r = mark.rect;
    const float scale = mark.size;
    const auto pixels = snapToPixels({r.x / scale, r.y / scale, r.width / scale, r.height / scale});
    Text label{.value = mark.text, .style = static_cast<TextStyle>(mark.style), .marquee = true};
    const float width = measureText(device.dwrite(), label);
    if (width <= pixels.width || pixels.width <= 0 || pixels.height <= 0) return nullptr;

    // Draw both copies once on the island device. The compositor runs the
    // loop even when playback is paused and the panel stops requesting frames.
    const auto& t = tokens();
    const float lead = t.marqueeFadeWidth;
    mc::ICompositionGraphicsDevice graphics{nullptr};
    winrt::check_hresult(compositor.as<mc::ICompositorInterop>()->CreateGraphicsDevice(device.d2d(), &graphics));
    auto surface = graphics.CreateDrawingSurface({std::ceil(lead + 2 * width + t.marqueeGap), pixels.height},
                                                dx::DirectXPixelFormat::B8G8R8A8UIntNormalized, dx::DirectXAlphaMode::Premultiplied);
    auto native = surface.as<mc::ICompositionDrawingSurfaceInterop>();
    winrt::com_ptr<ID2D1DeviceContext> dc;
    POINT offset{};
    winrt::check_hresult(native->BeginDraw(nullptr, __uuidof(ID2D1DeviceContext), dc.put_void(), &offset));
    try {
        dc->SetDpi(96, 96);
        device.configureText(dc.get(), false, false);
        dc->SetTransform(D2D1::Matrix3x2F::Translation(float(offset.x), float(offset.y)));
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        paintMarquee(dc.get(), device.dwrite(), label, width, lead, t.marqueeGap, pixels.height, mark.color);
    } catch (...) {
        native->EndDraw();
        throw;
    }
    winrt::check_hresult(native->EndDraw());
    Vec2 size{pixels.width + lead, pixels.height};
    auto [text, mask] = marqueeBrushes(compositor, surface, size, lead, width + t.marqueeGap);
    auto brush = compositor.CreateMaskBrush();
    brush.Source(text);
    brush.Mask(mask);
    auto visual = compositor.CreateSpriteVisual();
    visual.Brush(brush);
    visual.Size({size.x, size.y});
    visual.Scale({scale, scale, 1});
    visual.Offset({snapEdge(pixels.x - lead) * scale, pixels.y * scale, 0});
    return visual;
}
} // namespace

void Window::syncMarquee()
{
    using host::ElementCompositionPreview;
    auto title = std::find_if(scene.marks.begin(), scene.marks.end(), [](const auto& m) { return m.marquee; });
    if (title == scene.marks.end()) {
        if (titleVisual) ElementCompositionPreview::SetElementChildVisual(playerLayer, nullptr);
        lastTitle.reset();
        titleVisual = nullptr;
        return;
    }
    if (lastTitle != *title || titleGeneration != device.generation()) {
        if (titleVisual) ElementCompositionPreview::SetElementChildVisual(playerLayer, nullptr);
        titleVisual = nullptr;
        lastTitle = *title;
        titleGeneration = device.generation();
        guardedTask("Preview song title", [&] {
            auto visual = makeTitle(ElementCompositionPreview::GetElementVisual(playerLayer).Compositor(), device, *title);
            if (visual) ElementCompositionPreview::SetElementChildVisual(playerLayer, visual);
            titleVisual = visual;
        });
    }
    // Leave fitting titles and the fallback in the ordinary text painter.
    if (titleVisual) title->kind = settings::Kind::ScrollingTitle;
}

} // namespace cup::platform::graphite
