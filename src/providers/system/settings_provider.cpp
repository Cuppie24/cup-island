#include "providers/system/settings_provider.h"

#include "core/tokens.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace cup {
namespace {

// The theme's place in tokens.json's list. An unknown name counts as the
// default: the theme that is the colours as written (Midnight), wherever it's
// listed (decision 226: Graphite is listed first), else the first.
std::size_t indexOf(const std::string& theme)
{
    const auto& themes = tokens().themes;
    auto it = std::find_if(themes.begin(), themes.end(), [&](const Theme& t) { return t.name == theme; });
    if (it == themes.end()) it = std::find_if(themes.begin(), themes.end(), [](const Theme& t) { return t.colors.empty(); });
    return it == themes.end() ? 0 : static_cast<std::size_t>(it - themes.begin());
}

const char* transparencyText(Transparency level)
{
    return level == Transparency::Low ? "low" : level == Transparency::High ? "high" : "medium";
}

std::string trimmed(std::string text)
{
    text.erase(text.find_last_not_of(" \t\r\n") + 1); // a hand-edited file's newline
    return text;
}

// A name tokens.json still has: a saved one that was renamed or removed falls back to the default.
std::string known(const std::string& theme)
{
    const auto& themes = tokens().themes;
    return themes.empty() ? std::string() : themes[indexOf(theme)].name;
}

// The index after a choice's prefix ("theme.pick:3" -> 3), if the action is one.
std::optional<std::size_t> choiceIndex(const std::string& actionId, const char* prefix)
{
    std::string p(prefix);
    if (actionId.size() <= p.size() || actionId.compare(0, p.size(), p) != 0) return std::nullopt;
    std::size_t at = 0;
    for (char c : actionId.substr(p.size())) {
        if (c < '0' || c > '9') return std::nullopt;
        at = at * 10 + static_cast<std::size_t>(c - '0');
    }
    return at;
}

} // namespace

