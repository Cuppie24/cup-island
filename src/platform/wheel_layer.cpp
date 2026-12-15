#include "platform/wheel_layer.h"

#include "core/geometry.h"
#include "core/tokens.h"
#include "platform/blob_shape.h"
#include "platform/element_painting.h"
#include "platform/element_parts.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace cup::platform {
namespace {

std::wstring number(float v) { return std::to_wstring(v); }

// Its options, at rest, sit this far down the panel: the picked one's middle on the band's.
float columnY(const WheelScene& w)
{
    float middle = w.band.y - w.frame.y + w.band.height / 2;
    return std::round(middle - (static_cast<float>(w.picked) * w.rowHeight + w.rowHeight / 2));
}

// An option's frame in the column: a band's height, on its row's middle, the band's width.
Rect optionFrame(const WheelScene& w, std::size_t i)
{
    float top = static_cast<float>(i) * w.rowHeight + w.rowHeight / 2 - w.band.height / 2;
    return { w.band.x - w.frame.x, std::round(top), w.band.width, w.band.height };
}

bool sameShape(const WheelScene& a, const WheelScene& b)
{
    return a.actionId == b.actionId && a.options == b.options && a.unit == b.unit && a.scale == b.scale && a.rowHeight == b.rowHeight &&
           a.band.width == b.band.width && a.band.height == b.band.height && a.frame.width == b.frame.width && a.frame.height == b.frame.height;
}

} // namespace

void WheelLayer::build(wuc::Compositor const& c, GraphicsDevice& device, wuc::ContainerVisual const& root)
{
    compositor_ = c;
    device_ = &device;
    const Tokens& t = tokens();
    layer_ = c.CreateContainerVisual();
    layer_.Opacity(0.0f);
    root.Children().InsertAtTop(layer_); // over the page, the toasts and the floating timer
    shapes_ = c.CreateShapeVisual();
    layer_.Children().InsertAtBottom(shapes_);
    // A menu's raised colour and faint edge (decision 142): it stands apart from the page under it.
    panel_ = c.CreateRoundedRectangleGeometry();
    fill_ = c.CreateColorBrush(toUiColor(t.islandHighlightColor));
    edge_ = c.CreateColorBrush(toUiColor(t.trackColor));
    auto panel = c.CreateSpriteShape(panel_);
    panel.FillBrush(fill_);
    panel.StrokeBrush(edge_);
    panel.StrokeThickness(t.dividerThickness);
    shapes_.Shapes().Append(panel);
    band_ = c.CreateRoundedRectangleGeometry();
    bandFill_ = c.CreateColorBrush(toUiColor(t.buttonHoverColor));
    auto band = c.CreateSpriteShape(band_);
    band.FillBrush(bandFill_);
    shapes_.Shapes().Append(band);
    window_ = c.CreateContainerVisual();
    window_.Clip(c.CreateInsetClip());
    layer_.Children().InsertAtTop(window_);
    column_ = c.CreateContainerVisual();
    window_.Children().InsertAtTop(column_);
    unit_ = c.CreateSpriteVisual();
    layer_.Children().InsertAtTop(unit_);
}

