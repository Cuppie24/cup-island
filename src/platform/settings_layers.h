#pragma once
#include "platform/settings_paint.h"

namespace cup::platform {
// One viewport under the native title bar. Each part can move without
// repainting its text, artwork or the wallpaper under the glass.
class SettingsLayers {
  public:
    SettingsLayers(GraphicsDevice& device, wuc::Compositor const& compositor, wuc::ContainerVisual const& root);
    void resize(int top, Vec2 pixels, float scale);
    bool current() const { return generation_ == device_.generation(); }
    bool draw(const settings::Scene& page, bool playbackOnly = false);
    const ImageData& image(int id) { return paint_.image(id); }

  private:
    struct Layer {
        wuc::SpriteVisual visual{nullptr};
        wuc::CompositionDrawingSurface surface{nullptr};
        Vec2 size{}, position{};
        Rect frame{};
        std::array<std::vector<settings::Mark>, 2> saved;
        bool visible = false, valid = false;
    };
    GraphicsDevice& device_;
    wuc::Compositor compositor_;
    SettingsPaint paint_;
    wuc::SpriteVisual viewport_;
    wuc::CompositionColorBrush paper_;
    std::optional<Color> background_;
    std::array<Layer, static_cast<size_t>(settings::Part::Count)> layers_;
    std::uint64_t generation_ = 0;
    float scale_ = 1;
};
} // namespace cup::platform