void SettingsProvider::start(Host& host)
{
    host_ = &host;
    // Settings from anywhere (decision 160): its button's own tap.
    host_->publishCommands({ { .id = settings_action::kOpenWindow,
                               .title = "Cup Island settings",
                               .keywords = { "settings", "preferences", "options", "cup island" },
                               .glyph = Glyph::Settings,
                               .activityId = kPanelId } });
    page_ = SettingsPage::List;
    windowOpen_ = false;
    nativePageIndex_ = -1;
    beforeReset_.reset();
    seeing_.clear();
    loadSeen(); // first: a first run is told by nothing saved yet, and the lines below save
    // Start with Windows is on until the user turns it off (decision 030):
    // set once, the first time, so a later "off" (here or in Task Manager) sticks.
    if (hooks_.setStartsWithWindows && trimmed(host_->load(kAutostartKey)).empty()) {
        hooks_.setStartsWithWindows(true);
        host_->save(kAutostartKey, "on");
    }
    // Shortcuts (decision 032): the saved keys, registered system-wide. One
    // another app already has stays as saved, and the page says so.
    shortcuts_ = loadBindings(host_->load(kShortcutsKey));
    recording_.reset();
    shortcutNote_.clear();
    if (hotkeysActive_) bindAll();
    displays_ = hooks_.listDisplays ? hooks_.listDisplays() : std::vector<DisplayChoice>{};
    wantedDisplay_ = trimmed(host_->load(kDisplayKey));
    placeIsland();
    visibility_ = { trimmed(host_->load(kHideKey)) == "on", trimmed(host_->load(kIdleKey)) != "off" };
    if (hooks_.setVisibility) hooks_.setVisibility(visibility_);
    int savedOffset = 0;
    std::istringstream input(trimmed(host_->load(kOffsetKey)));
    offset_ = input >> savedOffset && input.eof() && savedOffset >= kMinOffset
                  ? std::min(savedOffset, kMaxOffset) : kDefaultOffset;
    if (hooks_.setOffset) hooks_.setOffset(float(offset_) / kDefaultOffset);
    reducePreview_ = trimmed(host_->load(kPreviewMotionKey)) == "on";
    musicWave_ = trimmed(host_->load(kMusicWaveKey)) != "off";
    if (hooks_.setMusicWave) hooks_.setMusicWave(musicWave_);
    auto savedStyle = trimmed(host_->load(kStyleKey));
    style_ = savedStyle == "hybrid" ? IslandStyle::Hybrid : savedStyle == "floating" ? IslandStyle::Floating : IslandStyle::Notch;
    if (hooks_.setIslandStyle) hooks_.setIslandStyle(style_);
    tabsOnTop_ = trimmed(host_->load(kTabRowKey)) != "bottom";
    if (hooks_.placeTabRow) hooks_.placeTabRow(tabsOnTop_);
    coverColours_ = trimmed(host_->load(kCoverColoursKey)) == "on";
    if (hooks_.setCoverColours) hooks_.setCoverColours(coverColours_);
    std::string fade = trimmed(host_->load(kFadeKey));
    fadeSpeed_ = fade == "fast" ? FadeSpeed::Fast : fade == "slow" ? FadeSpeed::Slow : FadeSpeed::Medium;
    if (hooks_.setFadeSpeed) hooks_.setFadeSpeed(fadeSpeed_);
    compactColours_ = trimmed(host_->load(kCompactColoursKey)) != "off"; // on until turned off: as before (decision 192)
    if (hooks_.setCompactColours) hooks_.setCompactColours(compactColours_);
    std::string glass = trimmed(host_->load(kGlassKey));
    glass_ = glass != "off"; // on until turned off, after an update too (decision 089)
    // Liquid only where it can be drawn: saved on another Windows, it's the frosted glass here (decision 165).
    liquid_ = glass == "liquid" && hooks_.setGlassStyle;
    if (hooks_.setGlassStyle) hooks_.setGlassStyle(liquid_ ? GlassStyle::Liquid : GlassStyle::Frosted); // first: the glass comes on as what it is
    if (hooks_.setGlass) hooks_.setGlass(glass_);
    std::string level = trimmed(host_->load(kTransparencyKey));
    transparency_ = level == "low" ? Transparency::Low : level == "high" ? Transparency::High : Transparency::Medium;
    if (hooks_.setTransparency) hooks_.setTransparency(transparency_);
    // The windows' glass is their own (decision 226). Nothing saved yet (a
    // first run, or the first after that update): as they looked, glass only
    // while the island's and "Glass for windows" were on, as see-through as
    // the island. Saved at once, so a later change to the island's leaves them be.
    std::string appGlass = trimmed(host_->load(kAppGlassKey));
    appGlass_ = appGlass.empty() ? glass_ && trimmed(host_->load(kGlassWindowsKey)) != "off" : appGlass != "off";
    std::string appLevel = trimmed(host_->load(kAppTransparencyKey));
    appTransparency_ = appLevel.empty() ? transparency_ : appLevel == "low" ? Transparency::Low : appLevel == "high" ? Transparency::High : Transparency::Medium;
    if (appGlass.empty()) host_->save(kAppGlassKey, appGlass_ ? "on" : "off");
    if (appLevel.empty()) host_->save(kAppTransparencyKey, transparencyText(appTransparency_));
    if (hooks_.setAppTransparency) hooks_.setAppTransparency(appTransparency_); // first: the glass comes on as see-through as picked
    if (hooks_.setAppGlass) hooks_.setAppGlass(appGlass_);
    auto savedTheme = trimmed(host_->load(kThemeKey));
    if (hooks_.nativePage) {
        lightTheme_ = trimmed(host_->load("islandlight"));
        darkTheme_ = trimmed(host_->load("islanddark"));
        const auto mode = trimmed(host_->load("islandmode"));
        switchSystem_ = trimmed(host_->load("themeswitch")) == "system";
        // Migrate the user's existing choice into its own category only.
        islandMode_ = mode == "light" ? 0 : mode == "dark" ? 1 : 2;
        if (mode.empty() && !savedTheme.empty()) {
            for (const auto& t : tokens().themes) {
                if (!isIslandTheme(t) || t.name != savedTheme) continue;
                islandMode_ = t.light ? 0 : 1;
                (t.light ? lightTheme_ : darkTheme_) = savedTheme;
                host_->save(t.light ? "islandlight" : "islanddark", savedTheme);
                host_->save("islandmode", t.light ? "light" : "dark");
            }
        }
        islandLight_ = islandMode_ == 2 ? windowsLight_ : islandMode_ == 0;
        resolveThemes();
    } else pick(known(savedTheme));
    // After the island's: with no theme of their own yet (nothing saved, or
    // "like the island" from before decision 226) the windows start at the
    // island's, and keep it from then on: saved, so the island's next pick isn't theirs.
    std::string savedMode = trimmed(host_->load(kWindowThemeKey));
    std::string savedName = trimmed(host_->load(kWindowThemeNameKey));
    windowTheme_ = parseWindowThemeMode(savedMode);
    pickWindowTheme(windowTheme_, savedName);
    if (savedMode != windowThemeText(windowTheme_)) host_->save(kWindowThemeKey, windowThemeText(windowTheme_));
    if (savedName != windowThemeName_) host_->save(kWindowThemeNameKey, windowThemeName_);
}

