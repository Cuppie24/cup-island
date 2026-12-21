#include "core/motion.h"
#include "core/easing.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cup {

ThemeReveal islandThemeReveal(Rect bounds, const TabStrip* tabs, Vec2 tabOffset, float margin)
{
    Vec2 centre{bounds.x + bounds.width / 2, bounds.y + bounds.height / 2};
    if (tabs) {
        for (const auto& tab : tabs->buttons) {
            if (tab.id != "#panel/system.theme" && tab.id != "#panel/theme") continue;
            centre = {tabOffset.x + tab.frame.x + tab.frame.width / 2, tabOffset.y + tab.frame.y + tab.frame.height / 2};
            break;
        }
    }
    const float x = std::max(centre.x - bounds.x, bounds.x + bounds.width - centre.x);
    const float y = std::max(centre.y - bounds.y, bounds.y + bounds.height - centre.y);
    return {centre, std::hypot(x, y) + margin};
}

namespace {

// A damped spring on a time scale of one duration (decision 080). Its
// damping ratio ζ is 1 - bounce; its natural frequency ω is settle / ζ, so
// the envelope e^(-ζωt) is e^(-settle) by t = 1. A high settle does nearly
// all its moving early (8.5: half the way in an eighth of the time), which
// made big morphs feel rushed; a lower one spreads it out. What's left at
// t = 1 is scaled away (springProgress), so the end never jumps.
constexpr float kMaxBounce = 0.9f; // past this it rings for the whole duration
constexpr float kCritical = 1e-3f; // bounce below this is treated as none: the formulas below divide by it

float dampingOf(float bounce) { return 1.0f - std::clamp(bounce, 0.0f, kMaxBounce); }

// The spring released from 1 at rest (x0 = 1, v0 = 0), or from 0 at unit
// speed (x0 = 0, v0 = 1): its displacement from the end at time t.
float displacement(const Motion& m, float t, bool fromRest)
{
    float zeta = dampingOf(m.bounce), omega = std::max(m.settle, 1.0f) / zeta;
    float decay = std::exp(-zeta * omega * t);
    if (1.0f - zeta < kCritical) return fromRest ? (1.0f + omega * t) * decay : t * decay;
    float omegaD = omega * std::sqrt(1.0f - zeta * zeta); // how fast it rings
    if (fromRest) return decay * (std::cos(omegaD * t) + zeta * omega / omegaD * std::sin(omegaD * t));
    return decay * std::sin(omegaD * t) / omegaD;
}

// The inverse of overshootOf: the bounce that goes past by `share`.
float bounceFor(float share)
{
    if (share <= 0) return 0;
    if (share >= overshootOf(kMaxBounce)) return kMaxBounce;
    float l = std::log(share);
    return 1.0f - -l / std::sqrt(std::numbers::pi_v<float> * std::numbers::pi_v<float> + l * l);
}

// First reversal of the damped spring, in fractions of its original duration.
float firstPeak(const Motion& m)
{
    float zeta = dampingOf(m.bounce);
    if (1 - zeta < kCritical) return 1;
    float omegaD = std::max(m.settle, 1.0f) / zeta * std::sqrt(1 - zeta * zeta);
    return std::min(1.0f, std::numbers::pi_v<float> / omegaD);
}

float area(Rect r) { return r.width * r.height; }

} // namespace

void followLift(const Scene& previous, Scene& next, const Tokens& t)
{
    if (!previous.lifted || !next.lifted || t.reducedMotion || t.liftFollowDuration <= Ms{ 0 }) return;
    // Integrate elapsed time instead of restarting a keyframe on every input
    // message. A stream of moves faster than the display still advances.
    float elapsed = float((next.now - previous.now).count()) / float(t.liftFollowDuration.count());
    float weight = std::exp(-4 * std::clamp(elapsed, 0.0f, 1.0f));
    auto follow = [&](float from, float target) {
        float lag = (from - target) * weight;
        if (elapsed >= 1 || std::abs(lag) < 0.5f) return target;
        next.followTick = next.now + t.liftFollowDuration / 3;
        return target + lag;
    };
    next.offset.x = follow(previous.offset.x, next.offset.x);
    next.freeTop = follow(previous.freeTop, next.freeTop);
    if (next.detached) next.offset.y = next.freeTop;
}

float verticalProgress(const Motion& m, float t)
{
    if (m.shrinking && m.curve == MorphCurve::Spring) {
        // Follow the same spring up to the first horizontal reversal. Scale
        // that stroke to the target height, then hold it as the sides rebound.
        float peak = firstPeak(m);
        if (m.heightDuration > Ms{ 0 }) t *= float(m.duration.count()) / float(m.heightDuration.count());
        if (t >= peak) return 1;
        return springProgress(m, t) / springProgress(m, peak);
    }
    if (m.curve != MorphCurve::Handle) return morphProgress(m, t);
    float at = m.heightDuration > Ms{ 0 } ? t * float(m.duration.count()) / float(m.heightDuration.count()) : 1;
    if (m.bounce > 0) return springProgress(m, at);
    return cubicBezierEase({ { 0.22f, 1.16f }, { 0.35f, 1 } }, at);
}

