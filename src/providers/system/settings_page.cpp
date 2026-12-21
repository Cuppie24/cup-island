#include "providers/system/settings_provider.h"

#include <algorithm>
#include <charconv>

namespace cup {
namespace {
namespace P = settings_action;

std::vector<std::string> keys(const Bindings& bindings)
{
    std::vector<std::string> out;
    for (const Binding& b : bindings) out.push_back(chordText(b.chord));
    return out;
}

std::string status(const UpdateNote& note)
{
    if (note.checking) return "Checking…";
    if (!note.found) return "";
    switch (*note.found) {
    case CheckOutcome::Available: return note.version + " available";
    case CheckOutcome::Failed: return note.why.empty() ? "Couldn't check for updates" : note.why;
    case CheckOutcome::UpToDate: return "Up to date";
    case CheckOutcome::DevBuild: return "Updates unavailable in development builds";
    }
    return "";
}
} // namespace

// Decision 048. Use the same offered, unseen IDs for the gear, pages and labels.
// Native Settings folds the old subpages into switches and segmented controls.
std::vector<SettingNotice> SettingsProvider::nativeNotices() const
{
    std::vector<SettingNotice> result;
    const bool light = std::any_of(tokens().themes.begin(), tokens().themes.end(),
                                   [&](const Theme& theme) { return theme.name == theme_ && theme.light; });
    for (const auto& item : hooks_.announced) {
        const auto& id = item.id;
        if (seen_.contains(id)) continue;
        if (id == "islandstyle") result.push_back({id, "style", 0});
        else if (id == "hideidle") result.push_back({id, "idle", 0});
        else if (id == "themeswitch") result.push_back({id, "themeswitch", 1});
        else if (id == "tabrow") result.push_back({id, "tabs", 1});
        else if (light && hooks_.setGlass && (id == "glass" || (id == "liquidglass" && hooks_.setGlassStyle) ||
                                              (id == "transparency" && hooks_.setTransparency)))
            result.push_back({id, "theme", 1, true});
        else if (id == "glass" && hooks_.setGlass) result.push_back({id, "glass", 1});
        else if (id == "liquidglass" && hooks_.setGlass && hooks_.setGlassStyle) result.push_back({id, "glass", 1});
        else if (id == "transparency" && hooks_.setGlass && hooks_.setTransparency)
            result.push_back({id, glass_ ? "opacity" : "glass", 1, !glass_});
        else if (id == "musicwave") result.push_back({id, "wave", 2});
        else if ((id == "musiccolours" || id == "covercolours") && hooks_.setCoverColours) result.push_back({id, "cover", 2});
        else if (id == "compactcolours" && hooks_.setCoverColours && hooks_.setCompactColours)
            result.push_back({id, coverColours_ ? "compact" : "cover", 2, !coverColours_});
        else if (id == "fade" && hooks_.setFadeSpeed) result.push_back({id, coverColours_ ? "fade" : "cover", 2, !coverColours_});
    }
    return result;
}

void SettingsProvider::noteShown(const std::vector<SettingNotice>& notices)
{
    for (const auto& n : notices)
        if (n.page == nativePageIndex_ && !n.nested) seeing_.insert(n.id);
}

// The provider owns the preferences, including any changes from outside the page.
SettingsState SettingsProvider::pageState(bool light) const
{
    SettingsState s;
    s.notices = nativeNotices();
    s.style = static_cast<int>(style_);
    s.gap = offset_;
    s.tabs = tabsOnTop_ ? 0 : 1;
    s.themeName = theme_;
    s.lightTheme = lightTheme_;
    s.darkTheme = darkTheme_;
    s.themeRevision = themeRevision_;
    s.islandMode = islandMode_;
    s.switchSystem = switchSystem_;
    s.windowsLight = windowsLight_;
    s.glass = !hooks_.setGlass || !glass_ ? 0 : liquid_ ? 2 : 1;
    s.glassMax = !hooks_.setGlass ? 0 : hooks_.setGlassStyle ? 2 : 1;
    s.opacity = static_cast<int>(transparency_);
    s.fade = 2 - static_cast<int>(fadeSpeed_);
    s.light = light;
    s.systemTheme = windowTheme_ == WindowThemeMode::System;
    s.reducePreview = reducePreview_;
    s.idle = visibility_.idle;
    s.wave = musicWave_;
    s.cover = coverColours_;
    s.compact = compactColours_;
    s.start = hooks_.startsWithWindows && hooks_.startsWithWindows();
    s.keys = keys(shortcuts_);
    s.defaults = keys(defaultBindings());
    for (std::size_t i = 0; i < commands().size(); ++i)
        if (recording_ == commands()[i].command) s.record = static_cast<int>(i);
    s.note = recording_ ? "" : shortcutNote_;
    s.undo = beforeReset_.has_value();
    s.version = hooks_.version;
    s.status = status(updateNote_);
    s.checking = updateNote_.checking;
    s.canCheck = static_cast<bool>(hooks_.checkForUpdates);
    s.notes = hooks_.openPage && (!hooks_.version.empty() || (offer_ && !offer_->page.empty()));
    if (offer_) {
        s.offer = offer_->version;
        s.installing = offer_->stage == UpdateStage::Installing;
        s.mandatory = offer_->mandatory;
        s.download = offer_->stage == UpdateStage::Failed && !offer_->download.empty();
        s.problem = offer_->problem;
    }
    return s;
}

void SettingsProvider::setWindowAppearance(std::optional<bool> light)
{
    if (!host_ || !hooks_.applyWindowTheme) return;
    if (light) {
        const auto& themes = tokens().themes;
        auto it = std::find_if(themes.begin(), themes.end(), [light](const Theme& t) { return t.light == *light; });
        if (it == themes.end()) return;
        pickWindowTheme(WindowThemeMode::Manual, it->name);
    } else {
        pickWindowTheme(WindowThemeMode::System, windowThemeName_);
    }
    host_->save(kWindowThemeKey, windowThemeText(windowTheme_));
    host_->save(kWindowThemeNameKey, windowThemeName_);
}

std::string SettingsProvider::pageAction(const std::string& message)
{
    if (!host_ || !windowOpen_ || message.size() > 80) return {};
    auto press = [&](std::string id, float value = 0) {
        onAction({ this->id(), "", std::move(id), value, "", kSettingsWindowId });
    };
    if (message == "center") {
        press(P::kCentreIsland);
        return "Island centred";
    }
    if (message == "logs") press(P::kCopyLogs);
    else if (message == "check") press(P::kCheckUpdates);
    else if (message == "install") press(P::kInstallUpdate);
    else if (message == "download") press(P::kDownloadUpdate);
    else if (message == "notes") press(P::kWhatsNew);
    else if (message == "latest" && hooks_.openPage) hooks_.openPage("https://github.com/Cuppie24/cup-island/releases/latest");
    else if (message == "releases" && hooks_.openPage) hooks_.openPage("https://github.com/Cuppie24/cup-island/releases");
    else if (message == "cancel") keysPressed(std::nullopt);
    else if (message == "resetkeys") {
        press(P::kResetShortcuts);
    } else if (message == "undokeys" && beforeReset_) {
        stopRecording();
        shortcutNote_.clear();
        shortcuts_ = *beforeReset_;
        beforeReset_.reset();
        host_->save(kShortcutsKey, saveBindings(shortcuts_));
        if (hotkeysActive_) {
            if (hooks_.unbindHotkeys) hooks_.unbindHotkeys();
            bindAll();
        }
        publish();
    } else if (message.starts_with("key:") && recording_) {
        if (auto chord = parseChord(message.substr(4))) keysPressed(chord);
        else return "Use Ctrl, Alt or Win with a letter, digit, Space or F1–F12";
    } else if (message == "islandTheme") {
        if (!switchSystem_) toggleIslandTheme();
        else if (hooks_.switchWindows) hooks_.switchWindows();
    } else if (message.starts_with("light:") || message.starts_with("dark:")) {
        const bool light = message.starts_with("light:");
        const auto name = message.substr(light ? 6 : 5);
        for (const auto& theme : tokens().themes) {
            if (theme.name != name || !isIslandTheme(theme) || theme.light != light) continue;
            (light ? lightTheme_ : darkTheme_) = name;
            host_->save(light ? "islandlight" : "islanddark", name);
            if (light == islandLight_) pick(name);
            else publish();
            return {};
        }
    } else {
        const auto split = message.find(':');
        if (split == std::string::npos) return {};
        const auto key = message.substr(0, split);
        const auto arg = message.substr(split + 1);
        int value = 0;
        auto [end, error] = std::from_chars(arg.data(), arg.data() + arg.size(), value);
        if (error != std::errc{} || end != arg.data() + arg.size() || value < 0 || std::to_string(value) != arg) return {};
        if (key == "gap" && value >= kMinOffset && value <= kMaxOffset)
            press(P::kSetOffset, float(value - kMinOffset) / (kMaxOffset - kMinOffset));
        else if (key == "islandMode" && value <= 2) setIslandMode(value);
        else if (key == "themeswitch" && value <= 1) {
            switchSystem_ = value != 0;
            host_->save("themeswitch", switchSystem_ ? "system" : "island");
            updateThemeButton();
            publish();
        }
        else if (key == "style" && value <= 2) press(P::kPickStyle + arg);
        else if (key == "tabs" && value <= 1) press(P::kPickTabRow + arg);
        else if (key == "opacity" && value <= 2) press(P::kPickTransparency + arg);
        else if (key == "fade" && value <= 2) press(P::kPickFade + std::to_string(2 - value));
        else if (key == "window" && value == 0) setWindowAppearance(std::nullopt);
        else if (key == "window" && (value == 1 || value == 2)) setWindowAppearance(value == 1);
        else if (key == "glass" && value <= 2) {
            if (hooks_.setGlassStyle) press(P::kPickGlass + arg);
            else if (value <= 1 && glass_ != bool(value)) press(P::kToggleGlass);
        } else if (key == "edit" && static_cast<std::size_t>(value) < commands().size()) {
            press(P::kEditShortcut + arg);
        } else if (key == "resetkey" && static_cast<std::size_t>(value) < commands().size()) {
            press(P::kResetShortcut + arg);
        } else if (key == "page" && value <= 5) {
            if (value != 3) keysPressed(std::nullopt);
            nativePageIndex_ = value;
            noteShown(nativeNotices());
        } else if (value <= 1) {
            if (key == "reduce" && reducePreview_ != bool(value)) {
                reducePreview_ = bool(value);
                host_->save(kPreviewMotionKey, reducePreview_ ? "on" : "off");
                publish();
            }
            if (key == "idle" && visibility_.idle != bool(value)) press(P::kToggleIdleHide);
            if (key == "wave" && musicWave_ != bool(value)) press(P::kToggleMusicWave);
            if (key == "cover" && coverColours_ != bool(value)) press(P::kToggleCoverColours);
            if (key == "compact" && compactColours_ != bool(value)) press(P::kToggleCompactColours);
            if (key == "start" && hooks_.startsWithWindows && hooks_.startsWithWindows() != bool(value)) press(P::kToggleAutostart);
        }
    }
    return {};
}

} // namespace cup
