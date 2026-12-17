// Blob's motion off the screen edge and back: the dragged bubble, the lifted
// island (decision 026), and their flared corners folding (decision 025).
// Composition hand-offs here follow decision 008.

#include "platform/blob.h"

#include "platform/blob_shape.h"
#include "platform/spring_motion.h"

#include <algorithm>

namespace cup::platform {

void Blob::follow(std::optional<Vec2> centre, Vec2 fling)
{
    if (!centre) return land(fling);
    centre_ = *centre;
    lifted_ = false;
    drag_.InsertVector2(L"Centre", toFloat2(*centre));
    if (!following_) startFollowing(L"Vector3(drag.Centre.X - pill.Size.X / 2, drag.Centre.Y - pill.Size.Y / 2, 0)");
}

void Blob::lift(const Scene& scene, Vec2 fling)
{
    if (!scene.lifted) return land(fling);
    const Tokens& t = tokens();
    centre_ = { scene.offset.x + scene.size.x / 2, offset_.y };
    lifted_ = true;
    // Keep both targets live. Moving back across the threshold during the
    // catch-up reverses the blend from its current value, without a jump.
    Vec2 target{ centre_.x, scene.resistedTop };
    if (!following_ || t.reducedMotion || t.liftFollowDuration <= Ms{ 0 }) {
        drag_.InsertVector2(L"Centre", toFloat2(target));
        drag_.InsertScalar(L"FreeY", scene.freeTop);
    } else {
        // Retarget from the live compositor value, including between mouse
        // messages. Stationary axes finish without a timer or another event.
        auto ease = compositor_.CreateCubicBezierEasingFunction({ 0, 0 }, { 0.35f, 1 });
        if (target != followTarget_) {
            auto follow = compositor_.CreateVector2KeyFrameAnimation();
            follow.InsertKeyFrame(1, toFloat2(target), ease);
            follow.Duration(t.liftFollowDuration);
            drag_.StartAnimation(L"Centre", follow);
        }
        if (scene.freeTop != freeTarget_) {
            auto follow = compositor_.CreateScalarKeyFrameAnimation();
            follow.InsertKeyFrame(1, scene.freeTop, ease);
            follow.Duration(t.liftFollowDuration);
            drag_.StartAnimation(L"FreeY", follow);
        }
    }
    followTarget_ = target;
    freeTarget_ = scene.freeTop;
    // Fold the notch corners as the pill yields, before the cursor catches it.
    float stretch = std::max(t.liftDetach / 3, 1.0f);
    drag_.InsertScalar(L"HalfWidth", scene.size.x / 2);
    drag_.InsertScalar(L"Contact", floating_ ? 0.0f : std::max(0.0f, 1 - 4 * scene.resistedTop / stretch));
    if (!following_) {
        drag_.InsertScalar(L"Blend", 0);
        startFollowing(L"Vector3(drag.Centre.X - pill.Size.X / 2, drag.Centre.Y + (drag.FreeY - drag.Centre.Y) * drag.Blend, 0)");
        auto contact = compositor_.CreateExpressionAnimation(L"drag.Contact * (1 - drag.Blend)");
        contact.SetReferenceParameter(L"drag", drag_);
        shape_.StartAnimation(L"Attached", contact);
    }
    if (scene.detached == detached_) return;
    detached_ = scene.detached;
    auto settle = compositor_.CreateScalarKeyFrameAnimation();
    settle.InsertKeyFrame(1.0f, detached_ ? 1.0f : 0.0f, easingFor(compositor_, t.morphEase));
    settle.Duration(std::max(Ms{ 1 }, t.reducedMotion ? t.reducedMotionDuration : t.liftCatchDuration));
    drag_.StartAnimation(L"Blend", settle);
}

void Blob::startFollowing(std::wstring const& expression)
{
    following_ = true;
    auto anim = compositor_.CreateExpressionAnimation(expression);
    anim.SetReferenceParameter(L"pill", body_);
    anim.SetReferenceParameter(L"drag", drag_);
    body_.StartAnimation(L"Offset", anim);
    if (!lifted_) setAttached(false); // off the screen edge: round, no ears (decision 025)
}

void Blob::land(Vec2 fling)
{
    if (!following_) return;
    // Let go: spring from where it was dropped to where it belongs, carrying
    // on a little the way it was thrown (decision 080). An explicit
    // animation with both ends, because stopping the cursor expression and
    // setting Offset left it stuck at the drop point on a real build (decision 008).
    following_ = false;
    Vec2 from = lifted_ ? Vec2{ centre_.x - size_.x / 2, centre_.y } : Vec2{ centre_.x - size_.x / 2, centre_.y - size_.y / 2 };
    body_.ImplicitAnimations(nullptr); // so setting the resting value below doesn't start a morph of its own
    body_.Offset(toFloat3(offset_));
    body_.ImplicitAnimations(implicit_);
    body_.StartAnimation(L"Offset", springOffset(compositor_, from, offset_, motion_, fling, lifted_ ? drag_ : nullptr)); // replaces the cursor expression
    setAttached(!floating_, motion_.curve == MorphCurve::Smooth);
    detached_ = false;
    lifted_ = false;
}

void Blob::setAttached(bool on, bool styleChange)
{
    // Position and corner rounding move together for the whole transition.
    // The flares derive from this same animated value (blob_shape.h).
    const Tokens& t = tokens();
    Ms duration = t.reducedMotion ? t.reducedMotionDuration : t.morphDuration;
    if (lifted_ && !following_) duration = motion_.duration;
    Bezier ease = styleChange ? Bezier{ { 1.0f / 3, 0 }, { 2.0f / 3, 1 } } : t.morphEase;
    auto anim = compositor_.CreateScalarKeyFrameAnimation();
    anim.InsertKeyFrame(1.0f, on ? 1.0f : 0.0f, easingFor(compositor_, ease));
    anim.Duration(std::max(duration, Ms{ 1 }));
    shape_.StartAnimation(L"Attached", anim);
}

void Blob::setFloating(const Scene& scene, const Motion& motion)
{
    if (handle_ != scene.handle || handleHovered_ != scene.handleHovered) {
        handle_ = scene.handle;
        handleHovered_ = scene.handleHovered;
        fadeFill(motion.duration);
    }
    if (scene.floating == floating_ && scene.floatingDesktop == floatingDesktop_) return;
    floating_ = scene.floating;
    floatingDesktop_ = scene.floatingDesktop;
    // A detached pill stays round until landing.
    if (!following_) setAttached(!floating_, motion.curve != MorphCurve::Spring);
    fadeGlow(motion.duration);
}

void Blob::setStanding(bool on)
{
    if (on == standing_) return;
    standing_ = on;
    shape_.InsertScalar(L"Up", on ? 1.0f : 0.0f);
}

void Blob::setEars(bool left, bool right)
{
    // Flush with the screen's edge, that side's ear would hang off the
    // monitor: it folds into the body there (decision 026).
    auto fold = [&](const wchar_t* property, bool on, bool& current) {
        if (on == current) return;
        current = on;
        auto anim = compositor_.CreateScalarKeyFrameAnimation();
        anim.InsertKeyFrame(1.0f, on ? 1.0f : 0.0f, easingFor(compositor_, tokens().morphEase));
        anim.Duration(tokens().morphDuration);
        shape_.StartAnimation(property, anim);
    };
    fold(L"LeftEar", left, leftEar_);
    fold(L"RightEar", right, rightEar_);
}

} // namespace cup::platform
