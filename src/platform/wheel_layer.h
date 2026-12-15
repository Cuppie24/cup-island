#pragma once
// A chip's open wheel (decision 213): a raised panel over its chip, a band across its middle, and
// a column of options that glides under the band as the wheel turns. Each option is drawn twice,
// at the band's size and at the others', and the two cross-fade with its distance from the band,
// so every option is sharp at rest and none is a scaled picture. It grows and fades in from its
// chip, and shrinks back into it as it closes.

#include "core/layout.h"
#include "platform/graphics_device.h"
#include "platform/win.h"

#include <optional>
#include <string>
#include <vector>

namespace cup::platform {

class WheelLayer {
public:
    void build(wuc::Compositor const& compositor, GraphicsDevice& device, wuc::ContainerVisual const& root);
    void show(const std::optional<WheelScene>& wheel, Ms now); // window coordinates
    void refresh(bool coloursOnly); // tokens changed: its colours fade, its words are drawn again

private:
    struct Option {
        // Not "small": Windows headers #define it (rpcndr.h).
        wuc::SpriteVisual quiet{ nullptr }, sharp{ nullptr };
        wuc::CompositionDrawingSurface quietSurface{ nullptr }, sharpSurface{ nullptr };
    };
    void rebuild(const WheelScene& wheel); // the options' sprites and their fades, for these options at this size
    void paint();                          // their words, and the unit's
    void open(const WheelScene& wheel);    // grows and fades in from its chip
    void close();                          // shrinks back into it, fading out

    wuc::Compositor compositor_{ nullptr };
    GraphicsDevice* device_ = nullptr;
    wuc::ContainerVisual layer_{ nullptr };  // at the panel's frame: scales and fades as one
    wuc::ShapeVisual shapes_{ nullptr };     // its panel and band
    wuc::CompositionRoundedRectangleGeometry panel_{ nullptr }, band_{ nullptr };
    wuc::CompositionColorBrush fill_{ nullptr }, edge_{ nullptr }, bandFill_{ nullptr };
    wuc::ContainerVisual window_{ nullptr }; // the panel's inside, clipped: the column shows only there
    wuc::ContainerVisual column_{ nullptr }; // the options, a row apart; its Offset glides as it turns
    wuc::ImplicitAnimationCollection glide_{ nullptr };
    wuc::SpriteVisual unit_{ nullptr };      // "min", at the band's right
    wuc::CompositionDrawingSurface unitSurface_{ nullptr };
    std::vector<Option> options_;

    // What's built: another wheel, other options or another size builds it again.
    std::optional<WheelScene> built_;
    std::uint64_t generation_ = 0; // the device's: a GPU reset lost the words' pixels
    bool shown_ = false;           // open, or opening; false while it closes and after
};

} // namespace cup::platform
