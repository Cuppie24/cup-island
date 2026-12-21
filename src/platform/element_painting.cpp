#include "platform/element_painting.h"
#include "platform/icon_outline.h"

#include "core/chip.h"
#include "core/item_metrics.h"
#include "core/keycaps.h"
#include "core/segments.h"
#include "core/text_edit.h"
#include "core/tokens.h"
#include "platform/figures.h"
#include "platform/text_format.h"

#include <d2d1effects.h>
#include <dwrite_3.h>

#include <algorithm>
#include <functional>
#include <cstdint>
#include <cmath>
#include <cwchar>
#include <string>

namespace cup::platform {

std::wstring widen(const std::string& utf8)
{
    if (utf8.empty()) return {};
    int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), length);
    return out;
}

namespace {

bool hasFont(IDWriteFactory* dw, const wchar_t* family)
{
    winrt::com_ptr<IDWriteFontCollection> fonts;
    UINT32 index = 0;
    BOOL exists = FALSE;
    if (SUCCEEDED(dw->GetSystemFontCollection(fonts.put())))
        fonts->FindFamilyName(family, &index, &exists);
    return exists;
}

} // namespace

// Windows 11's Segoe UI Variable comes in optical sizes, cut for the pixel
// size they're shown at: Small stays sturdy and open at caption sizes, where
// the Text cut turns thin and soft; Display is tighter for big numbers. The
// ranges are physical pixels (sizes here are already scaled), a property of
// the font, not of the design, so they aren't tokens (decision 024). Windows 10: Segoe UI.
const wchar_t* textFamily(IDWriteFactory* dw, float pixelSize)
{
    // (Not named `small`: the Windows SDK's rpcndr.h has `#define small char`.)
    static const bool hasVariable = hasFont(dw, L"Segoe UI Variable Text");
    static const bool hasSmallCut = hasFont(dw, L"Segoe UI Variable Small");
    static const bool hasDisplayCut = hasFont(dw, L"Segoe UI Variable Display");
    if (!hasVariable) return L"Segoe UI";
    if (hasSmallCut && pixelSize <= 12.5f) return L"Segoe UI Variable Small";
    if (hasDisplayCut && pixelSize >= 28.0f) return L"Segoe UI Variable Display";
    return L"Segoe UI Variable Text";
}

namespace {

const wchar_t* iconFamily(IDWriteFactory* dw)
{
    static const wchar_t* family = hasFont(dw, L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
    return family;
}

// Same code points in Segoe Fluent Icons and Segoe MDL2 Assets.
const wchar_t* codepoint(Glyph glyph)
{
    switch (glyph) {
    case Glyph::Play: return L"";
    case Glyph::Pause: return L"";
    case Glyph::Next: return L"";
    case Glyph::Previous: return L"";
    case Glyph::Shuffle: return L"";
    case Glyph::Repeat: return L"";
    case Glyph::RepeatOne: return L"";
    case Glyph::Source: return L"";
    case Glyph::Music: return L"";
    case Glyph::Warning: return L"";
    case Glyph::Timer: return L"";
    case Glyph::Stop: return L"\uE71A";
    case Glyph::Home: return L"\uE80F";
    case Glyph::Eye:
    case Glyph::EyeOff: return L"\uE890"; // View
    case Glyph::SystemTheme: return L"\uE7F4"; // Monitor
    case Glyph::Sun: return L"\uE706";  // Brightness
    case Glyph::Moon: return L"\uE708"; // QuietHours (crescent)
    case Glyph::Copy: return L"\uE8C8";
    case Glyph::Checked: return L"\uE73A";   // CheckboxComposite
    case Glyph::Unchecked: return L"\uE739"; // Checkbox
    case Glyph::Delete: return L"\uE74D";
    case Glyph::Edit: return L"\uE70F";
    case Glyph::OpenApp: return L"\uE8A7"; // OpenInNewWindow
    case Glyph::Settings: return L"\uE713";
    case Glyph::ChevronLeft: return L"\uE76B";
    case Glyph::ChevronRight: return L"\uE76C";
    case Glyph::ChevronDown: return L"\uE70D"; // the Done row, open (decision 071)
    case Glyph::Download: return L"\uE896";
    case Glyph::Search: return L"\uE721"; // search (decision 079); in MDL2 Assets and Fluent Icons alike
    case Glyph::File: return L"\uE8A5";
    case Glyph::Folder: return L"\uE8B7";
    case Glyph::Refresh: return L"\uE72C"; // Check for updates (decision 091)
    case Glyph::Reset: return L"\uE7A7"; // Undo: a shortcut back to its default (decision 103)
    case Glyph::Close: return L"\uE711"; // Cancel: a close ✕
    case Glyph::Centre: return L"\uE8E3"; // AlignCenter: back to the middle
    case Glyph::Minus: return L"\uE738";  // Remove
    case Glyph::Plus: return L"\uE710";   // Add
    case Glyph::Pin: return L"\uE718";
    case Glyph::Pinned: return L"\uE840"; // Pinned, the outline with its needle; paintGlyph fills it (PinnedFill under it)
    case Glyph::Chart: return L"\uE9D2"; // AreaChart: the statistics (decision 066)
    case Glyph::Palette: return L"\uE790"; // Color: a window's Appearance page (decision 104)
    case Glyph::Sliders: return L"\uE9E9"; // Equalizer: its General page
    case Glyph::Expand: return L"\uE740"; // FullScreen: a card opening its window (Pomodoro, decision 106)
    case Glyph::Maximize: return L"\uE922"; // ChromeMaximize: a window's own title bar (decision 117)
    case Glyph::Restore: return L"\uE923";  // ChromeRestore: ...when it's maximized
    case Glyph::Minimize: return L"\uE921"; // ChromeMinimize: a window's own title bar, as Windows draws its own (decision 123)
    case Glyph::CloseWindow: return L"\uE8BB"; // ChromeClose
    case Glyph::Grip: return L"\uE76F";     // GripperBarHorizontal; paintGlyph draws a card's handle as one line instead (decision 134)
    case Glyph::More: return L"\uE712";     // More (…): a window card's menu (decision 142)
    // The playing app's volume, on media's card (decision 180): a speaker with more waves the louder it is.
    case Glyph::Volume: return L"\uE995";    // Volume3
    case Glyph::VolumeMid: return L"\uE994"; // Volume2
    case Glyph::VolumeLow: return L"\uE993"; // Volume1
    case Glyph::Muted: return L"\uE74F";  // Mute
    case Glyph::StopSolid:
    case Glyph::PauseSolid:
    case Glyph::PlaySolid:
    case Glyph::NextSolid: return L""; // drawn as shapes (paintSolid)
    case Glyph::Tasks: return L"\uE9D5";   // CheckList: Productivity's tasks page (decision 202)
    case Glyph::Sidebar: return L"\uE90C"; // DockLeft: a pane at the left, a sidebar's toggle (decision 202)
    case Glyph::Sync: return L"\uE895";   // Sync: a page of lyrics back to the line being sung
    case Glyph::Lyrics: return L"\uED1E"; // Subtitles: lines of words, media's lyrics button (decision 180)
    case Glyph::Success: return L"\uEC61"; // CompletedSolid: a toast saying it worked (decision 208)
    case Glyph::Failure: return L"\uEB90"; // StatusErrorFull: ...or that it didn't
    case Glyph::Gauge: return L"\uEC4A";    // SpeedHigh: something costs performance (liquid glass's question, decision 165)
    case Glyph::Fire: return L"\U0001F525"; // not in the icon fonts: Segoe UI Emoji's, in colour (paintGlyph)
    }
    return L"?";
}

} // namespace

winrt::com_ptr<IDWriteTextFormat> format(IDWriteFactory* dw, const wchar_t* family, float size,
                                         float weight, DWRITE_TEXT_ALIGNMENT align, bool italic)
{
    weight = std::clamp(weight, 1.0f, 999.0f);
    winrt::com_ptr<IDWriteTextFormat> f;
    winrt::check_hresult(dw->CreateTextFormat(family, nullptr, static_cast<DWRITE_FONT_WEIGHT>(std::lround(weight)),
                                              italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, // slanted by Windows where the font has no italic
                                              DWRITE_FONT_STRETCH_NORMAL, size, L"", f.put()));
    // A variable font (Segoe UI Variable) takes the exact weight on its weight
    // axis, e.g. 500 between Regular and Semibold. Without IDWriteTextFormat3
    // (before Windows 10 1803) the nearest weight above is used (decision 015).
    if (auto variable = f.try_as<IDWriteTextFormat3>()) {
        DWRITE_FONT_AXIS_VALUE axis{ DWRITE_FONT_AXIS_TAG_WEIGHT, weight };
        variable->SetFontAxisValues(&axis, 1);
    }
    f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    f->SetTextAlignment(align);
    f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    // Long titles end in "…" instead of being cut mid-letter.
    DWRITE_TRIMMING trimming{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
    winrt::com_ptr<IDWriteInlineObject> ellipsis;
    if (SUCCEEDED(dw->CreateEllipsisTrimmingSign(f.get(), ellipsis.put()))) f->SetTrimming(&trimming, ellipsis.get());
    return f;
}

namespace {

D2D1::ColorF toD2d(const Color& c) { return D2D1::ColorF(c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f); }

} // namespace

winrt::com_ptr<ID2D1SolidColorBrush> brushOf(ID2D1DeviceContext* dc, const Color& color)
{
    winrt::com_ptr<ID2D1SolidColorBrush> brush;
    winrt::check_hresult(dc->CreateSolidColorBrush(toD2d(color), brush.put()));
    return brush;
}

void setLineHeight(IDWriteTextFormat* format, float height)
{
    format->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, height, height * 0.8f); // the baseline about where Segoe UI's own spacing puts it
}

std::size_t hitOffset(IDWriteTextLayout* layout, const std::string& utf8, float x, float y)
{
    BOOL trailing = FALSE, inside = FALSE;
    DWRITE_HIT_TEST_METRICS hit{};
    if (FAILED(layout->HitTestPoint(x, y, &trailing, &inside, &hit))) return utf8.size();
    return utf8Offset(utf8, hit.textPosition + (trailing ? hit.length : 0)); // the nearer edge of the character hit
}

namespace {

// One line of text in `rect`, centred on its capitals, not its line box (decision 122): Segoe UI's line
// has more room over its capitals than under its baseline, so text centred by its line sat low in
// every row, button and field. As decision 094 does for times (figureNudge).
void drawString(ID2D1DeviceContext* dc, IDWriteFactory* dw, IDWriteTextFormat* f, const std::wstring& text, D2D1_RECT_F rect, const Color& color)
{
    float width = std::max(0.0f, rect.right - rect.left), height = std::max(0.0f, rect.bottom - rect.top);
    winrt::com_ptr<IDWriteTextLayout> layout;
    if (FAILED(dw->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), f, width, height, layout.put()))) return;
    float nudge = figureNudge(dw, layout.get()); // 0 for several lines, or a font it can't read
    dc->DrawTextLayout(D2D1::Point2F(rect.left, rect.top + nudge), layout.get(), brushOf(dc, color).get(),
                       D2D1_DRAW_TEXT_OPTIONS_CLIP | D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT); // an emoji in its colours (🔥, decision 064)
}

