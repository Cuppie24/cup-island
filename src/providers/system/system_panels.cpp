#include "providers/system/system_panels.h"

namespace cup {

// The icon and label describe the result of the next press.
CommandSpec themeCommand(bool dark, bool island)
{
    return { .id = ThemePresenter::kToggle,
             .title = std::string("Switch ") + (island ? "island" : "Windows") + (dark ? " to light mode" : " to dark mode"),
             .keywords = { "theme", "dark mode", "light mode", island ? "island theme" : "windows theme", "night" },
             .glyph = dark ? Glyph::Sun : Glyph::Moon,
             .activityId = ThemePresenter::kPanelId };
}

void ThemePresenter::show(std::optional<bool> dark, bool island)
{
    if (dark == last_ && island == island_) return;
    last_ = dark;
    island_ = island;
    if (!dark) {
        host_.removePanel(kPanelId);
        host_.publishCommands({});
        return;
    }
    const auto command = themeCommand(*dark, island);
    host_.publishPanel({ .id = kPanelId, .content = { .label = command.title }, .tapAction = kToggle,
                         .rowButton = command.glyph, .rowSpot = Panel::RowSpot::BesideCorner });
    host_.publishCommands({command});
}

} // namespace cup
