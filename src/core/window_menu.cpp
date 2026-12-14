#include "core/window_menu.h"

#include "core/menu.h"
#include "core/tokens.h"
#include "core/window_page.h"

#include <algorithm>

namespace cup {
namespace {

const WindowSection* cardOf(const OpenWindow& w, const std::string& section)
{
    for (const WindowPage& page : w.content.pages) {
        if (page.id != w.page) continue;
        for (const WindowSection& s : page.sections)
            if (s.id == section) return &s;
    }
    return nullptr;
}

} // namespace

std::optional<std::string> cardMenuOf(const std::string& actionId)
{
    std::string prefix = kWindowCardMenu;
    if (actionId.rfind(prefix, 0) != 0 || actionId.size() == prefix.size()) return std::nullopt;
    return actionId.substr(prefix.size());
}

std::optional<std::string> cardHeaderAt(const WindowScene& s, Vec2 point)
{
    if (s.dialog || !s.pane.contains(point) || overFloating(s, point)) return std::nullopt; // a pill over the page is no card (decision 202)
    Vec2 at = toPage(s, point);
    const std::string prefix = "card.", suffix = "/fill";
    for (const Placed& p : s.page) {
        if (p.key.rfind(prefix, 0) != 0 || !p.key.ends_with(suffix) || !p.frame.contains(at)) continue;
        std::string name = p.key.substr(0, p.key.size() - suffix.size());
        if (cardHeader(s.page, name, p.frame).contains(at)) return name.substr(prefix.size());
    }
    return std::nullopt;
}

std::optional<Menu> openCardMenu(const OpenWindow& w, const std::string& section)
{
    const WindowSection* card = cardOf(w, section);
    if (!card || card->menu.empty()) return std::nullopt;
    return Menu{ .providerId = w.key.providerId, .activityId = w.key.windowId, .row = section, .items = card->menu };
}

std::optional<Menu> openCardMenu(const OpenWindow& w, const WindowScene& s, const std::string& section, Vec2 at)
{
    std::optional<Menu> menu = openCardMenu(w, section);
    if (menu) menu->at = toPage(s, at); // page coordinates: it stays at its spot on the card as the page scrolls
    return menu;
}

std::optional<MenuScene> placeWindowMenu(const OpenWindow& w, const WindowScene& s, const Menu& menu, Ms now, const MeasureText& measure)
{
    const WindowSection* card = cardOf(w, menu.row);
    if (!card || card->menu != menu.items) return std::nullopt; // gone, or another menu now: it closes
    Source source{ .providerId = w.key.providerId, .activityId = w.key.windowId };
    if (menu.at) { // a right-click on its header (decision 196): at the pointer, below it or else above it
        Vec2 point{ menu.at->x + s.pane.x, menu.at->y + s.pane.y - s.scroll };
        Rect spot{ point.x, point.y, 0, 0 };
        Menu sized = menu;
        sized.at = Vec2{ 0, 0 };
        float height = placeMenu(sized, source, spot, s.pane, now, measure).frame.height;
        // Below unless it only fits above; neither: the side with more room, kept in the pane.
        float roomBelow = s.pane.y + s.pane.height - point.y, roomAbove = point.y - s.pane.y;
        bool below = height <= roomBelow || (height > roomAbove && roomBelow >= roomAbove);
        sized.at = Vec2{ point.x, below ? point.y : point.y - height };
        MenuScene placed = placeMenu(sized, source, spot, s.pane, now, measure);
        placed.from = point; // it grows from the pointer, above or below
        return placed;
    }
    std::string action = kWindowCardMenu + menu.row;
    const Placed* button = nullptr;
    for (const Placed& p : s.page)
        if (auto* b = std::get_if<Button>(&p.item); b && b->actionId == action) button = &p;
    if (!button) return std::nullopt;
    // The button in window coordinates; the menu under it, right edges together, as wide as it needs.
    Rect at{ button->frame.x + s.pane.x, button->frame.y + s.pane.y - s.scroll, button->frame.width, button->frame.height };
    Menu sized = menu;
    sized.at = Vec2{ 0, 0 };
    float width = placeMenu(sized, source, at, s.pane, now, measure).frame.width;
    sized.at = Vec2{ at.x + at.width - width, at.y + at.height + tokens().menuGap };
    return placeMenu(sized, source, at, s.pane, now, measure);
}

std::optional<Action> menuChoice(const WindowScene& s, const Menu& menu, std::size_t index)
{
    if (index >= menu.items.size() || !menu.items[index].enabled) return std::nullopt;
    return Action{ .providerId = s.providerId, .actionId = menu.items[index].actionId, .windowId = s.windowId };
}

} // namespace cup
