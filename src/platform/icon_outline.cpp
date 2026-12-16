#include "platform/icon_outline.h"

namespace cup::platform {

bool paintHeavyIcon(ID2D1DeviceContext* dc, IDWriteFactory* dw, const wchar_t* family, wchar_t code, float fontSize, D2D1_POINT_2F origin,
                    ID2D1Brush* brush, float stroke)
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
    // The outline is about the glyph's origin; the surface's own transform (its atlas offset) stays under it.
    D2D1_MATRIX_3X2_F was{};
    dc->GetTransform(&was);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(origin.x, origin.y) * was);
    dc->FillGeometry(path.get(), brush);
    if (stroke > 0) dc->DrawGeometry(path.get(), brush, stroke);
    dc->SetTransform(was);
    return true;
}

} // namespace cup::platform