void SettingsProvider::loadSeen()
{
    seen_.clear();
    std::istringstream lines(host_->load(kSeenKey));
    std::string line;
    if (std::getline(lines, line) && trimmed(line) == "seen1") {
        while (std::getline(lines, line))
            if (!trimmed(line).empty()) seen_.insert(trimmed(line));
        return;
    }
    // Nothing saved by this or an older version: a fresh install, where every
    // setting except the switch starts as seen, or an update from before
    // tags existed, which kept other settings (all announced ones are new).
    bool fresh = true;
    for (const char* key : { kAutostartKey, kThemeKey, kDisplayKey, kShortcutsKey, kStyleKey, kHideKey, kIdleKey, kOffsetKey, kMusicWaveKey, kTabRowKey, kCoverColoursKey, kFadeKey, kCompactColoursKey, kGlassKey, kTransparencyKey, kGlassWindowsKey, kAppGlassKey, kAppTransparencyKey, kWindowThemeKey })
        if (!trimmed(host_->load(key)).empty()) fresh = false;
    if (!fresh) return;
    for (const SettingItem& s : hooks_.announced) {
        if (hooks_.nativePage && s.id == "themeswitch") continue;
        seen_.insert(s.id);
    }
    std::string saved = "seen1\n";
    for (const std::string& id : seen_) saved += id + "\n";
    host_->save(kSeenKey, saved);
}

void SettingsProvider::placeTabRow(bool top)
{
    tabsOnTop_ = top;
    host_->save(kTabRowKey, top ? "top" : "bottom");
    if (hooks_.placeTabRow) hooks_.placeTabRow(top);
    publish();
}

void SettingsProvider::pickFade(FadeSpeed speed)
{
    fadeSpeed_ = speed;
    host_->save(kFadeKey, speed == FadeSpeed::Fast ? "fast" : speed == FadeSpeed::Slow ? "slow" : "medium");
    if (hooks_.setFadeSpeed) hooks_.setFadeSpeed(speed);
    publish();
}

void SettingsProvider::pickGlass(bool on, bool liquid)
{
    glass_ = on;
    liquid_ = on && liquid;
    // The style first, so glass coming on is the picked one from its first frame.
    if (hooks_.setGlassStyle && on) hooks_.setGlassStyle(liquid_ ? GlassStyle::Liquid : GlassStyle::Frosted);
    hooks_.setGlass(glass_);
    host_->save(kGlassKey, !glass_ ? "off" : liquid_ ? "liquid" : "on");
    publish();
}

void SettingsProvider::pickTransparency(Transparency level)
{
    transparency_ = level;
    host_->save(kTransparencyKey, transparencyText(level));
    if (hooks_.setTransparency) hooks_.setTransparency(level);
    publish();
}

void SettingsProvider::pickAppTransparency(Transparency level)
{
    appTransparency_ = level;
    host_->save(kAppTransparencyKey, transparencyText(level));
    if (hooks_.setAppTransparency) hooks_.setAppTransparency(level);
    publish();
}

// Manual with no theme picked yet (or one tokens.json no longer has) starts at
// the island's, so the windows first look as they did (decision 226).
void SettingsProvider::pickWindowTheme(WindowThemeMode mode, const std::string& manual)
{
    windowTheme_ = mode;
    const auto& themes = tokens().themes;
    bool kept = std::any_of(themes.begin(), themes.end(), [&](const Theme& t) { return t.name == manual; });
    windowThemeName_ = kept ? manual : mode == WindowThemeMode::Manual ? theme_ : std::string();
    if (hooks_.applyWindowTheme) hooks_.applyWindowTheme(windowTheme_, windowThemeName_);
    publish();
}

void SettingsProvider::stop()
{
    if (!host_) return;
    stopRecording();
    if (windowOpen_) host_->closeWindow(kSettingsWindowId);
    windowOpen_ = false;
    beforeReset_.reset();
    host_->removePanel(kPanelId);
    host_ = nullptr;
}

