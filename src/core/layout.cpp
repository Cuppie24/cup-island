#include "core/layout.h"

#include "core/badges.h"
#include "core/dialog.h"
#include "core/item_metrics.h"
#include "core/toast_stack.h"
#include "core/lift.h"
#include "core/menu.h"
#include "core/slot_layout.h"
#include "core/split.h"
#include "core/tabs.h"
#include "core/tokens.h"

#include <algorithm>
#include <cmath>

namespace cup {
namespace {

Source sourceFor(const IslandState& s, Mode mode)
{
    if (mode == Mode::Alert) return { &s.alert->content, s.alert->providerId, s.alert->activityId };
    if (mode != Mode::Compact && mode != Mode::Split && mode != Mode::Expanded) return {};
    if (mode != Mode::Expanded) return { &s.activities[0].content, s.activities[0].providerId, s.activities[0].id }; // the top one
    // Expanded shows the card that was opened: an activity's, else a dormant panel's (decision 009).
    const Draft* draft = s.draft ? &*s.draft : nullptr; // fills its TextInput (decision 016)
    const ListDrag* drag = s.listDrag ? &*s.listDrag : nullptr; // lists: decision 029
    if (const Activity* a = findActivity(s, s.expandedId)) return { &a->content, a->providerId, a->id, draft, &s.scrolls, drag, &s.keptText };
    if (const Panel* p = findPanel(s, s.expandedId)) return { &p->content, p->providerId, p->id, draft, &s.scrolls, drag, &s.keptText };
    return {};
}

} // namespace

bool stacked(const Content& c) { return c.card != CardLayout::Standard; }

float coverSize(const Content& c) { return c.smallCover ? tokens().smallCoverSize : tokens().expandedArtSize; }

namespace {

// That stack's frame: the card less its padding. A List card's is narrower
// and centred (decision 030): a few short rows don't need the island's width.
Rect stackFrame(const Content& c, Vec2 size)
{
    const Tokens& t = tokens();
    float p = t.expandedPadding;
    if (c.card != CardLayout::List && c.card != CardLayout::Search) return { p, p, std::max(0.0f, size.x - 2 * p), size.y - 2 * p };
    float width = std::max(0.0f, size.x - 2 * (p + t.listCardInset));
    if (c.card == CardLayout::List) width = std::min(width, t.listCardWidth); // Search's rows use its whole width
    float top = p + t.listCardVerticalInset; // room above and below: a page of settings, not a packed activity card
    return { (size.x - width) / 2, top, width, std::max(0.0f, size.y - 2 * top) };
}

} // namespace

// A stacked card grows to fit its rows (a to-do list), never below Expanded's
// size and never past `most` (the canvas, on the island: decision 016).
float centredCardHeight(const Source& source, Vec2 size, float most, const MeasureText& measure)
{
    const Tokens& t = tokens();
    const Content& c = *source.content;
    Rect frame = stackFrame(c, size);
    // A page within the card keeps the card's main view's height (Content::sizedLike, decision 070).
    const Slot& sizing = c.sizedLike.empty() ? c.expandedCenter : c.sizedLike;
    float needed = slotHeight(sizing, { frame.x, frame.y, frame.width, size.y }, source, measure) + 2 * frame.y;
    // A List card (Settings) is never as squeezed as an activity's: listCardMinHeight at least.
    float least = c.card == CardLayout::List   ? std::max(t.expandedSize.y, t.listCardMinHeight)
                  : c.card == CardLayout::Search ? 0.0f // as tall as its rows: the field alone, then its results
                                                 : t.expandedSize.y;
    return std::clamp(needed, least, std::max(least, most));
}

float standardCardHeight(const Source& source, Vec2 size, float most, const MeasureText& measure)
{
    const Tokens& t = tokens();
    const Slot& under = source.content->expandedBottom;
    float p = t.expandedPadding, top = p + coverSize(*source.content) + t.slotGap; // as slotFrames puts the bottom slot
    float bottom = under.empty() ? 0 : slotHeight(under, { p, top, std::max(0.0f, size.x - 2 * p), size.y }, source, measure);
    return std::clamp(top + bottom + p, t.expandedSize.y, std::max(t.expandedSize.y, most));
}

namespace {

// The padding a mode keeps on every side of its content.
float paddingFor(Mode mode)
{
    const Tokens& t = tokens();
    switch (mode) {
    case Mode::Compact:
    case Mode::Split: return t.compactInset;
    case Mode::Alert: return t.alertPadding;
    case Mode::Expanded: return t.expandedPadding;
    default: return 0;
    }
}

// Where each slot sits inside the pill (PS §5.1). Every slot keeps the mode's
// padding from the pill's edges: with the nested corner radius that keeps
// rounded content concentric with the pill's corners.
std::vector<SlotFrame> slotFrames(Mode mode, Vec2 size, const Content& c)
{
    const Tokens& t = tokens();
    float p = paddingFor(mode);
    switch (mode) {
    case Mode::Compact:
    case Mode::Split: {
        float side = size.y - 2 * p, centerX = p + side + t.itemSpacing;
        return { { "compactLeading", &c.compactLeading, { p, p, side, side }, true },
                 { "compactCenter", &c.compactCenter, { centerX, p, std::max(0.0f, size.x - 2 * centerX), side } },
                 { "compactTrailing", &c.compactTrailing, { size.x - p - side, p, side, side }, true } };
    }
    case Mode::Alert: {
        float side = size.y - 2 * p, centerX = p + side + t.slotGap;
        // A square like the compact ends: an icon centred in it, so it sits in
        // the middle of the island's rounded end (decision 006), not against its edge.
        return { { "alertLeading", &c.alertLeading, { p, p, side, side }, true },
                 { "alertCenter", &c.alertCenter, { centerX, p, size.x - centerX - p, side } } };
    }
    case Mode::Expanded: {
        if (stacked(c)) {
            Rect stack = stackFrame(c, size);
            if (c.overTop.empty()) return { { "expandedCenter", &c.expandedCenter, stack } };
            // Content::overTop: across the stack's top, as tall as its buttons; placed after the rows, so it's drawn over them.
            float tall = 0;
            for (const Row& r : c.overTop)
                for (const auto* edge : { &r.leading, &r.trailing, &r.items })
                    for (const Item& item : *edge) tall = std::max(tall, heightOf(item, {}, 0, {}));
            return { { "expandedCenter", &c.expandedCenter, stack }, { "overTop", &c.overTop, { stack.x, stack.y, stack.width, tall } } };
        }
        // The bottom slot starts right under the art: its rows spread in what's left (decision 119).
        float art = coverSize(c), y = p, centerX = p + art + t.slotGap, bottomY = y + art;
        float corner = t.buttonSize, cornerX = size.x - p - corner;
        float centerRight = c.expandedTrailing.empty() ? size.x - p : cornerX - t.slotGap;
        return { { "expandedLeading", &c.expandedLeading, { p, y, art, art }, false, true },
                 { "expandedCenter", &c.expandedCenter, { centerX, y, centerRight - centerX, art } },
                 { "expandedTrailing", &c.expandedTrailing, { cornerX, y, corner, corner } },
                 { "expandedBottom", &c.expandedBottom, { p, bottomY, size.x - 2 * p, size.y - bottomY - p }, false, false, true } };
    }
    default:
        return {};
    }
}

// Split: the 2nd activity's `minimal` slot, else its compact leading one
// (PS §5.1). Same shape as the pill (straight top, rounded bottom), so its
// content gets the same nested corner radius.
BubbleScene bubbleFor(const IslandState& s, Ms now)
{
    const Activity& a = s.activities[1];
    BubbleScene bubble;
    bubble.frame = bubbleHomeFrame(s);
    bubble.activityId = a.id;
    if (s.bubbleDrag) {
        Rect f = bubble.frame;
        bubble.dragCentre = Vec2{ f.x + f.width / 2 + s.bubbleDrag->x, f.y + f.height / 2 + s.bubbleDrag->y };
    }

    float inset = tokens().compactInset, side = bubble.frame.width - 2 * inset;
    float nestedRadius = std::max(0.0f, pillCornerRadius({ bubble.frame.width, bubble.frame.height }) - inset);
    const Slot& slot = a.content.minimal.empty() ? a.content.compactLeading : a.content.minimal;
    placeSlot({ "minimal", &slot, { inset, inset, side, side }, true }, { &a.content, a.providerId, a.id }, nestedRadius, now,
              bubble.elements);
    return bubble;
}



// Idle: the local time, centred in the pill, once the platform has synced the clock.
void placeClock(const IslandState& s, Scene& scene, const MeasureText& measure)
{
    auto time = timeOfDay(s, scene.now);
    if (!time) return;
    Text text{ formatClock(*time, s.clock->hour24), TextStyle::Body };
    float width = std::min(measure(text) + 1, scene.size.x); // +1: rounding never trips the "…"
    Rect frame{ (scene.size.x - width) / 2, 0, width, scene.size.y };
    scene.elements.push_back({ .key = "clock", .item = text, .frame = frame, .hitFrame = frame });
    scene.clockTick = nextMinute(*time, scene.now);
}

} // namespace

void placeLift(const IslandState& state, Scene& scene)
{
    float top = islandTop(state);
    scene.lifted = true;
    scene.detached = state.detached;
    float height = state.screenHeight > 0 ? state.screenHeight : tokens().canvas.y;
    float bottom = std::max(top, height - scene.size.y);
    float pull = std::max(0.0f, state.pullBase + state.pressDrag.y);
    // Keep the first third of the pull anchored even during a horizontal
    // drag. Yield at most 1/12 of the remaining travel before breaking free.
    float anchor = tokens().liftDetach / 3;
    float range = std::max(0.0f, tokens().liftDetach - anchor);
    float stretch = std::clamp(pull - anchor, 0.0f, range);
    float give = range > 0 ? stretch / (8 + 4 * stretch / range) : 0;
    scene.resistedTop = std::min(top + give, bottom);
    scene.freeTop = std::min(top + pull, bottom);
    scene.offset = { liftedCentre(state) - scene.size.x / 2, scene.detached ? scene.freeTop : scene.resistedTop };
}

Scene layout(const IslandState& state, Ms now, const MeasureText& measure)
{
    Scene scene;
    scene.now = now;
    scene.mode = mode(state);
    if (scene.mode == Mode::Alert && state.alert) scene.alertPosted = state.alert->postedAt;
    scene.floating = scene.floatingDesktop = floatsOnDesktop(state);
    if ((hideAtRest(state) && !state.peek) || (state.pressedHandle && isLifted(state))) {
        scene.handle = scene.floating = true;
        scene.handleHovered = state.handleHovered;
        scene.size = state.handleHovered ? tokens().handleHoverSize : tokens().handleSize;
        float centre = placementOf(state, scene.mode).pillX + pillWidth(state, scene.mode) / 2;
        scene.offset = { centre - scene.size.x / 2, tokens().handleInset };
        if (isLifted(state)) placeLift(state, scene);
        scene.bubbleTuck = { scene.offset.x + scene.size.x / 2, scene.offset.y };
        return scene;
    }
    float top = islandTop(state);
    float tabSpace = tabStripSpace(state);
    scene.size = modeSize(scene.mode);
    scene.size.x = pillWidth(state, scene.mode); // wider for a line of lyrics (Content::widePill, decision 180)
    Source source = sourceFor(state, scene.mode);
    MeasureText measureText = measure ? measure : MeasureText{ estimateTextWidth };
    if (scene.mode == Mode::Expanded && source.content && stacked(*source.content)) {
        scene.size.y = centredCardHeight(source, scene.size, tokens().canvas.y - top - tabSpace, measureText);
    } else if (scene.mode == Mode::Expanded && source.content) {
        scene.size.y = standardCardHeight(source, scene.size, tokens().canvas.y - top - tabSpace, measureText);
    }
    scene.size.y += tabSpace;
    // Where the island rests along the top edge, or lifted under the pointer (decision 026).
    if (isLifted(state)) {
        placeLift(state, scene);
    } else {
        Placement at = placementOf(state, scene.mode, scene.size.x); // its real width: a wider card grows to both sides
        scene.offset = { at.pillX, top };
        scene.flushLeft = at.flushLeft;
        scene.flushRight = at.flushRight;
    }
    // On the top edge, inside the pill's right end: the bubble shrinks into it
    // and buds back out of it hanging from the edge, like the pill, never
    // floating up from the middle of a tall card.
    float tuckInset = std::min(scene.size.x, tokens().bubbleSize) / 2;
    scene.bubbleTuck = { scene.offset.x + scene.size.x - tuckInset, scene.offset.y };
    if (scene.mode == Mode::Split && !scene.lifted) scene.bubble = bubbleFor(state, now); // lifted: tucked into the pill
    scene.dropTarget = swapPreview(state);
    // Not a card hung from a window (Content::noTopBand, decision 181): its top is that window's edge.
    const Content* shown = scene.mode == Mode::Expanded ? cardContent(state, state.expandedId) : nullptr;
    if (scene.mode == Mode::Expanded && !(shown && shown->noTopBand))
        scene.collapseZone = Rect{ 0, -top, scene.size.x, top + std::min(tokens().collapseZoneHeight, scene.size.y) };

    if (scene.mode == Mode::Idle) placeClock(state, scene, measureText);

    // The card's content keeps Expanded's size; the tab strip, if any, adds room above it (decisions 009, 047).
    Vec2 contentSize{ scene.size.x, scene.size.y - tabSpace };
    std::size_t contentFrom = scene.elements.size();
    float nestedRadius = std::max(0.0f, pillCornerRadius(scene.size) - paddingFor(scene.mode));
    if (source.content) {
        scene.label = source.content->label;
        scene.activityId = source.activityId;
        // A dialog over this card takes the content's place, at the card's
        // size: nothing morphs when a question opens or closes (decision 020).
        Content asked;
        if (const Dialog* d = scene.mode == Mode::Expanded ? dialogOver(state, source.activityId) : nullptr) {
            asked = dialogContent(*d);
            source.content = &asked;
            scene.label = d->title;
        }
        for (const SlotFrame& slot : slotFrames(scene.mode, contentSize, *source.content)) {
            std::size_t from = scene.elements.size();
            placeSlot(slot, source, nestedRadius, now, scene.elements, measureText);
            // Only the media timeline opts into a wave. Keep the same seek area and
            // leave the compact equalizer and the provider's original timeline intact.
            if (!state.musicWave && slot.name == "expandedBottom") {
                for (std::size_t i = from; i < scene.elements.size(); ++i)
                    if (auto* bar = std::get_if<Progress>(&scene.elements[i].item)) bar->wavy = false;
            }
            // Over the card's rows (Content::overTop), each takes clicks on itself and half a gap round
            // it, not on the strip between the two: what's under that stays the rows'.
            if (slot.name == "overTop") {
                for (std::size_t i = from; i < scene.elements.size(); ++i) {
                    Rect f = scene.elements[i].frame;
                    float m = tokens().itemSpacing / 2;
                    scene.elements[i].hitFrame = { f.x - m, f.y - m, f.width + 2 * m, f.height + 2 * m };
                }
                // ...and a list under them fades out round each (InList::holes): nothing shows through
                // a button, and the words between them stay.
                float fade = tokens().overTopFade;
                for (std::size_t i = contentFrom; i < from; ++i) {
                    std::optional<InList>& list = scene.elements[i].list;
                    if (!list) continue;
                    const Rect& window = list->viewport;
                    for (std::size_t b = from; b < scene.elements.size(); ++b) {
                        if (!std::holds_alternative<Button>(scene.elements[b].item)) continue;
                        Rect f = scene.elements[b].frame;
                        bool over = f.x < window.x + window.width + fade && f.x + f.width > window.x - fade &&
                                    f.y < window.y + window.height + fade && f.y + f.height > window.y - fade;
                        if (over) list->holes.push_back({ f.x - window.x, f.y - window.y, f.width, f.height });
                    }
                    if (!list->holes.empty()) list->holeFade = fade;
                }
            }
        }
    }
    // Laid out as if from the card's top, then moved down under the strip.
    if (tabSpace > 0 && state.tabsOnTop) moveDown(scene.elements, contentFrom, tabSpace); // at the bottom, the strip only adds room under the content
    // Toasts float over the card's bottom, above its content, which doesn't move for them (decision 071),
    // the newest lowest (decision 208).
    if (scene.mode == Mode::Expanded && source.content && !dialogOver(state, source.activityId))
        if (const std::vector<Toast>* toasts = toastsOn(state, source.activityId); toasts && !toasts->empty()) {
            float bottom = scene.size.y - tokens().expandedPadding - (tabSpace > 0 && !state.tabsOnTop ? tabSpace : 0);
            scene.toasts = placeToasts(*toasts, source, scene.size, bottom, now, measureText);
        }
    scene.tabs = tabStripFor(state, scene.size, nestedRadius, measureText, scene.elements);
    // A row's menu, over everything (decision 086): it may leave the island's
    // shape, never the render layer (the monitor's width by the canvas's height).
    const Menu* menu = state.card.menu ? &*state.card.menu : nullptr;
    if (scene.mode == Mode::Expanded && source.content && menu && menu->activityId == source.activityId) {
        Rect row = rowFrame(scene, menu->row);
        float screen = state.screenWidth > 0 ? state.screenWidth : tokens().canvas.x;
        Rect bounds{ -scene.offset.x, -scene.offset.y, screen, tokens().canvas.y };
        if (row.width > 0 || menu->at) scene.menu = placeMenu(*menu, source, row, bounds, now, measureText);
    }
    scene.badges = badgeCentres(scene);
    scene.accentBadges = badgeCentres(scene, true);
    return scene;
}

std::vector<SlotFrame> cardSlots(const Content& content, Vec2 size) { return slotFrames(Mode::Expanded, size, content); }

void moveDown(std::vector<Placed>& elements, std::size_t from, float dy)
{
    for (std::size_t i = from; i < elements.size(); ++i) {
        Placed& p = elements[i];
        p.frame.y += dy;
        p.hitFrame.y += dy;
        if (p.listRow) p.listRow->y += dy;
        if (p.wholeRow) p.wholeRow->y += dy;
        if (p.list) p.list->viewport.y += dy;
    }
}

float pillCornerRadius(Vec2 size)
{
    return std::min(std::min(size.x, size.y) / 2, tokens().maxCornerRadius);
}

Scene hangingFrom(Scene scene, float top)
{
    scene.offset.y = top;
    return scene;
}

Scene standingOn(Scene scene, float floor)
{
    scene.standing = true;
    scene.offset.y = floor - scene.size.y;
    return scene;
}

Rect pillHitBounds(const Scene& scene)
{
    Rect bounds{ scene.offset.x, scene.offset.y, scene.size.x, scene.size.y };
    if (scene.lifted) return bounds;
    if (scene.handle) bounds.height += scene.offset.y; // Extra grab area below the thin handle.
    // The line can be reached by running the pointer against the screen edge
    // in every style. A revealed floating pill still leaves its gap click-through.
    if (scene.handle || (scene.floatingDesktop && scene.collapseZone)) {
        bounds.height += bounds.y;
        bounds.y = 0;
    }
    return bounds;
}

bool inHandleGrace(const IslandState& state, const Scene& scene, Vec2 point)
{
    // The hit window follows the pill down. Keep the hover that revealed it
    // while the pointer is anywhere between its top edge and the monitor edge.
    if (!state.peek || !scene.floatingDesktop || scene.lifted || scene.handle) return false;
    return Rect{ scene.offset.x, 0, scene.size.x, scene.offset.y }.contains(point);
}

Rect bubbleHitBounds(const Scene& scene)
{
    return scene.bubble ? scene.bubble->frame : Rect{};
}

Rect interactiveBounds(const Scene& scene)
{
    Rect pill = pillHitBounds(scene);
    auto grow = [&pill](Rect r) {
        float left = std::min(pill.x, r.x), top = std::min(pill.y, r.y);
        float right = std::max(pill.x + pill.width, r.x + r.width), bottom = std::max(pill.y + pill.height, r.y + r.height);
        pill = { left, top, right - left, bottom - top };
    };
    if (scene.bubble) grow(bubbleHitBounds(scene));
    if (scene.menu) grow({ scene.offset.x + scene.menu->frame.x, scene.offset.y + scene.menu->frame.y, scene.menu->frame.width, scene.menu->frame.height }); // decision 086
    return pill;
}

const Text* editedText(const Scene& scene, const std::string& activityId, const std::string& actionId)
{
    for (const Placed& p : scene.elements)
        if (auto* text = std::get_if<Text>(&p.item); text && p.activityId == activityId && text->editAction == actionId) return text;
    return nullptr;
}

const TextInput* inputNamed(const Scene& scene, const std::string& activityId, const std::string& actionId)
{
    for (const Placed& p : scene.elements)
        if (auto* input = std::get_if<TextInput>(&p.item); input && p.activityId == activityId && input->actionId == actionId)
            return input;
    return nullptr;
}

const Placed* listAt(const Scene& scene, Vec2 point)
{
    for (const Placed& p : scene.elements)
        if (p.list && p.list->viewport.contains(point)) return &p;
    return nullptr;
}

std::optional<Ms> sceneDeadline(const Scene& scene)
{
    std::optional<Ms> next = scene.clockTick;
    if (scene.followTick && (!next || *scene.followTick < *next)) next = scene.followTick;
    std::vector<const Placed*> all;
    for (const Placed& p : scene.elements) all.push_back(&p);
    if (scene.bubble)
        for (const Placed& p : scene.bubble->elements) all.push_back(&p);
    for (const Placed* item : all) {
        const Placed& p = *item;
        if (p.changesAt && (!next || *p.changesAt < *next)) next = p.changesAt; // the next line of a song (decision 180)
        if (!p.ticking || !p.ticking->playing || p.ticking->rate <= 0) continue;
        long long position = p.ticking->positionAt(scene.now).count();
        if (p.ticking->duration > Ms{ 0 } && position >= p.ticking->duration.count()) continue;
        // Playback ms until the shown second changes, for elapsed or remaining labels.
        long long remaining = p.ticking->duration.count() - position;
        long long untilElapsed = 1000 - position % 1000;
        long long untilRemaining = remaining > 0 ? remaining % 1000 + 1 : untilElapsed;
        long long playbackMs = std::min(untilElapsed, untilRemaining);
        Ms wallMs{ static_cast<long long>(std::ceil(static_cast<double>(playbackMs) / p.ticking->rate)) };
        Ms at = scene.now + wallMs;
        if (!next || at < *next) next = at;
    }
    return next;
}

} // namespace cup
