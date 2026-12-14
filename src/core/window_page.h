#pragma once
// A window's page laid out (decisions 104, 117): its header across the pane,
// its title, then its sections as groups of rows in one column, or as cards
// side by side. Part of windowLayout; pure.

#include "core/layout.h"
#include "core/slot_layout.h"
#include "core/window_content.h"
#include "core/window_movables.h"

#include <optional>
#include <vector>

namespace cup {

// Where the cards of a WindowPage::cards page go: as many columns as fit in
// `available` at windowCardMinWidth or more, windowCardGap apart, sharing the
// row's width (decision 120: fixed widths left them small and a gap at the
// right); narrower than one card, the one column is as wide as there is.
struct CardGrid {
    int columns = 1;
    float width = 0; // each card's
};
CardGrid cardGrid(float available);

// Each card's frame, in order, row by row from `top` at `left`: a row as
// tall as its tallest card, one short of cards centred (decision 123). `heights`: each card's.
// Each card is stretched to its row's tallest (decision 140), except where `ownHeight[i]`:
// "New group"'s dashed outline keeps its own (decision 153).
std::vector<Rect> cardFrames(const CardGrid& grid, const std::vector<float>& heights, Vec2 topLeft, const std::vector<bool>& ownHeight = {});

// A page laid out (placePage): how tall it is, padding included; the line
// under its header, if it has one; and what can be dragged on it (decision 129).
struct PlacedPage {
    float height = 0;
    std::optional<Rect> rule;
    std::vector<Movable> movables;
    std::vector<DropZone> dropZones;
};

// The page's items in `out` (page coordinates: the pane's top-left
// unscrolled), `paneWidth` wide. `accent`: the window's, for a header's
// progress (WindowPage::headerProgress). `maxWidth`: its rows' widest (none:
// windowPageMaxWidth; a centred window's is wider, decision 201).
PlacedPage placePage(const WindowPage& page, float paneWidth, const Source& fields, Ms now, const MeasureText& measure, std::vector<Placed>& out,
                     std::optional<Color> accent = std::nullopt, std::optional<float> maxWidth = std::nullopt);

// A card's header: from its top to its title row's bottom, its whole width
// (page coordinates). It picks the card up (decision 143) and a right-click
// there opens its menu (decision 196). `name`: its items' key prefix,
// "card.<id>"; `card`: its frame. Empty: it has no title row.
Rect cardHeader(const std::vector<Placed>& page, const std::string& name, Rect card);

// The key of a card's drag handle (WindowSection::moveAction): "<slot>/handle".
inline constexpr const char* kWindowCardMenu = "window.menu."; // + a card's id: its "…" (WindowSection::menu, decision 142), opened by the host
inline constexpr const char* kWindowDragHandle = "window.drag"; // its action: never sent, a press on it starts a drag

// A window's text a step up from the island's (decision 112): Title, Body
// and Caption become their Window kin. Providers write the plain styles, so
// the same rows read the same on a card and in a window.
Slot windowStyled(Slot slot);

} // namespace cup
