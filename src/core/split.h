#pragma once
// Split's geometry (PS §3.1): the compact pill and its detached bubble, and
// the drag-to-swap rule (decision 007). Shared by reduce() and layout().

#include "core/geometry.h"
#include "core/island.h"

namespace cup {

// Shared by the resting pill, cards, alerts and the split bubble.
bool floatsOnDesktop(const IslandState& s);
float islandTop(const IslandState& s);

// Render-layer coordinates: the pill at the top edge where the island rests
// (decision 026), the bubble a gap to its right, vertically centred on it.
Rect splitPillFrame(const IslandState& s);
Rect bubbleHomeFrame(const IslandState& s);

// Pill to bubble at rest. With flared top corners it's the two flares, so
// their curves meet at the screen edge in one arch (decision 025); without,
// bubbleGap.
float splitGap(bool floating = false);

// Dragged this far from its home, is the bubble over the pill? (Its centre
// is inside the pill: then letting go swaps them.)
bool bubbleOverPill(const IslandState& s, Vec2 drag);

// A press on the bubble that has moved this far is a drag, not a click.
bool isDrag(Vec2 drag);

} // namespace cup