void WheelLayer::rebuild(const WheelScene& w)
{
    const Tokens& t = tokens();
    column_.Children().RemoveAll();
    options_.clear();
    float middle = w.band.y - w.frame.y + w.band.height / 2;
    for (std::size_t i = 0; i < w.options.size(); ++i) {
        Rect f = optionFrame(w, i);
        Option o;
        o.quietSurface = device_->createSurface({ f.width, f.height });
        o.sharpSurface = device_->createSurface({ f.width, f.height });
        o.quiet = compositor_.CreateSpriteVisual();
        o.sharp = compositor_.CreateSpriteVisual();
        for (auto [sprite, surface] : { std::pair{ o.quiet, o.quietSurface }, std::pair{ o.sharp, o.sharpSurface } }) {
            sprite.Brush(compositor_.CreateSurfaceBrush(surface));
            sprite.Size({ f.width, f.height });
            sprite.Offset({ f.x, f.y, 0 });
            column_.Children().InsertAtTop(sprite);
        }
        // How far its middle is from the band's, in rows, as the column glides: the band's size
        // at none, the others' from one row out, quieter the farther it is (the board's 0.5, then 0.22).
        std::wstring distance = L"(Abs(col.Offset.Y + " + number(static_cast<float>(i) * w.rowHeight + w.rowHeight / 2) + L" - " + number(middle) +
                                L") / " + number(std::max(1.0f, w.rowHeight)) + L")";
        auto sharp = compositor_.CreateExpressionAnimation(L"Clamp(1 - " + distance + L", 0, 1)");
        sharp.SetReferenceParameter(L"col", column_);
        o.sharp.StartAnimation(L"Opacity", sharp);
        auto quiet = compositor_.CreateExpressionAnimation(L"Clamp(" + distance + L", 0, 1) * Clamp(0.78 - 0.28 * " + distance + L", 0.08, 0.5)");
        quiet.SetReferenceParameter(L"col", column_);
        o.quiet.StartAnimation(L"Opacity", quiet);
        options_.push_back(o);
    }
    // The unit at the band's right, in from its end as a row's text is.
    float inset = std::round(t.chipPadding * w.scale);
    unitSurface_ = device_->createSurface({ std::max(1.0f, w.band.width - inset), w.band.height });
    unit_.Brush(compositor_.CreateSurfaceBrush(unitSurface_));
    unit_.Size({ std::max(1.0f, w.band.width - inset), w.band.height });
    unit_.Offset({ w.band.x - w.frame.x, w.band.y - w.frame.y, 0 });
    built_ = w;
    generation_ = device_->generation();
    paint();
}

void WheelLayer::paint()
{
    if (!built_) return;
    const WheelScene& w = *built_;
    IDWriteFactory* dw = device_->dwrite();
    for (std::size_t i = 0; i < options_.size() && i < w.options.size(); ++i) {
        Rect f = optionFrame(w, i);
        Text quiet{ .value = w.options[i], .style = TextStyle::WheelValue, .centred = true, .scale = w.scale };
        Text sharp{ .value = w.options[i], .style = TextStyle::WheelPicked, .centred = true, .scale = w.scale };
        device_->draw(options_[i].quietSurface, [&](ID2D1DeviceContext* dc) { paintText(dc, dw, quiet, { f.width, f.height }); }, false, /* windowText */ true);
        device_->draw(options_[i].sharpSurface, [&](ID2D1DeviceContext* dc) { paintText(dc, dw, sharp, { f.width, f.height }); }, /* bigText */ true, true);
    }
    Text unit{ .value = w.unit, .style = TextStyle::WindowCaption, .alignEnd = true, .scale = w.scale };
    auto size = unitSurface_.Size();
    device_->draw(unitSurface_, [&](ID2D1DeviceContext* dc) { paintText(dc, dw, unit, { size.Width, size.Height }); }, false, true); // a window's (decision 218)
}

void WheelLayer::open(const WheelScene& w)
{
    const Tokens& t = tokens();
    shown_ = true;
    layer_.CenterPoint({ w.from.x - w.frame.x, w.from.y - w.frame.y, 0 });
    Ms duration = std::max(t.wheelOpenDuration, Ms{ 1 });
    auto ease = easingFor(compositor_, t.morphEase);
    auto opacity = compositor_.CreateScalarKeyFrameAnimation();
    opacity.InsertExpressionKeyFrame(0.0f, L"this.StartingValue");
    opacity.InsertKeyFrame(1.0f, 1.0f, ease);
    opacity.Duration(duration);
    auto scale = compositor_.CreateVector3KeyFrameAnimation();
    scale.InsertKeyFrame(0.0f, { t.contentArriveScale, t.contentArriveScale, 1.0f });
    scale.InsertKeyFrame(1.0f, { 1.0f, 1.0f, 1.0f }, ease);
    scale.Duration(duration);
    if (t.reducedMotion) {
        layer_.Opacity(1.0f);
        layer_.Scale({ 1.0f, 1.0f, 1.0f });
        return;
    }
    layer_.StartAnimation(L"Opacity", opacity);
    layer_.StartAnimation(L"Scale", scale);
}

