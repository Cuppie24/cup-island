// Unit tests for the parts of core/ that aren't state rules. State rules
// live in scenarios/*.scenario instead.

#include "core/easing.h"
#include "core/island.h"
#include "core/hit_test.h"
#include "core/layout.h"
#include "core/split.h"
#include "core/text_edit.h"
#include "core/tokens.h"
#include "expect.h"

#include <algorithm>
#include <cmath>

namespace cup::test {

void runUnitTests()
{
    // Pixel snapping (decision 071): each edge to the nearest pixel, so the centre stays (rounding the size up drifted it low).
    Rect snapped = snapToPixels({ 10.4f, 20.6f, 27.2f, 27.2f });
    expect(snapped == Rect{ 10, 21, 28, 27 }, "both edges to the nearest pixel");
    expect(std::abs((snapped.y + snapped.height / 2) - (20.6f + 13.6f)) <= 0.5f, "the centre within half a pixel of where it was");

    // Offsets between the draft's UTF-8 bytes and DirectWrite's UTF-16 units (decision 043).
    std::string mixed = "aé€😀b"; // 1, 2, 3 and 4 bytes; the emoji is a surrogate pair
    expect(utf16Index(mixed, 0) == 0 && utf16Index(mixed, 1) == 1 && utf16Index(mixed, 3) == 2 && utf16Index(mixed, 6) == 3,
           "utf16Index counts one unit per BMP character");
    expect(utf16Index(mixed, 10) == 5 && utf16Index(mixed, 11) == 6, "...and two for one outside it");
    expect(utf8Offset(mixed, 3) == 6 && utf8Offset(mixed, 5) == 10 && utf8Offset(mixed, 6) == 11 && utf8Offset(mixed, 99) == 11,
           "utf8Offset maps back, clamped to the end");
    expect(utf8Offset(mixed, 4) == 10, "half a surrogate pair rounds to after the character");

    // Easing: pinned endpoints, monotonic, and ease-out (ahead of linear).
    Bezier ease = tokens().morphEase;
    expect(cubicBezierEase(ease, 0.0f) == 0.0f, "ease(0) == 0");
    expect(cubicBezierEase(ease, 1.0f) == 1.0f, "ease(1) == 1");
    expect(cubicBezierEase(ease, 0.5f) > 0.5f, "ease-out is ahead of linear at 0.5");
    float previous = 0.0f;
    bool monotonic = true;
    for (int i = 1; i <= 100; ++i) {
        float v = cubicBezierEase(ease, i / 100.0f);
        monotonic = monotonic && v >= previous;
        previous = v;
    }
    expect(monotonic, "ease is monotonic");

    // Idle island has no deadline: nothing ticks, zero cost (TR §5, §8).
    IslandState idle;
    expect(!nextDeadline(idle).has_value(), "idle island schedules no ticks");

    // Layout: pill is centered in the canvas and hangs from the top edge.
    Scene scene = layout(idle, Ms{ 0 });
    expect(scene.size == tokens().idleSize, "idle uses idle size");
    expect(scene.offset.x * 2 + scene.size.x == tokens().canvas.x, "pill is horizontally centered");
    expect(scene.offset.y == 0, "pill is flush with the top edge");
    // The flared top corners stick out beside the widest pill (decision 025): still on the canvas.
    float widest = std::max({ tokens().expandedSize.x, tokens().receptiveSize.x, tokens().alertSize.x, tokens().compactSize.x });
    expect(widest + 2 * tokens().flareRadius <= tokens().canvas.x, "the widest pill's flared corners fit the canvas");

    {
        IslandState floating = reduce(idle, IslandStyleChanged{ IslandStyle::Floating }, Ms{ 0 });
        Scene pill = layout(floating, Ms{ 0 });
        expect(pillHitBounds(scene).contains({ scene.offset.x + scene.size.x / 2, 0 }), "notch: the top pixel opens the pill");
        float centreX = pill.offset.x + pill.size.x / 2;
        expect(pill.offset.y > 0 && interactiveBounds(pill).y == pill.offset.y &&
               !pillHitBounds(pill).contains({ centreX, pill.offset.y - 1 }) &&
               pillHitBounds(pill).contains({ centreX, pill.offset.y }),
               "floating: clicks pass through the gap right up to the pill");
        IslandState resting = reduce(floating, IslandVisibility{ false, true }, Ms{ 0 });
        resting = reduce(resting, FloatingOffsetChanged{ 2 }, Ms{ 0 });
        Scene line = layout(resting, Ms{ 0 });
        Rect target = interactiveBounds(line);
        expect(line.handle && target.contains({ centreX, 0 }) && target.contains({ centreX, line.offset.y + line.size.y / 2 }) &&
               !target.contains({ line.offset.x - 1, 0 }) && !target.contains({ line.offset.x + line.size.x, 0 }),
               "floating: the line and the strip directly above it reach the top edge");
        resting = reduce(resting, HandleHovered{ true }, Ms{ 0 });
        expect(interactiveBounds(layout(resting, Ms{ 0 })).y == 0, "the growing handle stays under a pointer at the top edge");
        resting = reduce(resting, Tick{}, tokens().handleRevealDelay);
        Scene peek = layout(resting, tokens().handleRevealDelay);
        expect(!peek.handle && peek.offset.y == 2 * tokens().floatingGap &&
               inHandleGrace(resting, peek, { centreX, 0 }) && inHandleGrace(resting, peek, { centreX, line.offset.y }) &&
               inHandleGrace(resting, peek, { centreX, peek.offset.y - 1 }),
               "the hover survives the entire trip from the old line to the revealed pill");
        expect(interactiveBounds(peek).y == peek.offset.y && !inHandleGrace(resting, peek, { centreX, peek.offset.y }) &&
               !inHandleGrace(resting, peek, { peek.offset.x - 1, 0 }) && !inHandleGrace(resting, peek, { centreX, -1 }) &&
               !inHandleGrace(floating, pill, { centreX, 0 }),
               "grace is confined to the gap above a peek and leaves desktop clicks alone");
        IslandState hidden = floating;
        hidden.hidden = true;
        expect(interactiveBounds(layout(hidden, Ms{ 0 })).height == 0, "hidden: no invisible target at the top");
        for (const char* id : { "a", "b" })
            floating = reduce(floating, ActivityStarted{ { .id = id } }, Ms{ 0 });
        Scene split = layout(floating, Ms{ 0 });
        expect(split.floating && split.bubble && split.bubble->frame.y == tokens().floatingGap &&
               split.bubble->frame.x == split.offset.x + split.size.x + tokens().bubbleGap,
               "floating: the bubble lines up beside the pill without flares");
        Rect hit = pillHitBounds(split);
        expect(interactiveBounds(split).y == split.offset.y && hit.y == split.offset.y && hit.height == split.size.y,
               "floating: the split pill leaves the gap clear");
        expect(split.bubble && bubbleHitBounds(split) == split.bubble->frame,
               "floating: only the bubble itself is a target");
        Scene opened = layout(reduce(floating, PillClicked{}, Ms{ 0 }), Ms{ 0 });
        expect(interactiveBounds(opened).y == 0 && inCollapseZone(opened, { 5, -opened.offset.y }) &&
               !inCollapseZone(opened, { 5, tokens().collapseZoneHeight }),
               "floating: the gap closes the card without extending down over its controls");
        Scene dialog = hangingFrom(scene, 200);
        dialog.floating = true;
        expect(interactiveBounds(dialog).y == 200, "a file dialog's floating island stays local to the dialog");
    }

    {
        IslandState floating = reduce(idle, IslandStyleChanged{ IslandStyle::Floating }, Ms{ 0 });
        Content tall{ .card = CardLayout::Centred };
        tall.expandedCenter.assign(100, row({ Text{ "row" } }));
        floating = reduce(floating, PanelPublished{ { .id = "tall", .content = tall } }, Ms{ 0 });
        floating = reduce(floating, CardOpened{ "tall" }, Ms{ 0 });
        Scene card = layout(floating, Ms{ 0 });
        expect(card.offset.y + card.size.y == tokens().canvas.y, "floating: tall cards reserve the gap above them");
    }

    // Split: the gap is the two flares, so they meet in one arch (decision 025).
    expect(splitGap() == 2 * tokens().flareRadius, "the bubble sits two flares from the pill");
    {
        Tokens saved = tokens(), flat = saved;
        flat.flareRadius = 0;
        setTokens(flat);
        expect(splitGap() == flat.bubbleGap, "without flares the gap is bubbleGap");
        setTokens(saved);
    }

    // Expanded shows the opened activity's content.
    IslandState s;
    s = reduce(s, ActivityStarted{ { .id = "media", .content = { .label = "Song", .expandedCenter = { row({ Text{ "Song" } }) } } } }, Ms{ 0 });
    s = reduce(s, PillClicked{}, Ms{ 10 });
    scene = layout(s, Ms{ 10 });
    expect(scene.mode == Mode::Expanded, "click on compact expands");
    expect(scene.label == "Song", "expanded shows the activity's content");
    expect(scene.elements.size() == 1 && scene.elements[0].key == "expandedCenter/0/0", "one placed text");

    // An alert's icon (an update, a battery warning): centred in its leading
    // square, so it sits in the middle of the island's rounded end, as far
    // from the top and bottom as from the side (decision 006).
    IslandState alerting;
    alerting = reduce(alerting, AlertPosted{ { .content = { .label = "Update", .alertLeading = { row({ Icon{ Glyph::Download } }) },
                                                            .alertCenter = { row({ Text{ "Update available" } }) } } } }, Ms{ 0 });
    Scene alert = layout(alerting, Ms{ 0 });
    const Placed& icon = alert.elements[0];
    float fromSide = icon.frame.x, fromTop = icon.frame.y;
    expect(alert.mode == Mode::Alert && icon.key == "alertLeading/0/0" &&
           std::abs(icon.frame.x + icon.frame.width / 2 - alert.size.y / 2) < 0.5f && std::abs(fromSide - fromTop) < 0.5f,
           "an alert's icon sits in the middle of the rounded end, not against its edge");
}

} // namespace cup::test