void drawString(ID2D1DeviceContext* dc, IDWriteFactory* dw, IDWriteTextFormat* f, const std::wstring& text, Vec2 size, const Color& color)
{
    drawString(dc, dw, f, text, D2D1::RectF(0, 0, size.x, size.y), color);
}

struct TextLook {
    float fontSize;
    Color color;
    float weight; // 1..999, from tokens
};

TextLook lookOf(TextStyle style)
{
    const Tokens& t = tokens();
    switch (style) {
    case TextStyle::Title: return { t.titleFontSize, t.titleTextColor, t.titleFontWeight };
    case TextStyle::Body: break;
    case TextStyle::Caption:
    case TextStyle::Digits: return { t.captionFontSize, t.captionTextColor, t.captionFontWeight };
    case TextStyle::Display: return { t.displayFontSize, t.titleTextColor, t.displayFontWeight };
    case TextStyle::Heading: return { t.headingFontSize, t.captionTextColor, t.headingFontWeight }; // quiet: decision 090
    case TextStyle::Result: return { t.resultFontSize, t.bodyTextColor, t.bodyFontWeight };
    case TextStyle::ResultDetail: return { t.resultDetailFontSize, t.captionTextColor, t.captionFontWeight };
    case TextStyle::PageTitle: return { t.pageTitleFontSize, t.titleTextColor, t.pageTitleFontWeight };
    case TextStyle::Hero: return { t.heroFontSize, t.titleTextColor, t.heroFontWeight };
    case TextStyle::CardTitle: return { t.cardTitleFontSize, t.titleTextColor, t.cardTitleFontWeight };
    case TextStyle::WindowTitle: return { t.windowTitleFontSize, t.titleTextColor, t.windowTitleFontWeight }; // decision 112
    case TextStyle::WindowBody: return { t.windowBodyFontSize, t.bodyTextColor, t.windowBodyFontWeight };
    case TextStyle::WindowCaption: return { t.windowCaptionFontSize, t.captionTextColor, t.windowCaptionFontWeight };
    case TextStyle::Lyric: return { t.lyricFontSize, t.bodyTextColor, t.lyricFontWeight }; // a page of lyrics (decision 180)
    case TextStyle::LyricSung: return { t.lyricSungFontSize, t.titleTextColor, t.lyricSungFontWeight };
    case TextStyle::WindowHero: return { t.windowHeroFontSize, t.titleTextColor, t.windowHeroFontWeight }; // decision 206
    case TextStyle::WindowDigits: return { t.windowDigitsFontSize, t.titleTextColor, t.windowDigitsFontWeight };
    case TextStyle::WheelValue: return { t.wheelValueFontSize, t.titleTextColor, t.wheelValueFontWeight }; // decision 213
    case TextStyle::WheelPicked: return { t.wheelPickedFontSize, t.titleTextColor, t.wheelPickedFontWeight };
    }
    return { t.bodyFontSize, t.bodyTextColor, t.bodyFontWeight };
}

