#pragma once
// Settings (decisions 022, 030, 104): a button in the page row that opens the
// Settings window, and what the window's actions do. The island's theme and the
// windows' (decision 226), each with its glass (decision 089), colours
// from music (decision 052), Start with Windows, the keyboard
// shortcuts (decisions 031, 032), Copy logs and Centre island (decision 026).
// It also remembers the monitor the island was dragged to (decisions 023, 178): not a setting any more, but kept under its key.
// Picks are kept in the host's store (decision 028); recolouring, moving the
// island, the Run key, hotkeys and the clipboard are the app's (handed in),
// so this stays pure and is tested on Linux. The window itself: settings_window.h.

#include "core/provider.h"
#include "providers/system/settings_scene.h"
#include "core/shortcuts.h"
#include "providers/system/settings_window.h"

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace cup {

// A connected monitor the island can be on.
struct DisplayChoice {
    std::string id;   // stable across reboots and replugging (its device path)
    std::string name; // its friendly name, e.g. "DELL U2720Q"
    bool operator==(const DisplayChoice&) const = default;
};

// What the card needs from the app.
struct SettingsHooks {
    std::function<void(const std::string&)> applyTheme;  // recolours the island (tokens.json's "themes")
    std::function<bool()> copyLogs;                      // true: the log is on the clipboard
    std::function<std::vector<DisplayChoice>()> listDisplays; // connected monitors, in Windows' order
    std::function<void(const std::string&)> applyDisplay; // moves the island; "" = the main display
    std::function<void()> centreIsland;                  // back to the middle of the top edge (decision 026)
    std::function<bool()> startsWithWindows;             // read each time: Task Manager may have changed it
    std::function<void(bool)> setStartsWithWindows;
    // System-wide shortcuts (decision 032): registers `chord` for `command`
    // in place of what it had; false if Windows refused (another app has it).
    std::function<bool(Command, const Chord&)> bindHotkey;
    std::function<void()> unbindHotkeys; // every command's, until bound again
    // On: the app sends the next key pressed on the island to keysPressed()
    // instead of acting on it. Off again once one arrives, or on cancel.
    std::function<void(bool)> captureKeys;
    std::string version; // the running build's, shown under the list (decision 036); empty: no line
    // "Check for updates" (decision 036): checks now, then calls back on the
    // UI thread with what it found (Available: the offer's version; Failed: why). Empty: no row.
    std::function<void(std::function<void(CheckOutcome, const std::string&)>)> checkForUpdates;
    std::function<void()> installUpdate; // installs the offer (decisions 037, 152)
    std::function<void(const std::string&)> openPage; // a page in the browser: What's new (decision 152). Empty: no row
    std::function<void(IslandStyle)> setIslandStyle;
    std::function<void(IslandVisibility)> setVisibility;
    std::function<void(float)> setOffset;
    std::function<void(bool)> setMusicWave;
    std::function<void(bool top)> placeTabRow; // the tab row along the card's top or bottom (decision 048)
    // The island in the playing cover's colours, or always the theme's (decision 052). Empty: no row.
    std::function<void(bool on)> setCoverColours;
    // How fast colours fade, cover to cover and theme to theme (decision 053). Empty: no choice.
    std::function<void(FadeSpeed)> setFadeSpeed;
    // ...and in the small island (Compact, Split) too, or only once it opens (decision 192). Empty: no row.
    std::function<void(bool on)> setCompactColours;
    // The island as glass, or solid (decision 089). Empty: no row (Windows 10 can't blur behind it).
    std::function<void(bool on)> setGlass;
    // Which glass (decision 165): Windows' frosted one or liquid glass. Empty:
    // no choice (this Windows can't draw liquid glass), and Glass is a switch.
    std::function<void(GlassStyle)> setGlassStyle;
    // How see-through the glass is (decision 096). Empty: no choice.
    std::function<void(Transparency)> setTransparency;
    // Providers' windows (Settings' own) as glass, whatever the island is (decisions 104, 226). Empty: no row.
    std::function<void(bool on)> setAppGlass;
    // ...and how see-through theirs is (decision 226). Empty: no choice.
    std::function<void(Transparency)> setAppTransparency;
    // The app theme (decisions 150, 226): like Windows' app mode, or the
    // named theme (Manual). The app resolves it (windowThemeFor). Empty: no row.
    std::function<void(WindowThemeMode, const std::string& manual)> applyWindowTheme;
    std::function<void(std::optional<bool>)> themeButton; // island darkness, or null to control Windows
    std::function<void()> switchWindows;
    bool nativePage = false; // the host draws SettingsState directly, so only request title-bar chrome
    // What can be tagged "New" (decision 048): the shipped list, unless a test brings its own.
    std::vector<SettingItem> announced = announcedSettings();
};

class SettingsProvider : public Provider {
public:
    explicit SettingsProvider(SettingsHooks hooks) : hooks_(std::move(hooks)) {}

    const char* id() const override { return "system.settings"; }
    void start(Host& host) override; // applies the saved theme and display, Start with Windows the first time
    void stop() override;
    void onAction(const Action& action) override; // the button's tap (opens the window), the window's rows and choices
    void onWindowClosed(const std::string& windowId) override; // reopened, it starts at its pages; what was seen stays seen

    // The update offer changed (UpdateProvider::onStatus): one found, its
    // install under way or failed, or none. Settings' "Check for updates" row turns into it (decision 091).
    void updateStatusChanged(const std::optional<UpdateStatus>& offer);

    // tokens.json was reloaded: its themes may have changed (one renamed, removed).
    void refresh();
    void toggleIslandTheme();
    void windowsChanged(bool light, bool fromButton);
    void toggleHide();
    // Local settings page. Only named settings and bounded choices cross the boundary.
    SettingsState pageState(bool light) const;
    std::string pageAction(const std::string& message);
    // Title-bar menus can change the shared preference while Settings is closed.
    void setWindowAppearance(std::optional<bool> light); // nullopt follows Windows
    // A key pressed while captureKeys is on: the new keys for the shortcut
    // being changed, or nothing (Esc) to leave it. A chord that can't be bound
    // (no Ctrl/Alt/Win, another command's, taken by another app) changes nothing.
    void keysPressed(const std::optional<Chord>& chord);
    // While recording, a command's own registered keys were pressed (they
    // reach the app as that hotkey, not as keys): the same as pressing them.
    void shortcutPressed(Command command) { keysPressed(chordOf(shortcuts_, command)); }
    // Off while a fullscreen app hides the island (decision 032): the
    // shortcuts are let go, so their keys reach that app; on again after.
    // Before start(), it only says whether start() registers them.
    void setHotkeysActive(bool on);
    // Monitors were plugged, unplugged or rearranged: re-list them and put the
    // island back on the one it was dragged to (or on the main display if that's gone).
    void refreshDisplays();
    // The user dragged the island onto this monitor (decision 178): it's the
    // one it starts on from now, and comes back to when it's plugged in again.
    void islandMovedTo(const std::string& displayId);

    static constexpr const char* kPanelId = kSettingsPanelId;
    // Store keys (Host::load/save): the theme's name, the display's id ("" = the main display: never dragged to another),
    // and Start with Windows as last set ("on"/"off"; "" = never: it starts on, decision 030).
    // The app reads the display's too, at startup, to open on the right monitor.
    static constexpr const char* kThemeKey = "theme";
    static constexpr const char* kDisplayKey = "display";
    static constexpr const char* kAutostartKey = "autostart";
    static constexpr const char* kShortcutsKey = "shortcuts"; // saveBindings' text
    static constexpr const char* kHideKey = "hideisland";
    static constexpr const char* kIdleKey = "hideidle";
    static constexpr const char* kOffsetKey = "floatingoffset";
    static constexpr const char* kPreviewMotionKey = "preview-reduce-motion";
    static constexpr const char* kMusicWaveKey = "musicwave";
    static constexpr const char* kStyleKey = "islandstyle"; // "notch" (default) or "floating" or "hybrid"
    static constexpr const char* kTabRowKey = "tabrow";       // "top" or "bottom" ("": top)
    static constexpr const char* kCoverColoursKey = "covercolours"; // "on" or "off" ("": on, decision 052)
    static constexpr const char* kFadeKey = "fade";           // "fast", "medium" or "slow" ("": medium, decision 053)
    static constexpr const char* kCompactColoursKey = "compactcolours"; // "on" or "off" ("": on, decision 192)
    static constexpr const char* kGlassKey = "glass";         // "on", "off" or "liquid" ("": on, decision 089; liquid: on, as liquid glass, decision 165)
    static constexpr const char* kTransparencyKey = "transparency"; // "low", "medium" or "high" ("": medium, decision 096)
    static constexpr const char* kGlassWindowsKey = "glasswindows"; // before decision 226: "off" turned the windows' glass off under the island's. Only read
    static constexpr const char* kAppGlassKey = "appglass";         // "on" or "off" ("": as the island's glass and glasswindows were, decision 226)
    static constexpr const char* kAppTransparencyKey = "apptransparency"; // "low", "medium" or "high" ("": the island's, decision 226)
    static constexpr const char* kWindowThemeKey = "windowtheme";        // "system" or "manual" ("" or "island": manual, at the island's theme; decision 226)
    static constexpr const char* kWindowThemeNameKey = "windowthemename"; // Manual's theme
    static constexpr const char* kSeenKey = "seen";           // "seen1", then the announced settings seen, one id per line

private:
    void pick(const std::string& theme); // apply it, show it
    void placeIsland();                   // apply the wanted display if connected, else the main one
    void openWindow();                    // the window, or to the front if it's open
    void open(SettingsPage page);         // a page within a page
    SettingsView view() const;
    void publish();
    void stopRecording();
    void rebind(Command command, const Chord& chord); // to `chord` unless it conflicts; the note says why
    void resetAll();                                  // every command to its default (decision 103)
    void bindAll(); // registers every shortcut; one another app has stays, the page says so
    void loadSeen();  // what's been seen; a first run has seen everything (nothing is new on a fresh install)
    std::vector<SettingNotice> nativeNotices() const;
    void noteShown(const std::vector<SettingNotice>& notices);
    void placeTabRow(bool top);
    void pickFade(FadeSpeed speed);
    void pickTransparency(Transparency level);
    void pickAppTransparency(Transparency level);
    void pickWindowTheme(WindowThemeMode mode, const std::string& manual); // apply it, save it, show it

    SettingsHooks hooks_;
    Host* host_ = nullptr;
    SettingsPage page_ = SettingsPage::List;
    std::string theme_, lightTheme_, darkTheme_;
    int islandMode_ = 2;
    unsigned themeRevision_ = 0;
    bool switchSystem_ = false, windowsLight_ = false, islandLight_ = false;
    void resolveThemes();
    void setIslandMode(int mode);
    void updateThemeButton();
    std::vector<DisplayChoice> displays_;
    std::string wantedDisplay_;  // where the user dragged it, kept while that monitor is unplugged
    std::optional<UpdateStatus> offer_;
    Bindings shortcuts_;
    std::optional<Command> recording_;
    std::optional<Bindings> beforeReset_;
    bool hotkeysActive_ = true;
    std::string shortcutNote_;
    UpdateNote updateNote_;
    IslandStyle style_ = IslandStyle::Notch;
    IslandVisibility visibility_{ false, true };
    int offset_ = kDefaultOffset;
    bool musicWave_ = true;
    bool reducePreview_ = false;
    bool tabsOnTop_ = true;
    bool coverColours_ = true;
    FadeSpeed fadeSpeed_ = FadeSpeed::Medium;
    bool compactColours_ = true; // decision 192
    bool glass_ = true;
    bool liquid_ = false; // ...as liquid glass (decision 165)
    void pickGlass(bool on, bool liquid);
    Transparency transparency_ = Transparency::Medium;
    bool appGlass_ = true;                             // the windows' own (decision 226)
    Transparency appTransparency_ = Transparency::Medium;
    WindowThemeMode windowTheme_ = WindowThemeMode::Manual;
    std::string windowThemeName_; // Manual's; kept while another mode is picked
    std::set<std::string> seen_;     // announced settings seen in earlier visits (decision 048)
    std::set<std::string> seeing_;   // ...and shown during this one: seen once the window closes
    bool windowOpen_ = false;        // the window is on screen
    int nativePageIndex_ = -1;       // first reported when the surface is drawn
    std::string sidebar_ = kAppearancePage; // the page the user has it on
};

} // namespace cup
