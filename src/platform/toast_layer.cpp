#include "platform/toast_layer.h"

#include "core/motion.h"
#include "core/tokens.h"
#include "platform/blob_shape.h"
#include "platform/element_parts.h"
#include "platform/text_format.h"

#include <algorithm>

namespace cup::platform {

void ToastLayer::build(wuc::Compositor const& c, GraphicsDevice& device, wuc::ContainerVisual const& parent, wuc::Visual const& below)
{
    compositor_ = c;
    parent_ = parent;
    frame_ = c.CreateContainerVisual();
    frame_.Clip(c.CreateInsetClip()); // the card's edges: below the bottom one, the toast is out of sight
    if (below) parent.Children().InsertAbove(frame_, below);
    else {
        frame_.RelativeSizeAdjustment({ 1, 1 }); // a stack's: its frame's size, which the stack's owner sets
        parent.Children().InsertAtTop(frame_);
    }
    mover_ = c.CreateContainerVisual();
    frame_.Children().InsertAtTop(mover_);
    layer_ = c.CreateContainerVisual();
    layer_.Opacity(0.0f);
    mover_.Children().InsertAtTop(layer_);

    // The pill: the island's raised colour (the theme's), under the toast's text and button,
    // with the menu's faint edge and a shadow (decision 151): on a page of the same dark it stands apart.
    const Tokens& t = tokens();
    shape_ = c.CreateRoundedRectangleGeometry();
    fill_ = c.CreateColorBrush(toUiColor(t.islandHighlightColor));
    edge_ = c.CreateColorBrush(toUiColor(t.trackColor));
    auto pill = c.CreateSpriteShape(shape_);
    pill.FillBrush(fill_);
    pill.StrokeBrush(edge_);
    pill.StrokeThickness(t.dividerThickness);
    // Drawn straight into the tree, as the menu's panel is, so its edge is the shape's own.
    // (In a LayerVisual casting the shadow it came out fuzzy and stepped: decision 170.)
    // Soft: a window's tree is Hard, which leaves rounded corners aliased (decision 161).
    background_ = c.CreateShapeVisual();
    background_.BorderMode(wuc::CompositionBorderMode::Soft);
    background_.Shapes().Append(pill);
    // The hover's tint (decision 210): the pill's shape again, over its fill, clear until lifted.
    Color clear = t.hoverColor;
    clear.a = 0;
    tint_ = c.CreateColorBrush(toUiColor(clear));
    auto tint = c.CreateSpriteShape(shape_);
    tint.FillBrush(tint_);
    background_.Shapes().Append(tint);
    layer_.Children().InsertAtBottom(background_);
    // Its countdown bar (decisions 199, 223), over the pill and under its text and button: the pill's
    // own shape again, seen through a visual only as tall as the bar (a ShapeVisual shows nothing
    // outside its size), so the bar's ends are the pill's curve, drawn smooth. (A geometric clip cut
    // them stepped: it isn't antialiased; the visual's own straight top edge has nothing to step.)
    barShape_ = c.CreateRoundedRectangleGeometry();
    barFill_ = c.CreateColorBrush(toUiColor(t.captionTextColor));
    auto bar = c.CreateSpriteShape(barShape_);
    bar.FillBrush(barFill_);
    barVisual_ = c.CreateShapeVisual();
    barVisual_.BorderMode(wuc::CompositionBorderMode::Soft);
    barVisual_.Shapes().Append(bar);
    layer_.Children().InsertAbove(barVisual_, background_);
    // Its shadow, under it. DropShadow.Mask is Windows 10 1607 (decision 015).
    device_ = &device;
    shadow_ = c.CreateDropShadow();
    applyShadow();
    caster_ = c.CreateSpriteVisual(); // no brush: only its shadow shows
    caster_.Shadow(shadow_);
    layer_.Children().InsertAtBottom(caster_);
    elements_.init(c, device, layer_); // its text and button, above the pill
}

void ToastLayer::remove()
{
    if (parent_ && frame_) parent_.Children().Remove(frame_);
}

void ToastLayer::setShiny()
{
    if (shine_.shape) return;
    const Tokens& t = tokens();
    shine_ = makeShine(compositor_);
    background_.Shapes().Append(shine_.shape); // over the pill's own edge; placed with the next toast
    fadeShine(shine_, liquidShine(t, true), Ms{ 1 });
    elements_.setShiny(true); // its button too
}

void ToastLayer::setFloating()
{
    floating_ = true;
    edge_.Color(toUiColor(tokens().windowFloatEdgeColor));
    applyShadow();
}

void ToastLayer::setLifted(bool on)
{
    if (on == lifted_) return;
    lifted_ = on;
    const Tokens& t = tokens();
    Color tint = t.hoverColor;
    if (!on) tint.a = 0;
    fadeColor(tint_, tint, t.hoverFadeDuration);
    if (t.reducedMotion) return applyShadow();
    auto blur = compositor_.CreateScalarKeyFrameAnimation();
    blur.InsertKeyFrame(1.0f, on ? t.windowFloatHoverShadowBlur : t.windowFloatShadowBlur); // from wherever it is
    blur.Duration(t.hoverFadeDuration);
    shadow_.StartAnimation(L"BlurRadius", blur);
}

void ToastLayer::show(const std::optional<ToastScene>& toast, Ms now)
{
    elements_.apply(toast ? toast->elements : std::vector<Placed>{}, now);
    if (toast) {
        Rect f = snapToPixels(toast->frame); // on the pixels its button and text are on
        // The floating timer never glides: it moves in its frame only as the pane does (the sidebar
        // sliding, decision 206), and stays where it is on screen.
        if (!floating_ && shown_ && placed_ && (placed_->x != f.x || placed_->y != f.y)) glideFrom({ placed_->x - f.x, placed_->y - f.y });
        placed_ = f;
        background_.Offset({ f.x, f.y, 0 });
        background_.Size({ f.width, f.height });
        float half = tokens().dividerThickness / 2; // the edge's stroke inside the frame, not cut by it
        shape_.Offset({ half, half });
        shape_.Size({ std::max(0.0f, f.width - 2 * half), std::max(0.0f, f.height - 2 * half) });
        shape_.CornerRadius({ std::max(0.0f, toast->radius - half), std::max(0.0f, toast->radius - half) });
        placeShine(shine_, { 0, 0, f.width, f.height }, toast->radius);
        layer_.CenterPoint({ f.x + f.width / 2, f.y + f.height / 2, 0 }); // a press shrinks it about its middle
        caster_.Offset({ f.x, f.y, 0 });
        caster_.Size({ f.width, f.height });
        paintShadowMask({ f.width, f.height }, toast->radius);
        placeBar(f, toast->radius, toast->bar);
        runBar(*toast, now);
    }
    if (!toast) barUntil_ = Ms{ -1 }, barHeld_.reset(), placed_.reset(); // the next one's bar starts afresh
    if (!toast) setLifted(false); // gone from under the pointer
    if (toast && !shown_) layer_.Scale({ 1, 1, 1 }); // a press on the last one doesn't carry over
    if (toast) slide_ = toast->slide;
    if (toast.has_value() != shown_) animate(toast.has_value(), slide_); // a new one over a shown one just takes its place
    shown_ = toast.has_value();
}

void ToastLayer::press(bool down)
{
    const Tokens& t = tokens();
    if (down) playScale(compositor_, layer_, t.toastPressScale, t.pressDownDuration, t.pressDownEase);
    else playScale(compositor_, layer_, 1.0f, t.pressReleaseDuration, t.pressReleaseEase);
}

// Where core put it (ToastScene::bar, the toast's coordinates); none: a note's, hidden (decision 204).
// The visual is the bar's strip; the shape in it is the pill inside its edge, moved so it lies where
// the pill does (decision 223).
void ToastLayer::placeBar(Rect f, float radius, Rect bar)
{
    barVisual_.IsVisible(bar.width > 0);
    barVisual_.Offset({ f.x + bar.x, f.y + bar.y, 0 });
    float edge = bar.x; // the pill's edge, which the bar stays inside
    float r = std::max(0.0f, radius - edge);
    barShape_.Offset({ 0, edge - bar.y }); // the pill's top, from the strip's
    barShape_.Size({ bar.width, f.height - 2 * edge });
    barShape_.CornerRadius({ r, r });
    if (bar.width != barLength_ || bar.height != barHeight_) barUntil_ = Ms{ -1 }; // a new length: run again from here
    barLength_ = bar.width;
    barHeight_ = bar.height;
}

// Full when it came, empty when it goes: linear, as time is. Held (the pointer on
// it), it stops where it is, brighter; let go, it runs on from there.
void ToastLayer::runBar(const ToastScene& toast, Ms now)
{
    if (toast.until == barUntil_ && toast.heldLeft == barHeld_) return; // already running (or held) for this
    barUntil_ = toast.until;
    barHeld_ = toast.heldLeft;
    const Tokens& t = tokens();
    bool held = toast.heldLeft.has_value();
    Ms left = held ? *toast.heldLeft : std::max(toast.until - now, Ms{ 0 });
    float whole = static_cast<float>(std::max(toast.duration, Ms{ 1 }).count());
    float from = toast.duration > Ms{ 0 } ? std::clamp(static_cast<float>(left.count()) / whole, 0.0f, 1.0f) : 0.0f;
    fadeColor(barFill_, held ? t.buttonColor : t.captionTextColor, t.toastSlideDuration);
    // The window narrows from the right, not a scale: a scale would squash the curve at its left (decision 223).
    barVisual_.StopAnimation(L"Size");
    barVisual_.Size({ from * barLength_, barHeight_ });
    if (held || left <= Ms{ 0 } || barLength_ <= 0) return;
    auto drain = compositor_.CreateVector2KeyFrameAnimation(); // both ends given (decision 008)
    drain.InsertKeyFrame(0.0f, { from * barLength_, barHeight_ });
    drain.InsertKeyFrame(1.0f, { 0, barHeight_ }, compositor_.CreateLinearEasingFunction());
    drain.Duration(left);
    barVisual_.StartAnimation(L"Size", drain);
}

// Placed where it is now, it starts `by` away (where it was) and glides here: pushed up by a new
// one under it, or down into a gap one above or below it left (decision 208). Both ends given (decision 008).
void ToastLayer::glideFrom(Vec2 by)
{
    const Tokens& t = tokens();
    auto glide = compositor_.CreateVector3KeyFrameAnimation();
    glide.InsertKeyFrame(0.0f, { by.x, by.y, 0.0f });
    glide.InsertKeyFrame(1.0f, { 0.0f, 0.0f, 0.0f }, easingFor(compositor_, settleCurve(t)));
    glide.Duration(std::max(t.toastSlideDuration, Ms{ 1 }));
    mover_.StartAnimation(L"Offset", glide);
}

// In: up from below the card's bottom edge into place, fading in, settling
// just past it (decision 080). Out: back down past it, fading out.
void ToastLayer::animate(bool in, float slide)
{
    const Tokens& t = tokens();
    Ms duration = std::max(t.toastSlideDuration, Ms{ 1 });
    auto ease = easingFor(compositor_, t.morphEase);
    auto settle = in ? easingFor(compositor_, settleCurve(t)) : ease;
    auto opacity = compositor_.CreateScalarKeyFrameAnimation();
    if (in) opacity.InsertKeyFrame(0.0f, 0.0f);
    opacity.InsertKeyFrame(1.0f, in ? 1.0f : 0.0f, ease);
    opacity.Duration(duration);
    auto offset = compositor_.CreateVector3KeyFrameAnimation();
    if (in) offset.InsertKeyFrame(0.0f, { 0.0f, slide, 0.0f });
    offset.InsertKeyFrame(1.0f, { 0.0f, in ? 0.0f : slide, 0.0f }, settle);
    offset.Duration(duration);
    layer_.StartAnimation(L"Opacity", opacity);
    layer_.StartAnimation(L"Offset", offset);
}

// The shadow's mask: opaque where the pill is, its round ends too. Whole pixels (the
// frame is snapped), so the surface maps onto the caster one to one.
void ToastLayer::paintShadowMask(Vec2 size, float radius)
{
    bool same = shadowMask_ && size.x == maskSize_.x && size.y == maskSize_.y && radius == maskRadius_;
    if (same && maskGeneration_ == device_->generation()) return;
    if (!same) {
        shadowMask_ = device_->createSurface(size);
        shadow_.Mask(compositor_.CreateSurfaceBrush(shadowMask_));
    }
    auto paint = [&](ID2D1DeviceContext* dc) {
        dc->FillRoundedRectangle(D2D1_ROUNDED_RECT{ D2D1::RectF(0, 0, size.x, size.y), radius, radius }, brushOf(dc, Color{ 0, 0, 0, 255 }).get());
    };
    // False: the GPU was lost and the device rebuilt (decision 164); once more on the new one.
    if (!device_->draw(shadowMask_, paint)) device_->draw(shadowMask_, paint);
    maskSize_ = size;
    maskRadius_ = radius;
    maskGeneration_ = device_->generation();
}

void ToastLayer::applyShadow()
{
    const Tokens& t = tokens();
    shadow_.BlurRadius(floating_ ? (lifted_ ? t.windowFloatHoverShadowBlur : t.windowFloatShadowBlur) : t.toastShadowBlur);
    shadow_.Offset(toFloat3(t.toastShadowOffset));
    shadow_.Color(toUiColor(t.toastShadowColor));
}

void ToastLayer::refresh(bool coloursOnly)
{
    fadeColor(fill_, tokens().islandHighlightColor);
    fadeColor(edge_, floating_ ? tokens().windowFloatEdgeColor : tokens().trackColor);
    fadeColor(barFill_, barHeld_ ? tokens().buttonColor : tokens().captionTextColor);
    Color tint = tokens().hoverColor;
    if (!lifted_) tint.a = 0;
    fadeColor(tint_, tint);
    fadeShine(shine_, liquidShine(tokens(), true), recolorDuration(tokens()));
    applyShadow(); // a light theme's is fainter; tokens.json may have changed its size
    elements_.refresh(coloursOnly);
}

} // namespace cup::platform
