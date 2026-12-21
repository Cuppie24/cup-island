#include "platform/pill_renderer.h"
#include "platform/log.h"

#include "core/liquid_glass.h"
#include "core/motion.h"
#include "core/tokens.h"
#include "core/tokens_json.h"
#include "platform/blob_shape.h"
#include "platform/element_painting.h"
#include "platform/element_parts.h"
#include "platform/field_painting.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace cup::platform {

void PillRenderer::build(wuc::Compositor const& c, wuc::ContainerVisual const& root, const Scene& initial)
{
    queue_ = winrt::Windows::System::DispatcherQueue::GetForCurrentThread();
    compositor_ = c;
    device_.create(c);
    applied_ = tokens();
    live_ = c.CreateContainerVisual();
    live_.RelativeSizeAdjustment({1, 1});
    root.Children().InsertAtTop(live_);
    buildLayers(device_, live_, initial);
    apply(initial, {});
    liquid_.onLost = [this] {
        liquidFailed_ = true; // the frosted glass, until liquid is picked again
        pill_.setLiquid(nullptr);
    };
    // A fresh picture is up: the open card fades to it (if it's still open).
    liquid_.onReady = [this] { pill_.showLiquid(liquidDrawn(tokens(), cardOpen_)); };
    syncLiquid();
}

void PillRenderer::buildLayers(GraphicsDevice& device, const wuc::ContainerVisual& root, const Scene& initial)
{
    pill_.build(compositor_, device, root, initial.size, initial.offset);
    bubble_.build(compositor_, device, root, {}, initial.bubbleTuck);
    bridge_.build(compositor_, root, pill_, bubble_);
    menu_.build(compositor_, device, root);
}

void PillRenderer::syncLiquid()
{
    const Tokens& t = tokens();
    bool wanted = compositor_ && window_ && t.glass && t.glassStyle == GlassStyle::Liquid;
    if (!wanted) {
        liquidFailed_ = false;
        if (!liquid_.running()) return;
        pill_.setLiquid(nullptr);
        liquid_.stop();
        return;
    }
    if (!liquid_.running()) {
        if (!cardOpen_ || liquidFailed_) return; // defer even the D3D device until the first open
        if (!liquid_.start(compositor_, window_)) {
            liquidFailed_ = true;
            return;
        }
    }
    // The pill only: the bubble is never an open card (decision 172).
    pill_.setLiquid(liquid_.picture());
    liquid_.refresh(); // the tokens it draws with may be new
    activateLiquid();
}

void PillRenderer::layerChanged()
{
    if (!liquid_.running()) return;
    pill_.setLiquid(nullptr);
    liquid_.stop();
    syncLiquid();
}

void PillRenderer::activateLiquid()
{
    if (!liquid_.running()) return;
    bool drawn = liquidDrawn(tokens(), cardOpen_);
    // Collapsing: the frosted glass back at once, as the capture stops. Opening: onReady shows it.
    if (!drawn) pill_.showLiquid(false);
    liquid_.setActive(drawn);
}

void PillRenderer::placeLiquid(const Scene& scene, const Motion& morph)
{
    const Motion atOnce{ Ms{ 0 }, 0, 0 }; // dragged: it's where the pointer is
    Vec2 size = scene.size;
    // Each shape's flared corners as apply() gives them to its Blob (setEars).
    bool attached = !scene.floating;
    bool pillLeft = attached && !scene.flushLeft, pillRight = attached && !(scene.flushRight && !scene.bubble);
    if (scene.lifted) liquid_.place(0, { scene.offset.x, scene.offset.y, size.x, size.y }, false, false, false, atOnce);
    else liquid_.place(0, { scene.offset.x, scene.offset.y, size.x, size.y }, attached, pillLeft, pillRight, towardSize(morph, size));
    // Split never has a refracting surface (172).
}