void SettingsProvider::toggleHide()
{
    if (!host_) return;
    visibility_.manual = !visibility_.manual;
    host_->save(kHideKey, visibility_.manual ? "on" : "off");
    if (hooks_.setVisibility) hooks_.setVisibility(visibility_);
}

void SettingsProvider::onAction(const Action& action)
{
    if (!host_) return;
    if (action.activityId == kPanelId && action.actionId == settings_action::kOpenWindow) return openWindow(); // its button's tap
    if (action.windowId != kSettingsWindowId) return;
    const std::string& id = action.actionId;
    const auto& themes = tokens().themes;
    if (id == kWindowPage) { // another page in the sidebar: it opens at its settings
        sidebar_ = action.text;
        stopRecording();
        shortcutNote_.clear();
        page_ = SettingsPage::List;
        publish();
    } else if (id == settings_action::kOpenThemes && !themes.empty()) open(SettingsPage::Themes);
    else if (id == settings_action::kOpenWindowTheme && !themes.empty() && hooks_.applyWindowTheme) open(SettingsPage::WindowTheme);
    else if (auto at = choiceIndex(id, settings_action::kPickWindowThemeMode)) {
        // Picked in place (decision 093); the page stays, Manual's themes showing under it or going.
        if (*at <= 1 && hooks_.applyWindowTheme) {
            pickWindowTheme(*at == 0 ? WindowThemeMode::System : WindowThemeMode::Manual, windowThemeName_);
            host_->save(kWindowThemeKey, windowThemeText(windowTheme_));
            host_->save(kWindowThemeNameKey, windowThemeName_);
        }
    } else if (auto at = choiceIndex(id, settings_action::kPickWindowTheme)) {
        // Like the island's themes: this window, recoloured at once, is the preview.
        if (*at < themes.size() && windowTheme_ == WindowThemeMode::Manual && hooks_.applyWindowTheme) {
            pickWindowTheme(WindowThemeMode::Manual, themes[*at].name);
            host_->save(kWindowThemeNameKey, windowThemeName_);
        }
    }
    else if (id == settings_action::kOpenShortcuts) {
        page_ = SettingsPage::Shortcuts;
        publish();
    }
    else if (id == settings_action::kOpenMusicColours && hooks_.setCoverColours) {
        page_ = SettingsPage::MusicColours;
        publish();
    } else if (id == settings_action::kOpenGlass && hooks_.setGlass) {
        page_ = SettingsPage::Glass;
        publish();
    } else if (id == settings_action::kOpenAppGlass && hooks_.setAppGlass) {
        page_ = SettingsPage::AppGlass;
        publish();
    } else if (id == settings_action::kToggleAppGlass && hooks_.setAppGlass) {
        appGlass_ = !appGlass_;
        hooks_.setAppGlass(appGlass_); // this window changes at once: the preview
        host_->save(kAppGlassKey, appGlass_ ? "on" : "off");
        publish();
    } else if (auto at = choiceIndex(id, settings_action::kPickAppTransparency)) {
        if (*at <= 2 && hooks_.setAppTransparency) pickAppTransparency(*at == 0 ? Transparency::Low : *at == 2 ? Transparency::High : Transparency::Medium);
    } else if (auto at = choiceIndex(id, settings_action::kPickTransparency)) {
        // The page stays: the island, faded to it at once, is the preview.
        if (*at <= 2 && hooks_.setTransparency) pickTransparency(*at == 0 ? Transparency::Low : *at == 2 ? Transparency::High : Transparency::Medium);
    } else if (auto at = choiceIndex(id, settings_action::kPickFade)) {
        // The page stays: the next recolour shows the new speed.
        if (*at <= 2 && hooks_.setFadeSpeed) pickFade(*at == 0 ? FadeSpeed::Fast : *at == 2 ? FadeSpeed::Slow : FadeSpeed::Medium);
    }
    else if (auto at = choiceIndex(id, settings_action::kPickStyle)) {
        if (*at > 2) return;
        style_ = *at == 2 ? IslandStyle::Hybrid : *at == 1 ? IslandStyle::Floating : IslandStyle::Notch;
        host_->save(kStyleKey, style_ == IslandStyle::Hybrid ? "hybrid" : style_ == IslandStyle::Floating ? "floating" : "notch");
        if (hooks_.setIslandStyle) hooks_.setIslandStyle(style_);
        publish();
    } else if (id == settings_action::kToggleIdleHide) {
        visibility_.idle = !visibility_.idle;
        host_->save(kIdleKey, visibility_.idle ? "on" : "off");
        if (hooks_.setVisibility) hooks_.setVisibility(visibility_);
        publish();
    } else if (id == settings_action::kSetOffset && style_ != IslandStyle::Notch && std::isfinite(action.value)) {
        int next = kMinOffset + static_cast<int>(std::lround(std::clamp(action.value, 0.0f, 1.0f) * (kMaxOffset - kMinOffset)));
        if (next == offset_) return;
        offset_ = next;
        host_->save(kOffsetKey, std::to_string(next));
        if (hooks_.setOffset) hooks_.setOffset(float(next) / kDefaultOffset);
        publish();
    } else if (id == settings_action::kToggleMusicWave) {
        musicWave_ = !musicWave_;
        host_->save(kMusicWaveKey, musicWave_ ? "on" : "off");
        if (hooks_.setMusicWave) hooks_.setMusicWave(musicWave_);
        publish();
    } else if (auto at = choiceIndex(id, settings_action::kPickTabRow)) {
        if (*at <= 1) placeTabRow(*at == 0); // picked in place (decision 093): the island shows where the row went
    }
    else if (id == settings_action::kBack) {
        stopRecording();
        shortcutNote_.clear();
        page_ = SettingsPage::List;
        publish();
    } else if (auto at = choiceIndex(id, settings_action::kPickTheme)) {
        // The page stays: the island, recoloured at once, is the preview, so
        // trying one theme after another is a click each (decision 030).
        if (*at < themes.size() && isIslandTheme(themes[*at])) {
            pick(themes[*at].name);
            host_->save(kThemeKey, theme_);
        }
    } else if (auto at = choiceIndex(id, settings_action::kEditShortcut)) {
        if (*at < commands().size() && hooks_.captureKeys) {
            recording_ = commands()[*at].command;
            shortcutNote_ = "Press the new keys, or Esc to cancel";
            hooks_.captureKeys(true);
            publish();
        }
    } else if (auto at = choiceIndex(id, settings_action::kResetShortcut)) {
        if (*at < commands().size()) {
            stopRecording();
            shortcutNote_.clear();
            rebind(commands()[*at].command, commands()[*at].standard);
            publish();
        }
    } else if (id == settings_action::kResetShortcuts) {
        if (shortcuts_ == defaultBindings()) return;
        stopRecording();
        publish();
        host_->ask({.title = "Reset all shortcuts?", .message = "This will restore the default shortcuts and replace your custom bindings.",
                    .confirmLabel = "Reset shortcuts", .confirmAction = settings_action::kConfirmResetShortcuts,
                    .destructive = true, .windowId = kSettingsWindowId});
    } else if (id == settings_action::kConfirmResetShortcuts) {
        if (shortcuts_ != defaultBindings()) beforeReset_ = shortcuts_;
        resetAll();
        publish();
    } else if (id == settings_action::kToggleAutostart && hooks_.startsWithWindows && hooks_.setStartsWithWindows) {
        bool on = !hooks_.startsWithWindows();
        hooks_.setStartsWithWindows(on);
        host_->save(kAutostartKey, on ? "on" : "off");
        publish();
    } else if (id == settings_action::kToggleCoverColours && hooks_.setCoverColours) {
        coverColours_ = !coverColours_;
        hooks_.setCoverColours(coverColours_);
        host_->save(kCoverColoursKey, coverColours_ ? "on" : "off");
        publish();
    } else if (id == settings_action::kToggleCompactColours && hooks_.setCompactColours) {
        compactColours_ = !compactColours_;
        hooks_.setCompactColours(compactColours_);
        host_->save(kCompactColoursKey, compactColours_ ? "on" : "off");
        publish();
    } else if (id == settings_action::kToggleGlass && hooks_.setGlass) {
        pickGlass(!glass_, false);
    } else if (auto at = choiceIndex(id, settings_action::kPickGlass); at && hooks_.setGlass && hooks_.setGlassStyle) {
        // The page stays: the island, changed at once, is the preview.
        // Liquid is asked about first (decision 165): it's the one look that
        // costs something while it's on. Nothing changes until it's answered
        // yes; the row is drawn again as it was, under the question.
        if (*at == 2 && !liquid_) {
            publish();
            host_->ask({ .title = "Turn on liquid glass?",
                         .message = "This is an experimental feature. It uses more GPU and battery while the screen changes, and hides the island from screenshots and recordings.",
                         .confirmLabel = "Turn on",
                         .confirmAction = settings_action::kConfirmLiquid,
                         .windowId = kSettingsWindowId,
                         .glyph = Glyph::Gauge });
        } else if (*at <= 2) {
            pickGlass(*at != 0, *at == 2);
        }
    } else if (id == settings_action::kConfirmLiquid && hooks_.setGlass && hooks_.setGlassStyle) {
        pickGlass(true, true);
    } else if (id == settings_action::kWhatsNew) {
        if (std::string page = whatsNewPage(view()); hooks_.openPage && !page.empty()) hooks_.openPage(page);
    } else if (id == settings_action::kDownloadUpdate) {
        if (hooks_.openPage && offer_ && !offer_->download.empty()) hooks_.openPage(offer_->download);
    } else if (id == settings_action::kInstallUpdate) {
        if (hooks_.installUpdate && offer_ && offer_->stage != UpdateStage::Installing) hooks_.installUpdate();
    } else if (id == settings_action::kCheckUpdates) {
        if (!hooks_.checkForUpdates || updateNote_.checking) return;
        updateNote_ = { .checking = true };
        publish();
        hooks_.checkForUpdates([this](CheckOutcome found, const std::string& detail) {
            if (!host_) return; // stopped meanwhile
            bool failed = found == CheckOutcome::Failed; // detail: why, else the offer's version
            updateNote_ = { .found = found, .version = failed ? "" : detail, .why = failed ? detail : "" };
            publish();
        });
    } else if (id == settings_action::kCentreIsland) {
        if (hooks_.centreIsland) hooks_.centreIsland();
    } else if (id == settings_action::kCopyLogs) {
        // A note over the window (decision 207): the row itself stays "Copy logs".
        bool copied = hooks_.copyLogs && hooks_.copyLogs();
        host_->toast({ .text = copied ? "Logs copied" : "Couldn’t copy logs", .kind = copied ? ToastKind::Success : ToastKind::Error,
                       .windowId = kSettingsWindowId }); // a ✓ or a ✕ before it (decision 208)
    }
}