// Times, drawn with tabular figures so they don't jitter as they tick (decision 094).
bool figures(TextStyle style)
{
    return style == TextStyle::WheelValue || style == TextStyle::WheelPicked || style == TextStyle::Digits || style == TextStyle::Display || style == TextStyle::Hero || style == TextStyle::WindowHero ||
           style == TextStyle::WindowDigits;
}

// A big time's colons quieter than its digits (decisions 107, 205).
bool quietColons(TextStyle style) { return style == TextStyle::Hero || style == TextStyle::WindowHero || style == TextStyle::WindowDigits; }

winrt::com_ptr<IDWriteTextFormat> formatOf(IDWriteFactory* dw, const Text& text)
{
    TextLook look = lookOf(text.style);
    float size = look.fontSize * (text.scale > 0 ? text.scale : 1.0f); // a grown timer's time (decision 212)
    return format(dw, textFamily(dw, size), size, look.weight,
                  text.centred ? DWRITE_TEXT_ALIGNMENT_CENTER
                  : text.alignEnd ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING,
                  text.italic); // the line being sung (decision 180)
}

// Wrapped text (decision 045): the lines core broke it into, exactly lineHeight apart.
winrt::com_ptr<IDWriteTextLayout> wrappedLayout(IDWriteFactory* dw, const Text& text, float width, float height)
{
    std::wstring value = widen(text.wrapped.empty() ? text.value : text.wrapped);
    auto f = formatOf(dw, text);
    if (!text.wrapped.empty()) setLineHeight(f.get(), lineHeight(text.style));
    winrt::com_ptr<IDWriteTextLayout> layout;
    winrt::check_hresult(dw->CreateTextLayout(value.c_str(), static_cast<UINT32>(value.size()), f.get(), width, height, layout.put()));
    return layout;
}

void paintLine(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Text& text, D2D1_RECT_F rect, std::optional<Color> ink = std::nullopt); // below

} // namespace


void paintGroupFill(ID2D1DeviceContext* dc, const GroupFill& fill, Vec2 size, float radius)
{
    // A square end reaches a radius past the surface, which cuts it off: one
    // rounded rect gives any mix of rounded and square ends (decision 090).
    float top = fill.roundTop ? 0 : -radius, bottom = fill.roundBottom ? size.y : size.y + radius;
    if (fill.outline) { // where a dragged card or task lands (decision 134): a soft solid line, inside the surface
        float w = tokens().windowDropOutlineWidth, in = w / 2;
        D2D1_ROUNDED_RECT shape{ D2D1::RectF(in, top + in, size.x - in, bottom - in), std::max(0.0f, radius - in), std::max(0.0f, radius - in) };
        dc->DrawRoundedRectangle(shape, brushOf(dc, tokens().trackColor).get(), w);
        return;
    }
    if (fill.dashed) { // an outline, no fill (decision 122): its stroke inside the surface, half a width in
        winrt::com_ptr<ID2D1Factory> factory;
        dc->GetFactory(factory.put());
        winrt::com_ptr<ID2D1StrokeStyle> dashes;
        auto props = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND, 10.0f,
                                                 D2D1_DASH_STYLE_DASH);
        if (factory) factory->CreateStrokeStyle(props, nullptr, 0, dashes.put());
        float w = tokens().dashedBorderWidth, in = w / 2;
        D2D1_ROUNDED_RECT shape{ D2D1::RectF(in, top + in, size.x - in, bottom - in), std::max(0.0f, radius - in), std::max(0.0f, radius - in) };
        dc->DrawRoundedRectangle(shape, brushOf(dc, tokens().trackColor).get(), w, dashes.get());
        return;
    }
    dc->FillRoundedRectangle(D2D1_ROUNDED_RECT{ D2D1::RectF(0, top, size.x, bottom), radius, radius }, brushOf(dc, tokens().tileColor).get());
}

void paintDivider(ID2D1DeviceContext* dc, Vec2 size, bool faint)
{
    dc->FillRectangle(D2D1::RectF(0, 0, size.x, size.y), brushOf(dc, faint ? tokens().windowFloatDividerColor : tokens().trackColor).get());
}

namespace {

// Drawn `scale` times its size (decision 209): `paint` lays out in a box 1/scale the size and
// Direct2D scales it up, text included, as vectors, so it stays sharp and in proportion.
void paintScaled(ID2D1DeviceContext* dc, float scale, Vec2 size, const std::function<void(Vec2)>& paint)
{
    if (scale <= 0 || scale == 1) return paint(size);
    D2D1_MATRIX_3X2_F was{};
    dc->GetTransform(&was);
    dc->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale) * *D2D1::Matrix3x2F::ReinterpretBaseType(&was));
    paint(Vec2{ size.x / scale, size.y / scale });
    dc->SetTransform(was);
}

} // namespace

Text dialTime(const Dial& dial) { return Text{ .value = dial.shown, .style = TextStyle::WindowHero, .centred = true, .scale = dial.scale }; }

Rect dialTimeFrame(const Dial& dial, Vec2 size)
{
    // Where paintDial leaves room for it, at 1x, then grown as the dial is (decision 209).
    const Tokens& t = tokens();
    float s = dial.scale > 0 ? dial.scale : 1.0f;
    float line = lineHeight(TextStyle::WindowCaption), big = lineHeight(TextStyle::WindowHero), gap = t.windowDialGap;
    float headingHeight = dial.heading.empty() ? 0 : line + gap, labelHeight = dial.label.empty() ? 0 : line + gap;
    float top = (size.y / s - headingHeight - big - labelHeight) / 2 + headingHeight;
    return { 0, std::round(top * s), size.x, std::ceil(big * s) };
}

void paintDial(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Dial& dial, Vec2 whole, const Color& accent)
{
    if (dial.large) return paintScaled(dc, dial.scale, whole, [&](Vec2 size) {
        // A window's timer (decision 206): "Focus" in the accent, room for the time, "Round 2 of 4", windowDialGap
        // apart. The time is the visuals' own, its digits rolling (dialTime, decision 212).
        const Tokens& t = tokens();
        Text heading{ .value = dial.heading, .style = TextStyle::WindowCaption, .centred = true };
        Text label{ .value = dial.label, .style = TextStyle::WindowCaption, .centred = true };
        float line = lineHeight(TextStyle::WindowCaption), big = lineHeight(TextStyle::WindowHero), gap = t.windowDialGap;
        float headingHeight = dial.heading.empty() ? 0 : line + gap, labelHeight = dial.label.empty() ? 0 : line + gap;
        float top = (size.y - headingHeight - big - labelHeight) / 2;
        if (headingHeight > 0)
            drawString(dc, dw, formatOf(dw, heading).get(), widen(heading.value), D2D1::RectF(0, top, size.x, top + line), accent);
        top += headingHeight + big + gap;
        if (labelHeight > 0)
            drawString(dc, dw, formatOf(dw, label).get(), widen(label.value), D2D1::RectF(0, top, size.x, top + line), lookOf(label.style).color);
    });
    Vec2 size = whole;
    Text time{ .value = dial.shown, .style = TextStyle::Display, .centred = true };
    Text label{ .value = dial.label, .style = TextStyle::Caption, .centred = true };
    float timeHeight = lineHeight(TextStyle::Display), labelHeight = dial.label.empty() ? 0 : lineHeight(TextStyle::Caption);
    float top = (size.y - timeHeight - labelHeight) / 2;
    paintLine(dc, dw, time, D2D1::RectF(0, top, size.x, top + timeHeight)); // tabular figures: it ticks (decision 094)
    if (labelHeight > 0)
        drawString(dc, dw, formatOf(dw, label).get(), widen(label.value), D2D1::RectF(0, top + timeHeight, size.x, top + timeHeight + labelHeight),
                   lookOf(label.style).color);
}

