#include "core/item_metrics.h"

#include "core/chip.h"
#include "core/keycaps.h"
#include "core/segments.h"
#include "core/slot_layout.h"
#include "core/tokens.h"

#include <algorithm>
#include <cmath>

namespace cup {
namespace {

// The widest the label can get, so its frame never changes while it ticks:
// its shape ("25:00") with every digit replaced by the widest digit in this
// font and style. Windows' UI font has proportional digits ("4" is wider
// than "0"), so "00:00" alone isn't enough: "24:44" got cut to "2…".
std::string widestDigits(std::string s, TextStyle style, const MeasureText& measure)
{
    char widest = '0';
    float widestWidth = -1;
    for (char d = '0'; d <= '9'; ++d) {
        Text digit{ std::string(1, d), style };
        float w = measure ? measure(digit) : estimateTextWidth(digit);
        if (w > widestWidth) widestWidth = w, widest = d;
    }
    for (char& c : s)
        if (c >= '0' && c <= '9') c = widest;
    return s;
}

} // namespace

float lineHeight(TextStyle style)
{
    if (style == TextStyle::Hero) return std::ceil(tokens().heroLineHeight); // digits only (decision 107)
    if (style == TextStyle::WindowHero) return std::ceil(tokens().windowHeroLineHeight); // ...a window's too (decision 206)
    return std::ceil(fontSize(style) * 1.3f);
}

float stepWidth(const Steps& steps, int i)
{
    const Tokens& t = tokens();
    StepLength length = i >= 0 && static_cast<std::size_t>(i) < steps.lengths.size() ? steps.lengths[i] : StepLength::Dot;
    switch (length) {
    case StepLength::Dot: break;
    case StepLength::Short: return std::max(t.stepShortWidth, t.stepDotSize);
    case StepLength::Long: return std::max(t.stepLongWidth, t.stepDotSize);
    }
    return t.stepDotSize;
}


TextStyle detailStyleOf(TextStyle style)
{
    if (style == TextStyle::Result) return TextStyle::ResultDetail;
    bool window = style == TextStyle::WindowTitle || style == TextStyle::WindowBody || style == TextStyle::WindowCaption;
    return window ? TextStyle::WindowCaption : TextStyle::Caption; // a window's detail on its own step (decision 112)
}

float textWidth(const Text& text, const MeasureText& measure)
{
    auto widthOf = [&](const Text& t) { return measure ? measure(t) : estimateTextWidth(t); };
    float w = widthOf(text);
    if (!text.detail.empty()) w = std::max(w, widthOf(Text{ .value = text.detail, .style = detailStyleOf(text.style) }));
    return w;
}

float primarySize(const Button& button)
{
    if (button.size > 0) return button.size; // a design's own (decision 206)
    return button.compact ? tokens().compactPrimaryButtonSize : tokens().primaryButtonSize;
}

float primaryGlyphOf(const Button& button)
{
    if (button.glyphSize > 0) return button.glyphSize;
    return button.compact ? tokens().compactPrimaryGlyphSize : tokens().primaryGlyphSize;
}

bool isRing(const Item& item)
{
    auto* progress = std::get_if<Progress>(&item);
    return progress && progress->shape == ProgressShape::Ring;
}

bool isWavy(const Item& item)
{
    auto* progress = std::get_if<Progress>(&item);
    return progress && progress->wavy && progress->shape == ProgressShape::Bar;
}

float waveSwing()
{
    const Tokens& t = tokens();
    return t.progressHeight + 2 * std::max(t.progressWaveAmplitude, 0.0f);
}

float progressPinGap()
{
    const auto& t = tokens();
    return t.progressPinWidth / 2 + t.progressPinGap;
}

float wavePhase(float clockTurns, float head, float pull, float shift)
{
    constexpr float turn = 6.2831853f;
    const float turns = clockTurns + (pull * head - shift) / std::max(tokens().progressWaveLength, 1.f);
    return turn * (turns - std::floor(turns));
}

float openButtonWidth(Vec2 size, float fraction)
{
    return std::lerp(std::min(size.x, size.y), size.x, fraction);
}

float waveHeight(bool seekable)
{
    const Tokens& t = tokens();
    return seekable ? std::max(waveSwing(), t.progressPinHeight * std::max(t.progressPinGrow, 1.0f)) : waveSwing();
}

std::vector<Vec2> wavePoints(float length, float middle, float phase, float swing)
{
    const Tokens& t = tokens();
    std::vector<Vec2> points;
    if (t.progressWaveLength <= 0 || length <= 0) return points;
    constexpr int kPerWave = 16; // straight pieces per wave: smooth at any size a bar is drawn
    constexpr float kTurn = 6.2831853f;
    int count = static_cast<int>(std::ceil(length / t.progressWaveLength * kPerWave));
    for (int i = 0; i <= count; ++i) {
        float back = std::min(length, i * t.progressWaveLength / kPerWave); // how far behind the head
        // Straight at the head, the full swing a taper back: eased both ways, so no kink at either end.
        float grown = t.progressWaveTaper > 0 ? std::min(back / t.progressWaveTaper, 1.0f) : 1.0f;
        grown = grown * grown * (3 - 2 * grown);
        // sin(k * x - phase): a growing phase carries the ripples towards the head (+x).
        float y = middle - swing * grown * t.progressWaveAmplitude * std::sin(kTurn * -back / t.progressWaveLength - phase);
        points.push_back({ -back, y });
    }
    return points;
}

float knobSpeed(const Timeline& timeline, float width)
{
    if (!timeline.playing || timeline.duration <= Ms{ 0 } || width <= 0) return 0;
    return width * std::max(timeline.rate, 0.0f) * 1000.0f / static_cast<float>(timeline.duration.count());
}

float wavePull(float knob, float ripple, float slip)
{
    // On the bar the ripples run at c + (1 + pull) * knob; against the knob, at that less the knob.
    slip = std::clamp(slip, 0.0f, 1.0f);
    if (ripple <= 0 || knob <= 0 || std::abs(knob - ripple) >= slip * ripple) return -1;
    // Slower than the ripples: they run ahead of it at slip * c, on the bar a little faster than c.
    // Faster: it overtakes them by slip * c, and on the bar they run a little slower. Both meet
    // -1 at the band's edges, so the speed on the bar is c there whichever side a track is on.
    return knob < ripple ? -ripple * (1 - slip) / knob : -ripple * (1 + slip) / knob;
}

float dialDiameter(const Dial& dial, const MeasureText& measure)
{
    if (dial.large) return std::round(tokens().windowDialSize * dial.scale); // a window's timer: the design's size (decision 206), grown (209)
    // The longest it's sized for, and never under two digits a side: the ring keeps its size whatever the time.
    std::string shape = formatDuration(std::max({ dial.timeline.duration, dial.sizedFor, Ms{ 600000 } }));
    std::string widest = widestDigits(shape, TextStyle::Display, measure);
    Text time{ widest, TextStyle::Display };
    float w = measure ? measure(time) : estimateTextWidth(time);
    float h = lineHeight(TextStyle::Display) + (dial.label.empty() ? 0 : lineHeight(TextStyle::Caption));
    return std::ceil(std::sqrt(w * w + h * h) + 2 * tokens().dialInset); // the block's corners touch the circle
}

// Natural height of an item. Images fill the slot's square; a ring is
// `ringSide` (its row's height, or the slot's square when alone).
float heightOf(const Item& item, Rect slot, float ringSide, const MeasureText& measure)
{
    const Tokens& t = tokens();
    if (auto* dial = std::get_if<Dial>(&item)) return dialDiameter(*dial, measure);
    if (auto* text = std::get_if<Text>(&item)) // a detail line under it: a caption's height more (decision 079)
        return lineHeight(text->style) + (text->detail.empty() ? 0.0f : lineHeight(detailStyleOf(text->style)));
    if (std::holds_alternative<Image>(item)) return std::min(slot.width, slot.height);
    if (isRing(item)) return ringSide;
    if (auto* steps = std::get_if<Steps>(&item)) return std::round((t.stepDotSize + 2 * t.stepHaloWidth) * steps->scale); // room for the current one's ring
    if (std::holds_alternative<Swatch>(item)) return t.swatchSize;
    if (std::holds_alternative<Switch>(item)) return t.switchSize.y;
    if (std::holds_alternative<Tag>(item)) return t.tagHeight;
    if (auto* button = std::get_if<Button>(&item))
        return button->pill ? std::round(t.pillButtonHeight * (button->scale > 0 ? button->scale : 1.0f)) : button->size > 0 ? button->size : button->primary ? primarySize(*button) : button->large ? t.largeButtonSize
                                                     : button->compact ? t.smallButtonSize
                                                                       : t.buttonSize;
    // A field that reads as a button ("+ Add task", TextInput::icon): iconFieldHeight, a low row (decisions 123, 124).
    if (auto* input = std::get_if<TextInput>(&item)) {
        if (input->focused && input->focusedIcon) return t.smallButtonSize; // the row it adds, written: a row's height (decision 125)
        return input->large ? t.searchInputHeight : input->icon ? t.iconFieldHeight : t.inputHeight;
    }
    if (std::holds_alternative<Divider>(item)) return t.dividerThickness;
    if (std::holds_alternative<Keys>(item)) return t.keyCapHeight;
    if (std::holds_alternative<Segments>(item)) return t.segmentHeight;
    // Seekable bars get a taller row to be easy to click; a bar nobody clicks is just its line.
    if (auto* bar = std::get_if<Progress>(&item)) {
        float height = bar->seekable ? t.progressHitHeight : t.progressHeight;
        return bar->wavy ? std::max(height, waveHeight(bar->seekable)) : height; // room for the wave's swing and its knob (decision 167)
    }
    if (auto* label = std::get_if<TimeLabel>(&item)) return lineHeight(label->style);
    // One line, as slot_layout shows it: words, or a break's bigger note sign. Always room for either, so the row never changes height.
    if (std::holds_alternative<Lyrics>(item)) return std::max(lineHeight(TextStyle::Body), lineHeight(TextStyle::CardTitle));
    if (auto* icon = std::get_if<Icon>(&item); icon && icon->large) return t.largeIconSize;
    return t.iconSize; // Icon, Waveform
}

// Fixed width, or nothing for items that stretch (Text, Progress, Divider, Lyrics).
std::optional<float> fixedWidthOf(const Item& item, float height, const MeasureText& measure)
{
    const Tokens& t = tokens();
    if (auto* bar = std::get_if<Progress>(&item); bar && bar->level && !bar->stretchLevel && !isRing(item)) return t.levelBarWidth; // a volume (decision 180)
    if (std::holds_alternative<Text>(item) || std::holds_alternative<TextInput>(item) || std::holds_alternative<Divider>(item) ||
        std::holds_alternative<Lyrics>(item) || (std::holds_alternative<Progress>(item) && !isRing(item)))
        return std::nullopt;
    if (std::holds_alternative<Image>(item) || isRing(item) || std::holds_alternative<Dial>(item)) return height; // squares
    if (auto* steps = std::get_if<Steps>(&item)) {
        float width = 2 * t.stepHaloWidth; // room for the current one's ring
        for (int i = 0; i < steps->count; ++i) width += stepWidth(*steps, i) + (i > 0 ? t.stepDotGap : 0.0f);
        return std::round(width * steps->scale);
    }
    if (std::holds_alternative<Swatch>(item)) return t.swatchSize;
    if (std::holds_alternative<Switch>(item)) return t.switchSize.x;
    if (auto* keys = std::get_if<Keys>(&item)) return keysWidth(*keys, measure);
    if (auto* segments = std::get_if<Segments>(&item)) return segmentsWidth(*segments, measure);
    if (auto* tag = std::get_if<Tag>(&item)) {
        Text text{ tag->text, TextStyle::Caption };
        return (measure ? measure(text) : estimateTextWidth(text)) + 2 * t.tagPadding;
    }
    if (auto* button = std::get_if<Button>(&item)) {
        if (button->primary) return primarySize(*button);
        if (isChip(*button)) return chipParts(*button, measure).width; // decision 213
        if (button->pill) { // decision 202: its glyph and label, padded
            Text text{ button->label, TextStyle::Body };
            float label = button->label.empty() ? 0.0f : (measure ? measure(text) : estimateTextWidth(text));
            return 2 * t.pillButtonPadding + t.pillGlyphSize + (button->label.empty() ? 0.0f : t.pillGlyphGap + label);
        }
        if (button->round) return t.buttonSize;
        if (button->size > 0) return button->size;
        if (button->label.empty()) return button->large ? t.largeButtonSize : button->compact ? t.smallButtonSize : t.buttonSize;
        Text text{ button->label, button->quiet ? TextStyle::Caption : TextStyle::Body };
        return (measure ? measure(text) : estimateTextWidth(text)) + 2 * t.buttonLabelPadding;
    }
    if (auto* label = std::get_if<TimeLabel>(&item)) {
        if (label->style == TextStyle::Digits && !label->fitted) return t.timeLabelWidth; // a column, so rows of labels line up
        std::string widest = widestDigits(formatDuration(label->timeline.duration), label->style, measure);
        if (label->remaining && !label->countdown) widest = "-" + widest;
        Text text{ widest, label->style };
        return (measure ? measure(text) : estimateTextWidth(text)) + 1; // +1: rounding never trips the "…"
    }
    if (auto* icon = std::get_if<Icon>(&item); icon && icon->large) return t.largeIconSize;
    return t.iconSize; // Icon, Waveform
}

float fontSize(TextStyle style)
{
    const Tokens& t = tokens();
    switch (style) {
    case TextStyle::Title: return t.titleFontSize;
    case TextStyle::Body: return t.bodyFontSize;
    case TextStyle::Caption:
    case TextStyle::Digits: return t.captionFontSize;
    case TextStyle::Display: return t.displayFontSize;
    case TextStyle::Heading: return t.headingFontSize;
    case TextStyle::Result: return t.resultFontSize;
    case TextStyle::ResultDetail: return t.resultDetailFontSize;
    case TextStyle::PageTitle: return t.pageTitleFontSize;
    case TextStyle::Hero: return t.heroFontSize;
    case TextStyle::CardTitle: return t.cardTitleFontSize;
    case TextStyle::Lyric: return t.lyricFontSize;
    case TextStyle::LyricSung: return t.lyricSungFontSize;
    case TextStyle::WindowTitle: return t.windowTitleFontSize;
    case TextStyle::WindowBody: return t.windowBodyFontSize;
    case TextStyle::WindowCaption: return t.windowCaptionFontSize;
    case TextStyle::WindowHero: return t.windowHeroFontSize;
    case TextStyle::WindowDigits: return t.windowDigitsFontSize;
    case TextStyle::WheelValue: return t.wheelValueFontSize;
    case TextStyle::WheelPicked: return t.wheelPickedFontSize;
    }
    return t.bodyFontSize;
}

float estimateTextWidth(const Text& text) { return std::ceil(static_cast<float>(text.value.size()) * fontSize(text.style) * 0.5f); }

} // namespace cup