void SettingsProvider::islandMovedTo(const std::string& displayId)
{
    if (!host_ || displayId == wantedDisplay_) return;
    wantedDisplay_ = displayId; // the app has put it there already: only remembered
    host_->save(kDisplayKey, wantedDisplay_);
}

void SettingsProvider::open(SettingsPage page)
{
    page_ = page;
    publish();
}

// From its button's tap: the window opens on Appearance, or comes to the
// front where the user left it (decision 104).
void SettingsProvider::openWindow()
{
    bool wasOpen = windowOpen_;
    WindowOpen result = host_->openWindow({ .id = kSettingsWindowId, .size = WindowSize::ExtraLarge, .minSize = tokens().settingsWindowMinSize },
                                          hooks_.nativePage ? WindowContent{ .title = "Settings" } : settingsWindow(view()));
    windowOpen_ = result == WindowOpen::Opened || result == WindowOpen::Raised;
    if (windowOpen_ && !wasOpen) sidebar_ = kAppearancePage;
    publish(); // counts what's on it as being seen
}

void SettingsProvider::keysPressed(const std::optional<Chord>& chord)
{
    if (!host_ || !recording_) return;
    Command command = *recording_;
    stopRecording();
    shortcutNote_.clear();
    if (chord) rebind(command, *chord);
    publish();
}