namespace {

// `text` cut from its start to fit `width` ("…\\projects\\cwatis"): the
// longest end that fits after the "…". DirectWrite only trims ends.
std::wstring elidedStart(IDWriteFactory* dw, IDWriteTextFormat* f, const std::wstring& text, float width)
{
    auto widthOf = [&](const std::wstring& s) {
        winrt::com_ptr<IDWriteTextLayout> layout;
        if (FAILED(dw->CreateTextLayout(s.c_str(), static_cast<UINT32>(s.size()), f, 100000.0f, 1000.0f, layout.put()))) return 0.0f;
        DWRITE_TEXT_METRICS m{};
        layout->GetMetrics(&m);
        return m.widthIncludingTrailingWhitespace;
    };
    if (widthOf(text) <= width) return text;
    std::size_t lo = 0, hi = text.size();
    while (lo < hi) { // the fewest characters cut from the start
        std::size_t mid = (lo + hi) / 2;
        if (widthOf(L"\u2026" + text.substr(mid)) <= width) hi = mid;
        else lo = mid + 1;
    }
    if (lo < text.size() && text[lo] >= 0xDC00 && text[lo] <= 0xDFFF) ++lo; // never half a character
    return L"\u2026" + text.substr(lo);
}

// One line of `text` in `rect`, as Text asks: struck, wrapped, with bright
// digits or bright ranges, or plain.
void paintLine(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Text& text, D2D1_RECT_F rect, std::optional<Color> ink)
{
    Color color = ink.value_or(lookOf(text.style).color);
    if (!figures(text.style) && !text.struck && text.wrapped.empty() && !text.brightDigits && text.bright.empty()) {
        drawString(dc, dw, formatOf(dw, text).get(), widen(text.value), rect, color);
        return;
    }
    // Wrapped, struck through (a solved to-do), with bright digits (decision 068),
    // a search's matched parts (decision 079) or tabular figures (decision 094):
    // a layout carries each run's look.
    auto layout = wrappedLayout(dw, text, rect.right - rect.left, rect.bottom - rect.top);
    if (figures(text.style))
        useTabularFigures(dw, layout.get(), static_cast<UINT32>(widen(text.wrapped.empty() ? text.value : text.wrapped).size()));
    // One line on its capitals' middle (decisions 094, 120, 122): a time on its bar's or buttons' line,
    // any text in the middle of its row, as drawString does.
    float nudge = text.wrapped.empty() ? figureNudge(dw, layout.get()) : 0;
    auto quiet = brushOf(dc, tokens().captionTextColor); // kept alive until drawn
    if (quietColons(text.style)) { // its separators quieter than its digits (decisions 107, 205)
        std::wstring value = widen(text.value);
        for (UINT32 i = 0; i < value.size(); ++i)
            if (value[i] == L':') layout->SetDrawingEffect(quiet.get(), DWRITE_TEXT_RANGE{ i, 1 });
    }
    if (text.style == TextStyle::WindowHero) // set tight, as the design's -1.6 px (decision 206); IDWriteTextLayout1 is Windows 8
        if (auto tight = layout.try_as<IDWriteTextLayout1>()) {
            float half = -tokens().windowHeroTightening * text.scale / 2;
            tight->SetCharacterSpacing(half, half, 0, DWRITE_TEXT_RANGE{ 0, static_cast<UINT32>(widen(text.value).size()) });
        }
    if (text.struck) layout->SetStrikethrough(TRUE, DWRITE_TEXT_RANGE{ 0, static_cast<UINT32>(widen(text.value).size()) });
    auto bright = brushOf(dc, tokens().titleTextColor); // kept alive until drawn
    if (text.brightDigits) {
        std::wstring value = widen(text.wrapped.empty() ? text.value : text.wrapped);
        for (UINT32 i = 0; i < value.size();) {
            if (value[i] < L'0' || value[i] > L'9') { ++i; continue; }
            UINT32 start = i;
            while (i < value.size() && value[i] >= L'0' && value[i] <= L'9') ++i;
            layout->SetDrawingEffect(bright.get(), DWRITE_TEXT_RANGE{ start, i - start });
        }
    }
    float heavier = std::min(999.0f, lookOf(text.style).weight + 200.0f);
    for (auto [at, length] : text.bright) {
        if (at >= text.value.size()) continue;
        auto from = static_cast<UINT32>(utf16Index(text.value, at));
        auto to = static_cast<UINT32>(utf16Index(text.value, std::min(text.value.size(), at + length)));
        if (to <= from) continue;
        DWRITE_TEXT_RANGE range{ from, to - from };
        layout->SetDrawingEffect(bright.get(), range);
        layout->SetFontWeight(static_cast<DWRITE_FONT_WEIGHT>(std::lround(heavier)), range);
    }
    dc->DrawTextLayout(D2D1::Point2F(rect.left, rect.top + nudge), layout.get(), brushOf(dc, color).get(),
                       D2D1_DRAW_TEXT_OPTIONS_CLIP | D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
}

} // namespace

std::vector<TextCharacter> charactersOf(IDWriteFactory* dw, const Text& text, Vec2 size)
{
    std::wstring value = widen(text.value);
    auto layout = wrappedLayout(dw, text, size.x, size.y);
    if (figures(text.style)) useTabularFigures(dw, layout.get(), static_cast<UINT32>(value.size()));
    if (text.style == TextStyle::WindowHero) // set tight as paintLine sets it (decision 206): the characters' places closer
        if (auto tight = layout.try_as<IDWriteTextLayout1>()) {
            float half = -tokens().windowHeroTightening * text.scale / 2;
            tight->SetCharacterSpacing(half, half, 0, DWRITE_TEXT_RANGE{ 0, static_cast<UINT32>(value.size()) });
        }
    std::vector<TextCharacter> out;
    for (UINT32 i = 0; i < value.size();) {
        UINT32 length = value[i] >= 0xD800 && value[i] <= 0xDBFF && i + 1 < value.size() ? 2 : 1; // never half a character
        FLOAT x = 0, y = 0;
        DWRITE_HIT_TEST_METRICS hit{};
        if (SUCCEEDED(layout->HitTestTextPosition(i, FALSE, &x, &y, &hit)))
            out.push_back({ value.substr(i, length), hit.left, hit.width });
        i += length;
    }
    return out;
}

void paintCharacter(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Text& text, const std::wstring& character, float left, float height)
{
    Text alone = text; // its format, from the start of its own box
    alone.centred = alone.alignEnd = false;
    winrt::com_ptr<IDWriteTextLayout> layout;
    winrt::check_hresult(dw->CreateTextLayout(character.c_str(), static_cast<UINT32>(character.size()), formatOf(dw, alone).get(), 100000.0f,
                                              height, layout.put()));
    if (figures(text.style)) useTabularFigures(dw, layout.get(), static_cast<UINT32>(character.size()));
    const Tokens& t = tokens();
    Color color = quietColons(text.style) && character == L":" ? t.captionTextColor : lookOf(text.style).color;
    // A Hero time's digits on its box's middle, as paintText puts a whole one (decision 120):
    // centred by its line, it sat a few pixels under the buttons beside it.
    float nudge = text.style == TextStyle::Hero || text.style == TextStyle::WindowHero ? figureNudge(dw, layout.get()) : 0;
    dc->DrawTextLayout(D2D1::Point2F(left, nudge), layout.get(), brushOf(dc, color).get(), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
}

std::optional<Color> singleInkOf(const Text& text)
{
    // Hero: its separators in another colour (decision 107).
    if (text.brightDigits || !text.bright.empty() || !text.detail.empty() || text.style == TextStyle::Hero) return std::nullopt;
    for (unsigned char c : text.value)
        if (c >= 0xF0) return std::nullopt; // a 4-byte character: likely an emoji, drawn in its own colours (decision 064)
    return lookOf(text.style).color;
}

void paintText(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Text& text, Vec2 size, std::optional<Color> ink)
{
    if (text.detail.empty()) {
        paintLine(dc, dw, text, D2D1::RectF(0, 0, size.x, size.y), ink);
        return;
    }
    // Two lines (decision 079): the text, then its detail in caption style,
    // centred together in the frame as core sized it (item_metrics).
    TextStyle under = detailStyleOf(text.style);
    float first = lineHeight(text.style), second = lineHeight(under);
    float top = std::max(0.0f, (size.y - first - second) / 2);
    paintLine(dc, dw, text, D2D1::RectF(0, top, size.x, top + first));
    Text detail{ .value = text.detail, .style = under, .alignEnd = text.alignEnd };
    auto f = formatOf(dw, detail);
    // A path loses its start; a description its end, as any text does (decision 090).
    std::wstring shown = text.detailTrimsEnd ? widen(text.detail) : elidedStart(dw, f.get(), widen(text.detail), size.x);
    drawString(dc, dw, f.get(), shown, D2D1::RectF(0, top + first, size.x, top + first + second),
               lookOf(under).color);
}

void paintLabel(ID2D1DeviceContext* dc, IDWriteFactory* dw, const std::string& label, Vec2 size, const Color& color, TextStyle style)
{
    Text text{ .value = label, .style = style, .centred = true };
    drawString(dc, dw, formatOf(dw, text).get(), widen(label), size, color);
}

void paintPrimaryButton(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Button& button, Vec2 size, std::optional<Color> ink)
{
    paintGlyph(dc, dw, button.glyph, primaryGlyphOf(button), size, ink.value_or(tokens().islandColor), /* precise */ true); // centred on its circle
}

void paintPillButton(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Button& button, Vec2 size, const Color& color)
{
    const Tokens& t = tokens();
    // Its glyph and label as one line, centred together on the pill (decision 202): measured, then placed.
    Text text{ .value = button.label, .style = TextStyle::Body };
    auto f = formatOf(dw, text);
    std::wstring label = widen(button.label);
    float labelWidth = 0;
    winrt::com_ptr<IDWriteTextLayout> layout;
    if (!label.empty() && SUCCEEDED(dw->CreateTextLayout(label.c_str(), static_cast<UINT32>(label.size()), f.get(), 100000.0f, size.y, layout.put()))) {
        DWRITE_TEXT_METRICS metrics{};
        if (SUCCEEDED(layout->GetMetrics(&metrics))) labelWidth = std::ceil(metrics.widthIncludingTrailingWhitespace);
    }
    float glyph = t.pillGlyphSize, gap = label.empty() ? 0.0f : t.pillGlyphGap;
    float x = std::max(0.0f, std::round((size.x - (glyph + gap + labelWidth)) / 2));
    D2D1_MATRIX_3X2_F was{};
    dc->GetTransform(&was);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(x, 0) * was);
    paintGlyph(dc, dw, button.glyph, t.pillGlyphSize, Vec2{ glyph, size.y }, color);
    dc->SetTransform(was);
    if (!label.empty()) drawString(dc, dw, f.get(), label, D2D1::RectF(x + glyph + gap, 0, std::min(size.x, x + glyph + gap + labelWidth + 1), size.y), color);
}

void paintChip(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Button& button, Vec2 size)
{
    const Tokens& t = tokens();
    // Where core put its parts (core/chip.h), measured as DirectWrite draws them, so they sit where it laid them out.
    ChipParts p = chipParts(button, [dw](const Text& text) { return measureText(dw, text); });
    float x = std::max(0.0f, std::round((size.x - p.width) / 2)); // its frame may be wider: a share of an even row
    auto dim = [&](Color c) { return button.enabled ? c : t.buttonDisabledColor; };
    if (button.dot && p.dot > 0) {
        Color dot = *button.dot;
        if (!button.enabled) dot.a = static_cast<std::uint8_t>(std::lround(dot.a * 0.35f)); // a running timer's: its colour kept, faint
        float r = p.dot / 2;
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + p.dotX + r, size.y / 2), r, r), brushOf(dc, dot).get());
    }
    if (!p.label.value.empty())
        drawString(dc, dw, formatOf(dw, p.label).get(), widen(p.label.value), D2D1::RectF(x + p.labelX, 0, x + p.labelX + p.labelWidth + 1, size.y),
                   dim(t.bodyTextColor));
    // The value bright among quiet words (decision 068).
    if (!p.value.value.empty())
        drawString(dc, dw, formatOf(dw, p.value).get(), widen(p.value.value), D2D1::RectF(x + p.valueX, 0, x + p.valueX + p.valueWidth + 1, size.y),
                   dim(t.titleTextColor));
}