static float horizontalSpring(const Motion& m, float t)
{
    if (!m.shrinking || m.heightDuration <= Ms{ 0 }) return springProgress(m, t);
    // Keep the inward stroke on its original clock. Only the return
    // gets extra time, with zero velocity and acceleration at rest.
    float rate = float(m.duration.count()) / float(m.heightDuration.count());
    float peak = firstPeak(m);
    if (t * rate <= peak) return springProgress(m, t * rate);
    if (t >= 1) return 1;
    float remaining = (1 - t) / (1 - peak / rate);
    float ease = remaining * remaining * remaining * (4 - 3 * remaining);
    return 1 + (springProgress(m, peak) - 1) * ease;
}

float morphProgress(const Motion& m, float t)
{
    if (m.curve == MorphCurve::Handle)
        return m.bounce > 0 ? springProgress(m, t) : cubicBezierEase({ { 0.22f, 1.24f }, { 0.35f, 1 } }, t);
    if (m.curve == MorphCurve::Spring) {
        float x = horizontalSpring(m, t);
        // Height stops at the target. Scale only the extra horizontal
        // travel so the inward stroke and the return keep their timing.
        if (m.shrinking && m.reboundScale < 1)
            return std::lerp(verticalProgress(m, t), x, m.reboundScale);
        return x;
    }
    float u = std::clamp(t, 0.0f, 1.0f);
    if (m.curve == MorphCurve::Anticipate) {
        // Four samples wind up, then a damped spring starts at rest.
        constexpr float windup = 4.0f / kSpringKeyframes, pull = 0.12f;
        if (u < windup) {
            float q = u / windup;
            return -pull * q * q * (3 - 2 * q);
        }
        return (1 + pull) * springProgress(m, (u - windup) / (1 - windup)) - pull;
    }
    return u * u * (3 - 2 * u);
}

float springProgress(const Motion& m, float t)
{
    if (t <= 0) return 0;
    if (t >= 1) return 1;
    // Stretched so it ends exactly at 1: a low settle leaves a little to go
    // (about 1.7% critically damped at settle 6), which would show as a snap.
    return (1.0f - displacement(m, t, true)) / (1.0f - displacement(m, 1.0f, true));
}

float springCarry(const Motion& m, float t)
{
    if (t <= 0 || t >= 1) return 0;
    return displacement(m, t, false) - t * displacement(m, 1.0f, false); // ...and this ends at 0
}

float overshootOf(float bounce)
{
    float zeta = dampingOf(bounce);
    if (1.0f - zeta < kCritical) return 0;
    return std::exp(-std::numbers::pi_v<float> * zeta / std::sqrt(1.0f - zeta * zeta));
}

float morphDistance(Rect from, Rect to)
{
    float resize = std::hypot(to.width - from.width, to.height - from.height);
    float move = std::hypot((to.x + to.width / 2) - (from.x + from.width / 2), to.y - from.y);
    return resize + move;
}

Motion morphMotion(Rect from, Rect to, const Tokens& t)
{
    if (t.reducedMotion) return { t.reducedMotionDuration, 0, t.morphSpringSettle };
    // Equal areas (a move along the edge, a landing) settle like growing: a
    // little past and back reads as arriving.
    bool shrinks = area(to) < area(from);
    Ms shortest = shrinks ? t.morphShrinkShortest : t.morphGrowShortest;
    Ms reference = shrinks ? t.morphShrinkReference : t.morphGrowReference;
    Ms ceiling = std::max(shrinks ? t.morphShrinkMax : t.morphGrowMax, shortest);
    // Square root through two points: no time at all for no distance beyond
    // the shortest, and `reference` at morphReferenceDistance. Each pixel adds
    // a little less than the one before, so a big morph gets more time without
    // dragging; the ceiling is only a guard (a huge display), not where morphs end up.
    float share = t.morphReferenceDistance > 0 ? std::sqrt(morphDistance(from, to) / t.morphReferenceDistance) : 1.0f;
    float ms = static_cast<float>(shortest.count()) + static_cast<float>((reference - shortest).count()) * share;
    Motion motion{ std::clamp(Ms{ std::lround(ms) }, shortest, ceiling),
                   std::clamp(shrinks ? t.morphShrinkBounce : t.morphGrowBounce, 0.0f, kMaxBounce), t.morphSpringSettle };
    if (shrinks) {
        motion.shrinking = true;
        motion.settle = t.morphShrinkSettle;
        // Limit the squeeze of a narrow handle independently of card height.
        if (from.width > to.width) {
            float limit = bounceFor(0.22f * to.width / (from.width - to.width));
            if (motion.bounce > limit) {
                // Keep the same time to the first reversal as damping increases.
                // Jumping directly to the opening spring's settle made short
                // collapses snap shut as soon as the width limit kicked in.
                auto frequency = [](float bounce) {
                    float zeta = dampingOf(bounce);
                    return std::sqrt(1 - zeta * zeta) / zeta;
                };
                if (limit >= kCritical)
                    motion.settle *= frequency(motion.bounce) / frequency(limit);
                motion.bounce = limit;
            }
        }
        return towardSize(motion, { to.width, to.height });
    }
    // Going past the end downward must stay on the canvas: the render layer
    // clips anything below it (decision 016).
    float grownDown = (to.y + to.height) - (from.y + from.height), room = t.canvas.y - (to.y + to.height);
    if (motion.bounce > 0 && grownDown > 0 && overshootOf(motion.bounce) * grownDown > room)
        motion.bounce = room > 0 ? std::min(motion.bounce, bounceFor(room / grownDown)) : 0.0f;
    return towardSize(motion, { to.width, to.height });
}

