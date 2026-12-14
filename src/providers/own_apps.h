#pragma once
// Windows that are apps of their own (decision 198): a provider's window with
// its own name, icon, taskbar button, pin and Start menu entry, while it stays
// in the island's process and needs the island running. Windows groups and pins
// by AppUserModelID, not by process: the platform gives the window that ID and
// a relaunch command, the installer a Start menu shortcut with the same ID,
// and a launch with "--app <id>" opens the window (starting the island first
// if it isn't running). Everything else in the process is Cup Island's own.

#include "core/open_windows.h"
#include "core/provider.h"

#include <string>
#include <vector>

namespace cup {

// The island's own identity (Settings' window, the tray): explicit, so a launch
// from an app's shortcut doesn't lend the whole process that app's ID.
// Never change it: pins hold it (installer/cup-island.iss's shortcut has it too).
inline constexpr const char* kIslandAppUserModelId = "CupIsland";

struct OwnApp {
    std::string id;             // "productivity": the launch's "--app <id>"
    std::string name;           // "Productivity": the taskbar's, the Start menu's
    std::string appUserModelId; // Windows' identity; never change it, pins hold it (as the installer's shortcut)
    int iconResource = 0;       // its ICON in the exe (assets/cup_island.rc)
    WindowKey window;           // the provider's window that is the app
    std::string openActivity;   // where its opening button is (the provider's panel)
    std::string openAction;     // ...and what it sends: opens the window, or raises it
};

// Every app of its own, in a fixed order: a launch names one to the running
// island by its place in it (single_instance.h).
const std::vector<OwnApp>& ownApps();

// The app a window is. Null: it's Cup Island's (Settings), grouped with the island.
const OwnApp* ownAppOf(const WindowKey& window);

// The app a launch asks for: "--app <id>" among its arguments (the exe's path
// left out). Null: none, or one this version doesn't know: the island alone.
const OwnApp* launchedApp(const std::vector<std::string>& args);

// Opening it: its provider's own action, as if the user clicked its button
// (so its window may open now, decision 104).
Action openingOf(const OwnApp& app);

} // namespace cup
