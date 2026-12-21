#pragma once
// State -> what the renderer should show: pill geometry plus every content
// item with its frame. Pure; the renderer applies a Scene and decides nothing.

#include "core/geometry.h"
#include "core/island.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace cup {

// Where a Placed sits in a scrolling list (Row::list, decision 029).
struct InList {
    std::string id;          // the list's (Row::list)
    std::size_t row = 0;     // its row's index in the list
    Rect viewport;           // the list's window, pill coordinates: the renderer clips to it, smoothly scrolled
    float offset = 0;        // how far the list is scrolled, as shown
    float max = 0;           // how far it can scroll
    std::string moveAction;  // its row's (Row::moveAction): it can be dragged to a new place
    bool dragged = false;    // its row is being dragged: it follows the pointer at once, the rest ease aside
    std::size_t dropAt = 0;  // dragged: the index it would land at if let go now
    // One of its rows is being carried: the list scrolls at once, not eased, so
    // the carried row (in the list's scroller) stays under the pointer (decision 071).
    bool carrying = false;
    // It's scrolled to keep a row in its middle (Host::centre, decision 180): it follows something
    // as that moves on, slowly (followScrollDuration), not at the wheel's quick step.
    bool following = false;
    // Buttons floating over it (Content::overTop, decision 180), in its window's coordinates
    // (from the window's top-left, not scrolled): round each, nothing of the list shows, and it
    // fades back in over holeFade past the button's edge. Elsewhere, between them too, it shows
    // as ever. The renderer masks the list itself: no plate in some colour, so the island
    // shows through as it is (glass, a cover's glow).
    std::vector<Rect> holes;
    float holeFade = 0;
    bool operator==(const InList&) const = default;
};

struct Placed {
    std::string key;    // "<slot>/<row>/<item>": stable across updates, so the renderer can diff
    Item item;          // TimeLabels arrive already formatted as Text
    Rect frame;         // pill coordinates
    Rect hitFrame;      // clickable area: the frame plus half the gap to each neighbour, so there are no dead strips
    float cornerRadius = 0; // nested in the pill's corner (pill radius - padding), capped at half the frame
    std::optional<Color> accent; // the content's accent, for the renderer to tint live data (decision 010)
    std::optional<InList> list;  // in a scrolling list: its frame and hit area are already scrolled (and clipped)
    std::optional<Rect> listRow; // its row is a list item (Row::listItem): lit here while the pointer is on the row
    std::optional<Rect> wholeRow; // ...listRow before the list's window clipped it: where the keys' highlight goes
    float listRowRadius = 0;
    bool litByRow = false;       // the row's background is its hover: no shape of its own (Row::clickAnywhere)
    bool noHoverShape = false;   // a button with no shape under the pointer: a card's drag line, the header round it its grip (decision 147)
    std::string providerId;
    std::string activityId;
    std::optional<Timeline> ticking; // time labels: the text changes as playback moves
    std::optional<Ms> changesAt;     // the line being sung (Lyrics): when its text next changes (decision 180)
    // A page-row icon that isn't the shown page's (decisions 072, 165): drawn grey
    // and dim until the pointer is on its button.
    bool muted = false;
    // Art that sits on the card: a soft shadow under it (the expanded card's cover, decision 094).
    bool raised = false;
    // Following the pointer (a window's drag, decision 129): moved at once, never glided (decision 132),
    // over everything, its card's background too (decision 134).
    bool carried = false;
    bool operator==(const Placed&) const = default;
};

// The Split bubble (PS §3.1): the 2nd activity's `minimal` slot, in a
// shape like the pill's.
struct BubbleScene {
    Rect frame;                    // at rest, render-layer coordinates
    std::vector<Placed> elements;  // bubble coordinates
    std::string activityId;
    std::optional<Vec2> dragCentre; // being dragged: centred on the cursor here, no easing (decision 007)
};

// One button of Expanded's page row (decision 165): a page's icon in the
// list, or a panel's button. Clicking a page's shows its card.
struct Tab {
    Rect frame;     // pill coordinates: the button's square
    Rect hitFrame;  // clickable area: the frame, or more (up to the card's edge, half the gaps beside it)
    std::string id; // a page's: its activity's or panel's id; a button's: kPanelButtonTab + its panel's id
    bool badge = false; // its content's Content::badge (decision 038)
    Rect lit;           // what lights up under the pointer
    float radius = 0;   // ...its corners
    bool accent = false; // its dot in the accent, not red (Content::badgeAccent, decision 152)
};

