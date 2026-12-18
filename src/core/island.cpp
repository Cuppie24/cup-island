#include "core/island.h"

#include "core/alert_queue.h"
#include "core/card_overlays.h"
#include "core/toast_stack.h"
#include "core/lift.h"
#include "core/lists.h"
#include "core/menu.h"
#include "core/split.h"
#include "core/text_edit.h"
#include "core/tokens.h"

#include <algorithm>

namespace cup {
namespace {

// --- Helpers --------------------------------------------------------------

Activity* findActivity(IslandState& s, const std::string& id)
{
    for (auto& a : s.activities)
        if (a.id == id) return &a;
    return nullptr;
}


// PS §6.2: the user's pick, then level, then relevance, then most recently
// started. The pick beats every level (decision 007).
void rank(IslandState& s)
{
    std::stable_sort(s.activities.begin(), s.activities.end(), [&](const Activity& a, const Activity& b) {
        bool pa = a.id == s.pinnedId, pb = b.id == s.pinnedId;
        if (pa != pb) return pa;
        if (a.level != b.level) return a.level > b.level;
        if (a.relevance != b.relevance) return a.relevance > b.relevance;
        return a.startOrder > b.startOrder;
    });
}

void collapse(IslandState& s)
{
    s.expandedId.clear();
    s.stayOpen = false; // a pin lasts while it's open (decision 046)
}

void expand(IslandState& s, const std::string& id, Ms now)
{
    s.expandedId = id;
    s.lastPointerAt = now;
}

// Unsent text in a field: Expanded doesn't time out under it (decision 016).
bool typing(const IslandState& s) { return s.draft && !s.draft->text.empty(); }

// Busy on the island's card: typing, or a row's menu open (decision 086). It doesn't time out under them.
bool busy(const IslandState& s) { return s.islandPressed || typing(s) || s.card.menu.has_value(); }

// Is what Expanded shows still there? A card stays while its activity or its
// panel exists: a panel's activity ending shows the dormant card (decision 009).
bool expandedViewExists(const IslandState& s)
{
    return findActivity(s, s.expandedId) || findPanel(s, s.expandedId);
}

// The card shown asks to stay open on a click between its controls (Content::keepOpen).
bool shownCardKeepsOpen(const IslandState& s)
{
    if (const Activity* a = findActivity(s, s.expandedId)) return a->content.keepOpen;
    const Panel* p = findPanel(s, s.expandedId);
    return p && p->content.keepOpen;
}

// The shown card stays up however long it's left alone (decision 062).
bool shownCardIgnoresIdle(const IslandState& s)
{
    if (const Activity* a = findActivity(s, s.expandedId)) return a->content.noIdleTimeout;
    const Panel* p = findPanel(s, s.expandedId);
    return p && p->content.noIdleTimeout;
}

// Runs after every event: expire timers, drop stale state, show the next alert.
void settle(IslandState& s, Ms now)
{
    std::erase_if(s.activities, [&](const Activity& a) { return a.expiresAt && now >= *a.expiresAt; });
    if (!s.pinnedId.empty() && !findActivity(s, s.pinnedId)) s.pinnedId.clear(); // a pick dies with its activity

    if (isExpanded(s)) {
        bool timedOut = now >= s.lastPointerAt + tokens().expandedIdleTimeout && !busy(s) && !s.stayOpen && !shownCardIgnoresIdle(s);
        if (timedOut || !expandedViewExists(s)) collapse(s);
    }
    expireToasts(s.card.toasts, now); // a toast goes by itself (decision 071), unless held (199), each on its own clock (208)
    dropStaleOverlays(s); // a draft, dialog or toast goes with its card
    dropStaleMenu(s);     // ...and a row's menu, or when its row changed (decision 086)
    focusFieldFirst(s);   // ...and a card that is its field has it at once (decision 079)

    settleAlerts(s, now); // after Expanded may have closed: alerts it held back can show

    // The bubble left the screen mid-drag (an alert, an activity ended): drop the drag.
    if (s.bubbleDrag && mode(s) != Mode::Split) s.bubbleDrag.reset();
    settleLift(s);
    if (!hideAtRest(s)) {
        s.handleHovered = s.peek = false;
        s.handleDue.reset();
    } else if (s.handleDue && now >= *s.handleDue) {
        s.peek = s.handleHovered;
        s.handleDue.reset();
    }
}

void onClick(IslandState& s, Ms now)
{
    switch (mode(s)) {
    case Mode::Alert: {
        // Clicking an alert opens its activity, or the card of the panel it
        // names (an update offer is a panel, never live: decision 036), else
        // the top activity.
        std::string target = s.alert->activityId;
        if (!findActivity(s, target)) {
            const Panel* p = findPanel(s, target);
            if (!p || !p->tapAction.empty() || !hasCard(p->content)) target = s.activities.empty() ? "" : s.activities.front().id;
        }
        s.alert.reset();
        if (!target.empty()) expand(s, target, now);
        break;
    }
    case Mode::Compact:
    case Mode::Split:
        expand(s, s.activities.front().id, now);
        break;
    case Mode::Expanded:
        // Cards close, unless theirs says to stay (Content::keepOpen, decision 030).
        if (!shownCardKeepsOpen(s) && !s.stayOpen) collapse(s);
        break;
    case Mode::Idle:
        // Nothing running: the first page's card, so the row's icons are at hand (decision 170).
        if (std::string page = defaultPage(s); !page.empty()) expand(s, page, now);
        break;
    case Mode::Receptive:
    case Mode::Hidden:
        break;
    }
}

// --- Event handlers -------------------------------------------------------

void handle(IslandState& s, const ActivityStarted& e, Ms)
{
    if (Activity* existing = findActivity(s, e.activity.id)) {
        auto order = existing->startOrder;
        *existing = e.activity;
        existing->startOrder = order;
    } else {
        s.activities.push_back(e.activity);
        s.activities.back().startOrder = s.nextStartOrder++;
    }
    rank(s);
}

void handle(IslandState& s, const ActivityUpdated& e, Ms)
{
    if (Activity* a = findActivity(s, e.id)) a->content = e.content;
}

void handle(IslandState& s, const ActivityEnded& e, Ms)
{
    std::erase_if(s.activities, [&](const Activity& a) { return a.id == e.id; });
}

void handle(IslandState& s, const AlertPosted& e, Ms now)
{
    if (postAlert(s, e.alert, now)) collapse(s); // only critical interrupts Expanded
}
void handle(IslandState& s, const PillClicked&, Ms now) { onClick(s, now); }
void handle(IslandState& s, const TopClicked&, Ms)
{
    const Content* card = cardContent(s, s.expandedId);
    if (card && card->noTopBand) return; // hung from a window, its top is that window's edge, not a band to click (decision 181)
    if (isExpanded(s)) collapse(s); // whatever would keep it open: the top always closes (decision 108)
}
void handle(IslandState& s, const ClickedOutside&, Ms)
{
    if (!s.stayOpen) collapse(s); // pinned: it stays over whatever was clicked (decision 046)
}
void handle(IslandState& s, const IslandVisibility& e, Ms) { s.visibility = e; }
void handle(IslandState& s, const FloatingOffsetChanged& e, Ms) { s.floatingOffsetFactor = e.factor; }
void handle(IslandState& s, const HandleHovered& e, Ms now)
{
    if (!hideAtRest(s) || s.handleHovered == e.over) return;
    s.handleHovered = e.over;
    if (s.pressedHandle || e.over == s.peek) s.handleDue.reset();
    else s.handleDue = now + (e.over ? tokens().handleRevealDelay : tokens().handleHideDelay);
}

void handle(IslandState& s, const MusicWaveChanged& e, Ms) { s.musicWave = e.on; }
void handle(IslandState& s, const IslandStyleChanged& e, Ms) { s.floating = e.floating; }
void handle(IslandState& s, const TabRowPlaced& e, Ms) { s.tabsOnTop = e.top; }
void handle(IslandState& s, const StayOpenToggled&, Ms now)
{
    if (!isExpanded(s)) return;
    s.stayOpen = !s.stayOpen;
    s.lastPointerAt = now; // unpinned: the idle timeout starts over from here
}
// Esc closes (decision 033; a card's own step back is its provider's, Content::backAction).
void handle(IslandState& s, const EscapePressed&, Ms) { collapse(s); }
void handle(IslandState& s, const PointerMoved&, Ms now) { s.lastPointerAt = now; }

void handle(IslandState& s, const DragEntered& e, Ms)
{
    if (!e.accepted) return;
    s.dragging = true;
    suspendShowingAlert(s);
}

void handle(IslandState& s, const DragLeft&, Ms) { s.dragging = false; }
void handle(IslandState& s, const Dropped&, Ms) { s.dragging = false; }

void handle(IslandState& s, const HiddenChanged& e, Ms)
{
    s.hidden = e.hidden;
    if (!e.hidden) return;
    collapse(s);
    suspendShowingAlert(s);
    std::erase_if(s.alertQueue, [](const Alert& a) { return a.level < Level::TimeSensitive; });
}

void handle(IslandState&, const Tick&, Ms) {} // settle() does the work

void handle(IslandState& s, const BubbleClicked&, Ms now)
{
    if (mode(s) == Mode::Split) expand(s, s.activities[1].id, now);
    else onClick(s, now); // no bubble on screen (e.g. an alert covers it): an ordinary click
}

void handle(IslandState& s, const ActivityPromoted& e, Ms now)
{
    if (!findActivity(s, e.id)) return;
    s.pinnedId = e.id;
    rank(s);
    if (isExpanded(s)) s.lastPointerAt = now; // the user is busy here
}

void handle(IslandState& s, const BubbleDragged& e, Ms)
{
    if (mode(s) != Mode::Split || s.lift) return;
    if (s.bubbleDrag || isDrag(e.drag)) s.bubbleDrag = e.drag; // small wobbles stay a click
}

void handle(IslandState& s, const BubbleReleased&, Ms now)
{
    bool swap = swapPreview(s);
    s.bubbleDrag.reset();
    if (swap) handle(s, ActivityPromoted{ s.activities[1].id }, now);
}

void handle(IslandState& s, const BubbleDragCancelled&, Ms) { s.bubbleDrag.reset(); }

// Moving the island along the top edge (lift.h, decision 026).
void handle(IslandState& s, const IslandPressed& e, Ms) { pressIsland(s, e.pointerY); }
void handle(IslandState& s, const IslandDragged& e, Ms) { dragIsland(s, e.drag); }
void handle(IslandState& s, const IslandReleased&, Ms now)
{
    bool fromHandle = s.pressedHandle;
    bool carried = isLifted(s);
    releaseIsland(s);
    s.lastPointerAt = now;
    if (fromHandle && s.handleHovered && hideAtRest(s))
        s.handleDue = now + tokens().handleRevealDelay;
    if (carried && !fromHandle && hideAtRest(s)) {
        // Finish landing as a pill before folding back into the line.
        s.peek = true;
        s.handleHovered = false;
        s.handleDue = now + tokens().morphGrowMax + tokens().handleHideDelay;
    }
}
void handle(IslandState& s, const ScreenResized& e, Ms) { s.screenWidth = e.width; s.screenHeight = e.height; }
void handle(IslandState& s, const IslandCarried& e, Ms) { carryIsland(s, e); }
void handle(IslandState& s, const SpotRestored& e, Ms) { s.spot = e.spot; }

void handle(IslandState& s, const ActivitySwitched& e, Ms now)
{
    if (!findActivity(s, e.id)) {
        // A dormant panel's icon in the page row (decision 165): its card.
        const Panel* p = findPanel(s, e.id);
        if (isExpanded(s) && p && p->tapAction.empty() && hasCard(p->content)) expand(s, e.id, now);
        return;
    }
    handle(s, ActivityPromoted{ e.id }, now);
    if (isExpanded(s)) expand(s, e.id, now);
}

void handle(IslandState& s, const PanelPublished& e, Ms)
{
    for (Panel& p : s.panels) {
        if (p.id == e.panel.id) {
            p = e.panel; // keeps its place in the page row
            return;
        }
    }
    s.panels.push_back(e.panel);
}

void handle(IslandState& s, const PanelRemoved& e, Ms)
{
    std::erase_if(s.panels, [&](const Panel& p) { return p.id == e.id; });
}

// The island's shortcut, or the app launched again (decision 170): with nothing open, the default page's card.
void handle(IslandState& s, const IslandOpened&, Ms now)
{
    if (isExpanded(s)) return;
    if (std::string page = defaultPage(s); !page.empty()) expand(s, page, now);
}

// A provider closing its card (search, after starting an app: decision 079).
// Only that card, while it's shown and not pinned (decision 046).
void handle(IslandState& s, const CardCloseRequested& e, Ms)
{
    if (s.expandedId == e.id && !s.stayOpen) collapse(s);
}

// The activity shortcut (decision 050): the card of the pill's activity, the
// one a click on the pill opens, from anywhere (another card, an alert).
// Pressed again on that card, it closes.
void handle(IslandState& s, const ActivityOpened&, Ms now)
{
    if (s.activities.empty()) return;
    const std::string& top = s.activities.front().id;
    if (s.expandedId == top) collapse(s);
    else expand(s, top, now);
}

// A running panel opens like its icon (and becomes the pick); a dormant one shows its card.
void handle(IslandState& s, const CardOpened& e, Ms now)
{
    if (findActivity(s, e.id)) {
        handle(s, ActivityPromoted{ e.id }, now);
        expand(s, e.id, now);
    } else if (const Panel* p = findPanel(s, e.id); p && p->tapAction.empty() && hasCard(p->content)) {
        expand(s, e.id, now); // a toggle's tap goes to its provider: no card
    }
}

// --- Over a card: a text draft, a dialog (card_overlays.h), lists (lists.h) ------

void handle(IslandState& s, const InputFocused& e, Ms now) { focusInput(s, e, now); }
// Editing the field (text_edit.h, decision 043) counts as activity: the card stays open.
Draft* busyDraft(IslandState& s, Ms now)
{
    if (!s.draft) return nullptr;
    s.lastPointerAt = now;
    return &*s.draft;
}
// Typing into the field closes a row's menu: the rows under it change (decision 086).
void handle(IslandState& s, const TextTyped& e, Ms now)
{
    if (Draft* d = busyDraft(s, now)) {
        closeMenu(s);
        insertAtCaret(*d, e.text);
    }
}
void handle(IslandState& s, const TextErased& e, Ms now)
{
    if (Draft* d = busyDraft(s, now)) {
        closeMenu(s);
        eraseAtCaret(*d, e.forward, e.word);
    }
}
void handle(IslandState& s, const CaretMoved& e, Ms now) { if (Draft* d = busyDraft(s, now)) moveCaret(*d, e.move, e.select); }
void handle(IslandState& s, const CaretPlaced& e, Ms now) { if (Draft* d = busyDraft(s, now)) placeCaret(*d, e.at, e.select); }
void handle(IslandState& s, const WordSelected& e, Ms now) { if (Draft* d = busyDraft(s, now)) selectWordAt(*d, e.at); }
void handle(IslandState& s, const AllSelected&, Ms now) { if (Draft* d = busyDraft(s, now)) selectAll(*d); }
void handle(IslandState& s, const InputSubmitted&, Ms now) { submitText(s, now); }
void handle(IslandState& s, const InputCancelled&, Ms) { dropDraft(s); } // Esc: stop typing; the text waits (decision 050)
void handle(IslandState& s, const DialogShown& e, Ms now) { showDialog(s, e, now); }
void handle(IslandState& s, const DialogClosed&, Ms) { closeDialog(s); }
void handle(IslandState& s, const ToastShown& e, Ms now) { showToast(s, e, now); }
void handle(IslandState& s, const ToastClosed& e, Ms) { closeToast(s, e); }
void handle(IslandState& s, const ToastHeld& e, Ms now) { holdToast(s, e, now); }
void handle(IslandState& s, const ListScrolled& e, Ms now) // lists.h, decision 029
{
    closeMenu(s); // a menu doesn't scroll with its row
    scrollList(s, e, now);
}
void handle(IslandState& s, const MenuOpened& e, Ms now) { openMenu(s, e, now); } // menu.h, decision 086
void handle(IslandState& s, const MenuLit& e, Ms now) { lightMenu(s, e, now); }
void handle(IslandState& s, const MenuClosed&, Ms) { closeMenu(s); }
void handle(IslandState& s, const ListRevealed& e, Ms) { revealListRow(s, e); }
void handle(IslandState& s, const ListDragStarted& e, Ms now) { startListDrag(s, e, now); }
void handle(IslandState& s, const ListDragMoved& e, Ms now) { moveListDrag(s, e, now); }
void handle(IslandState& s, const ListDragEnded&, Ms) { s.listDrag.reset(); }

void handle(IslandState& s, const ClockSynced& e, Ms now) { s.clock = WallClock{ e.timeOfDay - now, e.hour24 }; }

} // namespace

bool pressSquashes(const IslandState& s)
{
    if (mode(s) != Mode::Expanded) return true;
    return !shownCardKeepsOpen(s) && !s.stayOpen;
}

// --- Public API -------------------------------------------------------------

IslandState reduce(IslandState state, const Event& event, Ms now)
{
    std::visit([&](const auto& e) { handle(state, e, now); }, event);
    settle(state, now);
    return state;
}


Mode restingMode(const IslandState& s)
{
    if (s.activities.empty()) return Mode::Idle;
    if (s.activities.size() == 1) return Mode::Compact;
    return Mode::Split;
}

bool swapPreview(const IslandState& s)
{
    return s.bubbleDrag && mode(s) == Mode::Split && bubbleOverPill(s, *s.bubbleDrag);
}

Mode mode(const IslandState& s)
{
    if (s.hidden) return Mode::Hidden;
    if (s.dragging) return Mode::Receptive;
    if (isExpanded(s)) return Mode::Expanded;
    if (s.alert) return Mode::Alert;
    return restingMode(s);
}

bool hideAtRest(const IslandState& s)
{
    return (s.visibility.manual || (s.visibility.idle && s.activities.empty())) &&
           mode(s) == restingMode(s) && !s.lift && !s.bubbleDrag;
}

std::optional<Ms> nextDeadline(const IslandState& s)
{
    std::optional<Ms> next;
    auto consider = [&](Ms t) { if (!next || t < *next) next = t; };

    if (s.handleDue) consider(*s.handleDue);
    if (s.alert) consider(s.alertUntil);
    for (const auto& a : s.activities)
        if (a.expiresAt) consider(*a.expiresAt);
    if (isExpanded(s) && !busy(s) && !s.stayOpen && !shownCardIgnoresIdle(s)) consider(s.lastPointerAt + tokens().expandedIdleTimeout);
    for (const auto& a : s.alertQueue) consider(a.postedAt + tokens().heldAlertMaxAge + Ms{ 1 });
    if (auto end = toastsEnd(s.card.toasts)) consider(*end);
    return next;
}


} // namespace cup
