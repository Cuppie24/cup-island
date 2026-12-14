#pragma once
// A window card's menu (decision 142), pure: a card with WindowSection::menu
// has a "…" at its title row's end (kWindowCardMenu + its id); clicked, its
// menu opens under it, right edges together, the island's menu (decision 086)
// in the window. A right-click on the card's header opens the same menu at the
// pointer (decision 196). The app keeps which one is open (a core Menu: `row`
// is the card's id; `at`, a right-click's point in page coordinates) and asks
// these where it is and what a click or key means.

#include "core/island.h"
#include "core/window_layout.h"

#include <optional>
#include <string>

namespace cup {

// The card a "…" button's action opens the menu of: its id. None: not one.
std::optional<std::string> cardMenuOf(const std::string& actionId);

// The card whose header is under `point` (window coordinates): its id. None:
// not on a header, or a question is up (decision 196).
std::optional<std::string> cardHeaderAt(const WindowScene& scene, Vec2 point);

// The menu for card `section` on the window's shown page, closed (nothing lit).
// `at`: opened by a right-click there (window coordinates). None: no such card,
// or it has no menu.
std::optional<Menu> openCardMenu(const OpenWindow& window, const std::string& section);
std::optional<Menu> openCardMenu(const OpenWindow& window, const WindowScene& scene, const std::string& section, Vec2 at);

// Laid out in window coordinates, kept in the pane: under its "…"; opened
// by a right-click, its top-left at the pointer (it scrolls with the page),
// above the pointer where there's no room below, to its left where there's
// none to the right (decision 196). None: its card or its "…" isn't on the
// page any more, or its items changed.
std::optional<MenuScene> placeWindowMenu(const OpenWindow& window, const WindowScene& scene, const Menu& menu, Ms now,
                                         const MeasureText& measure);

// What choosing item `index` sends: its action, from the window. None: no
// such item, or it's dim.
std::optional<Action> menuChoice(const WindowScene& scene, const Menu& menu, std::size_t index);

} // namespace cup
