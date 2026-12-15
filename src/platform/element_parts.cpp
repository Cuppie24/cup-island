#include "platform/element_parts.h"

#include "platform/effects.h"
#include "platform/log.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>

namespace cup::platform {
namespace {

using namespace winrt::Windows::UI::Composition;

// Composition rejects zero-length animations.
Ms atLeast1(Ms d) { return std::max(d, Ms{ 1 }); }

CompositionEasingFunction easeOf(Compositor const& c, Bezier curve)
{
    return c.CreateCubicBezierEasingFunction(toFloat2(curve.c1), toFloat2(curve.c2));
}

CompositionColorBrush brushOf(Compositor const& c, const Color& color) { return c.CreateColorBrush(toUiColor(color)); }

// How long, in wall time, until a running timeline reaches its end; nothing if it isn't moving.
std::optional<Ms> wallTimeLeft(const Timeline& timeline, Ms now)
{
    if (!timeline.playing || timeline.rate <= 0 || timeline.duration <= Ms{ 0 }) return std::nullopt;
    Ms left = timeline.duration - timeline.positionAt(now);
    Ms wall{ static_cast<long long>(static_cast<double>(left.count()) / timeline.rate) };
    if (wall <= Ms{ 0 }) return std::nullopt;
    return std::min(wall, Ms{ 24LL * 3600 * 1000 }); // Composition caps durations
}

// Breathing waveform: symmetric ease-in-out, so a bar slows at its top and bottom.
constexpr Bezier kBreath{ { 0.45f, 0.0f }, { 0.55f, 1.0f } };
// Peak height per bar (fraction of the frame), repeating: uneven looks alive.
constexpr float kPeaks[] = { 0.6f, 1.0f, 0.78f };

} // namespace

void fadeIn(Compositor const& c, Visual const& visual, float opacity, Ms delay, bool arrive)
{
    const Tokens& t = tokens();
    auto anim = c.CreateScalarKeyFrameAnimation();
    anim.InsertKeyFrame(0.0f, 0.0f);
    anim.InsertKeyFrame(1.0f, opacity, easeOf(c, t.morphEase));
    anim.Duration(atLeast1(t.contentFadeDuration));
    anim.DelayTime(delay);
    anim.DelayBehavior(AnimationDelayBehavior::SetInitialValueBeforeDelay);
    visual.StartAnimation(L"Opacity", anim);
    if (!arrive || t.reducedMotion || t.contentArriveScale >= 1.0f) return;
    // About its own middle (its CenterPoint), with a hint of overshoot: it
    // arrives instead of just showing up, and settles with the pill.
    float from = t.contentArriveScale;
    auto grow = c.CreateVector3KeyFrameAnimation();
    grow.InsertKeyFrame(0.0f, { from, from, 1.0f });
    grow.InsertKeyFrame(1.0f, { 1.0f, 1.0f, 1.0f }, easeOf(c, t.settleEase));
    grow.Duration(atLeast1(t.contentArriveDuration));
    grow.DelayTime(delay);
    grow.DelayBehavior(AnimationDelayBehavior::SetInitialValueBeforeDelay);
    visual.StartAnimation(L"Scale", grow);
}

void fadeTo(Compositor const& c, Visual const& visual, float opacity, Ms duration)
{
    auto anim = c.CreateScalarKeyFrameAnimation();
    anim.InsertKeyFrame(1.0f, opacity, easeOf(c, tokens().morphEase));
    anim.Duration(atLeast1(duration));
    visual.StartAnimation(L"Opacity", anim);
}

void fadeColor(CompositionObject const& target, const Color& color)
{
    fadeColor(target, color, recolorDuration(tokens()));
}

void fadeColor(CompositionObject const& target, const Color& color, Ms duration)
{
    // Animated from wherever it is, so a fade cut short by the next one carries on smoothly.
    auto anim = target.Compositor().CreateColorKeyFrameAnimation();
    // A recolour eases off the mark (recolorEase, decision 171); a quick fade keeps the compositor's own curve.
    if (auto curve = recolorCurve(tokens(), duration)) anim.InsertKeyFrame(1.0f, toUiColor(color), easeOf(target.Compositor(), *curve));
    else anim.InsertKeyFrame(1.0f, toUiColor(color));
    anim.Duration(atLeast1(duration));
    // Straight from colour to colour. The default goes round the hue wheel, so
    // orange to teal passed through a bright green: a second change (decision 051).
    anim.InterpolationColorSpace(CompositionColorSpace::Rgb);
    target.StartAnimation(L"Color", anim);
}

void fadeInSurface(SpriteVisual const& host, CompositionDrawingSurface const& fresh, Ms duration)
{
    auto c = host.Compositor();
    auto brush = host.Brush().try_as<CompositionSurfaceBrush>();
    if (!brush) return;
    // Old over new, not new over old: a fading-in picture's soft rounded edge
    // let the old one's (the light placeholder) show through as a thin rim.
    auto old = c.CreateSpriteVisual();
    old.RelativeSizeAdjustment({ 1.0f, 1.0f });
    old.Brush(c.CreateSurfaceBrush(brush.Surface()));
    host.Children().InsertAtTop(old);
    brush.Surface(fresh);
    auto batch = c.CreateScopedBatch(CompositionBatchTypes::Animation);
    fadeTo(c, old, 0.0f, duration);
    batch.End();
    batch.Completed([host, old](auto&&, auto&&) { host.Children().Remove(old); });
}

void glideFrom(Compositor const& c, Visual const& visual, wfn::float3 from, wfn::float3 to, Ms duration)
{
    const Tokens& t = tokens();
    visual.Offset(to);
    if (t.reducedMotion) return;
    auto anim = c.CreateVector3KeyFrameAnimation();
    anim.InsertKeyFrame(0.0f, from);
    anim.InsertKeyFrame(1.0f, to, easeOf(c, t.morphEase));
    anim.Duration(atLeast1(duration > Ms{ 0 } ? duration : t.scrollDuration)); // as a list's rows glide (decision 029)
    visual.StartAnimation(L"Offset", anim);
}

void slideFrame(Compositor const& c, Visual const& visual, Rect was, Rect to, Ms duration)
{
    const Tokens& t = tokens();
    visual.Offset({ to.x, to.y, 0 });
    visual.Size({ to.width, to.height });
    if (t.reducedMotion || was == to) return;
    auto move = c.CreateVector3KeyFrameAnimation();
    move.InsertKeyFrame(0.0f, { was.x, was.y, 0 });
    move.InsertKeyFrame(1.0f, { to.x, to.y, 0 }, easeOf(c, t.morphEase));
    move.Duration(atLeast1(duration));
    visual.StartAnimation(L"Offset", move);
    auto size = c.CreateVector2KeyFrameAnimation();
    size.InsertKeyFrame(0.0f, { was.width, was.height });
    size.InsertKeyFrame(1.0f, { to.width, to.height }, easeOf(c, t.morphEase));
    size.Duration(atLeast1(duration));
    visual.StartAnimation(L"Size", size);
}

void resizeFrom(Compositor const& c, Visual const& visual, Vec2 from, Vec2 to, wfn::float3 was, wfn::float3 at, Ms duration)
{
    const Tokens& t = tokens();
    visual.Offset(at);
    if (t.reducedMotion || to.x <= 0 || to.y <= 0) return;
    // Scaled about its middle (its CenterPoint), a visual's corner moves: its
    // offset starts that much back, on the same curve, so the corner goes
    // straight from where it was to where it is.
    wfn::float3 scale{ from.x / to.x, from.y / to.y, 1.0f };
    wfn::float3 start{ was.x - to.x / 2 * (1 - scale.x), was.y - to.y / 2 * (1 - scale.y), 0.0f };
    auto grow = c.CreateVector3KeyFrameAnimation();
    grow.InsertKeyFrame(0.0f, scale);
    grow.InsertKeyFrame(1.0f, { 1.0f, 1.0f, 1.0f }, easeOf(c, t.morphEase));
    grow.Duration(atLeast1(duration));
    visual.StartAnimation(L"Scale", grow);
    auto move = c.CreateVector3KeyFrameAnimation();
    move.InsertKeyFrame(0.0f, start);
    move.InsertKeyFrame(1.0f, at, easeOf(c, t.morphEase));
    move.Duration(atLeast1(duration));
    visual.StartAnimation(L"Offset", move);
}

void unroll(Compositor const& c, Visual const& visual, Vec2 size, wfn::float3 at, bool in, std::function<void()> done)
{
    const Tokens& t = tokens();
    if (t.reducedMotion || size.x <= 0 || size.y <= 0) {
        if (done) done();
        return;
    }
    // Scaled about its middle, its left end would move: its offset goes with it, on the same curve (as resizeFrom).
    wfn::float3 folded{ std::min(1.0f, size.y / size.x), 1.0f, 1.0f }, whole{ 1.0f, 1.0f, 1.0f };
    wfn::float3 foldedAt{ at.x - size.x / 2 * (1 - folded.x), at.y, 0.0f };
    Ms duration = atLeast1(t.openButtonDuration);
    auto batch = c.CreateScopedBatch(CompositionBatchTypes::Animation);
    auto grow = c.CreateVector3KeyFrameAnimation();
    grow.InsertKeyFrame(0.0f, in ? folded : whole);
    grow.InsertKeyFrame(1.0f, in ? whole : folded, easeOf(c, t.morphEase));
    grow.Duration(duration);
    visual.StartAnimation(L"Scale", grow);
    auto move = c.CreateVector3KeyFrameAnimation();
    move.InsertKeyFrame(0.0f, in ? foldedAt : at);
    move.InsertKeyFrame(1.0f, in ? at : foldedAt, easeOf(c, t.morphEase));
    move.Duration(duration);
    visual.StartAnimation(L"Offset", move);
    if (!in) fadeTo(c, visual, 0.0f, t.openButtonDuration);
    batch.End();
    if (done) batch.Completed([done](auto&&, auto&&) { done(); });
}

void playScale(Compositor const& c, Visual const& visual, float scale, Ms duration, Bezier curve)
{
    auto anim = c.CreateVector3KeyFrameAnimation();
    anim.InsertKeyFrame(1.0f, { scale, scale, 1.0f }, easeOf(c, curve));
    anim.Duration(atLeast1(duration));
    visual.StartAnimation(L"Scale", anim); // replaces whatever was animating Scale
}

// --- Progress ----------------------------------------------------------------

float progressOverhang() { return tokens().progressKnobSize / 2; }

ProgressParts createProgress(Compositor const& c, Vec2 frame, const Color& accent, bool wavy, bool pinned, ID2D1Factory* factory)
{
    const Tokens& t = tokens();
    float h = t.progressHeight, x = progressOverhang(), y = (frame.y - h) / 2;
    auto bar = [&](float width, CompositionColorBrush const& brush) {
        auto geometry = c.CreateRoundedRectangleGeometry();
        geometry.Size({ width, h });
        geometry.Offset({ x, y });
        geometry.CornerRadius({ h / 2, h / 2 });
        auto shape = c.CreateSpriteShape(geometry);
        shape.FillBrush(brush);
        return std::pair{ geometry, shape };
    };

    ProgressParts parts;
    parts.visual = c.CreateShapeVisual();
    parts.track = brushOf(c, t.trackColor);
    parts.accent = brushOf(c, accent);
    parts.knobBrush = brushOf(c, t.knobColor);
    auto [track, trackShape] = bar(frame.x, parts.track);
    parts.visual.Shapes().Append(trackShape);
    auto [fill, fillShape] = bar(0, parts.accent);
    parts.visual.Shapes().Append(fillShape);
    parts.fill = fill;
    if (wavy) parts.wave = createWave(c, factory, frame, parts.accent, fill);
    parts.pinned = parts.wave.visual && pinned;
    if (parts.wave.visual) {
        // The wave is the filled part (decision 167). The fill stays, unseen: its width is what
        // playback animates, and the wave's head, the knob and the track read it.
        fillShape.FillBrush(brushOf(c, Color{ 0, 0, 0, 0 }));
        parts.wave.visual.Offset({ x, 0.0f, 0.0f });
        parts.visual.Children().InsertAtTop(parts.wave.visual);
        // The track starts past the head, and past the knob with a little gap if there is one.
        float gap = parts.pinned ? t.progressPinWidth / 2 + t.progressPinGap : 0.0f;
        auto start = c.CreateExpressionAnimation(L"Vector2(Min(fill.Offset.X + fill.Size.X + gap, fill.Offset.X + width), fill.Offset.Y)");
        start.SetReferenceParameter(L"fill", fill);
        start.SetScalarParameter(L"gap", gap);
        start.SetScalarParameter(L"width", frame.x);
        track.StartAnimation(L"Offset", start);
        auto rest = c.CreateExpressionAnimation(L"Vector2(Max(width - fill.Size.X - gap, 0), fill.Size.Y)");
        rest.SetReferenceParameter(L"fill", fill);
        rest.SetScalarParameter(L"gap", gap);
        rest.SetScalarParameter(L"width", frame.x);
        track.StartAnimation(L"Size", rest);
    }

    // The knob is bound to the fill's live (animating) end, so it tracks
    // playback on the compositor with no app code per frame.
    auto center = c.CreateExpressionAnimation(L"Vector2(fill.Offset.X + fill.Size.X, fill.Offset.Y + fill.Size.Y / 2)");
    center.SetReferenceParameter(L"fill", fill);
    if (parts.pinned) {
        // A wavy bar's (decision 167): an upright pill on the bar's line at the wave's head, where
        // the wave has straightened to meet it. Always there; showKnob grows it under the pointer.
        // In a layer over the wave, which is a child visual and so over every shape of the bar's own.
        float w = t.progressPinWidth, tall = t.progressPinHeight;
        auto pin = c.CreateRoundedRectangleGeometry();
        pin.Size({ w, tall });
        pin.CornerRadius({ w / 2, w / 2 });
        auto corner = c.CreateExpressionAnimation(L"Vector2(fill.Offset.X + fill.Size.X - half, top)");
        corner.SetReferenceParameter(L"fill", fill);
        corner.SetScalarParameter(L"half", w / 2);
        corner.SetScalarParameter(L"top", (frame.y - tall) / 2);
        pin.StartAnimation(L"Offset", corner);
        parts.knob = c.CreateSpriteShape(pin);
        parts.knob.FillBrush(parts.knobBrush);
        parts.knob.StartAnimation(L"CenterPoint", center); // grows from its own middle
        auto top = c.CreateShapeVisual();
        top.RelativeSizeAdjustment({ 1.0f, 1.0f });
        top.Shapes().Append(parts.knob);
        parts.visual.Children().InsertAtTop(top);
        return parts;
    }
    float r = t.progressKnobSize / 2;
    auto knob = c.CreateEllipseGeometry();
    knob.Radius({ r, r });
    knob.StartAnimation(L"Center", center);
    parts.knob = c.CreateSpriteShape(knob);
    parts.knob.FillBrush(parts.knobBrush);
    parts.knob.StartAnimation(L"CenterPoint", center); // grows from its own middle
    parts.knob.Scale({ 0.0f, 0.0f });
    parts.visual.Shapes().Append(parts.knob);
    return parts;
}

void armProgress(Compositor const& c, CompositionRoundedRectangleGeometry const& fill, const Timeline& timeline,
                 float width, Ms now)
{
    float height = tokens().progressHeight;
    float from = timeline.fractionAt(now) * width;
    holdProgress(fill, from);
    auto wall = wallTimeLeft(timeline, now);
    if (!wall) return;
    auto anim = c.CreateVector2KeyFrameAnimation();
    anim.InsertKeyFrame(0.0f, { from, height });
    anim.InsertKeyFrame(1.0f, { width, height }, c.CreateLinearEasingFunction());
    anim.Duration(*wall);
    fill.StartAnimation(L"Size", anim);
}

void holdProgress(CompositionRoundedRectangleGeometry const& fill, float fillWidth)
{
    fill.StopAnimation(L"Size");
    fill.Size({ fillWidth, tokens().progressHeight });
}

void showKnob(Compositor const& c, CompositionSpriteShape const& knob, bool visible, bool pinned)
{
    // A plain bar's knob is there only under the pointer; a wavy bar's always, and bigger then (decision 167).
    float s = pinned ? (visible ? std::max(tokens().progressPinGrow, 1.0f) : 1.0f) : (visible ? 1.0f : 0.0f);
    auto anim = c.CreateVector2KeyFrameAnimation();
    anim.InsertKeyFrame(1.0f, { s, s }, easeOf(c, tokens().morphEase));
    anim.Duration(atLeast1(tokens().hoverFadeDuration));
    knob.StartAnimation(L"Scale", anim);
}

// --- Ring --------------------------------------------------------------------

RingParts createRing(Compositor const& c, Vec2 frame, const Color& accent, float thickness)
{
    float r = std::max(0.0f, std::min(frame.x, frame.y) / 2 - thickness / 2); // the stroke stays inside the frame
    wfn::float2 centre{ frame.x / 2, frame.y / 2 };
    auto circle = [&](CompositionColorBrush const& brush) {
        auto geometry = c.CreateEllipseGeometry();
        geometry.Center(centre);
        geometry.Radius({ r, r });
        auto shape = c.CreateSpriteShape(geometry);
        shape.StrokeBrush(brush);
        shape.StrokeThickness(thickness);
        shape.StrokeStartCap(CompositionStrokeCap::Round);
        shape.StrokeEndCap(CompositionStrokeCap::Round);
        return std::pair{ geometry, shape };
    };

    RingParts parts;
    parts.visual = c.CreateShapeVisual();
    parts.track = brushOf(c, tokens().trackColor);
    parts.accent = brushOf(c, accent);
    parts.visual.Shapes().Append(circle(parts.track).second);
    auto [arc, arcShape] = circle(parts.accent);
    // An ellipse's path starts at 3 o'clock: turn it so the arc starts at 12.
    arcShape.CenterPoint(centre);
    arcShape.RotationAngleInDegrees(-90.0f);
    arc.TrimEnd(0.0f);
    parts.visual.Shapes().Append(arcShape);
    parts.arc = arc;
    return parts;
}

void armRing(Compositor const& c, CompositionEllipseGeometry const& arc, const Timeline& timeline, Ms now)
{
    float from = timeline.fractionAt(now);
    arc.StopAnimation(L"TrimEnd");
    arc.TrimEnd(from);
    auto wall = wallTimeLeft(timeline, now);
    if (!wall) return;
    auto anim = c.CreateScalarKeyFrameAnimation();
    anim.InsertKeyFrame(0.0f, from);
    anim.InsertKeyFrame(1.0f, 1.0f, c.CreateLinearEasingFunction());
    anim.Duration(*wall);
    arc.StartAnimation(L"TrimEnd", anim);
}

// --- Waveform ----------------------------------------------------------------

WaveformParts createWaveform(Compositor const& c, Vec2 frame, const Color& accent)
{
    const Tokens& t = tokens();
    size_t count = std::max<size_t>(t.waveformBarCount, 1);
    float w = t.waveformBarWidth, gap = t.waveformBarGap;
    float x = (frame.x - (static_cast<float>(count) * w + static_cast<float>(count - 1) * gap)) / 2;

    WaveformParts parts;
    parts.visual = c.CreateShapeVisual();
    parts.accent = brushOf(c, accent);
    for (size_t i = 0; i < count; ++i) {
        auto bar = c.CreateRoundedRectangleGeometry();
        bar.CornerRadius({ w / 2, w / 2 });
        bar.Size({ w, w }); // a dot until it plays
        // Stays vertically centred at whatever height it's animating through.
        auto offset = c.CreateExpressionAnimation(L"Vector2(left, (height - bar.Size.Y) / 2)");
        offset.SetReferenceParameter(L"bar", bar);
        offset.SetScalarParameter(L"left", x + static_cast<float>(i) * (w + gap));
        offset.SetScalarParameter(L"height", frame.y);
        bar.StartAnimation(L"Offset", offset);
        auto shape = c.CreateSpriteShape(bar);
        shape.FillBrush(parts.accent);
        parts.visual.Shapes().Append(shape);
        parts.bars.push_back(bar);
    }
    return parts;
}

void animateWaveform(Compositor const& c, const WaveformParts& parts, float height, bool active)
{
    const Tokens& t = tokens();
    float w = t.waveformBarWidth;
    for (size_t i = 0; i < parts.bars.size(); ++i) {
        auto anim = c.CreateVector2KeyFrameAnimation();
        if (!active) {
            // Paused: each bar settles from wherever it is into a still dot.
            anim.InsertKeyFrame(1.0f, { w, w }, easeOf(c, t.morphEase));
            anim.Duration(atLeast1(t.contentFadeDuration));
        } else {
            float peak = std::max(w, height * kPeaks[i % std::size(kPeaks)]);
            anim.InsertKeyFrame(0.0f, { w, w });
            anim.InsertKeyFrame(0.5f, { w, peak }, easeOf(c, kBreath));
            anim.InsertKeyFrame(1.0f, { w, w }, easeOf(c, kBreath));
            // Neighbours run slightly slower, so the bars drift in and out of step.
            anim.Duration(atLeast1(t.waveformPeriod + t.waveformPeriod * static_cast<long long>(i) / 6));
            anim.IterationBehavior(AnimationIterationBehavior::Forever);
        }
        parts.bars[i].StartAnimation(L"Size", anim);
    }
}

// --- Button ------------------------------------------------------------------

ButtonParts createButton(Compositor const& c, Vec2 frame, float cornerRadius, CompositionDrawingSurface const& glyph,
                         const Color& hover)
{
    auto shape = c.CreateRoundedRectangleGeometry();
    shape.Size(toFloat2(frame));
    shape.CornerRadius({ cornerRadius, cornerRadius });
    ButtonParts parts;
    parts.hover = brushOf(c, hover);
    auto fill = c.CreateSpriteShape(shape);
    fill.FillBrush(parts.hover);

    parts.highlight = c.CreateShapeVisual();
    parts.highlight.Size(toFloat2(frame));
    parts.highlight.Shapes().Append(fill);
    parts.highlight.Opacity(0.0f);

    auto glyphVisual = c.CreateSpriteVisual();
    glyphVisual.Brush(c.CreateSurfaceBrush(glyph));
    glyphVisual.Size(toFloat2(frame));

    parts.visual = c.CreateContainerVisual();
    parts.visual.Children().InsertAtTop(parts.highlight);
    parts.visual.Children().InsertAtTop(glyphVisual);
    parts.glyph = glyphVisual;
    return parts;
}

// --- Swimming text -----------------------------------------------------------

MarqueeBrush createMarqueeBrush(Compositor const& c, CompositionDrawingSurface const& surface, Vec2 visualSize, float fadeWidth,
                                float travel, CompositionColorBrush const& ink)
{
    const Tokens& t = tokens();
    auto text = c.CreateSurfaceBrush(surface);
    text.Stretch(CompositionStretch::None); // natural size, pinned left: the visual is a window onto it
    text.HorizontalAlignmentRatio(0.0f);
    text.VerticalAlignmentRatio(0.0f);

    Ms scroll{ static_cast<long long>(travel / std::max(t.marqueeSpeed, 1.0f) * 1000.0f) };
    Ms total = atLeast1(t.marqueePause + scroll);
    float hold = static_cast<float>(t.marqueePause.count()) / static_cast<float>(total.count());
    auto anim = c.CreateVector2KeyFrameAnimation();
    anim.InsertKeyFrame(0.0f, { 0.0f, 0.0f });
    if (hold > 0.0f && hold < 1.0f) anim.InsertKeyFrame(hold, { 0.0f, 0.0f });
    anim.InsertKeyFrame(1.0f, { -travel, 0.0f }, c.CreateLinearEasingFunction());
    anim.Duration(total);
    anim.IterationBehavior(AnimationIterationBehavior::Forever);
    text.StartAnimation(L"Offset", anim);

    // Soft edges: text dissolves where it enters and leaves instead of being cut.
    float fade = std::clamp(fadeWidth / std::max(visualSize.x, 1.0f), 0.0f, 0.5f);
    auto mask = c.CreateLinearGradientBrush();
    mask.StartPoint({ 0.0f, 0.0f });
    mask.EndPoint({ 1.0f, 0.0f });
    const std::pair<float, std::uint8_t> stops[] = { { 0.0f, 0 }, { fade, 255 }, { 1.0f - fade, 255 }, { 1.0f, 0 } };
    // An opacity mask: only alpha matters, so it's not a colour token.
    for (auto [offset, alpha] : stops)
        mask.ColorStops().Append(c.CreateColorGradientStop(offset, winrt::Windows::UI::Color{ alpha, 255, 255, 255 }));

    if (ink) {
        // Each layer source-in the ones before: the edges' alpha, the text's
        // in it, the colour in both. One effect, nothing nested (decision 100).
        static bool refused = false;
        if (!refused) {
            try {
                using wuc::CompositionEffectSourceParameter;
                auto effect = composite(L"Swim", D2D1_COMPOSITE_MODE_SOURCE_IN,
                                        { CompositionEffectSourceParameter(L"Edges"), CompositionEffectSourceParameter(L"Text"),
                                          CompositionEffectSourceParameter(L"Ink") });
                auto brush = c.CreateEffectFactory(effect).CreateBrush();
                brush.SetSourceParameter(L"Edges", mask);
                brush.SetSourceParameter(L"Text", text);
                brush.SetSourceParameter(L"Ink", ink);
                return { brush, true };
            } catch (winrt::hresult_error const& e) {
                refused = true;
                logLine("swimming text: its colour can't fade (0x%08lx): redrawn at once", static_cast<unsigned long>(e.code()));
            }
        }
    }
    auto brush = c.CreateMaskBrush();
    brush.Source(text);
    brush.Mask(mask);
    return { brush, false };
}

} // namespace cup::platform
