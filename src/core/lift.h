#pragma once
// Drag the pill along the top edge or pull it away. Release returns it
// to the top of the current monitor (decisions 026 and 178).

#include "core/island.h"
#include "core/placement.h"

#include <optional>

namespace cup {

// --- The gesture: reduce() calls these -------------------------------------
void pressIsland(IslandState& s, float pointerY);
void dragIsland(IslandState& s, Vec2 drag);
void releaseIsland(IslandState& s);
void carryIsland(IslandState& s, const IslandCarried& event);
void settleLift(IslandState& s);

// --- Where things are: layout() and the bubble's drag rule ------------------
bool canLift(Mode mode); // the pill and alerts; never Expanded (or Receptive, Hidden)
bool isLifted(const IslandState& s);
float screenWidthOf(const IslandState& s); // the canvas width until the platform says
Vec2 modeSize(Mode mode);                  // the pill's size per mode, before content (a tall card) grows it
// The pill's width in `mode`: the mode's, or widePillWidth while the top activity asks for a
// wide pill (Content::widePill: a line of lyrics between its ends, decision 180).
float pillWidth(const IslandState& s, Mode mode);
Footprint footprintOf(const IslandState& s, Mode mode); // the shapes side by side at rest: Split adds the bubble
// At rest, from s.spot. `width`: the pill's when it isn't the mode's
// (a Centred card is wider than Expanded, decision 043), so it still
// widens to both sides from its centre.
Placement placementOf(const IslandState& s, Mode mode, std::optional<float> width = std::nullopt);
float liftedCentre(const IslandState& s);  // lifted: the pill's centre x, on the screen

} // namespace cup