void paintRoundButton(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Button& button, Vec2 size)
{
    const Tokens& t = tokens();
    bool on = button.on.value_or(false);
    float r = std::min(size.x, size.y) / 2;
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(size.x / 2, size.y / 2), r, r), brushOf(dc, on ? t.liveColor : t.trackColor).get());
    paintLabel(dc, dw, button.label, size, on ? t.islandColor : t.buttonColor);
}

std::size_t caretAt(IDWriteFactory* dw, const Text& text, Vec2 size, Vec2 at)
{
    // As drawn (paintText), but unbounded across: a click on a trimmed text's "…" lands at its end.
    // Its lines are already broken (Text::wrapped), so nothing rewraps.
    auto layout = wrappedLayout(dw, text, 100000.0f, size.y);
    return hitOffset(layout.get(), text.value, at.x, at.y);
}

float measureText(IDWriteFactory* dw, const Text& text)
{
    std::wstring value = widen(text.value);
    winrt::com_ptr<IDWriteTextLayout> layout;
    winrt::check_hresult(dw->CreateTextLayout(value.c_str(), static_cast<UINT32>(value.size()), formatOf(dw, text).get(),
                                              100000.0f, 1000.0f, layout.put()));
    if (figures(text.style)) useTabularFigures(dw, layout.get(), static_cast<UINT32>(value.size())); // measured as drawn
    DWRITE_TEXT_METRICS metrics{};
    winrt::check_hresult(layout->GetMetrics(&metrics));
    return std::ceil(metrics.widthIncludingTrailingWhitespace);
}

