#include "app/file_picker.h"

#include "core/file_dialog.h"
#include "core/lift.h"
#include "core/tokens.h"
#include "platform/file_dialog_watcher.h"
#include "platform/watchdog.h"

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
DialogSpot g_spot;        // where the user dragged it (decision 186): for this dialog only, the next starts at the bottom
std::optional<Vec2> g_press; // the pill is held: the cursor then, or where the island last changed ends
DialogSpot g_pressSpot;   // ...and where the island was
bool g_dragging = false;  // that press has moved far enough to be a drag
// Let go while leaning: it eases back upright (core: settlingPull), a step every kSettleStep.
UINT_PTR g_settleTimer = 0;
float g_settleFrom = 0;
std::chrono::steady_clock::time_point g_settleStart;
constexpr UINT kSettleStep = 15; // ms: about a frame; Windows' timers go no finer
UINT_PTR g_hideTimer = 0;                         // faded out, its windows hide when this fires
UINT_PTR g_movedTimer = 0;                        // moved with the dialog: layersMoved when it has come to rest

void CALLBACK onMovedTimer(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    g_movedTimer = 0;
    platform::guardedTask("after the file dialog moved", [] { g_hooks.onIsland([] { g_hooks.layersMoved(); }); });
}

// By the dialog, as core places it. On the dialog's island.
void place()
{
    if (!g_dialog) return;
    DialogPlace want = placeByDialog(g_dialog->bounds, g_dialog->list, g_hooks.workAreaOf(g_dialog->bounds), tokens().canvas,
                                     modeSize(Mode::Compact), isExpanded(g_hooks.state()), g_spot);
    if (g_place == want) return; // where it is: a move would start liquid glass over
    bool turned = !g_place || g_place->above != want.above || g_place->floating != want.floating;
    g_place = want;
    g_hooks.moveTo(want.origin);
    if (turned) g_hooks.restand(); // dispatches, and so comes back here: by then it's where it is
    // A dragged dialog moves many times a second: liquid glass, which starts
    // a new capture of the screen each time, waits until it rests. An open
    // card (it only moves as it opens or closes) has it at once.
    if (g_movedTimer) KillTimer(nullptr, std::exchange(g_movedTimer, 0));
    if (isExpanded(g_hooks.state())) g_hooks.layersMoved();
    else g_movedTimer = SetTimer(nullptr, 0, static_cast<UINT>(tokens().pickerRecheck.count()), onMovedTimer);
}

void stopSettling()
{
    if (g_settleTimer) KillTimer(nullptr, std::exchange(g_settleTimer, 0));
}

void CALLBACK onSettleStep(HWND, UINT, UINT_PTR, DWORD)
{
    Ms since = std::chrono::duration_cast<Ms>(std::chrono::steady_clock::now() - g_settleStart);
    float pull = g_dialog ? settlingPull(g_settleFrom, since) : 0;
    if (pull <= 0.5f) { // upright, to the pixel
        pull = 0;
        stopSettling();
    }
    g_spot.pull = pull;
    if (g_dialog) platform::guardedTask("settling the file dialog's island", [] { g_hooks.onIsland([] { place(); }); });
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
    if (came || went) stopSettling(); // a lean being eased out was the last dialog's
    g_hooks.onIsland([&] {
        if (went) {
            if (isExpanded(g_hooks.state())) g_hooks.dispatch(EscapePressed{}, "file dialog gone"); // nothing left to give a file to
            hide();
            return;
        }
        if (came) g_spot = {}; // each dialog starts with it at the bottom, in the middle (decision 186)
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

void filePickerPress(Vec2 cursor)
{
    stopSettling(); // caught mid-way: it's held again, upright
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
    SpotDrag dragged = dragSpot(g_pressSpot, drag, g_dialog->bounds, *g_dialog->list, modeSize(Mode::Compact));
    g_spot = dragged.spot;
    if (dragged.moved) { // at the list's other end: the way back is measured from here
        g_press = cursor;
        g_pressSpot = g_spot;
    }
    place();
    return true;
}

bool filePickerRelease()
{
    g_press.reset();
    if (!std::exchange(g_dragging, false)) return false;
    // Let go: it eases back upright where it is, not in one jump.
    g_settleFrom = g_spot.pull;
    g_settleStart = std::chrono::steady_clock::now();
    stopSettling();
    if (g_settleFrom > 0) g_settleTimer = SetTimer(nullptr, 0, kSettleStep, onSettleStep);
    return true;
}

bool filePickerAvailable() { return g_dialog && g_dialog->reachable; }

bool filePickerStands() { return g_place && g_place->above; }
bool filePickerFloats() { return g_place && g_place->floating; }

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