void WheelLayer::close()
{
    const Tokens& t = tokens();
    shown_ = false;
    if (t.reducedMotion) {
        layer_.Opacity(0.0f);
        return;
    }
    Ms duration = std::max(t.wheelCloseDuration, Ms{ 1 });
    auto ease = easingFor(compositor_, t.morphEase);
    auto opacity = compositor_.CreateScalarKeyFrameAnimation();
    opacity.InsertExpressionKeyFrame(0.0f, L"this.StartingValue");
    opacity.InsertKeyFrame(1.0f, 0.0f, ease);
    opacity.Duration(duration);
    auto scale = compositor_.CreateVector3KeyFrameAnimation();
    scale.InsertExpressionKeyFrame(0.0f, L"this.StartingValue");
    scale.InsertKeyFrame(1.0f, { t.contentArriveScale, t.contentArriveScale, 1.0f }, ease);
    scale.Duration(duration);
    layer_.StartAnimation(L"Opacity", opacity);
    layer_.StartAnimation(L"Scale", scale);
}

void WheelLayer::show(const std::optional<WheelScene>& wheel, Ms)
{
    if (!wheel) {
        if (shown_) close(); // shrinks back into its chip; what it set stays
        return;
    }
    const Tokens& t = tokens();
    const WheelScene& w = *wheel;
    bool fresh = !shown_ || !built_ || built_->actionId != w.actionId;
    if (!built_ || !sameShape(*built_, w)) rebuild(w);
    else if (device_->generation() != generation_) { // a GPU reset: every surface lost its pixels
        generation_ = device_->generation();
        paint();
    }
    Rect f = snapToPixels(w.frame);
    layer_.Offset({ f.x, f.y, 0 });
    layer_.Size({ f.width, f.height });
    shapes_.Size({ f.width, f.height });
    window_.Size({ f.width, f.height });
    float half = t.dividerThickness / 2; // the edge's stroke inside the frame
    panel_.Offset({ half, half });
    panel_.Size({ std::max(0.0f, f.width - 2 * half), std::max(0.0f, f.height - 2 * half) });
    panel_.CornerRadius({ w.radius, w.radius });
    float bandRadius = std::max(0.0f, w.radius - (w.band.x - w.frame.x)); // nested in the panel's corners (decision 006)
    band_.Offset({ w.band.x - w.frame.x, w.band.y - w.frame.y });
    band_.Size({ w.band.width, w.band.height });
    band_.CornerRadius({ bandRadius, bandRadius });
    // The column: put at its option at once when it opens, glided there as it turns.
    float y = columnY(w);
    if (fresh || t.reducedMotion) {
        column_.ImplicitAnimations(nullptr);
        column_.StopAnimation(L"Offset");
        column_.Offset({ 0, y, 0 });
    } else if (column_.Offset().y != y) {
        if (!glide_) {
            auto offset = compositor_.CreateVector3KeyFrameAnimation();
            offset.InsertExpressionKeyFrame(1.0f, L"this.FinalValue", easingFor(compositor_, t.morphEase));
            offset.Duration(std::max(t.wheelScrollDuration, Ms{ 1 }));
            offset.Target(L"Offset");
            glide_ = compositor_.CreateImplicitAnimationCollection();
            glide_.Insert(L"Offset", offset);
        }
        column_.ImplicitAnimations(glide_);
        column_.Offset({ 0, y, 0 }); // from wherever a glide under way has it: quick turns carry on smoothly
    }
    if (fresh) open(w);
}

void WheelLayer::refresh(bool coloursOnly)
{
    const Tokens& t = tokens();
    fadeColor(fill_, t.islandHighlightColor);
    fadeColor(edge_, t.trackColor);
    fadeColor(bandFill_, t.buttonHoverColor);
    glide_ = nullptr; // its duration may have changed
    if (coloursOnly) paint(); // the words' colours: drawn again in place
    else built_.reset();      // sizes too: built again at the next show
}

} // namespace cup::platform