void SettingsProvider::rebind(Command command, const Chord& chord)
{
    Chord was = chordOf(shortcuts_, command);
    if (chord == was) return;
    // Abort on any conflict: the old keys stay, and the note says why.
    if (std::string problem = bindingProblem(shortcuts_, command, chord); !problem.empty()) {
        shortcutNote_ = problem;
    } else if (hooks_.bindHotkey && !hooks_.bindHotkey(command, chord)) {
        hooks_.bindHotkey(command, was); // back to the old keys
        shortcutNote_ = chordText(chord) + " is taken by another app";
    } else {
        beforeReset_.reset();
        for (Binding& b : shortcuts_)
            if (b.command == command) b.chord = chord;
        host_->save(kShortcutsKey, saveBindings(shortcuts_));
    }
}

// All at once, not one by one (decision 103): swapped keys (the island on Ctrl+Alt+Q,
// the activity on Ctrl+Q) would each clash with the other's on the way back.
// The defaults never clash among themselves, so everything is let go and
// registered afresh; one another app has stays the default, and the note says so.
void SettingsProvider::resetAll()
{
    stopRecording();
    shortcutNote_.clear();
    Bindings defaults = defaultBindings();
    if (shortcuts_ == defaults) return;
    shortcuts_ = defaults;
    host_->save(kShortcutsKey, saveBindings(shortcuts_));
    if (!hotkeysActive_) return; // registered when the island shows again
    if (hooks_.unbindHotkeys) hooks_.unbindHotkeys();
    bindAll();
}

