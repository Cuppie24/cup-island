#pragma once
// Notices when a file dialog (Windows' Open or Save) of another app is in
// front, follows it as it moves, and gives it a path (decision 181). Windows
// has no event for it: a WinEvent hook on foreground changes finds a dialog
// with Explorer's file view in it (core/file_dialog.h decides which window
// is one). Event-driven, no polling. Every API here is Windows Vista or
// older (decision 015).

#include "platform/win.h"

#include <functional>
#include <optional>
#include <string>

namespace cup::platform {

struct FileDialogSeen {
    HWND hwnd{};
    Rect bounds; // its visible frame, screen pixels
    // The bottom edge of its file list (Explorer's view, scrollbar included),
    // screen pixels: what a pill floating inside the dialog stays above. None if it wasn't found.
    std::optional<float> listBottom;
    // It takes messages and keys from this process. Not an elevated app's,
    // from an island that isn't elevated (UIPI): nothing can be given to it.
    bool reachable = true;
    bool operator==(const FileDialogSeen&) const = default;
};

// `onChange`: one came in front or moved, or (nothing) it closed or another
// app's window is in front. The island's own windows in front change
// nothing: its card takes the keys while the dialog waits. Called on this
// (the UI) thread, only when something changed.
void watchFileDialogs(std::function<void(std::optional<FileDialogSeen>)> onChange);

// Shows `folder` in the dialog being watched and puts `name` (a file in it,
// or nothing) in its "File name" field, both UTF-8. The dialog comes in
// front and is taken there through its address bar (asked to become a
// field, the path put in it, Enter), a step every pickerRecheck; then the
// name goes in, the keys with it. The dialog is never confirmed: that chooses, and closes it, which is
// the user's to do. An old-style dialog, with no such bar, gets the whole
// path in "File name" instead. False if there's no dialog, it's out of
// reach, or no "File name" field was found in it.
bool giveToFileDialog(const std::string& folder, const std::string& name);

// The dialog being watched gets the keys back: the island's card closed
// without a pick (Esc), and the user goes on in the dialog.
void focusFileDialog();

} // namespace cup::platform
