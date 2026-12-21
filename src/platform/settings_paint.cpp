#include "platform/settings_paint.h"
#include "platform/text_format.h"
#include "platform/element_painting.h"
#include "core/item_metrics.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace cup::platform {
namespace {
using settings::Kind;
using settings::Mark;
D2D1_RECT_F bounds(Rect r)
{
    return D2D1::RectF(r.x, r.y, r.x + r.width, r.y + r.height);
}
D2D1_COLOR_F color(Color c)
{
    return D2D1::ColorF(c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f);
}

void clip(ID2D1DeviceContext* dc, ID2D1Geometry* shape)
{
    auto layer = D2D1::LayerParameters1(D2D1::InfiniteRect(), shape);
    dc->PushLayer(&layer, nullptr);
}
winrt::com_ptr<ID2D1Bitmap1> upload(ID2D1DeviceContext* dc, const ImageData& data)
{
    winrt::com_ptr<ID2D1Bitmap1> result;
    auto props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    winrt::check_hresult(dc->CreateBitmap(D2D1::SizeU(data.width, data.height), data.bgra.data(), data.width * 4, &props, result.put()));
    return result;
}
} // namespace

const ImageData& SettingsPaint::image(int id)
{
    // Embedded originals are immutable and shared by consecutive Settings
    // windows. Only the D2D bitmap copies belong to the graphics device.
    static std::map<int, ImageData> images;
    auto it = images.find(id);
    return it != images.end() ? it->second : images.emplace(id, settingsImage(id)).first->second;
}

void SettingsPaint::picture(ID2D1DeviceContext* dc, const Mark& mark)
{
    auto& bmp = bitmaps_[mark.style];
    if (!bmp && mark.style == styleWallpaper) {
        static const auto mountains = [] {
            auto gray = image(306);
            auto& pixels = gray.bgra;
            for (size_t i = 0; i < pixels.size(); i += 4) {
                auto y = uint8_t((19 * pixels[i] + 183 * pixels[i + 1] + 54 * pixels[i + 2]) / 256);
                pixels[i] = pixels[i + 1] = pixels[i + 2] = y;
            }
            return gray;
        }();
        bmp = upload(dc, mountains);
    }
    if (!bmp) bmp = upload(dc, image(mark.style));
    Rect r = mark.rect;
    auto pixels = bmp->GetSize();
    float scale = std::max(r.width / pixels.width, r.height / pixels.height);
    float w = r.width / scale, h = r.height / scale;
    auto src = bounds({(pixels.width - w) / 2, (pixels.height - h) / 2, w, h});
    if (mark.size > 0) clip(dc, outline(r, mark.size, 0).get());
    auto dest = bounds(r);
    dc->DrawBitmap(bmp.get(), &dest, mark.color.a / 255.f, D2D1_INTERPOLATION_MODE_LINEAR, &src);
    if (mark.size > 0) dc->PopLayer();
}

// A low-resolution, prefiltered wallpaper. Only the fixed preview needs a
// lens map, rebuilt on placement changes and reused during playback.
void SettingsPaint::lens(ID2D1DeviceContext* dc, const Mark& mark, Rect wallpaper, float scale)
{
    if (!mark.style) return;
    Rect r = mark.rect;
    r.x -= wallpaper.x;
    r.y -= wallpaper.y;
    bool liquid = mark.style == 2;
    const int id = liquid ? 312 : 311;
    const int w = std::max(1, int(wallpaper.width)), h = std::max(1, int(wallpaper.height));
    if (cachedSize_ != Vec2{float(w), float(h)}) {
        cachedSize_ = {float(w), float(h)};
        bitmaps_.erase(311);
        bitmaps_.erase(312);
        lens_.prepare(image(306), w, h);
        bitmaps_[311] = upload(dc, lens_.frosted());
    }
    LensKey key{r, mark.size, mark.value, scale};
    if (liquid && (!bitmaps_[312] || cachedLens_ != key)) {
        const auto& refracted = lens_.liquid(r, mark.size, mark.value, scale);
        auto& bitmap = bitmaps_[312];
        if (!bitmap) bitmap = upload(dc, refracted);
        else winrt::check_hresult(bitmap->CopyFromMemory(nullptr, refracted.bgra.data(), w * 4));
        cachedLens_ = key;
    }
    auto dest = bounds(wallpaper);
    dc->DrawBitmap(bitmaps_[id].get(), &dest, 1, D2D1_INTERPOLATION_MODE_LINEAR, nullptr);
}

