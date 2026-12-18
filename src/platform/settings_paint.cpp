#include "platform/settings_paint.h"
#include "platform/text_format.h"
#include "platform/element_painting.h"
#include "core/item_metrics.h"
#include "core/liquid_profile.h"
#include <algorithm>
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
    if (!images_.contains(id)) images_[id] = settingsImage(id);
    return images_.at(id);
}

void SettingsPaint::picture(ID2D1DeviceContext* dc, const Mark& mark)
{
    auto& bmp = bitmaps_[mark.style];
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
void SettingsPaint::lens(ID2D1DeviceContext* dc, const Mark& mark, Rect wallpaper)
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
        const auto& src = image(306);
        const int nx = (w + 3) / 4, ny = (h + 3) / 4;
        auto& low = images_[311];
        low = {nx, ny};
        low.bgra.resize(nx * ny * 4, 255);
        float scale = std::min(float(src.width) / nx, float(src.height) / ny);
        for (int y = 0; y < ny; y++)
            for (int x = 0; x < nx; x++) {
                int sum[3]{};
                for (int j = 0; j < 4; j++)
                    for (int i = 0; i < 4; i++) {
                        int u = int(src.width * .5f + (x - nx * .5f + (i + .5f) / 4) * scale);
                        int v = int(src.height * .5f + (y - ny * .5f + (j + .5f) / 4) * scale);
                        for (int c = 0; c < 3; c++) sum[c] += src.bgra[4 * (v * src.width + u) + c];
                    }
                for (int c = 0; c < 3; c++) low.bgra[4 * (y * nx + x) + c] = uint8_t(sum[c] / 16);
            }
        auto temp = low;
        auto blur = [&](bool across) {
            for (int y = 0; y < ny; y++)
                for (int x = 0; x < nx; x++)
                    for (int c = 0; c < 3; c++) {
                        constexpr int kernel[] = {1, 8, 28, 56, 70, 56, 28, 8, 1};
                        int total = 0;
                        for (int d = -4; d <= 4; d++) {
                            int u = std::clamp(x + (across ? d : 0), 0, nx - 1), v = std::clamp(y + (across ? 0 : d), 0, ny - 1);
                            total += low.bgra[4 * (v * nx + u) + c] * kernel[d + 4];
                        }
                        temp.bgra[4 * (y * nx + x) + c] = uint8_t(total / 256);
                    }
            temp.bgra.swap(low.bgra);
        };
        blur(true);
        blur(false);
        images_[312] = low;
        for (int n = 0; n < 3; n++) {
            blur(true);
            blur(false);
        }
        for (auto& channel : low.bgra) channel = uint8_t(channel * .55f);
        for (size_t i = 3; i < low.bgra.size(); i += 4) low.bgra[i] = 255;
        bitmaps_[311] = upload(dc, low);
    }
    if (liquid && (!bitmaps_[312] || cachedLens_ != r)) {
        const auto& low = images_[312];
        ImageData refracted{w, h};
        refracted.bgra.resize(w * h * 4, 255);
        const auto& t = tokens();
        profile::Lens lens;
        float ear = mark.value;
        float past = ear > 0 ? mark.size + t.glassLiquidRim : 0;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                auto edge = lens.liquidEdge(x + .5f - r.x, y + .5f - r.y + past, r.width, r.height + past, mark.size, y + .5f - r.y, ear);
                float f = std::clamp(1 - edge.depth / std::max(.01f, t.glassLiquidRim), 0.f, 1.f);
                float bend = t.glassLiquidBend * f * f;
                auto sample = [](float point, int bound, int count) {
                    float a = std::abs(point);
                    if (a > bound) a = 2 * bound - a;
                    return std::clamp(a * count / bound - .5f, 0.f, float(count - 1));
                };
                float u = sample(x + edge.nx * bend, w, low.width), v = sample(y + edge.ny * bend, h, low.height);
                float rgb[3];
                for (int c = 0; c < 3; c++) {
                    auto row = [&](int j) {
                        int i = 4 * (j * low.width + int(u)) + c;
                        return std::lerp(float(low.bgra[i]), float(low.bgra[i + (int(u) + 1 < low.width ? 4 : 0)]), u - int(u));
                    };
                    rgb[c] = std::lerp(row(int(v)), row(std::min(int(v) + 1, low.height - 1)), v - int(v)) / 255;
                }
                float lum = rgb[0] * .0722f + rgb[1] * .7152f + rgb[2] * .2126f;
                float spec = t.glassLiquidLipOpacity * lens.liquidSpecular(edge);
                for (int c = 0; c < 3; c++) {
                    float col = std::clamp(std::lerp(lum, rgb[c], t.glassLiquidSaturation), 0.f, 1.f);
                    refracted.bgra[4 * (y * w + x) + c] =
                        uint8_t(255 * std::clamp(col * lens.liquidTransmit(lum, t.glassLiquidDim) + spec, 0.f, 1.f));
                }
            }
        bitmaps_[312] = upload(dc, refracted);
        cachedLens_ = r;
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