Motion towardSize(Motion motion, Vec2 size)
{
    if (size.x <= 0 || size.y <= 0) {
        motion.bounce = 0;
        if (motion.curve == MorphCurve::Handle) motion.curve = MorphCurve::Smooth;
    }
    return motion;
}

bool alertPulses(const Scene& was, const Scene& next, const Tokens& t)
{
    if (t.reducedMotion || next.mode != Mode::Alert || next.size != was.size) return false; // a morph shows the change itself
    return was.mode != Mode::Alert || next.alertPosted != was.alertPosted;
}

Ms revealDelay(const Motion& morph, Rect from, Rect to, const Tokens& t)
{
    if (t.reducedMotion || from == to || area(to) < area(from)) return Ms{ 0 };
    // The first moment the spring gets that far (it can pass it again on the
    // way back from an overshoot); fine steps, since a frame is ~1/20 of a morph.
    constexpr int kSteps = 200;
    for (int i = 0; i <= kSteps; ++i) {
        float at = static_cast<float>(i) / kSteps;
        if (morphProgress(morph, at) >= t.contentRevealAt)
            return Ms{ std::lround(at * static_cast<float>(morph.duration.count())) };
    }
    return morph.duration;
}

HandleFade handleFade(const Motion& motion, bool hiding, const Tokens& t)
{
    if (t.reducedMotion) return { Ms{ 0 }, t.reducedMotionDuration };
    if (!hiding || !motion.shrinking) return { Ms{ 0 }, t.handleFillDuration };
    // Match the compositor's first settled height sample. The width can
    // still rebound while the white fades in.
    for (int i = 1; i < kSpringKeyframes; ++i) {
        if (verticalProgress(motion, float(i) / kSpringKeyframes) < 1) continue;
        Ms delay = std::chrono::ceil<Ms>(std::chrono::duration<float, std::milli>(
            float(motion.duration.count()) * i / kSpringKeyframes));
        return { delay, std::min(t.handleFillDuration, motion.duration - delay) };
    }
    return { motion.duration, t.handleFillDuration };
}

std::vector<Ms> staggerDelays(const std::vector<float>& tops, const Tokens& t)
{
    std::vector<Ms> delays(tops.size(), Ms{ 0 });
    if (t.reducedMotion || tops.empty() || t.contentStaggerRows == 0) return delays;
    // A row is a top within a pixel of another's: things side by side in a
    // row (an icon and its title) arrive together.
    std::vector<float> rows(tops);
    std::sort(rows.begin(), rows.end());
    std::vector<float> distinct;
    for (float top : rows)
        if (distinct.empty() || top - distinct.back() > 1.0f) distinct.push_back(top);
    for (std::size_t i = 0; i < tops.size(); ++i) {
        std::size_t row = 0;
        while (row + 1 < distinct.size() && tops[i] - distinct[row + 1] > -1.0f) ++row;
        delays[i] = t.contentStagger * static_cast<long long>(std::min(row, t.contentStaggerRows - 1));
    }
    return delays;
}

