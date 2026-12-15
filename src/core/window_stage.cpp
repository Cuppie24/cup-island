#include "core/window_stage.h"

#include "core/tokens.h"
#include "core/window_page.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace cup {

float placeStage(const std::vector<Row>& stage, Vec2 pane, const Source& fields, Ms now, const MeasureText& measure, std::vector<Placed>& out)
{
    const Tokens& t = tokens();
    Vec2 pad = t.windowPagePadding;
    float width = std::max(0.0f, pane.x - 2 * pad.x);
    std::vector<Slot> slots;
    std::vector<float> heights;
    float total = 0;
    for (const Row& r : stage) {
        slots.push_back(windowStyled({ r }));
        heights.push_back(std::round(slotHeight(slots.back(), { 0, 0, width, 0 }, fields, measure)));
        total += heights.back();
    }
    if (stage.empty()) return 2 * pad.y;
    // As the board's column: its items spaced evenly from top to bottom, the last gap down to the room left at its foot.
    float room = pane.y - 2 * pad.y - t.windowStageFoot - total;
    float gap = std::max(t.sectionGap, std::floor(room / static_cast<float>(stage.size())));
    float y = pad.y;
    for (std::size_t i = 0; i < slots.size(); ++i) {
        placeSlot({ "stage." + std::to_string(i), &slots[i], { pad.x, y, width, heights[i] } }, fields, heights[i] / 2, now, out, measure);
        y += heights[i] + gap;
    }
    return y + t.windowStageFoot + pad.y; // its last gap is in `y`: then the foot's room and the padding under it
}

} // namespace cup
