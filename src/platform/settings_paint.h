#pragma once
#include "platform/graphics_device.h"
#include "providers/system/settings_scene.h"
#include "providers/system/settings_lens.h"
#include <map>
#include <tuple>

namespace cup::platform {
ImageData settingsImage(int resource);

class SettingsPaint {
  public:
    static constexpr int styleWallpaper = -1; // monochrome thumbnail of the preview backdrop
    explicit SettingsPaint(GraphicsDevice& device) : device_(device) {}
    void draw(ID2D1DeviceContext* dc, const settings::Scene& page, float scale, settings::Part part);
    const ImageData& image(int id);

  private:
    void picture(ID2D1DeviceContext* dc, const settings::Mark& mark);
    void lens(ID2D1DeviceContext* dc, const settings::Mark& mark, Rect wallpaper, float scale);
    IDWriteTextLayout* label(const settings::Mark& mark);
    winrt::com_ptr<ID2D1PathGeometry> outline(Rect r, float radius, float ear);
    GraphicsDevice& device_;
    std::uint64_t generation_ = 0;
    std::shared_ptr<const ImageData> liveArt_;
    std::map<int, ImageData> images_;
    std::map<int, winrt::com_ptr<ID2D1Bitmap1>> bitmaps_;
    std::map<std::tuple<std::string, int, float, float, float>, winrt::com_ptr<IDWriteTextLayout>> labels_;
    settings::PreviewLens lens_;
    struct LensKey {
        Rect frame;
        float radius, ear, scale;
        bool operator==(const LensKey&) const = default;
    };
    LensKey cachedLens_{};
    Vec2 cachedSize_{};
};
} // namespace cup::platform