SceneMotion sceneMotion(const Scene& was, const Scene& next, Vec2 pointer, const Tokens& t)
{
    Rect from = interactiveBounds(was), to = interactiveBounds(next);
    SceneMotion motion{ morphMotion(from, to, t), {}, alertPulses(was, next, t) };
    // A floating file-dialog card follows its window's own motion.
    // Hybrid changes attachment as part of the normal card spring.
    bool styleChange = was.mode == next.mode && was.floatingDesktop != next.floatingDesktop && !was.handle && !next.handle;
    if (styleChange && !was.lifted && !next.lifted && !t.reducedMotion) {
        motion.morph.duration = t.islandStyleDuration;
        motion.morph.bounce = 0.42f;
        motion.morph.curve = MorphCurve::Anticipate;
    }
    if (!styleChange || was.mode != next.mode) motion.reveal = revealDelay(motion.morph, from, to, t);
    // Keep the small line hover distinct from the spring into the pill.
    auto compact = [](Mode m) { return m == Mode::Idle || m == Mode::Compact || m == Mode::Split; };
    // Let the outgoing card fade before its compact replacement arrives.
    if (was.mode == Mode::Expanded && compact(next.mode) && !next.handle && !t.reducedMotion)
        motion.reveal = std::min(t.contentFadeDuration / 2, motion.morph.duration / 2);
    if ((was.handle || next.handle) && compact(was.mode) && compact(next.mode) && !was.lifted && !t.reducedMotion) {
        if (motion.morph.shrinking) {
            motion.morph.duration = t.handleWidthDuration;
        } else {
            float bounce = next.handle ? 0.0f : 0.34f;
            motion.morph = Motion{ t.handleWidthDuration, bounce, t.morphSpringSettle, MorphCurve::Handle, t.handleHeightDuration };
        }
        motion.reveal = next.handle ? Ms{ 0 } : t.handleContentDelay;
    }
    if (was.mode == Mode::Expanded && compact(next.mode) && motion.morph.shrinking &&
        motion.morph.curve == MorphCurve::Spring) {
        auto& close = motion.morph;
        float peak = firstPeak(close);
        if (close.duration < t.morphShrinkMax && peak < 1) {
            close.heightDuration = close.duration;
            close.duration += std::min(close.duration / 8, t.morphShrinkMax - close.duration);
        }
        // Match the normalized spring's peak to the visible pill width.
        float squeeze = (springProgress(close, peak) - 1) * (was.size.x - next.size.x);
        float limit = next.handle ? t.handleCompressionLimit : t.pillCompressionLimit;
        if (squeeze > 0 && next.size.x > 0)
            close.reboundScale = std::clamp(limit * next.size.x / squeeze, 0.0f, 1.0f);
    }
    auto carried = [](const Scene& s) { return s.bubble && s.bubble->dragCentre; };
    if (was.detached && !next.lifted) {
        motion.morph.bounce = 0;
        if (!t.reducedMotion && !next.floating) motion.morph.curve = MorphCurve::Smooth;
    } else if (was.lifted && !next.lifted) motion.fling = { pointer.x, 0 };
    else if (carried(was) && !carried(next)) motion.fling = pointer;
    return motion;
}

bool coverResized(const Scene& was, const Scene& next)
{
    if (was.mode != Mode::Expanded || next.mode != Mode::Expanded || was.activityId.empty() || was.activityId != next.activityId) return false;
    auto cover = [](const Scene& s) -> const Placed* {
        for (const Placed& p : s.elements)
            if (p.key == "expandedLeading/0/0" && std::holds_alternative<Image>(p.item)) return &p;
        return nullptr;
    };
    const Placed *a = cover(was), *b = cover(next);
    return a && b && (a->frame.width != b->frame.width || a->frame.height != b->frame.height);
}

PointerTrack trackPointer(PointerTrack track, Vec2 at, Ms when, const Tokens& t)
{
    if (!track.started) return { true, at, when, {}, false };
    Ms gap = when - track.when;
    // Two moves in the same millisecond: wait for the next, which measures
    // from the same baseline over a real time.
    if (gap <= Ms{ 0 }) return track;
    float ms = static_cast<float>(gap.count());
    Vec2 now{ (at.x - track.at.x) / ms, (at.y - track.at.y) / ms };
    // Smoothed, so one jittery move doesn't decide the throw; the first, or
    // one after a pause (the old speed is stale), stands alone.
    constexpr float kLatest = 0.6f;
    Vec2 velocity = !track.measured || gap > t.flingStale ? now : lerp(track.velocity, now, kLatest);
    return { true, at, when, velocity, true };
}

Vec2 flingVelocity(const PointerTrack& track, Ms now, const Tokens& t)
{
    if (!track.started || t.reducedMotion || now - track.when > t.flingStale) return {};
    float speed = std::hypot(track.velocity.x, track.velocity.y);
    if (speed <= t.flingMaxSpeed || speed <= 0) return track.velocity;
    float cap = t.flingMaxSpeed / speed;
    return { track.velocity.x * cap, track.velocity.y * cap };
}

} // namespace cup
