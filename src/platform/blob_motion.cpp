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
    float previous = following_ ? centre_.y : (floating_ ? t.floatingGap : 0);
    centre_ = { scene.offset.x + scene.size.x / 2, offset_.y };
    lifted_ = true;
    drag_.InsertVector2(L"Centre", toFloat2(centre_));
    if (!following_) {
        drag_.InsertScalar(L"Drop", 0);
        startFollowing(L"Vector3(drag.Centre.X - pill.Size.X / 2, drag.Centre.Y + drag.Drop, 0)");
    }
    if (scene.detached == detached_) return;
    detached_ = scene.detached;
    // Ease out only the discontinuity at the threshold. Further cursor
    // movement goes directly to Centre without restarting the animation.
    auto settle = compositor_.CreateScalarKeyFrameAnimation();
    settle.InsertKeyFrame(0, previous - centre_.y);
    settle.InsertKeyFrame(1, 0, easingFor(compositor_, t.morphEase));
    settle.Duration(std::max(Ms{ 1 }, t.reducedMotion ? t.reducedMotionDuration : t.morphDuration * 2 / 5));
    drag_.StartAnimation(L"Drop", settle);
    if (!floating_) setAttached(!detached_);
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
    body_.StartAnimation(L"Offset", springOffset(compositor_, from, offset_, motion_, fling)); // replaces the cursor expression
    if (!lifted_ || detached_) setAttached(!floating_, detached_ && !floating_);
    detached_ = false;
}

void Blob::setAttached(bool on, bool styleChange)
{
    // One after the other, never together: the ears sit on the top corners,
    // so rounding those while an ear is still there leaves a sliver of it
    // floating off the shape. Leaving the edge, the ears draw back into the
    // body first, then the corners round; landing, the reverse. The second
    // waits out the first (a delay holds the current value meanwhile).
    const Tokens& t = tokens();
    Ms whole = t.reducedMotion ? t.reducedMotionDuration : t.morphDuration;
    if (on && detached_ && styleChange) whole = motion_.duration;
    Ms first = styleChange ? whole / kFlareDivisor : whole * 2 / 5;
    // Cubic smoothstep, matching morphProgress during the moving part.
    Bezier ease = styleChange ? Bezier{ { 1.0f / 3, 0 }, { 2.0f / 3, 1 } } : t.morphEase;
    auto play = [&](const wchar_t* property, float to, Ms delay, Ms duration) {
        auto anim = compositor_.CreateScalarKeyFrameAnimation();
        anim.InsertKeyFrame(1.0f, to, easingFor(compositor_, ease));
        anim.DelayTime(delay);
        anim.Duration(std::max(duration, Ms{ 1 }));
        shape_.StartAnimation(property, anim);
    };
    play(L"Flare", on ? 1.0f : 0.0f, on ? whole - first : Ms{ 0 }, first);
    play(L"Attached", on ? 1.0f : 0.0f, on ? Ms{ 0 } : first, whole - first);
}

void Blob::setFloating(const Scene& scene, const Motion& motion)
{
    if (scene.floating == floating_ && scene.floatingDesktop == floatingDesktop_) return;
    floating_ = scene.floating;
    floatingDesktop_ = scene.floatingDesktop;
    // A detached pill stays round until landing.
    if (!following_ || (lifted_ && !detached_)) setAttached(!floating_, motion.curve != MorphCurve::Spring);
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