void SettingsProvider::bindAll()
{
    if (!hooks_.bindHotkey) return;
    shortcutNote_.clear(); // a "taken" from before is told again if it still is
    for (const Binding& b : shortcuts_)
        if (!hooks_.bindHotkey(b.command, b.chord)) shortcutNote_ = chordText(b.chord) + " is taken by another app";
}

void SettingsProvider::setHotkeysActive(bool on)
{
    if (on == hotkeysActive_) return;
    hotkeysActive_ = on;
    if (!host_) return; // start() registers them, or not
    if (!on) {
        stopRecording(); // the island is going: so is the page waiting for keys
        if (hooks_.unbindHotkeys) hooks_.unbindHotkeys();
        return;
    }
    bindAll();
    publish();
}

void SettingsProvider::stopRecording()
{
    if (!recording_) return;
    recording_.reset();
    if (hooks_.captureKeys) hooks_.captureKeys(false);
}

// The window closed: next time it opens at its pages, not the page within
// one it was left on, and a shortcut waiting for keys stops waiting.
void SettingsProvider::onWindowClosed(const std::string& windowId)
{
    if (!host_ || windowId != kSettingsWindowId) return;
    windowOpen_ = false;
    nativePageIndex_ = -1;
    beforeReset_.reset();
    // What was shown this visit is seen now: next time it's not "New"
    // (decision 048). What wasn't shown (a page not opened) still is.
    bool newlySeen = false;
    for (const std::string& id : seeing_) newlySeen = seen_.insert(id).second || newlySeen;
    seeing_.clear();
    if (newlySeen) {
        std::string saved = "seen1\n";
        for (const std::string& id : seen_) saved += id + "\n";
        host_->save(kSeenKey, saved);
    }
    bool noted = updateNote_.found.has_value();
    if (!updateNote_.checking) updateNote_ = {}; // reopened: "Check for updates" says nothing until clicked again
    if (page_ == SettingsPage::List && !recording_) {
        if (noted || newlySeen) publish();
        return;
    }
    stopRecording();
    shortcutNote_.clear();
    page_ = SettingsPage::List;
    publish();
}

void SettingsProvider::updateStatusChanged(const std::optional<UpdateStatus>& offer)
{
    if (offer == offer_) return;
    offer_ = offer;
    if (host_) publish();
}

void SettingsProvider::refresh()
{
    if (!host_) return;
    ++themeRevision_; // the cached appearance page may have stale names or swatches
    if (hooks_.nativePage) resolveThemes();
    else pick(known(theme_));
    if (hooks_.applyWindowTheme) pickWindowTheme(windowTheme_, windowThemeName_); // the windows' may be gone too
}

void SettingsProvider::refreshDisplays()
{
    if (!host_) return;
    displays_ = hooks_.listDisplays ? hooks_.listDisplays() : std::vector<DisplayChoice>{};
    placeIsland();
}

void SettingsProvider::placeIsland()
{
    bool connected = std::any_of(displays_.begin(), displays_.end(), [&](const DisplayChoice& d) { return d.id == wantedDisplay_; });
    // Always: the same monitor may have a new size or place (a resolution change).
    if (hooks_.applyDisplay) hooks_.applyDisplay(connected ? wantedDisplay_ : std::string());
}