void SettingsPaint::draw(ID2D1DeviceContext* dc, const settings::Scene& page, float scale, Vec2 origin, bool progressOnly)
{
    if (device_.generation() != generation_) {
        generation_ = device_.generation();
        bitmaps_.clear();
        cachedSize_ = {};
    }
    D2D1::Matrix3x2F saved;
    dc->GetTransform(&saved);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(-origin.x, -origin.y) * D2D1::Matrix3x2F::Scale(scale, scale) * saved);
    winrt::com_ptr<ID2D1SolidColorBrush> brush;
    winrt::check_hresult(dc->CreateSolidColorBrush(D2D1::ColorF(0.f, 0.f, 0.f), brush.put()));
    auto first = progressOnly ? page.firstPlayback : 0;
    auto last = progressOnly ? page.lastPlayback : page.marks.size();
    for (std::size_t i = first; i < last; ++i) {
        if (!progressOnly && page.playback.width > 0 && i == page.firstPlayback) i = page.lastPlayback;
        if (i == last) break;
        const auto& m = page.marks[i];
        auto r = m.rect;
        if (m.kind == Kind::EndClip) {
            dc->PopLayer();
            continue;
        }
        if (r.width <= 0 || r.height <= 0) continue;
        brush->SetColor(color(m.color));
        if (m.kind == Kind::Box) dc->FillRoundedRectangle({bounds(r), m.size, m.size}, brush.get());
        if (m.kind == Kind::Outline) dc->DrawRoundedRectangle({bounds(r), m.size, m.size}, brush.get(), m.style == 2 ? 2.f : 1.f);
        if (m.kind == Kind::Clip) clip(dc, outline(r, m.size, m.value).get());
        if (m.kind == Kind::Picture) picture(dc, m);
        if (m.kind == Kind::Icon || m.kind == Kind::Label) dc->DrawTextLayout({r.x, r.y}, label(m), brush.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        if (m.kind == Kind::CardGlyph || m.kind == Kind::CardText) {
            D2D1::Matrix3x2F previous;
            dc->GetTransform(&previous);
            float factor = m.kind == Kind::CardText ? m.size : 1.f;
            dc->SetTransform(D2D1::Matrix3x2F::Scale(factor, factor) * D2D1::Matrix3x2F::Translation(r.x, r.y) * previous);
            Vec2 size{r.width / factor, r.height / factor};
            if (m.kind == Kind::CardGlyph) paintGlyph(dc, device_.dwrite(), static_cast<Glyph>(m.style), m.size, size, m.color, m.value > 0);
            else {
                Text text{.value = m.text, .style = static_cast<TextStyle>(m.style)};
                paintText(dc, device_.dwrite(), text, size, m.color);
            }
            dc->SetTransform(previous);
        }
        if (m.kind == Kind::Lens) {
            if (m.style) lens(dc, m, page.preview);
            dc->FillGeometry(outline(r, m.size, m.value).get(), brush.get());
        }
        if (m.kind == Kind::Glow || m.kind == Kind::Shine) {
            bool glow = m.kind == Kind::Glow;
            auto clear = color(settings::alpha(m.color, 0));
            D2D1_GRADIENT_STOP stops[] = {{0, glow ? clear : color(m.color)}, {.38f, clear}, {.62f, clear}, {1, color(m.color)}};
            winrt::com_ptr<ID2D1GradientStopCollection> colors;
            winrt::check_hresult(dc->CreateGradientStopCollection(stops, 4, colors.put()));
            winrt::com_ptr<ID2D1LinearGradientBrush> light;
            auto gradient = D2D1::LinearGradientBrushProperties({r.x, r.y}, {r.x + (glow ? 0 : r.width), r.y + r.height});
            winrt::check_hresult(dc->CreateLinearGradientBrush(gradient, colors.get(), light.put()));
            if (glow) dc->FillRectangle(bounds(r), light.get());
            else dc->DrawGeometry(outline(r, m.size, m.value).get(), light.get(), 1.1f);
        }
        if (m.kind == Kind::Wave) {
            float middle = r.y + r.height / 2;
            if (m.value <= 0) dc->FillRoundedRectangle({bounds(r), 2, 2}, brush.get());
            else {
                float phase = 6.2831853f * m.style / std::max(1.f, float(tokens().progressWavePeriod.count()));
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
