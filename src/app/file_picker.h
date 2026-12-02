#pragma once
// The app's side of a file dialog in front (decision 181): the dialog has an
// island of its own (main.cpp builds it), and this keeps it by the dialog:
// shown while one is in front, hung where core says (core/file_dialog.h:
// placeByDialog), moved with the dialog, hidden when it goes. The rules are
// core's; this makes the calls.

#include "core/file_dialog.h"
#include "core/island.h"
#include "core/motion.h"

#include <functional>
#include <optional>

namespace cup::app {

// What it needs from the app, which owns both islands (main.cpp).
struct FilePickerHooks {
    // Runs `work` on the dialog's island: `state`, `dispatch` and the calls
    // below mean that island inside it, and only there.
    std::function<void(const std::function<void()>& work)> onIsland;
    std::function<const IslandState&()> state;
    std::function<void(const Event&, const char* reason)> dispatch;
    std::function<Rect(Rect dialog)> workAreaOf;  // the dialog's monitor less its taskbar, screen pixels
    std::function<void(Vec2 origin, float height)> moveTo; // its layers there (screen pixels), this tall, at once
    // ...and, once they're where they'll stay, what's drawn from a picture of
    // the screen behind them (liquid glass) starts over from there.
    std::function<void()> layersMoved;
    // Its place in its layer changed (filePickerPlace): laid out again, and it moves there along `motion`.
    std::function<void(Motion motion)> relayout;
    std::function<void(bool visible)> setVisible; // its windows shown (without taking the keys) or hidden
    std::function<void(bool in)> fade;            // ...fading in from nothing, or out, over pickerFade
    std::function<void()> focus;                  // it takes the keys: its card's field is typed in
    std::function<bool()> hasKeys;                // it has them now
    // The dialog in front can be given a file, or (an elevated app's) it
    // can't: its Search's pill says which (SearchProvider::setAvailable).
    std::function<void(bool available)> setAvailable;
    // Where the user left it (decision 186), as core's text for it
    // (formatSpot): kept between runs. Unset: only while the app runs.
    std::function<std::string()> loadSpot;
    std::function<void(const std::string& spot)> saveSpot;
};

// Starts watching for file dialogs. After the dialog's island is built.
void watchFilePicker(FilePickerHooks hooks);

// After every dispatch on the dialog's island (called on it): its card
// opening or closing changes where it hangs, and closed, the dialog has the keys again.
void settleFilePicker();

// Its layer changed size (new tokens, called on the dialog's island): put by the dialog again.
void refitFilePicker();

// A press on the dialog's island, the pointer moving with it held, and its
// release, each with the cursor's place on the screen (decision 186): the
// resting pill can be dragged, sideways freely and to the list's other end.
// Called on the dialog's island. Move and release answer whether it's a drag:
// then the island's own handlers don't see it, and the release is no click.
void filePickerPress(Vec2 cursor);
bool filePickerMove(Vec2 cursor);
bool filePickerRelease();

// The dialog in front can be given a file. False for an elevated app's: its
// island is only a note saying so, and takes no clicks or keys.
bool filePickerAvailable();

// Where the dialog's island is in its layer (core/file_dialog.h): its scenes
// are laid out hanging from, or standing on, DialogPlace::line. None: no dialog.
std::optional<DialogPlace> filePickerPlace();

// Search's shortcut was pressed. With a file dialog in front it opens the
// dialog's island's card, and pressed again closes it; true then. False: no
// dialog, the shortcut is Search's own.
bool filePickerShortcut();

} // namespace cup::app
