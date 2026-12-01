#pragma once
// Selects a file in a file dialog's list by its name (decision 188), so the
// dialog shows which one "File name" means. The list in today's dialog is
// drawn by Explorer itself (no list control to send messages to), so it's
// asked through UI Automation, which is how a screen reader would do it.
// On a thread of its own: it's a call into another process, which may hang
// (decision 144), and the folder may still be filling. UI Automation is in
// every Windows since 7 (decision 015).

#include "platform/win.h"

#include <string>

namespace cup::platform {

// `list`: the dialog's file list (its SHELLDLL_DefView). Looks for an item
// named `fileName` (as it's shown: with its extension, or without where
// Windows hides extensions, if only one item is named so), scrolls it into
// view and selects it. Tries for a moment while the folder loads; gives up
// quietly if it isn't found or the dialog goes.
void selectInFileDialog(HWND list, const std::wstring& fileName);

} // namespace cup::platform
