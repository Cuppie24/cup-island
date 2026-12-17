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
    // Only Blend animates here. The scene has already filtered the cursor.
    drag_.InsertVector2(L"Centre", { centre_.x, scene.resistedTop });
    drag_.InsertScalar(L"FreeY", scene.freeTop);
    // Fold the notch corners as the pill yields, before the cursor catches it.
    float stretch = std::max(t.liftDetach / 3, 1.0f);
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

void Blob::setAttached(bool on, bool styleChange, Ms duration)
{
    // Position and corner rounding move together for the whole transition.
    // The flares derive from this same animated value (blob_shape.h).
    const Tokens& t = tokens();
    if (t.reducedMotion) duration = t.reducedMotionDuration;
    if (lifted_ && !following_) duration = motion_.duration;
    Bezier ease = styleChange ? Bezier{ { 1.0f / 3, 0 }, { 2.0f / 3, 1 } } : t.morphEase;
    auto anim = compositor_.CreateScalarKeyFrameAnimation();
    anim.InsertKeyFrame(1.0f, on ? 1.0f : 0.0f, easingFor(compositor_, ease));
    anim.Duration(std::max(duration, Ms{ 1 }));
    shape_.StartAnimation(L"Attached", anim);
}

void Blob::setFloating(const Scene& scene, const Motion& motion)
{
    bool handleChanged = handle_ != scene.handle;
    if (handleChanged) {
        handle_ = scene.handle;
        applyShadow();
        const Tokens& t = tokens();
        auto fade = handleFade(motion, handle_, t);
        auto white = compositor_.CreateScalarKeyFrameAnimation();
        white.DelayTime(fade.delay);
        white.InsertKeyFrame(1.0f, handle_ ? 1.0f : 0.0f, easingFor(compositor_, t.recolorEase));
        white.Duration(std::max(fade.duration, Ms{ 1 }));
        shape_.StartAnimation(L"LineWhite", white);
    }
    if (scene.floating == floating_ && scene.floatingDesktop == floatingDesktop_) {
        if (handleChanged) fadeGlow(motion.duration);
        return;
    }
    floating_ = scene.floating;
    floatingDesktop_ = scene.floatingDesktop;
    // A detached pill stays round until landing.
    if (!following_) {
        Ms duration = motion.curve == MorphCurve::Anticipate ? motion.duration : tokens().morphDuration;
        setAttached(!floating_, motion.curve != MorphCurve::Spring, duration);
    }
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
