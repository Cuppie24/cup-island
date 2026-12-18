// Where the island rests along the top edge (decision 026): the edge rule,
// snapping, and the saved spots. The gesture's rules are in lift.scenario.

#include "core/layout.h"
#include "core/lift.h"
#include "core/placement.h"
#include "core/tokens.h"
#include "expect.h"

namespace cup::test {

void runPlacementTests()
{
    const Tokens& t = tokens();
    const float W = 1000, flare = t.flareRadius;
    Footprint pill{ 160, 0 }, split{ 260, t.bubbleGap + t.bubbleSize };

    // Docks.
    expect(placeAt({ Dock::Centre }, pill, W).pillX == 420, "centre: the pill centred");
    expect(placeAt({ Dock::Centre }, split, W).pillX == 370, "centre in Split: the pill centred, the bubble beside it");
    Placement left = placeAt({ Dock::Left }, pill, W), right = placeAt({ Dock::Right }, split, W);
    expect(left.pillX == 0 && left.flushLeft && !left.flushRight, "left: flush, no left flare");
    expect(right.pillX + 260 + split.rightOfPill == W && right.flushRight && !right.flushLeft, "right in Split: the bubble flush");

    // The edge rule: a gap is 0 or at least the flare, never in between, in every mode.
    for (float x = 0; x <= 1; x += 0.001f) {
        for (Footprint f : { pill, split, Footprint{ t.expandedSize.x, 0 } }) {
            Placement p = placeAt({ Dock::Free, x }, f, W);
            float gapLeft = p.pillX, gapRight = W - (p.pillX + f.pillWidth + f.rightOfPill);
            bool ok = (gapLeft == 0 || gapLeft >= flare) && (gapRight == 0 || gapRight >= flare) && gapLeft >= 0 && gapRight >= 0;
            if (!ok) {
                expect(false, "free spot leaves a half flare or runs off the screen");
                x = 2;
                break;
            }
        }
    }
    Placement nearLeft = placeAt({ Dock::Free, (80 + flare / 2) / W }, pill, W);
    expect(nearLeft.pillX == 0 && nearLeft.flushLeft, "half a flare from the edge: pushed flush");
    expect(placeAt({ Dock::Free, (80 + flare) / W }, pill, W).pillX == flare, "a whole flare away: stays");

    // Lifted: on the screen, nothing more.
    expect(clampLifted(-50, 160, W) == 80 && clampLifted(2000, 160, W) == 920 && clampLifted(300, 160, W) == 300, "lifted: held on the screen");

    // Drops snap: the centre zone, then the edges (never narrower than the flare).
    expect(spotForDrop(500 + t.centreSnap, pill, W).dock == Dock::Centre, "centre snap, inclusive");
    expect(spotForDrop(80 + t.edgeSnap, pill, W).dock == Dock::Left, "edge snap");
    expect(spotForDrop(W - 40 - 130 - t.edgeSnap, split, W).dock == Dock::Right, "edge snap counts the bubble");
    Spot free = spotForDrop(300, pill, W);
    expect(free.dock == Dock::Free && free.fraction == 0.3f, "elsewhere: where it was let go");

    // Saved per monitor.
    std::map<std::string, Spot> spots{ { "", { Dock::Left } }, { "\\\\?\\DISPLAY#DEL", { Dock::Free, 0.25f } }, { "B", { Dock::Right } } };
    expect(parseSpots(formatSpots(spots)) == spots, "spots survive a save and a load");
    auto read = parseSpots("centre\tA\r\nbogus\tB\n0.4\tC\n1.5\tD\nno tab\n");
    expect(read.size() == 2 && read["A"].dock == Dock::Centre && read["C"].fraction == 0.4f, "unreadable lines are skipped");

    // layout(): the pill where it rests; flush sides marked; lifted below the edge.
    IslandState s;
    s = reduce(s, ScreenResized{ W }, Ms{ 0 });
    s = reduce(s, SpotRestored{ { Dock::Left } }, Ms{ 0 });
    Scene docked = layout(s, Ms{ 0 });
    expect(docked.offset == Vec2{ 0, 0 } && docked.flushLeft && !docked.flushRight && !docked.lifted, "docked left in Idle");
    s = reduce(s, ActivityStarted{ { .id = "a" } }, Ms{ 0 });
    s = reduce(s, ActivityStarted{ { .id = "b" } }, Ms{ 0 });
    s = reduce(s, SpotRestored{ { Dock::Right } }, Ms{ 0 });
    Scene splitRight = layout(s, Ms{ 0 });
    expect(splitRight.bubble && splitRight.bubble->frame.x + splitRight.bubble->frame.width == W && splitRight.flushRight,
           "docked right in Split: the bubble at the edge");
    s = reduce(s, IslandPressed{}, Ms{ 0 });
    s = reduce(s, IslandDragged{ { 0, t.liftDetach } }, Ms{ 1 });
    Scene lifted = layout(s, Ms{ 1 });
    expect(lifted.lifted && lifted.offset.y == t.liftDetach && !lifted.bubble && !lifted.flushRight,
           "lifted: below the edge, the bubble tucked into the pill");
    expect(lifted.offset.x == splitRight.offset.x, "lifting doesn't move it sideways");

    // The line always floats at its own inset, independent of the pill style.
    for (bool floating : { false, true }) {
        auto line = reduce(IslandState{}, ScreenResized{ W, 1080 }, Ms{ 0 });
        line = reduce(line, IslandStyleChanged{ floating ? IslandStyle::Floating : IslandStyle::Notch }, Ms{ 0 });
        line = reduce(line, IslandVisibility{ true, false }, Ms{ 0 });
        line = reduce(line, IslandPressed{ t.handleInset + 2 }, Ms{ 0 });
        line = reduce(line, IslandDragged{ { 120, 200 } }, Ms{ 1 });
        auto carried = layout(line, Ms{ 1 });
        expect(carried.handle && carried.detached && carried.offset.y == t.handleInset + 200 &&
               carried.offset.x + carried.size.x / 2 == 620, "line tracks both axes from its own starting point");
        expect(pillHitBounds(carried).height == carried.size.y, "detached line has no hit area trailing to the top");
        line = reduce(line, IslandCarried{ 1500, 600, 800, 650 }, Ms{ 2 });
        expect(layout(line, Ms{ 2 }).offset.y == 648, "line keeps the grab point across monitors");
        line = reduce(line, IslandReleased{}, Ms{ 3 });
        auto rest = layout(line, Ms{ 3 });
        expect(rest.handle && rest.offset.y == t.handleInset && rest.offset.x + rest.size.x / 2 == 600,
               "line lands at the saved horizontal position");
        line = reduce(line, IslandVisibility{ false, false }, Ms{ 4 });
        auto shown = layout(line, Ms{ 4 });
        expect(!shown.handle && shown.offset.x + shown.size.x / 2 == 600, "the pill shares the line's saved position");
    }

    s = reduce(IslandState{}, ScreenResized{ W, 1080 }, Ms{ 0 });
    s = reduce(s, IslandPressed{ 8 }, Ms{ 0 });
    float previous = 0, step = 1;
    for (float y = t.liftStartDistance + 1; y <= t.liftDetach; ++y) {
        s = reduce(s, IslandDragged{ { 20, y } }, Ms{ 1 });
        Scene pull = layout(s, Ms{ 1 });
        float delta = pull.resistedTop - previous;
        expect(pull.freeTop == y && pull.offset.x == 440, "horizontal drag stays responsive throughout the pull");
        if (y <= t.liftDetach / 3) {
            expect(pull.offset.y == 0 && !pull.detached, "the initial pull stays anchored");
            continue;
        }
        expect(delta > 0 && delta < step && pull.resistedTop <= 8, "progressive resistance limits travel before detachment");
        expect(pull.offset.y == (y < t.liftDetach ? pull.resistedTop : pull.freeTop), "switch targets exactly at detachment");
        previous = pull.resistedTop;
        step = delta;
    }
    s = reduce(s, IslandDragged{ { 20, 900 } }, Ms{ 1 });
    Scene low = layout(s, Ms{ 1 });
    expect(low.offset == Vec2{ 440, 900 }, "follows both axes beyond the normal canvas");
    auto released = reduce(s, IslandReleased{}, Ms{ 2 });
    expect(layout(released, Ms{ 2 }).offset == Vec2{ 440, 0 }, "straight up even near the centre");
    s = reduce(s, IslandCarried{ 1500, 600, 800, 650 }, Ms{ 3 });
    expect(layout(s, Ms{ 3 }).offset == Vec2{ 520, 642 }, "preserves the grab height across monitors");
    s = reduce(s, IslandDragged{ { 0, 400 } }, Ms{ 4 });
    expect(layout(s, Ms{ 4 }).offset.y == 800 - t.idleSize.y, "held on the new monitor");
    s = reduce(s, IslandDragged{ { 0, -640 } }, Ms{ 5 });
    expect(!s.detached && s.lift, "sticks to the new monitor's top without releasing");
}

} // namespace cup::test
