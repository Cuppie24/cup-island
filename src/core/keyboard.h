#pragma once
// Moving around the island with the arrow keys (decision 031). Pure: what
// the keyboard can land on in a Scene, and where an arrow goes from where it
// is. The app keeps which one has focus and lights it like a hover; Enter or
// Space clicks it.

#include "core/layout.h"

#include <optional>
#include <string>
#include <vector>

namespace cup {

enum class Arrow { Up, Down, Left, Right };

// Something the keyboard can land on: a button, a text field or clickable
// art; a page-row icon that isn't the shown page's, or a button there.
struct Focusable {
    std::string id;             // "el:<element key>", "tab:<a page-row button's id>"
    Rect frame;                 // where it is, to aim arrows and ring it: its row when the row is its click or it is the row's only stop, else its own shape (decision 225)
    Vec2 point;                 // where Enter clicks: inside its hit area, so hit-testing finds it
    std::optional<InList> list; // in a scrolling list: scroll it into view before landing (ListRevealed)
    std::string activityId;
    float radius = 0;           // its corners, for the focus ring: those of its hover shape
};

// Everything focusable in reading order (top to bottom, then left to right).
// With a dialog up, only its buttons: Cancel, then its answer.
std::vector<Focusable> focusables(const Scene& scene);

std::optional<Focusable> findFocusable(const Scene& scene, const std::string& id);

// Where `arrow` goes from `current`: the nearest one that way. Left and
// right stay on its row; up and down favour what's in line with it. Nothing
// that way: nothing. `current` not on screen
// (or empty): the first, so the first press shows where focus is.
std::optional<Focusable> moveFocus(const Scene& scene, const std::string& current, Arrow arrow);

// On a card that is its field (Content::fieldFirst, decision 079), where Up
// and Down take the highlight while the field keeps the keys: text fields
// are passed over, so Down from the field (nothing highlighted: `current`
// empty) is the first row after it, and Up from the first row is nothing,
// back to typing. At the last row, Down stays on it: the tab row isn't one
// of the card's rows.
std::optional<Focusable> moveAmongRows(const Scene& scene, const std::string& current, Arrow arrow);
bool fieldStop(const Scene& scene, const Focusable& focusable); // it's a text field

// On such a card, the row Enter opens while you type, lit as if highlighted:
// the first row after the field (decision 079). Down from typing goes to the
// row after it, and Up back to it is typing again.
std::optional<Focusable> defaultRow(const Scene& scene);

// Up or down from the last stop that way in a scrolling list that can still
// scroll that way: the list's scroll (a scrollStep), with focus staying put,
// so rows with nothing to click (Settings' list of keys) come into view.
// Nothing: move focus instead (moveFocus).
std::optional<ListScrolled> scrollInstead(const Scene& scene, const std::string& current, Arrow arrow);

// It's in view: not a list row scrolled out of its window. The focus ring
// shows only then; it would be drawn outside the list.
bool inView(const Focusable& focusable);

// Tab: the next one in reading order, round to the first after the last.
// Shift+Tab: the one before, round to the last before the first.
// `current` not on screen (or empty): the first, either way.
std::optional<Focusable> nextFocus(const Scene& scene, const std::string& current);
std::optional<Focusable> previousFocus(const Scene& scene, const std::string& current);

// Home and End: the first or the last one in reading order.
std::optional<Focusable> firstFocus(const Scene& scene);
std::optional<Focusable> lastFocus(const Scene& scene);

// Ctrl+Tab: the id of the page after the one shown in the row's list (decision
// 165), round to the first after the last; Ctrl+Shift+Tab: the one before, round to the last. From
// a card with no icon in the list (Search's), the first (or the last). Nothing without a page row.
std::optional<std::string> nextTab(const Scene& scene);
std::optional<std::string> previousTab(const Scene& scene);

} // namespace cup
