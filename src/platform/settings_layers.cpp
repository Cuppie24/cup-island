#include "platform/settings_layers.h"
#include <algorithm>
#include <cmath>

namespace cup::platform {
using settings::Part;
SettingsLayers::SettingsLayers(GraphicsDevice& device, wuc::Compositor const& c, wuc::ContainerVisual const& root)
    : device_(device), compositor_(c), paint_(device), viewport_(c.CreateSpriteVisual()), paper_(c.CreateColorBrush())
{
    viewport_.Clip(c.CreateInsetClip());
    viewport_.Brush(paper_);
    root.Children().InsertAtTop(viewport_);
    for (auto& layer : layers_) {
        layer.visual = c.CreateSpriteVisual();
        layer.visual.IsVisible(false);
        viewport_.Children().InsertAtTop(layer.visual);
    }
}

void SettingsLayers::resize(int top, Vec2 pixels, float scale)
{
    viewport_.Offset({0, float(top), 0});
    viewport_.Size(toFloat2(pixels));
    if (scale_ != scale) {
        scale_ = scale;
        for (auto& layer : layers_) layer.valid = false;
    }
}

bool SettingsLayers::draw(const settings::Scene& page, bool playbackOnly)
{
    if (!current()) {
        for (auto& layer : layers_) layer.valid = false;
        generation_ = device_.generation();
        playbackOnly = false;
    }
    if (background_ != page.background) {
        paper_.Color(toUiColor(page.background));
        background_ = page.background;
    }
    for (std::size_t i = 0; i < layers_.size(); i++) {
        const auto part = static_cast<Part>(i);
        if (playbackOnly && part != Part::Playback) continue;
        const auto& slice = page.slice(part);
        const auto& frame = slice.frame;
        auto& layer = layers_[i];
        bool visible = slice.last > slice.first && frame.width > 0 && frame.height > 0;
        if (visible != layer.visible) {
            layer.visual.IsVisible(visible);
            layer.visible = visible;
        }
        if (!visible) continue;
        Vec2 origin{frame.x * scale_, (frame.y + slice.offset) * scale_};
        if (layer.position != origin) {
            layer.position = origin;
            layer.visual.Offset(toFloat3(origin));
        }
        Vec2 size{std::ceil(frame.width * scale_), std::ceil(frame.height * scale_)};
        if (!layer.surface || layer.size != size) {
            layer.surface = device_.createSurface(size);
            layer.size = size;
            layer.visual.Size(toFloat2(size));
            layer.visual.Brush(compositor_.CreateSurfaceBrush(layer.surface));
            layer.valid = false;
        }
        auto ranges = page.pixelsFor(part);
        bool same = layer.valid && frame == layer.frame;
        for (std::size_t j = 0; same && j < ranges.size(); ++j)
            same = std::equal(ranges[j].begin(), ranges[j].end(), layer.saved[j].begin(), layer.saved[j].end());
        if (same) continue;
        layer.valid = false;
        if (!device_.draw(layer.surface, [&](ID2D1DeviceContext* dc) { paint_.draw(dc, page, scale_, part); }, false, true) || !current())
            return false;
        for (std::size_t j = 0; j < ranges.size(); ++j) layer.saved[j].assign(ranges[j].begin(), ranges[j].end());
        layer.frame = frame;
        layer.valid = true;
    }
    return true;
}
} // namespace cup::platform
