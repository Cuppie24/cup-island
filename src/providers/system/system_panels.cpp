#include "providers/system/system_panels.h"

namespace cup {

// The mode it's in, the way Settings words it; a click switches (the tap action).
Panel themePanel(bool dark)
{
    const char* mode = dark ? "Dark" : "Light";
    Content content{ .label = std::string(mode) + " mode" };
    // A button in the page row beside Settings' (decision 165): the mode it's in, a click switches.
    return { .id = ThemePresenter::kPanelId, .content = content, .tapAction = ThemePresenter::kToggle,
             .rowButton = dark ? Glyph::Moon : Glyph::Sun, .rowSpot = Panel::RowSpot::BesideCorner };
}

CommandSpec themeCommand(bool dark)
{
    return { .id = ThemePresenter::kToggle,
             .title = dark ? "Switch Windows to light mode" : "Switch Windows to dark mode",
             .keywords = { "theme", "dark mode", "light mode", "windows theme", "night" },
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
    auto panel = themePanel(*dark);
    auto command = themeCommand(*dark);
    if (island) {
        command.title = *dark ? "Switch island to light mode" : "Switch island to dark mode";
        command.keywords = {"theme", "dark mode", "light mode", "island theme", "night"};
    }
    panel.rowButton = command.glyph;
    panel.content.label = command.title;
    host_.publishPanel(panel);
    host_.publishCommands({command});
}

} // namespace cup
