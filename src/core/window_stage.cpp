#include "core/window_stage.h"

#include "core/tokens.h"
#include "core/window_page.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace cup {
namespace {

// An item drawn `scale` times its size (decision 209): what has a size of its own grows; text and the rest stay.
Item scaled(Item item, float scale)
{
    if (auto* dial = std::get_if<Dial>(&item)) dial->scale = scale;
    if (auto* steps = std::get_if<Steps>(&item)) steps->scale = scale;
    if (auto* button = std::get_if<Button>(&item)) {
        button->size = std::round(button->size * scale);
        button->glyphSize = std::round(button->glyphSize * scale);
        button->scale = scale; // a chip: its height, text and wheel (decision 213)
    }
    return item;
}

Row scaled(Row row, float scale)
{
    for (Item& item : row.items) item = scaled(item, scale);
    for (Item& item : row.trailing) item = scaled(item, scale);
    if (scale != 1) row.gap = std::round((row.gap > 0 ? row.gap : row.loose ? tokens().looseItemSpacing : tokens().itemSpacing) * scale);
    return row;
}

} // namespace

float stageScale(Vec2 pane)
{
    const Tokens& t = tokens();
    Vec2 room{ pane.x - 2 * t.windowPagePadding.x, pane.y - 2 * t.windowPagePadding.y };
    if (t.windowStageReference.x <= 0 || t.windowStageReference.y <= 0) return 1;
    float fits = std::min(room.x / t.windowStageReference.x, room.y / t.windowStageReference.y);
    // In eighths: a window dragged bigger steps through a few sizes, not one per pixel.
    return std::clamp(std::floor(fits * 8) / 8, 1.0f, std::max(1.0f, t.windowStageMaxScale));
}

float placeStage(const std::vector<Row>& stage, Vec2 pane, const Source& fields, Ms now, const MeasureText& measure, std::vector<Placed>& out)
{
    const Tokens& t = tokens();
    Vec2 pad = t.windowPagePadding;
    if (stage.empty()) return 2 * pad.y;
    float scale = stageScale(pane);
    float width = std::max(0.0f, pane.x - 2 * pad.x);
    float gap = std::round(t.windowStageGap * scale);
    std::vector<Row> rows;
    std::vector<Slot> slots;
    std::vector<float> heights;
    float total = gap * static_cast<float>(stage.size() - 1);
    for (const Row& r : stage) rows.push_back(scaled(r, scale));
    for (const Row& r : rows) {
        slots.push_back(windowStyled({ r }));
        heights.push_back(std::round(slotHeight(slots.back(), { 0, 0, width, 0 }, fields, measure)));
        total += heights.back();
    }
    // One composition in the pane's middle, as the board's column is in its own.
    float y = std::max(pad.y, std::round((pane.y - total) / 2));
    for (std::size_t i = 0; i < slots.size(); ++i) {
        placeSlot({ "stage." + std::to_string(i), &slots[i], { pad.x, y, width, heights[i] } }, fields, heights[i] / 2, now, out, measure);
        y += heights[i] + gap;
    }
    return y - gap + pad.y;
}

} // namespace cup