void PillRenderer::refreshAnimations(bool everything)
{
    if (everything || tokens().reducedMotion) cancelReveal();
    bool coloursOnly = !everything && onlyColorsDiffer(applied_, tokens());
    applied_ = tokens();
    pill_.refreshAnimations(coloursOnly);
    bubble_.refreshAnimations(coloursOnly);
    bridge_.refreshAnimations();
    menu_.refresh(coloursOnly);
    measured_.clear();
    syncLiquid(); // glass on or off, or another style (decision 165)
}

float PillRenderer::measure(const Text& text)
{
    if (!device_.dwrite()) return 0; // before build(): nothing laid out needs it yet
    auto key = std::make_pair(text.value, text.style);
    auto it = measured_.find(key);
    if (it != measured_.end()) return it->second;
    // Titles change with every track: don't grow forever. Roomy, as wrapping
    // to-dos measure each of their words (decision 045).
    if (measured_.size() > 2048) measured_.clear();
    return measured_[key] = measureText(device_.dwrite(), text);
}

std::size_t PillRenderer::caretAt(const Placed& element, Vec2 point)
{
    if (!device_.dwrite()) return 0;
    Vec2 size{ element.frame.width, element.frame.height };
    Vec2 local{ point.x - element.frame.x, point.y - element.frame.y }; // drawn from the frame's corner, at its size (element_visuals paint)
    if (auto* input = std::get_if<TextInput>(&element.item)) return platform::caretAt(device_.dwrite(), *input, size, local);
    if (auto* text = std::get_if<Text>(&element.item)) return platform::caretAt(device_.dwrite(), *text, size, local);
    return 0;
}

std::optional<std::size_t> PillRenderer::caretOnLine(const Placed& field, int direction)
{
    auto* input = std::get_if<TextInput>(&field.item);
    if (!device_.dwrite() || !input) return std::nullopt;
    return platform::caretOnLine(device_.dwrite(), *input, { field.frame.width, field.frame.height }, direction);
}

void PillRenderer::moveLift(const Scene& scene)
{
    pill_.lift(scene, {});
    if (cardOpen_) placeLiquid(scene, Motion{ Ms{ 0 } });
}

void PillRenderer::placeLayers(const Scene& scene, const SceneMotion& motion)
{
    // Geometry first, content later (decision 012). Building content means new
    // surfaces and Direct2D drawing for every element that appears, and while
    // this handler runs, Composition can't commit the new Size: the morph
    // would start only after all of it, which reads as lag on mouse-up.
    // Place first so the cursor expression knows its landing target.
    // Fade the outgoing layout in the same commit as the first size
    // change. Painting the incoming elements still runs on the queue.
    bool switchingCard = cardOpen_ != (scene.mode == Mode::Expanded);
    if (switchingCard) pill_.switchContentLayer(scene.mode == Mode::Expanded);
    pill_.setStanding(scene.standing); // before it's placed: the shape it morphs as (decision 181)
    pill_.setFloating(scene, motion.morph);
    pill_.place(scene.size, scene.offset, motion.morph);
    pill_.lift(scene, motion.fling);
    cardOpen_ = scene.mode == Mode::Expanded;
    if (!cardOpen_) activateLiquid(); // stop capture before changing the outline (172)
    placeLiquid(scene, motion.morph);
    if (cardOpen_) {
        if (!liquid_.running()) syncLiquid();
        else activateLiquid();
    }
    if (motion.pulse) pill_.pulse();
    if (switchingCard || motion.reveal > Ms{ 0 }) revealAt_ = std::chrono::steady_clock::now() + motion.reveal;
    // A side flush with the screen's edge has no ear: it would hang off the
    // monitor. In Split the right edge is the bubble's.
    pill_.setEars(!scene.flushLeft, !(scene.flushRight && !scene.bubble));
    pill_.setHighlighted(scene.dropTarget);
    pill_.setCard(scene.mode == Mode::Expanded); // the open card's glow (decision 166); the bubble never is one
    const TabStrip* tabs = scene.tabs ? &*scene.tabs : nullptr;
    // The page row (decision 165): the shown page's icon lit, the shape gliding to a newly picked one.
    std::optional<Rect> lit = tabs && tabs->active ? std::optional<Rect>(tabs->tabs[*tabs->active].lit) : std::nullopt;
    pill_.setSelectedTab(lit, lit ? tabs->tabs[*tabs->active].radius : 0);
    // Nothing left that lights up as an area: drop a stale hover. A list row's
    // stays: the app re-aims it after every scene, and clearing it here would
    // blink it on each tick of a countdown on the same card.
    bool listRows = std::any_of(scene.elements.begin(), scene.elements.end(), [](const Placed& p) { return p.listRow.has_value(); });
    if (!tabs && !listRows) pill_.setHovered(std::nullopt, 0);
    pill_.setBadges(scene.badges, scene.accentBadges);
    // A row's menu at once, not with the queued content: it answers a click or a key (decision 086).
    menu_.show(scene.menu, scene.offset, scene.now);

    // While the bubble is dragged it just follows the cursor: no neck, no
    // other motion (decision 007). The neck is for budding and settling.
    const BubbleScene* bubble = scene.bubble ? &*scene.bubble : nullptr;
    bubble_.setFloating(scene, motion.morph);
    bridge_.setEnabled(!(bubble && bubble->dragCentre));
    if (bubble) {
        bubble_.place({ bubble->frame.width, bubble->frame.height }, { bubble->frame.x, bubble->frame.y }, motion.morph);
        bubble_.setEars(true, !scene.flushRight);
        bubble_.follow(bubble->dragCentre, motion.fling);
    } else {
        // No bubble: shrink into the pill (it buds back out of the same spot).
        bubble_.follow(std::nullopt);
        bubble_.place({}, scene.bubbleTuck, motion.morph);
    }
}