SettingsView SettingsProvider::view() const
{
    SettingsView v{ .page = page_, .theme = theme_, .shortcuts = shortcuts_, .recording = recording_,
                    .shortcutNote = shortcutNote_, .version = hooks_.version, .style = style_,
                    .hideIdle = visibility_.idle, .offset = offset_, .musicWave = musicWave_, .tabsOnTop = tabsOnTop_, .announced = hooks_.announced };
    if (hooks_.checkForUpdates) v.update = updateNote_;
    v.offer = offer_;
    v.opensPages = static_cast<bool>(hooks_.openPage);
    if (hooks_.startsWithWindows) v.startsWithWindows = hooks_.startsWithWindows();
    if (hooks_.setCoverColours) v.coverColours = coverColours_;
    if (hooks_.setGlass) v.glass = glass_;
    if (hooks_.setGlass && hooks_.setGlassStyle) v.liquidGlass = liquid_; // a third pick beside off and on (decision 165)
    if (hooks_.setGlass && hooks_.setTransparency) v.transparency = transparency_; // on Glass' page
    if (hooks_.setAppGlass) v.appGlass = appGlass_; // the windows' own (decision 226)
    if (hooks_.setAppGlass && hooks_.setAppTransparency) v.appTransparency = appTransparency_; // on its page
    if (hooks_.setCoverColours && hooks_.setFadeSpeed) v.fadeSpeed = fadeSpeed_; // on Music colours' page
    if (hooks_.setCoverColours && hooks_.setCompactColours) v.compactColours = compactColours_; // ...and this
    if (hooks_.applyWindowTheme) {
        v.windowTheme = windowTheme_;
        v.windowThemeName = windowThemeName_;
    }
    // Still "New" while being seen: until the card closes. Only what this machine
    // has a row for: one it lacks (Glass on Windows 10) could never be seen, and its dot never went.
    std::set<std::string> offered = offeredSettings(v);
    for (const SettingItem& s : hooks_.announced)
        if (!seen_.count(s.id) && offered.count(s.id)) v.unseen.insert(s.id);
    return v;
}

void SettingsProvider::updateThemeButton()
{
    if (hooks_.themeButton) hooks_.themeButton(switchSystem_ ? std::nullopt : std::optional<bool>(!islandLight_));
}

void SettingsProvider::resolveThemes()
{
    auto resolve = [](bool light, std::string& name) {
        std::string fallback;
        for (const auto& t : tokens().themes) {
            if (!isIslandTheme(t) || t.light != light) continue;
            if (t.name == name) return;
            if (fallback.empty() || t.name == (light ? "Paper" : "Midnight")) fallback = t.name;
        }
        name = fallback;
    };
    resolve(true, lightTheme_);
    resolve(false, darkTheme_);
    if (lightTheme_.empty()) islandLight_ = false;
    else if (darkTheme_.empty()) islandLight_ = true;
    updateThemeButton();
    pick(islandLight_ ? lightTheme_ : darkTheme_);
}

void SettingsProvider::setIslandMode(int mode)
{
    islandMode_ = mode;
    host_->save("islandmode", mode == 0 ? "light" : mode == 1 ? "dark" : "system");
    islandLight_ = mode == 2 ? windowsLight_ : mode == 0;
    resolveThemes();
}

void SettingsProvider::toggleIslandTheme()
{
    if (host_) setIslandMode(islandLight_ ? 1 : 0);
}

void SettingsProvider::windowsChanged(bool light, bool fromButton)
{
    windowsLight_ = light;
    if (!host_) return;
    // Ignore the echo of our own Windows switch, but keep following external changes.
    if (islandMode_ == 2 && !fromButton && light != islandLight_) {
        islandLight_ = light;
        resolveThemes();
    } else publish();
}

void SettingsProvider::pick(const std::string& theme)
{
    theme_ = theme;
    if (hooks_.applyTheme) hooks_.applyTheme(theme_);
    publish();
}

void SettingsProvider::publish()
{
    if (hooks_.nativePage) {
        // No legacy page trees or registry reads just to compute the gear badge.
        SettingsView panel;
        panel.offer = offer_;
        auto notices = nativeNotices();
        for (const auto& item : notices) panel.unseen.insert(item.id);
        if (windowOpen_) noteShown(notices); // a switch can expose a new row without navigation
        host_->publishPanel(settingsPanel(panel));
        if (windowOpen_) host_->updateWindow(kSettingsWindowId, { .title = "Settings" });
        return;
    }
    SettingsView v = view();
    host_->publishPanel(settingsPanel(v));
    if (!windowOpen_) return;
    WindowContent window = settingsWindow(v);
    // On screen: what its page shows of the announced settings is being seen.
    for (const std::string& id : shownSettings(window, sidebar_, hooks_.announced)) seeing_.insert(id);
    host_->updateWindow(kSettingsWindowId, std::move(window));
}

} // namespace cup
