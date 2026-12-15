#pragma once
// A window page that is one thing (WindowPage::stage, decision 206): the
// timer's ring, its steps and its controls, spread down the pane as the
// canvas's board has them. Part of windowLayout; pure.

#include "core/layout.h"
#include "core/slot_layout.h"
#include "core/window_content.h"

#include <vector>

namespace cup {

// Each row centred across `pane` (its width and height), in page coordinates,
// windowStageGap apart, the column as a whole in the pane's middle (at the top
// padding if it doesn't fit; then the page scrolls). Big panes grow it
// (decision 209): stageScale's times, its dials, steps and buttons with their
// gaps, in proportion. Keys "stage.<row>/0/<item>". Returns the page's height.
// How much a stage grows in a pane of this size: how many times windowStageReference
// fits in it less its padding, from 1 up to windowStageMaxScale.
float stageScale(Vec2 pane);
float placeStage(const std::vector<Row>& stage, Vec2 pane, const Source& fields, Ms now, const MeasureText& measure, std::vector<Placed>& out);

} // namespace cup
