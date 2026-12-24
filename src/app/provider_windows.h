#pragma once
// Providers' windows on screen (decision 104): one platform window for each
// window the registry has open, laid out by core (windowLayout) and kept in
// step after every change; where each was left, remembered. What a click,
// a key or the wheel means is core's (windowHitTest) and the registry's.

#include "core/layout.h"
#include "providers/system/settings_scene.h"
#include "core/open_windows.h"
#include "platform/graphics_device.h"
#include "platform/win.h"

#include <filesystem>
#include <functional>
#include <string>

namespace cup {
class ProviderRegistry;
}

namespace cup::app {

struct WindowHooks {
    HINSTANCE instance{};
    platform::wuc::Compositor compositor{ nullptr }; // the island's: every window's visuals on it
    platform::GraphicsDevice* device = nullptr;      // the island renderer's
    ProviderRegistry* registry = nullptr;            // what's open, and where clicks go
    std::function<Ms()> now;
    MeasureText measure;                             // the island renderer's real font
    std::function<Rect()> pill;                      // the pill on screen (screen px): NearIsland opens under it
    std::function<std::string()> islandScreen;       // the monitor the island is on (Display::id)
    std::filesystem::path placesFile;                // where windows were left (window_placement.h)
    // A key in a window, before anything else: true if it was taken (Settings
    // recording a shortcut's new keys from its own window, decision 032).
    std::function<bool(const WindowKey& window, WPARAM key)> takeKey;
    std::function<SettingsState(bool)> settingsState;
    std::function<std::string(const std::string&)> settingsAction;
    std::function<bool()> systemTheme;
    std::function<void(std::optional<bool>)> setWindowAppearance;
};

void setWindowHooks(WindowHooks hooks);

// The registry's windows changed: the platform windows follow, once the
// current message is handled (a click in a window may close it).
void syncWindows();

// Tokens changed: recoloured (a theme, a cover) or rebuilt (tokens.json, display scale).
// Windows in a theme of their own (decision 150) are drawn with app::windowTokens().
void refreshWindows();
void setSettingsMedia(const NowPlaying* media, Ms clockOrigin);

// Glass (decision 104): Windows' Mica behind every window (decision 155), now and as
// they open. The app decides: Settings' app Glass (decision 226), while Windows' transparency is on.
void setWindowsGlass(bool on);

// The platform window shown for it; none if it isn't on screen. An owner for
// a dialog of the app's over it (the Save As of a group's export, decision 197).
HWND windowHwnd(const WindowKey& key);

// Every window gone at once, places saved: the app is exiting.
void closeAllWindows();

} // namespace cup::app