void PillRenderer::apply(const Scene& scene, const SceneMotion& motion)
{
    if (outgoing_ && (!outgoing_.Parent() || scene.lifted || interactiveBounds(scene) != revealBounds_)) cancelReveal();
    placeLayers(scene, motion);
    // Low priority runs after the compositor's own commit work. Only the
    // latest scene matters, so a burst of applies (pointer moves) queues one call.
    bool queued = pendingContent_.has_value();
    pendingContent_ = scene;
    auto run = [this] {
        // Outside the window procedure's try: an escaping exception would end the process.
        try {
            applyContent();
        } catch (winrt::hresult_error const& e) {
            logLine("WinRT error building content: 0x%08x %ls", static_cast<unsigned int>(e.code()), e.message().c_str());
        } catch (std::exception const& e) {
            logLine("Exception building content: %s", e.what()); // bad_alloc and co.: also fatal if let out
        }
    };
    if (!queued && !queue_.TryEnqueue(winrt::Windows::System::DispatcherQueuePriority::Low, run))
        run(); // queue shutting down: do it now
}

void PillRenderer::applyContent()
{
    if (!pendingContent_) return;
    Scene scene = *std::exchange(pendingContent_, std::nullopt);
    auto start = std::chrono::steady_clock::now();
    Ms reveal = std::max(Ms{ 0 }, std::chrono::duration_cast<Ms>(revealAt_ - start)); // what's left of it after the queue
    // The same card around a cover of another size (decision 180): it resizes and the rest glides.
    Ms glideFor = shownContent_ && coverResized(*shownContent_, scene) ? tokens().coverResizeDuration : Ms{ 0 };
    bool compact = !scene.handle && (scene.mode == Mode::Idle || scene.mode == Mode::Compact || scene.mode == Mode::Split);
    bool fromHandle = shownContent_ && shownContent_->handle && compact && !tokens().reducedMotion;
    pill_.setContent(scene.elements, scene.now, reveal, glideFor, fromHandle, compact);
    shownContent_ = scene;
    pill_.setToasts(scene.toasts, scene.now); // floating over it (decisions 071, 208)
    bubble_.setContent(scene.bubble ? scene.bubble->elements : std::vector<Placed>{}, scene.now, reveal);

    // Debug builds have a console: flag slow content builds when chasing lag.
    auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    if (took.count() > 8) {
        logLine("content took %lld ms", static_cast<long long>(took.count()));
    }
}

} // namespace cup::platform
