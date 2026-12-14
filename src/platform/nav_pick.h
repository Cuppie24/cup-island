#pragma once
// The picked page's highlight in a window's sidebar (decision 206): one shape
// kept between draws, so it can slide and stretch with the sidebar as it
// collapses or opens instead of jumping. (Rebuilt with the hover and the
// dots on every draw, a timer's tick cut its slide short.)

#include "core/geometry.h"
#include "core/tokens.h"
#include "platform/win.h"

#include <optional>

namespace cup::platform {

class NavPick {
public:
    // Added to `parent` above `below`: under the sidebar's items and the hover.
    void build(wuc::Compositor const& c, wuc::ContainerVisual const& parent, wuc::Visual const& below);
    // Where it is now (nullopt: no page picked, hidden). `slide` > 0: from where it was, over that long.
    void place(std::optional<Rect> frame, float radius, Ms slide);
    void recolour(); // tabSelectedColor, after a theme change

private:
    wuc::Compositor compositor_{ nullptr };
    wuc::ShapeVisual visual_{ nullptr };
    wuc::CompositionRoundedRectangleGeometry shape_{ nullptr };
    wuc::CompositionColorBrush fill_{ nullptr };
    std::optional<Rect> at_; // where it was last put: Composition never says (decision 008)
};

} // namespace cup::platform