IDWriteTextLayout* SettingsPaint::label(const Mark& m)
{
    bool icon = m.kind == Kind::Icon;
    int style = icon ? 2 : m.style;
    auto key = std::make_tuple(m.text, m.style, m.size, m.rect.width, m.rect.height);
    if (labels_.size() > 240) labels_.clear();
    auto& layout = labels_[key];
    if (layout) return layout.get();
    auto dw = device_.dwrite();
    winrt::com_ptr<IDWriteTextFormat> fmt;
    auto weight = style & 1 ? (m.size >= 18 ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_SEMI_BOLD) : DWRITE_FONT_WEIGHT_NORMAL;
    winrt::check_hresult(dw->CreateTextFormat(icon ? L"Segoe MDL2 Assets" : L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                              DWRITE_FONT_STRETCH_NORMAL, m.size, L"en-US", fmt.put()));
    fmt->SetWordWrapping(style == 4 ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    fmt->SetTextAlignment(style & 2 ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    if (!icon && style != 4) {
        winrt::com_ptr<IDWriteInlineObject> ellipsis;
        winrt::check_hresult(dw->CreateEllipsisTrimmingSign(fmt.get(), ellipsis.put()));
        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        fmt->SetTrimming(&trim, ellipsis.get());
    }
    auto text = icon ? std::wstring(1, wchar_t(m.style)) : widen(m.text);
    winrt::check_hresult(dw->CreateTextLayout(text.c_str(), UINT32(text.size()), fmt.get(), m.rect.width, m.rect.height, layout.put()));
    return layout.get();
}

winrt::com_ptr<ID2D1PathGeometry> SettingsPaint::outline(Rect r, float radius, float ear)
{
    winrt::com_ptr<ID2D1PathGeometry> path;
    winrt::check_hresult(device_.d2dFactory()->CreatePathGeometry(path.put()));
    winrt::com_ptr<ID2D1GeometrySink> sink;
    winrt::check_hresult(path->Open(sink.put()));
    float x = r.x, y = r.y, b = y + r.height, z = x + r.width;
    float a = std::min({radius, r.width / 2, r.height / 2}), k = .552285f;
    // Blend the concave and convex Bezier handles together for Hybrid.
    float share = std::clamp(ear / (radius > 13 ? 8.f : 4.f), 0.f, 1.f);
    float t = a * (1 - share), d = t + ear;
    sink->BeginFigure({x + t - ear, y}, D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine({z - t + ear, y});
    sink->AddBezier(D2D1::BezierSegment({z - (t - ear) * (1 - k), y}, {z, y + d * (1 - k)}, {z, y + d}));
    sink->AddLine({z, b - a});
    sink->AddBezier(D2D1::BezierSegment({z, b - a * (1 - k)}, {z - a * (1 - k), b}, {z - a, b}));
    sink->AddLine({x + a, b});
    sink->AddBezier(D2D1::BezierSegment({x + a * (1 - k), b}, {x, b - a * (1 - k)}, {x, b - a}));
    sink->AddLine({x, y + d});
    sink->AddBezier(D2D1::BezierSegment({x, y + d * (1 - k)}, {x + (t - ear) * (1 - k), y}, {x + t - ear, y}));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    winrt::check_hresult(sink->Close());
    return path;
}

void SettingsPaint::draw(ID2D1DeviceContext* dc, const settings::Scene& page, float scale, settings::Part part)
{
    if (device_.generation() != generation_) {
        generation_ = device_.generation();
        bitmaps_.clear();
        cachedSize_ = {};
    }
    auto origin = page.slice(part).frame;
    D2D1::Matrix3x2F saved;
    dc->GetTransform(&saved);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(-origin.x, -origin.y) * D2D1::Matrix3x2F::Scale(scale, scale) * saved);
    winrt::com_ptr<ID2D1SolidColorBrush> brush;
    winrt::check_hresult(dc->CreateSolidColorBrush(D2D1::ColorF(0.f, 0.f, 0.f), brush.put()));
    // An empty clip hides its entire subtree. Consume its matching end
    // without popping a Direct2D layer that was never pushed.
    unsigned skipped = 0;
    for (auto range : page.pixelsFor(part))
        for (const auto& m : range) {
            auto r = m.rect;
            if (m.kind == Kind::EndClip) {
                if (skipped) --skipped;
                else dc->PopLayer();
                continue;
            }
            if (skipped || r.width <= 0 || r.height <= 0) {
                if (m.kind == Kind::Clip) ++skipped;
                continue;
            }
            brush->SetColor(color(m.color));
            if (m.kind == Kind::Box) dc->FillRoundedRectangle({bounds(r), m.size, m.size}, brush.get());
            if (m.kind == Kind::OpenButton) dc->FillRoundedRectangle({bounds(r), m.size * m.value, m.size}, brush.get());
            if (m.kind == Kind::Outline) dc->DrawRoundedRectangle({bounds(r), m.size, m.size}, brush.get(), m.style == 2 ? 2.f : 1.f);
            if (m.kind == Kind::Clip) clip(dc, outline(r, m.size, m.value).get());
            if (m.kind == Kind::Picture) picture(dc, m);
            if (m.kind == Kind::Icon || m.kind == Kind::Label) dc->DrawTextLayout({r.x, r.y}, label(m), brush.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
            if (m.kind == Kind::NewLabel || m.kind == Kind::DottedLabel) {
                // Put the badge at the end of the actual DirectWrite text, keeping
                // enough room for it even when the title needs an ellipsis.
                const auto& t = tokens();
                bool tag = m.kind == Kind::NewLabel;
                float height = tag ? t.tagHeight : t.badgeSize;
                float width = height;
                Mark badge{Kind::Label, {0, 0, r.width, height}, t.tagTextColor, t.captionFontSize, "New", 3};
                DWRITE_TEXT_METRICS metrics{};
                if (tag) {
                    winrt::check_hresult(label(badge)->GetMetrics(&metrics));
                    width = std::ceil(metrics.width) + 2 * t.tagPadding;
                }
                Mark title = m;
                title.rect.width = std::max(0.f, r.width - width - t.itemSpacing);
                auto layout = label(title);
                dc->DrawTextLayout({r.x, r.y}, layout, brush.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                winrt::check_hresult(layout->GetMetrics(&metrics));
                badge.rect = {r.x + std::min(metrics.width, title.rect.width) + t.itemSpacing,
                              r.y + (r.height - height) / 2, width, height};
                brush->SetColor(color(t.badgeColor));
                dc->FillRoundedRectangle({bounds(badge.rect), height / 2, height / 2}, brush.get());
                if (tag) {
                    brush->SetColor(color(badge.color));
                    dc->DrawTextLayout({badge.rect.x, badge.rect.y}, label(badge), brush.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                }
            }
            if (m.kind == Kind::WindowIcon) paintWindowIcon(dc, device_.dwrite(), static_cast<wchar_t>(m.style), m.size, {r.width, r.height}, m.color);
            if (m.kind == Kind::WindowLabel) paintWindowLabel(dc, device_.dwrite(), m.text, m.size, {r.width, r.height}, m.color);
            if (m.kind == Kind::CardGlyph || m.kind == Kind::CardText) {
                D2D1::Matrix3x2F previous;
                dc->GetTransform(&previous);
                float factor = m.kind == Kind::CardText ? m.size : 1.f / scale;
                dc->SetTransform(D2D1::Matrix3x2F::Scale(factor, factor) * D2D1::Matrix3x2F::Translation(r.x, r.y) * previous);
                Vec2 size{r.width / factor, r.height / factor};
                if (m.kind == Kind::CardGlyph)
                    paintGlyph(dc, device_.dwrite(), static_cast<Glyph>(m.style), m.size * scale, size, m.color, m.value > 0, false, IconWeight{});
                else {
                    Text text{.value = m.text, .style = static_cast<TextStyle>(m.style),
                              .alignEnd = m.value == 2, .centred = m.value == 1};
                    paintText(dc, device_.dwrite(), text, size, m.color);
                }
                dc->SetTransform(previous);
            }
            if (m.kind == Kind::Lens) {
                if (m.style) lens(dc, m, page.preview, page.previewScale);
                dc->FillGeometry(outline(r, m.size, m.value).get(), brush.get());
            }
            if (m.kind == Kind::Glow || m.kind == Kind::GlowEdge || m.kind == Kind::Shine) {
                auto clear = color(settings::alpha(m.color, 0));
                std::array<D2D1_GRADIENT_STOP, kGlowStops> stops{};
                UINT count = 4;
                if (m.kind == Kind::Glow) {
                    count = kGlowStops;
                    for (UINT i = 0; i < count; ++i) {
                        const float down = float(i) / (count - 1);
                        stops[i] = {down, color(settings::alpha(m.color, glowFade(m.size, 1 - down)))};
                    }
                }
                else if (m.kind == Kind::GlowEdge) {
                    count = 2;
                    stops[0] = {.4f, clear};
                    stops[1] = {1, color(m.color)};
                }
                else {
                    stops[0] = {0, color(m.color)};
                    stops[1] = {.38f, clear};
                    stops[2] = {.62f, clear};
                    stops[3] = {1, color(m.color)};
                }
                winrt::com_ptr<ID2D1GradientStopCollection> colors;
                winrt::check_hresult(dc->CreateGradientStopCollection(stops.data(), count, colors.put()));
                winrt::com_ptr<ID2D1LinearGradientBrush> light;
                auto gradient = D2D1::LinearGradientBrushProperties({r.x, r.y}, {r.x + (m.kind == Kind::Shine ? r.width : 0), r.y + r.height});
                winrt::check_hresult(dc->CreateLinearGradientBrush(gradient, colors.get(), light.put()));
                if (m.kind == Kind::Glow) dc->FillRectangle(bounds(r), light.get());
                else dc->DrawGeometry(outline(r, m.size, m.value).get(), light.get(), 1.1f);
            }
            if (m.kind == Kind::Wave) {
                float middle = r.y + r.height / 2;
                if (m.value <= 0) dc->FillRoundedRectangle({bounds(r), 2, 2}, brush.get());
                else {
                    float clock = m.style / std::max(1.f, float(tokens().progressWavePeriod.count()));
                    float phase = wavePhase(clock, r.width / m.size);
                    auto points = wavePoints(r.width / m.size, 0, phase, m.value);
                    if (points.empty()) continue;
                    winrt::com_ptr<ID2D1PathGeometry> line;
                    winrt::check_hresult(device_.d2dFactory()->CreatePathGeometry(line.put()));
                    winrt::com_ptr<ID2D1GeometrySink> sink;
                    winrt::check_hresult(line->Open(sink.put()));
                    sink->BeginFigure({r.x + r.width, middle}, D2D1_FIGURE_BEGIN_HOLLOW);
                    for (const auto& p : points) sink->AddLine({r.x + r.width + p.x * m.size, middle + p.y * m.size});
                    sink->EndFigure(D2D1_FIGURE_END_OPEN);
                    winrt::check_hresult(sink->Close());
                    dc->DrawGeometry(line.get(), brush.get(), r.height);
                }
            }
        }
    dc->SetTransform(saved);
}
} // namespace cup::platform
