#include "app/file_picker.h"

#include "core/file_dialog.h"
#include "core/lift.h"
#include "core/tokens.h"
#include "platform/file_dialog_watcher.h"
#include "platform/watchdog.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <utility>

namespace cup::app {
namespace {

FilePickerHooks g_hooks;
std::optional<platform::FileDialogSeen> g_dialog; // the one in front
std::optional<DialogPlace> g_place;               // where the island's layers are
bool g_cardOpen = false;                          // as of the last settle
DialogSpot g_spot;        // where the user dragged it (decision 186)
float g_keptShift = 0;    // ...sideways: where the next dialog's starts too, at the bottom (its end isn't kept)
std::optional<Vec2> g_press; // the pill is held: where the cursor was then
DialogSpot g_pressSpot;   // ...and where the island was
bool g_dragging = false;  // that press has moved far enough to be a drag
std::chrono::steady_clock::time_point g_glideEnds; // sent to the list's other end, it's on its way until then
UINT_PTR g_hideTimer = 0;                         // faded out, its windows hide when this fires
UINT_PTR g_movedTimer = 0;                        // moved with the dialog: layersMoved when it has come to rest

void CALLBACK onMovedTimer(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    g_movedTimer = 0;
    platform::guardedTask("after the file dialog moved", [] { g_hooks.onIsland([] { g_hooks.layersMoved(); }); });
}

// By the dialog, as core places it. On the dialog's island.
// The layer is moved as a window, at once: it's one piece with the dialog.
// The island's own place in it (which end, a lean) is the renderer's to
// animate, along `motion`: moved by windows on a timer, as first built, it
// stuttered and showed for a frame where it wasn't.
void place(Motion motion = Motion{ .duration = Ms{ 1 } })
{
    if (!g_dialog) return;
    DialogPlace want = placeByDialog(g_dialog->bounds, g_dialog->list, g_hooks.workAreaOf(g_dialog->bounds), tokens().canvas,
                                     modeSize(Mode::Compact), isExpanded(g_hooks.state()), g_spot);
    if (g_place == want) return;
    bool layerMoves = !g_place || g_place->origin != want.origin || g_place->height != want.height;
    bool islandMoves = !g_place || g_place->line != want.line || g_place->above != want.above || g_place->floating != want.floating;
    bool fresh = !g_place;
    g_place = want;
    if (layerMoves) g_hooks.moveTo(want.origin, want.height);
    if (islandMoves) g_hooks.relayout(fresh ? Motion{ .duration = Ms{ 1 } } : motion); // dispatches, and so comes back here: by then it's where it is
    if (!layerMoves) return;
    // A dragged dialog moves many times a second: liquid glass, which starts
    // a new capture of the screen each time, waits until it rests. An open
    // card has it at once.
    if (g_movedTimer) KillTimer(nullptr, std::exchange(g_movedTimer, 0));
    if (isExpanded(g_hooks.state())) g_hooks.layersMoved();
    else g_movedTimer = SetTimer(nullptr, 0, static_cast<UINT>(tokens().pickerRecheck.count()), onMovedTimer);
}

void CALLBACK onHideTimer(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    g_hideTimer = 0;
    if (g_dialog) return; // one came back meanwhile
    platform::guardedTask("hiding the file dialog's island", [] { g_hooks.onIsland([] { g_hooks.setVisible(false); }); });
}

void show()
{
    if (g_hideTimer) KillTimer(nullptr, std::exchange(g_hideTimer, 0));
    g_hooks.setVisible(true);
    g_hooks.fade(true);
}

void hide()
{
    g_place.reset();
    g_hooks.fade(false);
    if (g_hideTimer) KillTimer(nullptr, g_hideTimer);
    g_hideTimer = SetTimer(nullptr, 0, static_cast<UINT>(tokens().pickerFade.count()), onHideTimer);
}

void onDialog(std::optional<platform::FileDialogSeen> seen)
{
    bool came = seen && !g_dialog, went = !seen && g_dialog;
    g_dialog = seen;
    g_hooks.onIsland([&] {
        if (went) {
            if (isExpanded(g_hooks.state())) g_hooks.dispatch(EscapePressed{}, "file dialog gone"); // nothing left to give a file to
            hide();
            return;
        }
        if (came) g_spot = { .shift = g_keptShift }; // each dialog starts with it at the bottom, as far sideways as it was left (decision 186)
        g_hooks.setAvailable(g_dialog->reachable);
        if (!g_dialog->reachable && isExpanded(g_hooks.state())) g_hooks.dispatch(EscapePressed{}, "file dialog out of reach");
        place(); // it came, or moved: the island moves with it, as one piece
        if (came) show();
    });
}

} // namespace

void watchFilePicker(FilePickerHooks hooks)
{
    g_hooks = std::move(hooks);
    if (g_hooks.loadShift) g_keptShift = g_hooks.loadShift();
    platform::watchFileDialogs(onDialog);
}

void settleFilePicker()
{
    if (!g_hooks.state) return;
    bool open = isExpanded(g_hooks.state());
    bool closed = std::exchange(g_cardOpen, open) && !open;
    place();
    // Closed with the keys still here (Esc, a pick the dialog refused): the
    // user goes on in the dialog. Closed by a click elsewhere, that has them.
    if (closed && g_dialog && g_hooks.hasKeys()) platform::focusFileDialog();
}

void refitFilePicker()
{
    g_place.reset();
    place();
}

// A move of the island in its layer over `over`, as its morphs go.
static Motion eased(Ms over) { return Motion{ .duration = over, .settle = tokens().morphSpringSettle }; }

void filePickerPress(Vec2 cursor)
{
    g_spot.pull = 0;
    g_press.reset();
    g_dragging = false;
    // The resting pill, floating in a dialog whose list was found: an open card isn't dragged.
    if (!g_dialog || !g_dialog->list || !g_hooks.state || isExpanded(g_hooks.state())) return;
    g_press = cursor;
    g_pressSpot = g_spot;
}

bool filePickerMove(Vec2 cursor)
{
    if (!g_press || !g_dialog || !g_dialog->list) return false;
    Vec2 drag{ cursor.x - g_press->x, cursor.y - g_press->y };
    if (!g_dragging && std::hypot(drag.x, drag.y) < tokens().dragStartDistance) return false; // still a click
    g_dragging = true;
    SpotDrag dragged = dragSpot(g_spot, g_pressSpot.shift + drag.x, cursor.y, g_dialog->bounds, *g_dialog->list, modeSize(Mode::Compact));
    g_spot = dragged.spot;
    // It glides to the other end; leaning, it trails the pointer a little. A
    // lean while it's still gliding takes what's left of the glide: a new
    // move replaces the old one, and the shorter time would rush it there.
    auto now = std::chrono::steady_clock::now();
    if (dragged.moved) g_glideEnds = now + tokens().pickerMove;
    Ms left = std::chrono::duration_cast<Ms>(g_glideEnds - now);
    // Sent to the other end it sets off sharply (pickerMoveSnap): the moment
    // the pointer crosses the middle is the moment it's seen to go.
    if (dragged.moved) place(Motion{ .duration = tokens().pickerMove, .settle = tokens().pickerMoveSnap });
    else place(eased(std::max(left, tokens().pickerLean)));
    return true;
}

bool filePickerRelease()
{
    g_press.reset();
    if (!std::exchange(g_dragging, false)) return false;
    g_spot.pull = 0; // let go: back upright where it is
    if (g_spot.shift != g_keptShift) { // where it was left sideways is where the next dialog's starts, and the next run's
        g_keptShift = g_spot.shift;
        if (g_hooks.saveShift) g_hooks.saveShift(g_keptShift);
    }
    Ms left = std::chrono::duration_cast<Ms>(g_glideEnds - std::chrono::steady_clock::now()); // let go mid-glide: not rushed there
    if (g_dialog) place(eased(std::max(left, tokens().pickerSettle)));
    return true;
}

bool filePickerAvailable() { return g_dialog && g_dialog->reachable; }

std::optional<DialogPlace> filePickerPlace() { return g_place; }

bool filePickerShortcut()
{
    if (!g_dialog || !g_hooks.state) return false;
    if (!g_dialog->reachable) return true; // its island only says it can't help: nothing to open, and not Search's own either
    g_hooks.onIsland([] {
        if (isExpanded(g_hooks.state())) {
            g_hooks.dispatch(EscapePressed{}, "shortcut"); // again: it closes, as Search's does
            return;
        }
        g_hooks.dispatch(PillClicked{}, "shortcut"); // as a click on its pill
        if (isExpanded(g_hooks.state())) g_hooks.focus();
    });
    return true;
}

} // namespace cup::app
