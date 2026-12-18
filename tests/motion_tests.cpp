// The pill's spring and the timing around it (decision 080, core/motion.h).
// The renderer and the interaction layer both run these curves (decision 001),
// so their ends and overshoot are what keeps the click area on the pill.

#include "core/liquid_glass.h"
#include "core/liquid_profile.h"
#include "core/motion.h"
#include "expect.h"

#include <algorithm>
#include <cmath>

namespace cup::test {
namespace {

bool near(float a, float b, float within = 0.005f) { return std::abs(a - b) <= within; }

// A spring with the default settle, for the curve's own shape.
Motion spring(float bounce) { return { Ms{ 300 }, bounce, Tokens{}.morphSpringSettle }; }

// The highest point a spring reaches on its way, sampled like a keyframe run (finer).
float peakOf(float bounce)
{
    float peak = 0;
    for (int i = 0; i <= 1000; ++i) peak = std::max(peak, springProgress(spring(bounce), i / 1000.0f));
    return peak;
}

void springTests()
{
    for (float bounce : { 0.0f, 0.1f, 0.22f, 0.5f }) {
        expect(springProgress(spring(bounce), 0) == 0 && springProgress(spring(bounce), 1) == 1, "a spring starts at 0 and ends at 1");
        // Settled by the end: the snap there is under a pixel even across a whole card.
        expect(near(springProgress(spring(bounce), 0.999f), 1, 0.002f), "a spring has settled by the end of its time: no jump");
        expect(springCarry(spring(bounce), 0) == 0 && near(springCarry(spring(bounce), 0.999f), 0, 0.001f), "a fling's push starts and ends at nothing");
        expect(springCarry(spring(bounce), 0.1f) > 0, "a fling pushes the way it was thrown");
    }
    expect(peakOf(0) <= 1.0f, "bounce 0 never goes past the end");
    float peak = peakOf(0.25f);
    expect(peak > 1.02f && peak < 1.04f, "bounce 0.25 goes about 3% past");
    expect(near(peak - 1, overshootOf(0.25f), 0.003f), "overshootOf says how far it goes past");
    expect(overshootOf(0) == 0, "no bounce, no overshoot");
    // Rises fast like the ease-out it replaced: most of the way in the first third.
    expect(springProgress(spring(0.25f), 0.4f) > 0.85f, "a spring covers most of the way early");
    expect(springProgress(spring(0.25f), 0.12f) < 0.5f, "...but not all of it at once: big morphs felt rushed at settle 8.5");
    Motion snappy = spring(0.25f);
    snappy.settle = 8.5f;
    expect(springProgress(snappy, 0.12f) > springProgress(spring(0.25f), 0.12f), "a higher settle is more front-loaded");
    expect(springProgress(spring(0), 0.5f) > springProgress(spring(0), 0.25f), "with no bounce it only moves forward");
}

void morphTests()
{
    Tokens t;
    Rect idle{ 190, 0, 160, 28 }, card{ 0, 0, 540, 420 };
    Motion grow = morphMotion(idle, card, t), shrink = morphMotion(card, idle, t);
    expect(grow.bounce == t.morphGrowBounce, "growing overshoots");
    expect(shrink.bounce > grow.bounce && shrink.bounce < t.morphShrinkBounce &&
           overshootOf(shrink.bounce) * (card.width - idle.width) <= 0.22f * idle.width + 0.01f,
           "narrow idle pill keeps a stronger horizontal spring within its squeeze limit");
    Motion nudge = morphMotion(idle, { 186, 0, 168, 28 }, t);
    expect(nudge.duration > t.morphGrowShortest && nudge.duration < grow.duration, "a short way takes less");
    expect(shrink.duration < grow.duration, "shrinking is quicker than growing");
    // Square root through the reference: no edge where every big morph ends up the same.
    Rect wide{ 190 - 250, 0, 160 + 500, 28 }; // 500 wider, about the same centre: the reference distance
    expect(near(morphDistance(idle, wide), 500, 0.5f), "growing about its centre: only the size counts");
    expect(near(static_cast<float>(morphMotion(idle, wide, t).duration.count()), static_cast<float>(t.morphGrowReference.count()), 1),
           "the reference distance takes the reference time");
    Rect taller{ 0, 0, 540, 600 };
    expect(morphMotion(idle, taller, t).duration > grow.duration, "a taller card takes longer than a shorter one");
    expect(morphDistance(idle, { 190, 0, 160 + 300, 28 + 400 }) > morphDistance(idle, { 190, 0, 160, 28 + 400 }),
           "growing both ways counts more than one");
    expect(morphDistance(idle, { 300, 0, 160, 28 }) == 110, "sliding along the edge counts its move");
    Tokens huge;
    huge.morphReferenceDistance = 10;
    expect(morphMotion(idle, card, huge).duration == huge.morphGrowMax, "the ceiling is only a guard");
    expect(morphMotion(idle, idle, t).duration == t.morphGrowShortest, "no way at all, the shortest");
    expect(morphMotion(idle, { 300, 0, 160, 28 }, t).bounce == t.morphGrowBounce, "a move along the edge settles like growing");

    // Grown to the canvas's bottom: going past would be clipped.
    Rect tall{ 100, 0, 340, t.canvas.y - 2 };
    Motion fit = morphMotion(idle, tall, t);
    expect(fit.bounce < t.morphGrowBounce, "overshoot is trimmed near the canvas's bottom");
    expect(overshootOf(fit.bounce) * (tall.height - idle.height) <= 2.01f, "...to the room left");
    expect(morphMotion(idle, { 100, 0, 340, t.canvas.y }, t).bounce == 0, "no room, no overshoot");

    expect(towardSize({ Ms{ 300 }, 0.3f }, { 0, 0 }).bounce == 0, "tucking away to nothing never overshoots (no negative size)");
    expect(towardSize({ Ms{ 300 }, 0.3f }, { 20, 20 }).bounce == 0.3f, "...growing out of it may");

    Tokens reduced;
    reduced.reducedMotion = true;
    Motion calm = morphMotion(idle, card, reduced);
    expect(calm.bounce == 0 && calm.duration == reduced.reducedMotionDuration, "reduced motion: short, no overshoot");
}

void pulseTests()
{
    Tokens t;
    Scene compact, alert, next;
    compact.mode = Mode::Compact;
    compact.size = { 260, 32 };
    alert = compact;
    alert.mode = Mode::Alert;
    alert.alertPosted = Ms{ 1000 };
    next = alert;
    expect(alertPulses(compact, alert, t), "an alert in a pill that keeps its size pulses");
    expect(!alertPulses(alert, alert, t), "the same alert laid out again doesn't");
    next.alertPosted = Ms{ 2000 };
    expect(alertPulses(alert, next, t), "a new one (or the same one posted again) does");
    next.size = { 300, 40 };
    expect(!alertPulses(alert, next, t), "a morph shows the change itself");
    Tokens reduced;
    reduced.reducedMotion = true;
    expect(!alertPulses(compact, alert, reduced), "reduced motion: no pulse");
}

void revealTests()
{
    Tokens t;
    Rect idle{ 190, 0, 160, 28 }, card{ 0, 0, 540, 420 };
    Motion grow = morphMotion(idle, card, t);
    Ms reveal = revealDelay(grow, idle, card, t);
    float at = static_cast<float>(reveal.count()) / static_cast<float>(grow.duration.count());
    expect(reveal > Ms{ 0 } && reveal < grow.duration / 2, "growing: content comes in early in the morph");
    expect(springProgress(grow, at) >= t.contentRevealAt, "...once the pill is contentRevealAt of the way");
    expect(springProgress(grow, at - 0.02f) < t.contentRevealAt, "...and no later");
    Motion small = morphMotion(idle, { 180, 0, 180, 32 }, t);
    expect(revealDelay(small, idle, { 180, 0, 180, 32 }, t) < reveal, "a small change comes in sooner");
    expect(revealDelay(morphMotion(card, idle, t), card, idle, t) == Ms{ 0 }, "shrinking: at once");
    expect(revealDelay(grow, card, card, t) == Ms{ 0 }, "no morph: at once");
    Tokens reduced;
    reduced.reducedMotion = true;
    expect(revealDelay(grow, idle, card, reduced) == Ms{ 0 }, "reduced motion: at once");
    Scene was, next;
    next.size = { 400, 200 };
    SceneMotion m = sceneMotion(was, next, {}, t);
    expect(m.reveal == revealDelay(m.morph, interactiveBounds(was), interactiveBounds(next), t), "a scene change carries its reveal");
}

void staggerTests()
{
    Tokens t;
    std::vector<Ms> d = staggerDelays({ 40, 8, 8.5f, 70 }, t);
    expect(d[1] == Ms{ 0 } && d[2] == Ms{ 0 }, "the top row arrives first, side by side together");
    expect(d[0] == t.contentStagger && d[3] == t.contentStagger * 2, "each row after the one above");
    std::vector<float> many;
    for (int i = 0; i < 10; ++i) many.push_back(i * 20.0f);
    expect(staggerDelays(many, t).back() == t.contentStagger * static_cast<long long>(t.contentStaggerRows - 1), "rows past the limit arrive with the last");
    Tokens reduced;
    reduced.reducedMotion = true;
    auto none = staggerDelays({ 0, 40 }, reduced);
    expect(none[1] == Ms{ 0 }, "reduced motion: everything at once");
}

void sceneMotionTests()
{
    Tokens t;
    Scene lifted, landed;
    lifted.size = landed.size = { 260, 32 };
    lifted.lifted = true;
    lifted.offset = { 100, 0 };
    landed.offset = { 140, 0 };
    SceneMotion m = sceneMotion(lifted, landed, { 1.5f, 0.7f }, t);
    expect(m.fling == Vec2{ 1.5f, 0 }, "a lifted island let go carries its sideways speed into the landing");
    expect(m.morph == morphMotion(interactiveBounds(lifted), interactiveBounds(landed), t), "...along the morph to where it lands");
    lifted.detached = true;
    lifted.offset.y = 900;
    auto drop = sceneMotion(lifted, landed, { 1.5f, 0.7f }, t);
    expect(drop.fling == Vec2{} && drop.morph.bounce == 0, "vertical return has no sideways fling or overshoot");
    expect(sceneMotion(landed, landed, { 1.5f, 0.7f }, t).fling == Vec2{}, "nothing let go, nothing flung");
    Scene dragged = landed, dropped = landed;
    dragged.bubble = BubbleScene{};
    dragged.bubble->dragCentre = Vec2{ 300, 40 };
    dropped.bubble = BubbleScene{};
    expect(sceneMotion(dragged, dropped, { 1.5f, 0.7f }, t).fling == Vec2{ 1.5f, 0.7f }, "the bubble let go carries it any way");
}

void islandStyleMotionTests()
{
    Tokens t;
    Scene notch;
    notch.size = t.idleSize;
    Scene floating = notch;
    floating.floating = true;
    floating.floatingDesktop = true;
    floating.offset.y = t.floatingGap;
    Motion out = sceneMotion(notch, floating, {}, t).morph;
    Motion back = sceneMotion(floating, notch, {}, t).morph;
    expect(out.duration == t.islandStyleDuration && back.duration == out.duration, "style: one duration for position and shape");
    for (Motion motion : { out, back }) {
        expect(near(morphProgress(motion, 0), 0) && near(morphProgress(motion, 1), 1), "style: settles exactly");
        expect(morphProgress(motion, 0.15f) < 0, "style: pulls back before moving");
        float peak = 0;
        for (int i = 1; i <= kSpringKeyframes; ++i)
            peak = std::max(peak, morphProgress(motion, float(i) / kSpringKeyframes));
        expect(peak > 1 && peak < 1.2f, "style: gentle overshoot");
    }
    t.reducedMotion = true;
    expect(sceneMotion(notch, floating, {}, t).morph.duration == t.reducedMotionDuration, "style: respect reduced motion");
}

void handleAndDragTests()
{
    Tokens t;
    Scene line, pill, card;
    line.handle = line.floating = true;
    line.size = t.handleSize;
    line.offset.y = t.handleInset;
    pill.size = t.idleSize;
    card.mode = Mode::Expanded;
    card.size = { 440, 300 };
    SceneMotion reveal = sceneMotion(line, pill, {}, t);
    expect(reveal.morph.duration == Ms{ 380 } && reveal.morph.heightDuration == Ms{ 320 } &&
           reveal.reveal == Ms{ 120 }, "line reveal uses the preview timings");
    expect(reveal.morph.bounce > t.morphGrowBounce && morphProgress(reveal.morph, 0.4f) > 1.05f &&
           morphProgress(reveal.morph, 0.85f) < 1, "the pill springs back after overshooting the reveal");
    expect(morphProgress(reveal.morph, 0.5f) > 1 && verticalProgress(reveal.morph, 0.5f) > 1 &&
           near(verticalProgress(reveal.morph, 320.0f / 380), 1), "line overshoots and height settles first");
    for (auto collapse : { sceneMotion(card, pill, {}, t).morph, sceneMotion(card, line, {}, t).morph,
                           sceneMotion(pill, line, {}, t).morph }) {
        float lastY = 0, peakX = 0;
        for (int i = 0; i <= kSpringKeyframes; ++i) {
            float at = float(i) / kSpringKeyframes;
            float y = verticalProgress(collapse, at);
            expect(y >= lastY && y <= 1, "shrinking height settles without vertical overshoot");
            lastY = y;
            float x = morphProgress(collapse, at);
            if (x < peakX) expect(near(y, 1), "height has settled when the sides rebound");
            if (x >= peakX && y < 0.99f)
                expect(x >= y && x <= 1.15f * y, "width and height travel together");
            peakX = std::max(peakX, x);
        }
        expect(near(lastY, 1) && peakX > 1, "horizontal shrink still rebounds");
    }
    for (auto source : { card, pill }) {
        Motion hide = sceneMotion(source, line, {}, t).morph;
        auto fade = handleFade(hide, true, t);
        expect(fade.delay > Ms{ 0 } && verticalProgress(hide, float(fade.delay.count()) / float(hide.duration.count())) == 1,
               "white waits for line height on both card and pill collapse");
        expect(fade.duration > Ms{ 0 } && fade.delay + fade.duration <= hide.duration, "white settles with the rebound");
        expect(handleFade(hide, false, t).delay == Ms{ 0 }, "a reversal starts clearing white immediately");
        Tokens reduced = t;
        reduced.reducedMotion = true;
        expect(handleFade(hide, true, reduced).delay == Ms{ 0 }, "reduced motion skips the wait");
    }
    Scene compact;
    compact.mode = Mode::Compact;
    compact.size = t.compactSize;
    for (auto target : { compact, pill }) {
        expect(sceneMotion(card, target, {}, t).reveal == t.contentFadeDuration / 2,
               "new pill content waits for the outgoing card fade");
        Tokens reduced = t;
        reduced.reducedMotion = true;
        expect(sceneMotion(card, target, {}, reduced).reveal == Ms{ 0 }, "reduced motion skips the card wait");
    }
    expect(sceneMotion(card, line, {}, t).reveal == Ms{ 0 }, "the line keeps its own white fade");
    Motion toPill = sceneMotion(card, compact, {}, t).morph;
    float reversal = 0.5f * float(toPill.heightDuration.count()) / float(toPill.duration.count());
    float inset = (card.size.x - compact.size.x) * (morphProgress(toPill, reversal) - 1) / 2;
    expect(inset >= 10 && inset <= 11 && near(verticalProgress(toPill, 0.5f), 1),
           "compact rebound travels 10–11 px per side at the first reversal");
    for (auto target : { compact, pill, line }) {
        auto close = sceneMotion(card, target, {}, t).morph;
        auto original = morphMotion(interactiveBounds(card), interactiveBounds(target), t);
        float rate = float(original.duration.count()) / float(close.duration.count());
        expect(close.duration > original.duration && close.duration <= t.morphShrinkMax &&
               near(verticalProgress(close, 0.33f * rate), verticalProgress(original, 0.33f)) &&
               near(verticalProgress(close, 0.5f * rate), 1),
               "only the return gets extra time, preserving the inward timing");
        float peak = 1;
        for (int i = 0; i <= kSpringKeyframes; ++i)
            peak = std::max(peak, morphProgress(close, float(i) / kSpringKeyframes));
        float compression = (peak - 1) * (card.size.x - target.size.x) / target.size.x;
        float limit = target.handle ? 0.07f : 0.10f;
        expect(compression <= limit + 0.0001f && compression > limit - 0.02f,
               "actual keyframes retain the rebound within the resting width limit");
        if (target.mode == Mode::Compact)
            expect(close.reboundScale == 1, "a natural spring below the cap is unchanged");
        float previous = morphProgress(close, 0.5f);
        for (int i = kSpringKeyframes / 2 + 1; i <= kSpringKeyframes; ++i) {
            float x = morphProgress(close, float(i) / kSpringKeyframes);
            expect(x <= previous && x >= 1, "the return settles without a second kick");
            previous = x;
        }
        expect(previous == 1 && morphProgress(close, 0.99f) < 1.00001f, "the sides glide to rest");
    }
    for (auto source : { line, pill }) {
        auto open = sceneMotion(source, card, {}, t).morph;
        auto close = sceneMotion(card, source, {}, t).morph;
        expect(open.curve == MorphCurve::Spring && near(open.bounce, 0.27f) && morphProgress(open, 0.5f) > 1,
               "opening from either size gently increases the original expansion spring");
        expect(close.curve == MorphCurve::Spring && close.bounce > 0 && close.shrinking,
               "closing to either size keeps the shrinking spring");
    }

    Scene last;
    last.lifted = last.detached = true;
    for (int i = 1; i <= 80; ++i) {
        Scene next;
        next.now = Ms{ i };
        next.lifted = next.detached = true;
        next.offset = { float(i), float(i) };
        next.freeTop = float(i);
        followLift(last, next, t);
        expect(next.offset.x > last.offset.x && next.offset.y > last.offset.y && i - next.offset.x < 10,
               "continuous 1 ms moves keep advancing on both axes");
        last = next;
    }
    expect(sceneDeadline(last).has_value(), "the final mouse move schedules catch-up");
    Scene stop = last;
    stop.followTick.reset();
    stop.now += t.liftFollowDuration;
    stop.freeTop = stop.offset.x = 80;
    followLift(last, stop, t);
    expect(stop.offset == Vec2{ 80, 80 } && !sceneDeadline(stop), "stationary target reached exactly");
    t.reducedMotion = true;
    expect(sceneMotion(line, pill, {}, t).morph.duration == t.reducedMotionDuration, "reduced motion has no handle bounce");
}

void flingTests()
{
    Tokens t;
    PointerTrack track;
    for (int i = 0; i <= 5; ++i) track = trackPointer(track, { i * 10.0f, 0 }, Ms{ 1000 + i * 10 }, t);
    Vec2 v = flingVelocity(track, Ms{ 1050 }, t);
    expect(near(v.x, 1.0f, 0.01f) && v.y == 0, "let go mid-drag: the pointer's speed");
    expect(flingVelocity(track, Ms{ 1050 } + t.flingStale + Ms{ 1 }, t) == Vec2{}, "stopped before letting go: no fling");
    PointerTrack fast;
    for (int i = 0; i <= 3; ++i) fast = trackPointer(fast, { i * 100.0f, 0 }, Ms{ i * 10 }, t);
    expect(near(flingVelocity(fast, Ms{ 30 }, t).x, t.flingMaxSpeed), "capped at flingMaxSpeed");
    PointerTrack same = trackPointer(trackPointer(PointerTrack{}, { 0, 0 }, Ms{ 0 }, t), { 50, 0 }, Ms{ 0 }, t);
    expect(same.velocity == Vec2{} && same.at == Vec2{}, "two moves in one millisecond wait for the next");
    Tokens reduced;
    reduced.reducedMotion = true;
    expect(flingVelocity(track, Ms{ 1050 }, reduced) == Vec2{}, "reduced motion: no fling");
}

// Liquid glass (decision 165): the shapes its shader bends follow the same
// spring, and a shape on the screen edge has no rim along its top.
void liquidShapeTests()
{
    Tokens t;
    t.maxCornerRadius = 20;
    t.glassLiquidRim = 10;
    t.flareRadius = 12;
    LiquidShape pill = liquidShape({ 100, 0, 200, 36 }, true, true, true, t);
    expect(pill.radius == 18 && pill.frame == Rect{ 100, -28, 200, 64 },
           "liquid: a pill on the edge: half its height round, its top a radius and a rim past the edge");
    expect(pill.top == 0 && pill.leftEar == 12 && pill.rightEar == 12, "liquid: its top corners flare into the edge, from its real top (decision 025)");
    LiquidShape flush = liquidShape({ 0, 0, 200, 36 }, true, false, true, t);
    expect(flush.leftEar == 0 && flush.rightEar == 12, "liquid: no flare on a side flush with the screen's (decision 026)");
    expect(liquidShape({ 100, 0, 200, 8 }, true, true, true, t).leftEar == 8, "liquid: a flare is no taller than the shape");
    LiquidShape card = liquidShape({ 100, 0, 400, 300 }, true, true, true, t);
    expect(card.radius == 20 && card.frame.y == -30 && card.frame.height == 330, "liquid: a card: the radius capped, the bottom where it was");
    LiquidShape lifted = liquidShape({ 100, 40, 200, 36 }, false, true, true, t);
    expect(lifted.frame == Rect{ 100, 40, 200, 36 } && lifted.leftEar == 0 && lifted.rightEar == 0,
           "liquid: off the edge: round all over, a rim all round, no flares");
    expect(liquidShape({ 100, 0, 0, 36 }, true, true, true, t) == LiquidShape{}, "liquid: no size, no shape");

    expect(liquidRing(Button{ .large = true }) && !liquidRing(Button{}) && !liquidRing(Button{ .compact = true }) &&
               !liquidRing(Button{ .large = true, .primary = true }),
           "liquid: a card's large controls get a shiny ring; small ones don't, a primary shines with its fill");
    expect(buttonShines(Button{ .large = true }, false) && !buttonShines(Button{ .enabled = false, .large = true }, false) &&
               buttonShines(Button{ .primary = true }, true) && !buttonShines(Button{ .enabled = false, .primary = true }, true) &&
               !buttonShines(Button{ .enabled = false, .on = false, .secondary = true }, true) && !buttonShines(Button{}, false),
           "liquid: a disabled button's shiny edge goes out, ring or fill (decision 203); a bare small one never had one");

    // Its picture only while a card is open (decision 172); its shiny edges whenever it's picked.
    Tokens liquid;
    liquid.glass = true;
    liquid.glassStyle = GlassStyle::Liquid;
    expect(liquidPicked(liquid) && liquidDrawn(liquid, true) && !liquidDrawn(liquid, false),
           "liquid: picked, its picture is drawn for an open card, not for the collapsed pill");
    liquid.glassStyle = GlassStyle::Frosted;
    expect(!liquidPicked(liquid) && !liquidDrawn(liquid, true), "liquid: frosted picked: neither");
    liquid.glassStyle = GlassStyle::Liquid;
    liquid.glass = false;
    expect(!liquidPicked(liquid) && !liquidDrawn(liquid, true), "liquid: a solid island (a light theme): neither");

    Motion plain{ Ms{ 300 }, 0, t.morphSpringSettle };
    Rect from{ 0, 0, 100, 40 }, to{ 50, 0, 300, 200 };
    expect(morphRect(from, to, plain, Ms{ 0 }) == from && morphRect(from, to, plain, Ms{ 300 }) == to && morphRect(from, to, plain, Ms{ 900 }) == to,
           "liquid: a morph starts where it was and ends where it's going, and stays");
    Rect mid = morphRect(from, to, plain, Ms{ 150 });
    float p = springProgress(plain, 0.5f);
    expect(near(mid.width, 100 + 200 * p, 0.01f) && near(mid.x, 50 * p, 0.01f) && mid.width > 100 && mid.width < 300,
           "liquid: on the way, the spring's own progress");
    expect(morphRect(from, to, Motion{ Ms{ 0 }, 0, 6 }, Ms{ 0 }) == to, "liquid: no duration: there at once");
    expect(morphRect(to, Rect{ 50, 0, 0, 0 }, Motion{ Ms{ 300 }, 0.4f, 6 }, Ms{ 290 }).width >= 0, "liquid: never a negative size");

    expect(liquidBounds({ pill, lifted }, 4) == Rect{ 96, -32, 208, 112 }, "liquid: a frame draws around every shape, a margin wider");
    expect(liquidBounds({ LiquidShape{} }, 4) == Rect{} && liquidBounds({}, 4) == Rect{}, "liquid: nothing to draw");
}

} // namespace

void runMotionTests()
{
    for (float scale : {.85f, 1.f, 1.0625f, 1.275f, 1.7f, 2.f}) {
        auto k = profile::blurKernel(8*scale);
        float sum=k.centre, stripes=k.centre;
        for (int i=0; i<4; ++i) {
            sum+=2*k.weights[i];
            float fraction=k.offsets[i]-(2*i+1);
            stripes+=2*k.weights[i]*(2*fraction-1);
        }
        expect(near(sum,1) && std::abs(stripes)<.02f, "liquid: preserve flat fields and reject alternating 4px stripes across DPI levels");
    }
    profile::Lens lens;
    // At a flared corner and the tangent to the straight side, in card pixels.
    auto left = lens.liquidEdge(-8,54,480,334,32,0,8);
    auto right = lens.liquidEdge(488,54,480,334,32,0,8);
    auto side = lens.liquidEdge(0,62,480,334,32,8,8);
    expect(near(left.depth,0) && near(right.depth,0) && near(left.ny,1) && near(right.ny,1),
           "liquid: both nested corners meet the screen with a vertical normal");
    expect(near(side.depth,0) && near(side.nx,-1) && near(side.ny,0),
           "liquid: refraction joins the straight wall continuously");
    auto flush = lens.liquidEdge(0,54,480,334,32,0,0);
    auto floating = lens.liquidEdge(240,0,480,280,32,0,0);
    expect(near(flush.depth,0) && near(flush.nx,-1) && near(floating.ny,-1),
           "liquid: a missing ear and floating top have distinct normals");
    Tokens glass;
    float mid = lens.liquidSlope(glass.glassLiquidRim / 2, glass.glassLiquidRim);
    expect(lens.liquidSlope(0, glass.glassLiquidRim) == 1 && mid * glass.glassLiquidBend > 10 &&
           lens.liquidClarity(mid) > .5f && lens.liquidSlope(glass.glassLiquidRim, glass.glassLiquidRim) == 0 &&
           lens.liquidClarity(0) == 0, "Liquid bends the outer scene while the centre remains diffuse");
    // Antialiasing can include samples just outside the geometric edge.
    float fringe = lens.liquidSpecular({-.5f, .62f, .7846f});
    expect(fringe <= 1 && near(fringe, lens.liquidSpecular({0, .62f, .7846f})),
           "liquid: partial edge pixels cannot amplify the reflection");
    float previous = 0;
    bool readable = true;
    for (int step = 0; step <= 255; ++step) {
        float grey = step / 255.f;
        float base = grey * lens.liquidTransmit(grey, glass.glassLiquidDim);
        float highlight = lens.liquidHighlight(base, glass.glassLiquidLipOpacity);
        readable &= base >= previous && base + highlight < .35f;
        previous = base;
    }
    expect(readable && previous > .30f, "liquid: the centre brightens monotonically and the brightest lip stays below 35%");
    expect(lens.liquidTransmit(.25f, glass.glassLiquidDim) >= .75f &&
           lens.liquidHighlight(.20f, glass.glassLiquidLipOpacity) == glass.glassLiquidLipOpacity &&
           lens.liquidHighlight(previous, glass.glassLiquidLipOpacity) < glass.glassLiquidLipOpacity,
           "liquid: let darker scenes through with their full reflection and soften it on white");

    liquidShapeTests();
    springTests();
    morphTests();
    pulseTests();
    revealTests();
    staggerTests();
    sceneMotionTests();
    islandStyleMotionTests();
    handleAndDragTests();
    flingTests();
}

} // namespace cup::test
