#pragma once
// A window page that is one thing (WindowPage::stage, decision 206): the
// timer's ring, its steps and its controls, spread down the pane as the
// canvas's board has them. Part of windowLayout; pure.

#include "core/layout.h"
#include "core/slot_layout.h"
#include "core/window_content.h"

#include <vector>

namespace cup {

// Each row centred across `pane` (its width and height), in page coordinates:
// the first at the top padding, the last windowStageFoot above the bottom
// padding, the rest evenly between (never closer than sectionGap; then the
// page scrolls). Keys "stage.<row>/0/<item>". Returns the page's height.
float placeStage(const std::vector<Row>& stage, Vec2 pane, const Source& fields, Ms now, const MeasureText& measure, std::vector<Placed>& out);

} // namespace cup