// A panel's button (Panel::rowButton, decision 113): this, then the panel's id.
inline constexpr const char* kHideTab = "#hide";
inline constexpr const char* kPanelButtonTab = "#panel/";

// Expanded's page row (decision 165): in the middle, an icon per page, always
// the same ones in the same order: every panel with a card, running or not,
// then activities that aren't panels. The shown one is lit, the rest grey.
// Search in the left corner; Settings in the right one with the theme
// switch beside it. No Home (decision 170).
struct TabStrip {
    std::vector<Tab> tabs;  // the pages' icons, in a stable order: a click doesn't reorder them
    std::optional<std::size_t> active; // the shown page's (lit); none on a row button's card
    float radius = 0;       // the buttons' highlight corners, nested in the card's
    std::vector<Tab> buttons;            // panels' buttons (Panel::rowButton), wherever each sits (Panel::rowSpot)
};

// A toast (decision 071): a pill floating over the card's bottom, above its
// content, which doesn't move for it; its text and button in it.
struct ToastScene {
    std::uint64_t id = 0; // Toast::id: which one, in its stack (decision 208)
    Rect frame;    // pill coordinates
    float radius = 0;
    float slide = 0; // how far it slides up into place: from just below the card's bottom edge
    // Its countdown bar (decision 199): full at until - duration, empty at until; held, it stays at heldLeft.
    Ms until{};
    Ms duration{};
    std::optional<Ms> heldLeft;
    // ...where it is, full (the toast's own coordinates): resting on the pill's edge along its bottom,
    // its round ends where they meet the curve of the pill's ends (decision 204). Empty: no bar.
    Rect bar;
    std::vector<Placed> elements; // keys "toast/<id>/..."
    bool operator==(const ToastScene&) const = default;
};

// A row's open menu (decision 086, core/menu.h): a rounded panel over the
// card, which may reach past the island's shape, its items one under another.
struct MenuScene {
    std::string activityId, row; // whose row it's for
    Rect frame;                  // pill coordinates
    float radius = 0;
    Vec2 from;                   // where it grows from: the pointer, or the row's top corner beside it
    std::vector<Rect> items;     // each item's band (pill coordinates): lit under the pointer or the keys
    std::vector<bool> enabled;   // ...and whether it can be chosen
    std::optional<std::size_t> lit;
    std::vector<Rect> lines;     // thin lines between its groups
    std::vector<Placed> elements; // keys "menu/<item>/0/<n>": the label, then its shortcut
    bool operator==(const MenuScene&) const = default;
};

// A chip's open wheel (Button::wheel, decision 213), laid out: window coordinates. Its options
// are a column that scrolls under a fixed band; the platform glides the column to `position`.
struct WheelScene {
    std::string actionId;          // the chip's: another chip's wheel opens afresh
    Rect frame;                    // the raised panel
    float radius = 0;
    Vec2 from;                     // it grows from here, and shrinks back to it: its chip's nearest edge's middle
    Rect band;                     // the picked option's band, across its middle
    float rowHeight = 0;           // options this far apart; option i's middle at the band's when position is i
    std::vector<std::string> options;
    std::string unit;              // at the band's right ("min")
    std::size_t picked = 0;        // the option in the band: where the column rests
    float scale = 1;               // its chip's (decision 209): text and sizes grown with it
    bool operator==(const WheelScene&) const = default;
};

