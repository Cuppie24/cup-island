#include "platform/blob.h"

#include "platform/blob_shape.h"
#include "platform/element_parts.h"
#include "platform/spring_motion.h"

#include <cmath>
#include <algorithm>
#include <string>
#include <utility>

namespace cup::platform {
namespace {

using namespace winrt::Windows::UI::Composition;

// Properties bound to the body's live (animating) size follow every morph
// without app code running per frame (blob_shape.h).
constexpr auto bind = bindToBlob;

// The fill's two ends: the highlight's colour (a drop target, decision 007) on both, or the island's.
Color leftColor(bool highlighted) { return highlighted ? tokens().islandHighlightColor : tokens().islandColor; }
Color rightColor(bool highlighted) { return highlighted ? tokens().islandHighlightColor : tokens().islandSecondColor; }

ShapeFill makeFill(Compositor const& c, Color left, Color right)
{
    ShapeFill f;
    f.leftEar = c.CreateColorBrush(toUiColor(left));
    f.rightEar = c.CreateColorBrush(toUiColor(right));
    f.left = c.CreateColorGradientStop(0.0f, toUiColor(left));
    f.right = c.CreateColorGradientStop(1.0f, toUiColor(right));
    f.gradient = c.CreateLinearGradientBrush(); // relative to the background's bounds: its left edge to its right
    f.gradient.StartPoint({ 0.0f, 0.5f });
    f.gradient.EndPoint({ 1.0f, 0.5f });
    f.gradient.ColorStops().Append(f.left);
    f.gradient.ColorStops().Append(f.right);
    return f;
}

void fade(ShapeFill& f, Color left, Color right, Ms duration)
{
    fadeColor(f.left, left, duration);
    fadeColor(f.leftEar, left, duration);
    fadeColor(f.right, right, duration);
    fadeColor(f.rightEar, right, duration);
}

} // namespace

void Blob::build(wuc::Compositor const& c, GraphicsDevice& device, wuc::ContainerVisual const& parent, Vec2 size, Vec2 offset)
{
    compositor_ = c;
    device_ = &device;
    size_ = size;
    offset_ = offset;

    body_ = c.CreateShapeVisual();
    body_.BorderMode(CompositionBorderMode::Soft); // smooth fallback fill, glow and rim (decision 133)
    body_.Size(toFloat2(size));
    body_.Offset(toFloat3(offset));
    drag_ = c.CreatePropertySet();
    drag_.InsertVector2(L"Centre", { offset.x + size.x / 2, offset.y + size.y / 2 });

    // Press-scale pivots on the middle of the top edge, so the shape stays
    // glued to the screen edge while its sides and bottom squash in.
    shape_ = c.CreatePropertySet();
    shape_.InsertScalar(L"MaxRadius", tokens().maxCornerRadius);
    shape_.InsertScalar(L"FlareRadius", tokens().flareRadius);
    shape_.InsertScalar(L"Attached", 1.0f); // hanging from the screen edge: a straight top
    shape_.InsertScalar(L"Up", 0.0f);       // 1: standing on a window's top edge, its flat side and flares its bottom (decision 181)
    shape_.InsertScalar(L"LeftEar", 1.0f);  // per side: 0 when flush with the screen's edge (decision 026)
    shape_.InsertScalar(L"RightEar", 1.0f);
    shape_.InsertScalar(L"Overlap", 1.0f);  // ears reach this far into the body: 0 as glass (blob_shape.cpp)
    shape_.InsertScalar(L"RimInset", 0.0f); // half the glass rim's width (decision 089)
    shape_.InsertScalar(L"GlowHeight", tokens().glassGlowHeight); // the glow's reach (decision 090)
    bind(c, body_, L"CenterPoint", L"Vector3(pill.Size.X / 2, 0, 0)", body_, shape_);

    buildShadow(c, parent);
    // Paint the curve once. Two opaque fills turn a half-covered edge pixel
    // into 75% coverage. The twin already supplies the fill even without glass.
    auto surface = outline_ ? outline_ : body_;
    fill_ = makeFill(c, fillColor(leftColor(false)), fillColor(rightColor(false)));
    auto background = addBackground(c, surface, shape_, fill_.gradient);
    addEars(c, surface, shape_, fill_.leftEar, fill_.rightEar, outline_ ? L"1" : L"shape.Overlap");
    buildGlow(c, background); // over the fill: the cover's colour from the bottom edge (decision 090)
    buildRim(c);

    // White belongs to the thin handle only. Keep the underlying gradient
    // and glass intact, even if a recolour interrupts a collapse.
    auto line = c.CreateShapeVisual();
    shape_.InsertScalar(L"LineWhite", 0.0f);
    shape_.InsertVector2(L"LineLimit", toFloat2(tokens().handleHoverSize));
    bind(c, line, L"Size", L"pill.Size", body_, shape_);
    // Gate on live size as well as time: a reversal can start on any frame.
    bind(c, line, L"Opacity",
         L"shape.LineWhite * Clamp(3 - 2 * Max(pill.Size.X / Max(1, shape.LineLimit.X), "
         L"pill.Size.Y / Max(1, shape.LineLimit.Y)), 0, 1)", body_, shape_);
    addBackground(c, line, shape_, c.CreateColorBrush(toUiColor(Color{ 255, 255, 255 })));
    body_.Children().InsertAtTop(line);

    // Content lives in a container clipped to the shape's live size, so new
    // content fading in during a grow morph never shows outside it.
    content_ = c.CreateContainerVisual();
    bind(c, content_, L"Size", L"pill.Size", body_, shape_);
    content_.Clip(c.CreateInsetClip());
    body_.Children().InsertAtTop(content_);
    badges_.build(c, body_, content_); // dots over the content (decision 038)
    accentBadges_.build(c, body_, content_, true); // ...and an update's, in the accent (decision 152)
    toast_.build(c, device, body_, content_); // a toast floats over the content too (decision 071)
    bind(c, toast_.frame(), L"Size", L"pill.Size", body_, shape_); // clipped to the card, like the content
    // Keep the clip on the shell. Centre the compact layout inside it on
    // every compositor frame, fitting both ends during the inward overshoot.
    compactLayout_ = c.CreateContainerVisual();
    auto& layout = compactLayout_;
    content_.Children().InsertAtTop(layout);
    shape_.InsertScalar(L"CompactWidth", 0.0f);
    bind(c, layout, L"Offset", L"Vector3(shape.CompactWidth > 0 ? (pill.Size.X - shape.CompactWidth) / 2 : 0, 0, 0)", body_, shape_);
    bind(c, layout, L"CenterPoint", L"Vector3(shape.CompactWidth / 2, pill.Size.Y / 2, 0)", body_, shape_);
    const std::wstring fit = L"Min(1, Max(0, pill.Size.X) / Max(1, shape.CompactWidth))";
    bind(c, layout, L"Scale", L"Vector3(" + fit + L", " + fit + L", 1)", body_, shape_);
    layout_ = c.CreateContainerVisual();
    compactLayout_.Children().InsertAtTop(layout_);
    elements_.init(c, device, layout_);
    elements_.setShiny(true); // filled controls shine on liquid glass (decision 165)
    toast_.setShiny();

    topGlow_.build(c, body_, shape_, content_, snapshot_); // the top band's glow, cut by the shadow's snapshot (decision 108)
    parent.Children().InsertAtTop(body_);

    // Attached last, so the initial Size/Offset above don't animate.
    refreshAnimations(false);
}

void Blob::switchContentLayer(bool expanded)
{
    // The card stays centred in the live clip at its own layout width.
    // Only the compact row inherits the pill's fit and rebound transform.
    layout_ = compositor_.CreateContainerVisual();
    if (expanded) {
        layout_.RelativeOffsetAdjustment({ 0.5f, 0, 0 });
        content_.Children().InsertAtTop(layout_);
    } else {
        compactLayout_.Children().InsertAtTop(layout_);
    }
    elements_.crossfadeTo(layout_);
}

void Blob::refreshAnimations(bool coloursOnly)
{
    const Tokens& t = tokens();
    implicit_ = springMorph(compositor_, motion_); // tokens.json may have changed the spring
    built_ = motion_;
    body_.ImplicitAnimations(implicit_);
    if (shadow_ && !handle_) {
        shadow_.BlurRadius(t.shadowBlur);
        shadow_.Offset(toFloat3(t.shadowOffset));
    }
    shape_.InsertVector2(L"LineLimit", { std::max(t.handleSize.x, t.handleHoverSize.x), std::max(t.handleSize.y, t.handleHoverSize.y) });
    shape_.InsertScalar(L"MaxRadius", t.maxCornerRadius);
    shape_.InsertScalar(L"FlareRadius", t.flareRadius);
    shape_.InsertScalar(L"GlowHeight", glowNow().height); // going out, the reach it has (decision 173)

    // Colours are tokens too, and every one fades, so a cover's colours or a
    // new theme ease in (decision 051): the fill, the shadow, the marks. Glass
    // on or off fades the same way (decision 089).
    applyGlass(recolorDuration(t)); // first: whether the blur is evened out sets the fill's strength
    fadeFill(recolorDuration(t));
    fadeGlow(recolorDuration(t));
    if (shadow_ && !handle_) fadeColor(shadow_, t.glass ? t.glassShadowColor : t.shadowColor);
    if (selectedTab_.brush) fadeColor(selectedTab_.brush, t.tabSelectedColor); // behind the shown page's icon (decision 165)
    if (hovered_.brush) fadeColor(hovered_.brush, t.hoverColor);
    if (focusRing_.brush) fadeColor(focusRing_.brush, t.focusRingColor);
    badges_.recolor();
    accentBadges_.recolor();
    topGlow_.recolor();
    toast_.refresh(coloursOnly);
    elements_.refresh(coloursOnly);
}

void Blob::place(Vec2 size, Vec2 offset, const Motion& motion)
{
    // At rest on whole pixels, so content inside isn't drawn between pixels
    // (blurry text). Rounded before the comparison below, so an unchanged
    // position still isn't re-set (decision 008).
    offset = { std::round(offset.x), std::round(offset.y) };
    // Only touch geometry on a real change: re-setting a property restarts
    // its implicit animation, which would stall a morph in flight. While
    // following, Offset belongs to the cursor expression; it lands later.
    motion_ = towardSize(motion, size);
    bool resize = size != size_, move = offset != offset_ && !following_;
    if ((resize || move) && motion_ != built_) {
        // Each morph has its own timing (decision 080): the implicit
        // animations are swapped before the change starts one. One already
        // running carries on; the new one starts from where it got to.
        implicit_ = springMorph(compositor_, motion_);
        built_ = motion_;
        body_.ImplicitAnimations(implicit_);
    }
    if (resize) body_.Size(toFloat2(size));
    if (move) body_.Offset(toFloat3(offset));
    size_ = size;
    offset_ = offset;
}

void Blob::setHighlighted(bool on)
{
    if (on == highlighted_) return;
    highlighted_ = on;
    fadeFill(tokens().hoverFadeDuration);
}

Color Blob::fillColor(Color color) const
{
    // The twin's layer handles transparency. Without snapshot support the
    // body has to apply it directly to the brushes (decision 089).
    return outline_ ? color : islandFill(tokens(), color);
}

void Blob::fadeFill(Ms duration)
{
    fade(fill_, fillColor(leftColor(highlighted_)), fillColor(rightColor(highlighted_)), duration);
}

// The shown page's line: grey like the row's buttons at rest, brighter than the dots (decision 109).
void Blob::setSelectedTab(std::optional<Rect> tab, float cornerRadius) { showMark(selectedTab_, tab, cornerRadius, tokens().tabSelectedColor, true); }


void Blob::setHovered(std::optional<Rect> area, float cornerRadius) { showMark(hovered_, area, cornerRadius, tokens().hoverColor, false); }

void Blob::setFocusRing(std::optional<Rect> area, float cornerRadius)
{
    Ring& ring = focusRing_;
    if (!ring.visual) {
        ring.shape = compositor_.CreateRoundedRectangleGeometry();
        ring.stroke = compositor_.CreateSpriteShape(ring.shape);
        ring.brush = compositor_.CreateColorBrush(toUiColor(tokens().focusRingColor)); // refreshAnimations() fades it
        ring.stroke.StrokeBrush(ring.brush);
        ring.visual = compositor_.CreateShapeVisual();
        ring.visual.Shapes().Append(ring.stroke);
        ring.visual.Opacity(0.0f);
        // Above the content, which adds its visuals at the top of content_ as
        // they come: a sibling over it stays over them all.
        body_.Children().InsertAbove(ring.visual, content_);
    }
    float width = tokens().focusRingWidth;
    ring.stroke.StrokeThickness(width);
    if (area == ring.at && cornerRadius == ring.radius) return;
    ring.at = area;
    ring.radius = cornerRadius;
    if (!area) {
        fadeTo(compositor_, ring.visual, 0.0f, tokens().hoverFadeDuration);
        return;
    }
    // A stroke is centred on its outline: inset by half its width, it's drawn
    // inside the frame and never clipped by the card's edge or a neighbour.
    float half = width / 2;
    ring.visual.Size({ area->width, area->height });
    ring.visual.Offset({ area->x, area->y, 0 });
    ring.shape.Offset({ half, half });
    ring.shape.Size({ std::max(0.0f, area->width - width), std::max(0.0f, area->height - width) });
    ring.shape.CornerRadius({ std::max(0.0f, cornerRadius - half), std::max(0.0f, cornerRadius - half) });
    // It moves at once, like hover, and only fades: no glide to hand off (decision 008).
    fadeTo(compositor_, ring.visual, 1.0f, tokens().hoverFadeDuration);
}

void Blob::showMark(Mark& mark, std::optional<Rect> at, float cornerRadius, const Color& color, bool slide)
{
    if (at == mark.at) return;
    std::optional<Rect> from = std::exchange(mark.at, at);
    if (!mark.visual) {
        mark.shape = compositor_.CreateRoundedRectangleGeometry();
        auto fill = compositor_.CreateSpriteShape(mark.shape);
        mark.brush = compositor_.CreateColorBrush(toUiColor(color)); // refreshAnimations() fades it
        fill.FillBrush(mark.brush);
        mark.visual = compositor_.CreateShapeVisual();
        mark.visual.Shapes().Append(fill);
        mark.visual.Opacity(0.0f);
        content_.Children().InsertAtBottom(mark.visual); // under the content it marks
    }
    if (!at) {
        fadeTo(compositor_, mark.visual, 0.0f, tokens().hoverFadeDuration);
        return;
    }
    at = snapToPixels(*at); // on the pixels the content it marks is on (decision 071)
    mark.visual.Size({ at->width, at->height });
    mark.shape.Size({ at->width, at->height });
    mark.shape.CornerRadius({ cornerRadius, cornerRadius });
    mark.visual.Offset({ at->x, at->y, 0 });
    if (slide && from) {
        // Glide from the old page to the new one: the one motion that says
        // "switched". Both ends explicit (decision 008). Its length too: a
        // line where a dot was is wider (decision 109).
        auto curve = easingFor(compositor_, settleCurve(tokens())); // just past, and back (decision 080)
        auto anim = compositor_.CreateVector3KeyFrameAnimation();
        anim.InsertKeyFrame(0.0f, { from->x, from->y, 0 });
        anim.InsertKeyFrame(1.0f, { at->x, at->y, 0 }, curve);
        anim.Duration(tokens().morphDuration);
        mark.visual.StartAnimation(L"Offset", anim);
        if (from->width != at->width || from->height != at->height) {
            auto size = compositor_.CreateVector2KeyFrameAnimation();
            size.InsertKeyFrame(0.0f, { from->width, from->height });
            size.InsertKeyFrame(1.0f, { at->width, at->height }, curve);
            size.Duration(tokens().morphDuration);
            mark.visual.StartAnimation(L"Size", size);
            mark.shape.StartAnimation(L"Size", size);
        }
    }
    fadeTo(compositor_, mark.visual, 1.0f, tokens().hoverFadeDuration);
}

void Blob::pressDown()
{
    const Tokens& t = tokens();
    playScale(t.pressScale, t.pressDownDuration, t.pressDownEase);
}

void Blob::pressRelease()
{
    const Tokens& t = tokens();
    playScale(1.0f, t.pressReleaseDuration, t.pressReleaseEase);
}

void Blob::pulse()
{
    const Tokens& t = tokens();
    body_.StartAnimation(L"Scale", pulseScale(compositor_, t.alertPulseScale, { t.alertPulseDuration, t.morphGrowBounce, t.morphSpringSettle }));
}

void Blob::playScale(float scale, Ms duration, Bezier curve)
{
    auto anim = compositor_.CreateVector3KeyFrameAnimation();
    anim.InsertKeyFrame(1.0f, { scale, scale, 1.0f }, easingFor(compositor_, curve));
    anim.Duration(duration);
    body_.StartAnimation(L"Scale", anim); // replaces whatever was animating Scale
}

} // namespace cup::platform
