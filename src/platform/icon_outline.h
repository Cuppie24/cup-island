#pragma once
// A font icon drawn heavier than its font has it (decision 222): Segoe's icon
// font has one weight, a one-pixel line at 16 px, thin beside a window's
// semibold labels. The glyph's outline is filled and stroked, so its lines
// grow evenly and its curves stay smooth.

#include "platform/graphics_device.h"

namespace cup::platform {

// `origin`: the glyph's origin on its baseline. `stroke`: the outline's stroke in pixels; a line
// grows by half of it on each side. `size`: the surface's; the stroked icon is kept inside it
// (decision 223), moved by whole pixels where that is enough. False (nothing drawn) if the font or
// its outline can't be had: the caller draws the glyph as text.
bool paintHeavyIcon(ID2D1DeviceContext* dc, IDWriteFactory* dw, const wchar_t* family, wchar_t code, float fontSize, D2D1_POINT_2F origin,
                    ID2D1Brush* brush, float stroke, Vec2 size);

} // namespace cup::platform