struct Scene {
    Mode mode = Mode::Idle;
    Vec2 size;                     // pill target size, render-layer coordinates
    Vec2 offset;                   // pill target top-left: on the top edge where the island rests (decision 026)
    // Standing on a window's top edge, not hanging from an edge above it
    // (decision 181, standingOn): its flat side and flares are its bottom.
    bool standing = false;
    bool floating = false;         // on no edge at all (inside a window, decision 181): all corners round, no flares
    bool floatingDesktop = false;  // Floating style on the desktop, distinct from a file picker inside a dialog
    bool handle = false;
    bool handleHovered = false;
    bool lifted = false;           // being dragged
    bool detached = false;         // pulled away from the top
    float resistedTop = 0;         // both live targets for the animated handoff
    float freeTop = 0;
    std::optional<Ms> followTick; // finish following even when the pointer stops
    bool flushLeft = false;        // the pill touches the screen's left edge: no flare on that side (decision 026)
    bool flushRight = false;       // the rightmost shape (the bubble in Split) touches the right edge
    std::vector<Placed> elements;  // content of the activity/alert being shown
    std::string activityId;        // whose content the pill shows (empty: none, or a standalone alert)
    std::optional<BubbleScene> bubble;
    std::optional<TabStrip> tabs;  // Expanded's page row (decision 165)
    std::vector<Vec2> badges;      // notification dots' centres (decision 038, core/badges.h)
    std::vector<Vec2> accentBadges; // ...those drawn in the accent, not red (decision 152)
    std::vector<ToastScene> toasts; // toasts floating over the card's bottom, oldest first (decisions 071, 208, core/toast_stack.h)
    std::optional<MenuScene> menu;   // a row's menu, open over the card (decision 086, core/menu.h)
    bool dropTarget = false;       // the dragged bubble is over the pill: letting go swaps them (pill lightens)
    Vec2 bubbleTuck;               // no bubble: it shrinks to this point, on the top edge inside the pill
    std::string label;             // accessible name of what's shown
    Ms alertPosted{};              // Alert: when the shown one went up; a new one in a pill that keeps its size pulses (core/motion.h)
    Ms now{};                      // when the scene was laid out (progress bars animate from here)
    std::optional<Ms> clockTick;   // Idle shows the time: re-layout at this moment (the next minute)
    // Expanded: the island's top band, collapseZoneHeight tall (decision 108). A click
    // in it closes the island whatever is under it; the pointer on it lights its glow.
    std::optional<Rect> collapseZone;
};

// A Text's width in pixels on one line, as it will be drawn. The platform
// measures with the real font (DirectWrite); core can't, it has no fonts.
using MeasureText = std::function<float(const Text& text)>;

// `measure` is only needed to centre content of unknown width (Expanded's
// tabs). Without it, a rough per-character estimate is used (tests).
Scene layout(const IslandState& state, Ms now, const MeasureText& measure = {});

// Reposition an already measured island without laying out its content again.
void placeLift(const IslandState& state, Scene& scene);

// `scene` standing on the line `floor` px down its render layer (decision 181):
// the island upside down in place, not in content. Its bottom edge is on the
// line whatever its size, so it grows upward; what's in it is laid out as ever.
// For an island over a window's top edge; a hanging one's offset is its top.
Scene standingOn(Scene scene, float floor);
// ...and hanging from the line `top` px down it: where it is by default, 0, moved down.
Scene hangingFrom(Scene scene, float top);

// What the interaction layer must cover: the pill, plus the bubble at rest in Split, plus a row's open menu (decision 086).
Rect interactiveBounds(const Scene& scene);
// Canvas coordinates. The gap above a collapsed floating island is click-through.
Rect pillHitBounds(const Scene& scene);
Rect bubbleHitBounds(const Scene& scene);
// Hover only. The desktop still receives clicks in this gap above a revealed pill.
bool inHandleGrace(const IslandState& state, const Scene& scene, Vec2 point);

// The pill's bottom corner radius at `size`: half the height, capped by
// tokens().maxCornerRadius. The renderer draws the same curve.
float pillCornerRadius(Vec2 size);

// The text an edit button (Button::editsText, `actionId`) edits, if it's on the scene (decision 029).
const Text* editedText(const Scene& scene, const std::string& activityId, const std::string& actionId);
// The TextInput with this actionId on that card, if it's on screen.
const TextInput* inputNamed(const Scene& scene, const std::string& activityId, const std::string& actionId);

// The list element under `point` (pill coordinates), if any: what the wheel scrolls.
const Placed* listAt(const Scene& scene, Vec2 point);

// When the scene next changes without any event (a time label's second
// ticking over, the idle clock's minute), so the app can arm its timer. Nothing = static.
std::optional<Ms> sceneDeadline(const Scene& scene);

} // namespace cup