void paintSegmentLabels(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Segments& segments, Vec2 size, const Color& color)
{
    // Each in its option's frame, core's (segments.h), so the labels sit where clicks land and the pill goes.
    Rect whole{ 0, 0, size.x, size.y };
    for (std::size_t i = 0; i < segments.options.size(); ++i) {
        Rect f = segmentFrame(segments, whole, i);
        Text text = segmentText(segments, i);
        drawString(dc, dw, formatOf(dw, text).get(), widen(text.value), D2D1::RectF(f.x, f.y, f.x + f.width, f.y + f.height), color);
    }
}

void paintKeys(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Keys& keys, Vec2 size)
{
    // Cap by cap, as core sized them (keycaps.h), with the same font's widths.
    const Tokens& t = tokens();
    MeasureText measure = [dw](const Text& text) { return measureText(dw, text); };
    float h = std::min(t.keyCapHeight, size.y), top = std::round((size.y - h) / 2), x = 0;
    float r = std::min(t.keyCapRadius, h / 2);
    for (const KeyPart& part : keyParts(keys.text)) {
        float w = keyPartWidth(part, measure);
        Text text = keyPartText(part);
        D2D1_RECT_F box = D2D1::RectF(x, top, x + w, top + h);
        if (part.cap) {
            // Over the group's fill, its colour again: a shade apart in every theme; edged like a swatch.
            D2D1_ROUNDED_RECT cap{ D2D1::RectF(x + 0.5f, top + 0.5f, x + w - 0.5f, top + h - 0.5f), r, r };
            dc->FillRoundedRectangle(cap, brushOf(dc, t.tileColor).get());
            dc->DrawRoundedRectangle(cap, brushOf(dc, t.trackColor).get(), 1.0f);
        }
        drawString(dc, dw, formatOf(dw, text).get(), widen(part.label), box, part.cap ? t.bodyTextColor : t.captionTextColor);
        x += w + t.keyCapGap;
    }
}

void paintMarquee(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Text& text, float width, float lead, float gap, float height,
                  std::optional<Color> ink)
{
    Text start = text;
    start.alignEnd = false;
    start.centred = false;
    auto f = formatOf(dw, start);
    std::wstring value = widen(text.value);
    Color color = ink.value_or(lookOf(text.style).color);
    // A pixel of slack, so rounding never trips the "…" trimming.
    for (float x : { lead, lead + width + gap }) drawString(dc, dw, f.get(), value, D2D1::RectF(x, 0, x + width + 1, height), color);
}

