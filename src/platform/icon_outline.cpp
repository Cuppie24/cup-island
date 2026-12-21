#include "platform/icon_outline.h"

#include <algorithm>
#include <cmath>

namespace cup::platform {
namespace {

// How far to move ink reaching from `low` to `high` so it lies within 0..`room`: by whole pixels,
// which keeps its lines on the pixel grid, or exactly centred when a whole pixel would push its
// other side out.
float fitShift(float low, float high, float room)
{
    if (low >= 0 && high <= room) return 0;
    float shift = low < 0 ? std::ceil(-low) : -std::ceil(high - room);
    if (low + shift >= 0 && high + shift <= room) return shift;
    return (room - (low + high)) / 2; // centred: as far in as it goes on both sides
}

} // namespace

bool paintHeavyIcon(ID2D1DeviceContext* dc, IDWriteFactory* dw, const wchar_t* family, wchar_t code, float fontSize, std::optional<D2D1_POINT_2F> baseline,
                    ID2D1Brush* brush, float stroke, Vec2 size)
{
    winrt::com_ptr<IDWriteFontCollection> fonts;
    UINT32 index = 0;
    BOOL exists = FALSE;
    if (FAILED(dw->GetSystemFontCollection(fonts.put())) || FAILED(fonts->FindFamilyName(family, &index, &exists)) || !exists) return false;
    winrt::com_ptr<IDWriteFontFamily> fontFamily;
    winrt::com_ptr<IDWriteFont> font;
    winrt::com_ptr<IDWriteFontFace> face;
    if (FAILED(fonts->GetFontFamily(index, fontFamily.put())) ||
        FAILED(fontFamily->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, font.put())) ||
        FAILED(font->CreateFontFace(face.put())))
        return false;
    UINT32 codepoint = code;
    UINT16 glyph = 0;
    if (FAILED(face->GetGlyphIndices(&codepoint, 1, &glyph)) || glyph == 0) return false; // 0: the font has no such glyph
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1PathGeometry> path;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (!factory || FAILED(factory->CreatePathGeometry(path.put())) || FAILED(path->Open(sink.put()))) return false;
    HRESULT outlined = face->GetGlyphRunOutline(fontSize, &glyph, nullptr, nullptr, 1, FALSE, FALSE, sink.get());
    if (FAILED(sink->Close()) || FAILED(outlined)) return false;
    // Kept inside its surface (decision 223): an icon's ink can fill its box, and the stroke, or its
    // origin rounded to a whole pixel, then reached past the edge and was cut off (a palette's top).
    // Moved in; shrunk about its middle only if the stroked icon is bigger than the surface.
    D2D1_RECT_F ink{};
    auto origin = baseline.value_or(D2D1_POINT_2F{});
    float scale = 1;
    const bool measured = SUCCEEDED(path->GetWidenedBounds(stroke, nullptr, nullptr, &ink)) &&
                          ink.right > ink.left && ink.bottom > ink.top && size.x > 0 && size.y > 0;
    if (!measured && !baseline) return false;
    if (measured) {
        scale = std::min({ 1.0f, size.x / (ink.right - ink.left), size.y / (ink.bottom - ink.top) });
        if (!baseline) {
            origin.x = std::round((size.x - (ink.left + ink.right) * scale) / 2);
            origin.y = std::round((size.y - (ink.top + ink.bottom) * scale) / 2);
        }
        origin.x += fitShift(origin.x + ink.left * scale, origin.x + ink.right * scale, size.x);
        origin.y += fitShift(origin.y + ink.top * scale, origin.y + ink.bottom * scale, size.y);
    }
    // The outline is about the glyph's origin; the surface's own transform (its atlas offset) stays under it.
    D2D1_MATRIX_3X2_F was{};
    dc->GetTransform(&was);
    dc->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale) * D2D1::Matrix3x2F::Translation(origin.x, origin.y) * was);
    dc->FillGeometry(path.get(), brush);
    if (stroke > 0) dc->DrawGeometry(path.get(), brush, stroke);
    dc->SetTransform(was);
    return true;
}

} // namespace cup::platform
