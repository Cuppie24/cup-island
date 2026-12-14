#include "platform/nav_pick.h"

#include "platform/element_parts.h"

#include <algorithm>
#include <cmath>

namespace cup::platform {

void NavPick::build(wuc::Compositor const& c, wuc::ContainerVisual const& parent, wuc::Visual const& below)
{
    compositor_ = c;
    shape_ = c.CreateRoundedRectangleGeometry();
    fill_ = c.CreateColorBrush(toUiColor(tokens().tabSelectedColor));
    auto sprite = c.CreateSpriteShape(shape_);
    sprite.FillBrush(fill_);
    visual_ = c.CreateShapeVisual();
    visual_.BorderMode(wuc::CompositionBorderMode::Soft); // antialiased corners (decision 161)
    visual_.Shapes().Append(sprite);
    visual_.IsVisible(false);
    parent.Children().InsertAbove(visual_, below);
}

void NavPick::place(std::optional<Rect> frame, float radius, Ms slide)
{
    if (frame == at_) return; // never re-set what hasn't changed: it would stop a slide (decision 008)
    visual_.IsVisible(frame.has_value());
    if (!frame) {
        at_.reset();
        return;
    }
    Rect to{ std::round(frame->x), std::round(frame->y), frame->width, frame->height };
    shape_.CornerRadius({ radius, radius });
    bool sliding = slide > Ms{ 0 } && at_ && !tokens().reducedMotion;
    // The visual as wide as the wider of the two, so the shape isn't cut while it stretches.
    Rect was = at_.value_or(to);
    visual_.Size({ std::max(was.width, to.width), std::max(was.height, to.height) });
    if (!sliding) {
        visual_.Offset({ to.x, to.y, 0 });
        shape_.Size({ to.width, to.height });
    } else {
        glideFrom(compositor_, visual_, { was.x, was.y, 0 }, { to.x, to.y, 0 }, slide);
        shape_.Size({ to.width, to.height });
        auto size = compositor_.CreateVector2KeyFrameAnimation();
        size.InsertKeyFrame(0.0f, { was.width, was.height });
        const Bezier& ease = tokens().morphEase; // as glideFrom's, so the two keep together
        size.InsertKeyFrame(1.0f, { to.width, to.height }, compositor_.CreateCubicBezierEasingFunction(toFloat2(ease.c1), toFloat2(ease.c2)));
        size.Duration(slide);
        shape_.StartAnimation(L"Size", size);
    }
    at_ = frame;
}

void NavPick::recolour() { fill_.Color(toUiColor(tokens().tabSelectedColor)); }

} // namespace cup::platform
