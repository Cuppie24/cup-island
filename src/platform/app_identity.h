#pragma once
// Taskbar identities (decision 198). Windows groups, labels and pins taskbar
// buttons by AppUserModelID, not by process: the island's process has one of
// its own, and a window that is an app of its own (Productivity) gets another,
// with its icon and the command that starts it again from a pin.
// All of it is in Windows 7 and later (decision 015).

#include "platform/win.h"

#include <string>
#include <vector>

namespace cup::platform {

// This launch's arguments, UTF-8, the exe's path left out ("--app productivity").
std::vector<std::string> launchArguments();

// First thing in main(), before any window: the process's own ID. Explicit, so
// a launch from an app's Start menu shortcut (which lends the process that
// shortcut's ID) doesn't put Settings' window in that app's group.
void setProcessIdentity(const std::wstring& appUserModelId);

struct WindowIdentity {
    std::wstring appUserModelId;    // "CupIsland.Productivity"
    std::wstring name;              // the pin's name: "Productivity"
    std::wstring relaunchArguments; // after the exe's path, to start it from a pin: "--app productivity"
    int iconResource = 0;           // its ICON in this exe: the window's, the pin's
};

// Before the window is first shown (the taskbar reads it then). false: Windows
// refused, logged; it stays in the island's group, still a working window.
bool giveWindowIdentity(HWND window, const WindowIdentity& identity);

// Before the window is destroyed: Windows asks for the properties to be cleared.
void takeWindowIdentity(HWND window);

} // namespace cup::platform