namespace {

// A task's box (Unchecked, Checked) drawn as lines on whole pixels (decision 215): the icon font's
// box at a size off its 4 px grid (15.3 px) put its one-pixel sides across two pixels, so its left
// and top looked thicker than its right and bottom.
IconWeight iconWeight; // setIconWeight(): the UI thread's only

bool paintCheckbox(ID2D1DeviceContext* dc, Glyph glyph, float fontSize, Vec2 size, const Color& color, float stroke)
{
    if (glyph != Glyph::Unchecked && glyph != Glyph::Checked) return false;
    float w = std::max(1.0f, std::round(fontSize / 16));               // the stroke: one pixel at 100%
    // A window's: heavier, beside a semibold title (decision 221). Its outer edge stays on whole pixels.
    if (stroke != 1) w = std::max(1.0f, stroke * fontSize / 16);
    float side = std::round(fontSize * 14 / 16);                       // the font's box: 14 of its 16
    float x = std::floor((size.x - side) / 2), y = std::floor((size.y - side) / 2);
    float r = std::round(fontSize * 3 / 16);
    auto brush = brushOf(dc, color);
    // The stroke's middle half a width in, so each side covers whole pixels.
    D2D1_ROUNDED_RECT box{ D2D1::RectF(x + w / 2, y + w / 2, x + side - w / 2, y + side - w / 2), r, r };
    dc->DrawRoundedRectangle(box, brush.get(), w);
    if (glyph == Glyph::Checked) {
        winrt::com_ptr<ID2D1Factory> factory;
        dc->GetFactory(factory.put());
        winrt::com_ptr<ID2D1PathGeometry> path;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        winrt::com_ptr<ID2D1StrokeStyle> round;
        if (!factory || FAILED(factory->CreatePathGeometry(path.put())) || FAILED(path->Open(sink.put()))) return true;
        auto at = [&](float u, float v) { return D2D1::Point2F(x + u * side, y + v * side); };
        sink->BeginFigure(at(0.27f, 0.52f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(at(0.43f, 0.68f));
        sink->AddLine(at(0.74f, 0.34f));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (FAILED(sink->Close())) return true;
        auto props = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
        factory->CreateStrokeStyle(props, nullptr, 0, round.put());
        dc->DrawGeometry(path.get(), brush.get(), w * 1.25f, round.get());
    }
    return true;
}

// The canvas's filled controls (decision 206), its SVG shapes in a 24-unit box: stop, pause, play, skip.
// Drawn, not a font's glyph: the icon fonts' are outlines. False: not one of them.
bool paintSolid(ID2D1DeviceContext* dc, Glyph glyph, float side, Vec2 size, const Color& color)
{
    if (glyph != Glyph::StopSolid && glyph != Glyph::PauseSolid && glyph != Glyph::PlaySolid && glyph != Glyph::NextSolid) return false;
    float k = side / 24;
    float ox = (size.x - side) / 2, oy = (size.y - side) / 2;
    auto at = [&](float x, float y) { return D2D1::Point2F(ox + x * k, oy + y * k); };
    auto brush = brushOf(dc, color);
    auto bar = [&](float x, float y, float w, float h, float r) {
        dc->FillRoundedRectangle(D2D1_ROUNDED_RECT{ D2D1::RectF(ox + x * k, oy + y * k, ox + (x + w) * k, oy + (y + h) * k), r * k, r * k }, brush.get());
    };
    // Its triangle, a little rounded at its corners; `dx` moves it along.
    auto triangle = [&](float dx) {
        winrt::com_ptr<ID2D1Factory> factory;
        dc->GetFactory(factory.put());
        winrt::com_ptr<ID2D1PathGeometry> path;
        if (FAILED(factory->CreatePathGeometry(path.put()))) return;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (FAILED(path->Open(sink.put()))) return;
        auto p = [&](float x, float y) { return at(x + dx, y); };
        sink->BeginFigure(p(5, 5.6f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(p(5, 18.4f));
        sink->AddBezier(D2D1::BezierSegment(p(5, 19.1f), p(5.8f, 19.5f), p(6.4f, 19.1f)));
        sink->AddLine(p(15.8f, 12.7f));
        sink->AddBezier(D2D1::BezierSegment(p(16.3f, 12.4f), p(16.3f, 11.6f), p(15.8f, 11.3f)));
        sink->AddLine(p(6.4f, 4.9f));
        sink->AddBezier(D2D1::BezierSegment(p(5.8f, 4.5f), p(5, 4.9f), p(5, 5.6f)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (SUCCEEDED(sink->Close())) dc->FillGeometry(path.get(), brush.get());
    };
    switch (glyph) {
    case Glyph::StopSolid: bar(5.5f, 5.5f, 13, 13, 2.5f); break;
    case Glyph::PauseSolid:
        bar(6, 4.5f, 4, 15, 1.2f);
        bar(14, 4.5f, 4, 15, 1.2f);
        break;
    case Glyph::PlaySolid: triangle(2); break; // the skip's triangle, moved to the middle by its weight
    case Glyph::NextSolid:
        triangle(0);
        bar(17, 4.5f, 2.4f, 15, 1.2f);
        break;
    default: break;
    }
    return true;
}

} // namespace

void setIconWeight(IconWeight weight) { iconWeight = weight; }

void paintWindowIcon(ID2D1DeviceContext* dc, IDWriteFactory* dw, wchar_t code, float fontSize, Vec2 size, Color ink)
{
    const float stroke = 2 * tokens().windowIconEmbolden * fontSize;
    if (paintHeavyIcon(dc, dw, iconFamily(dw), code, fontSize, std::nullopt, brushOf(dc, ink).get(), stroke, size)) return;
    auto fmt = format(dw, iconFamily(dw), fontSize, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER);
    drawString(dc, dw, fmt.get(), std::wstring(1, code), size, ink);
}

void paintWindowLabel(ID2D1DeviceContext* dc, IDWriteFactory* dw, const std::string& label, float fontSize, Vec2 size, Color ink)
{
    auto fmt = format(dw, textFamily(dw, fontSize), fontSize, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT_LEADING);
    drawString(dc, dw, fmt.get(), widen(label), size, ink);
}

void paintGlyph(ID2D1DeviceContext* dc, IDWriteFactory* dw, Glyph glyph, float fontSize, Vec2 size, const Color& color,
                bool precise, bool designSize, std::optional<IconWeight> weight)
{
    const auto chosenWeight = weight.value_or(iconWeight);
    if (glyph == Glyph::EyeOff) {
        float d = std::min(size.x, size.y) * 0.36f;
        dc->DrawLine({ size.x / 2 - d, size.y / 2 - d }, { size.x / 2 + d, size.y / 2 + d }, brushOf(dc, color).get(), d * 0.22f);
    }
    if (paintSolid(dc, glyph, fontSize, size, color)) return;
    if (paintCheckbox(dc, glyph, fontSize, size, color, chosenWeight.checkboxStroke)) return;
    if (glyph == Glyph::Grip) { // a card's drag handle: one rounded line (decision 134), not the icon font's two bars
        const Tokens& t = tokens();
        float w = std::min(size.x, t.windowDragLineWidth), h = std::min(size.y, t.windowDragLineThickness);
        float x = (size.x - w) / 2, y = (size.y - h) / 2;
        dc->FillRoundedRectangle(D2D1_ROUNDED_RECT{ D2D1::RectF(x, y, x + w, y + h), h / 2, h / 2 }, brushOf(dc, color).get());
        return;
    }
    // Fire (days in a row, decision 061) is an emoji: Segoe UI Emoji, on every Windows 10 and 11, drawn in its own colours.
    bool emoji = glyph == Glyph::Fire;
    // At one of the font's own sizes (decision 211), where asked: Segoe's icons are drawn on a 4 px grid
    // (16, 20, 24...), and in between (15.3 px: 18 at islandScale) their thin strokes fell
    // across pixel rows and came out stepped. The nearest one that fits its box. Only Productivity's
    // sidebar: everywhere at once, the island's icons came out smaller (17 to 16 px).
    if (designSize && !emoji && !precise && fontSize >= 12) {
        float grid = std::round(fontSize / 4) * 4, room = std::min(size.x, size.y);
        fontSize = grid <= std::ceil(room) || room <= 0 ? grid : std::max(12.0f, std::floor(room / 4) * 4);
    }
    auto f = format(dw, emoji ? L"Segoe UI Emoji" : iconFamily(dw), fontSize, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER); // icons: as designed
    auto layoutOf = [&](const wchar_t* text) {
        winrt::com_ptr<IDWriteTextLayout> layout;
        winrt::check_hresult(dw->CreateTextLayout(text, static_cast<UINT32>(wcslen(text)), f.get(), size.x, size.y, layout.put()));
        return layout;
    };
    // Centred by what it draws, not by the font's line box: the icon font's
    // ascent and descent aren't even, which left a checkbox off-centre in its
    // hover shape. The overhangs say how far the ink reaches past the box.
    auto glyphLayout = layoutOf(codepoint(glyph));
    D2D1_POINT_2F at = D2D1::Point2F(0, 0);
    DWRITE_OVERHANG_METRICS ink{};
    if (SUCCEEDED(glyphLayout->GetOverhangMetrics(&ink))) {
        float left = -ink.left, right = size.x + ink.right, top = -ink.top, bottom = size.y + ink.bottom;
        at = D2D1::Point2F(size.x / 2 - (left + right) / 2, size.y / 2 - (top + bottom) / 2);
        // A triangle centred by its box looks left of centre (its weight is at its flat side): nudged
        // right by a share of its width, as players do (a primary button's ▶, decision 071).
        if (precise && glyph == Glyph::Play) at.x += (right - left) * tokens().playGlyphNudge;
        if (!precise) at = D2D1::Point2F(std::round(at.x), std::round(at.y)); // its strokes on whole pixels (decision 211)
    }
    auto brush = brushOf(dc, color);
    // PinnedFill (U+E841) is only a fill layer, with no needle: it goes under the Pinned outline (decision 046),
    // in the same place, so the two line up.
    if (glyph == Glyph::Pinned) dc->DrawTextLayout(at, layoutOf(L"\uE841").get(), brush.get());
    // Precise: not snapped to the pixel grid, which could move it up to half a pixel off its circle's centre.
    D2D1_DRAW_TEXT_OPTIONS options = emoji ? D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT : D2D1_DRAW_TEXT_OPTIONS_NONE;
    if (precise) options = options | D2D1_DRAW_TEXT_OPTIONS_NO_SNAP;
    // A window's icon, heavier (decisions 221, 222): its outline filled and stroked, so its lines grow
    // by `embolden` of its size on each side. Not the title bar's small glyphs, an emoji, or the pin's
    // two layers. Drawn a few times side by side instead, its edges piled up and came out stepped.
    float stroke = 2 * chosenWeight.embolden * fontSize;
    if (stroke > 0 && !emoji && fontSize >= 12 && glyph != Glyph::Pinned) {
        DWRITE_TEXT_METRICS box{};
        DWRITE_LINE_METRICS line{};
        UINT32 lines = 0;
        if (SUCCEEDED(glyphLayout->GetMetrics(&box)) && SUCCEEDED(glyphLayout->GetLineMetrics(&line, 1, &lines)) && lines == 1) {
            D2D1_POINT_2F origin = D2D1::Point2F(at.x + box.left, at.y + box.top + line.baseline);
            if (!precise) origin = D2D1::Point2F(std::round(origin.x), std::round(origin.y)); // on whole pixels (decision 211)
            if (paintHeavyIcon(dc, dw, iconFamily(dw), codepoint(glyph)[0], fontSize, origin, brush.get(), stroke, size)) return;
        }
    }
    dc->DrawTextLayout(at, glyphLayout.get(), brush.get(), options);
}

void paintSteps(ID2D1DeviceContext* dc, const Steps& steps, Vec2 whole, const Color& accent)
{
    paintScaled(dc, steps.scale, whole, [&](Vec2 size) { // grown with the timer's page (decision 209)
        const Tokens& t = tokens();
        float r = t.stepDotSize / 2, y = size.y / 2, halo = t.stepHaloWidth;
        float x = halo; // the frame leaves room for the current one's ring
        for (int i = 0; i < steps.count; ++i) {
            float w = stepWidth(steps, i); // a dot, or a pill as long as its step (decision 107)
            auto pill = D2D1_ROUNDED_RECT{ D2D1::RectF(x, y - r, x + w, y + r), r, r };
            bool current = i == steps.done && steps.lit; // not running: no step is the live one (decision 122)
            if (current && steps.count > 1 && halo > 0) { // a faint ring of its accent around it; a lone dot (a header's) has none
                Color ring = accent;
                ring.a = static_cast<std::uint8_t>(std::lround(accent.a * std::clamp(t.stepHaloOpacity, 0.0f, 1.0f)));
                auto around = D2D1_ROUNDED_RECT{ D2D1::RectF(x - halo, y - r - halo, x + w + halo, y + r + halo), r + halo, r + halo };
                dc->FillRoundedRectangle(around, brushOf(dc, ring).get());
            }
            dc->FillRoundedRectangle(pill, brushOf(dc, i < steps.done ? t.stepDoneColor : current ? accent : t.stepTodoColor).get());
            x += w + t.stepDotGap;
        }
    });
}

void paintSwatch(ID2D1DeviceContext* dc, const Swatch& swatch, Vec2 size)
{
    float r = std::min(size.x, size.y) / 2, ring = std::max(1.0f, r / 9); // a hairline at any scale
    auto centre = D2D1::Point2F(size.x / 2, size.y / 2);
    dc->FillEllipse(D2D1::Ellipse(centre, r, r), brushOf(dc, swatch.fill).get());
    dc->DrawEllipse(D2D1::Ellipse(centre, r - ring / 2, r - ring / 2), brushOf(dc, tokens().trackColor).get(), ring);
    float dot = r * 0.4f; // the accent: a dot, like a theme's live colour on its island
    dc->FillEllipse(D2D1::Ellipse(centre, dot, dot), brushOf(dc, swatch.mark).get());
}

void paintTag(ID2D1DeviceContext* dc, IDWriteFactory* dw, const Tag& tag, Vec2 size)
{
    const Tokens& t = tokens();
    float r = size.y / 2;
    // The notification dots' colour: "New" and the dot on its parent are one signal (decision 038).
    dc->FillRoundedRectangle(D2D1_ROUNDED_RECT{ D2D1::RectF(0, 0, size.x, size.y), r, r }, brushOf(dc, t.badgeColor).get());
    float fontSize = std::min(t.captionFontSize, size.y * 0.75f);
    auto f = format(dw, textFamily(dw, fontSize), fontSize, t.titleFontWeight, DWRITE_TEXT_ALIGNMENT_CENTER);
    drawString(dc, dw, f.get(), widen(tag.text), size, t.tagTextColor);
}

void paintPicture(ID2D1DeviceContext* dc, const ImageData* data, Vec2 size, float side)
{
    side = std::min({ side, size.x, size.y });
    D2D1_MATRIX_3X2_F was{};
    dc->GetTransform(&was);
    // Whole pixels, like a glyph: an icon is drawn for its size, and a half
    // pixel off blurs it.
    float x = std::round((size.x - side) / 2), y = std::round((size.y - side) / 2);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(x, y) * was);
    paintImage(dc, data, { side, side }, 0);
    dc->SetTransform(was);
}

void paintImage(ID2D1DeviceContext* dc, const ImageData* data, Vec2 size, float cornerRadius)
{
    D2D1_ROUNDED_RECT shape{ D2D1::RectF(0, 0, size.x, size.y), cornerRadius, cornerRadius };
    if (!data || data->width <= 0 || data->height <= 0 ||
        data->bgra.size() < static_cast<size_t>(data->width) * static_cast<size_t>(data->height) * 4) {
        dc->FillRoundedRectangle(shape, brushOf(dc, tokens().imagePlaceholderColor).get());
        return;
    }

    winrt::com_ptr<ID2D1Bitmap1> bitmap;
    auto props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,
                                         D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    winrt::check_hresult(dc->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(data->width), static_cast<UINT32>(data->height)),
                                          data->bgra.data(), static_cast<UINT32>(data->width) * 4, &props, bitmap.put()));

    // Scale to cover the shape (crop the overflow), centred.
    float scale = std::max(size.x / static_cast<float>(data->width), size.y / static_cast<float>(data->height));
    float dx = (size.x - static_cast<float>(data->width) * scale) / 2;
    float dy = (size.y - static_cast<float>(data->height) * scale) / 2;

    winrt::com_ptr<ID2D1BitmapBrush1> brush;
    auto brushProps = D2D1::BitmapBrushProperties1(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP,
                                                   D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC);
    winrt::check_hresult(dc->CreateBitmapBrush(bitmap.get(), &brushProps, nullptr, brush.put()));
    brush->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale) * D2D1::Matrix3x2F::Translation(dx, dy));
    dc->FillRoundedRectangle(shape, brush.get());
}

void paintGrey(ID2D1DeviceContext* dc, const std::function<void(ID2D1DeviceContext*)>& paint)
{
    // Recorded by a second context of the same device into a command list,
    // then drawn here through a Saturation effect (Direct2D 1.1: every Windows 10).
    // The surface's own context keeps its target and its atlas offset.
    winrt::com_ptr<ID2D1Device> device;
    dc->GetDevice(device.put());
    winrt::com_ptr<ID2D1DeviceContext> recorder;
    winrt::com_ptr<ID2D1CommandList> list;
    winrt::com_ptr<ID2D1Effect> grey;
    if (!device || FAILED(device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, recorder.put())) ||
        FAILED(recorder->CreateCommandList(list.put())) || FAILED(dc->CreateEffect(CLSID_D2D1Saturation, grey.put()))) {
        paint(dc);
        return;
    }
    float dpiX = 96, dpiY = 96;
    dc->GetDpi(&dpiX, &dpiY);
    recorder->SetDpi(dpiX, dpiY);
    recorder->SetTextAntialiasMode(dc->GetTextAntialiasMode()); // as the surface draws text (GraphicsDevice::draw)
    winrt::com_ptr<IDWriteRenderingParams> params;
    dc->GetTextRenderingParams(params.put());
    if (params) recorder->SetTextRenderingParams(params.get());
    recorder->SetTarget(list.get());
    recorder->BeginDraw();
    paint(recorder.get());
    winrt::check_hresult(recorder->EndDraw());
    winrt::check_hresult(list->Close());
    grey->SetInput(0, list.get());
    winrt::check_hresult(grey->SetValue(D2D1_SATURATION_PROP_SATURATION, 0.0f));
    dc->DrawImage(grey.get());
}

} // namespace cup::platform
