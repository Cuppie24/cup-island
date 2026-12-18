#include "providers/system/settings_provider.h"
#include "indexer/json.h"

#include <algorithm>
#include <charconv>

namespace cup {
namespace {
namespace P = settings_action;

std::string quote(const std::string& s)
{
    std::string out;
    indexer::appendJsonString(out, s);
    return out;
}

std::string keys(const Bindings& bindings)
{
    std::string out = "[";
    for (const Binding& b : bindings) {
        if (out.size() > 1) out += ",";
        out += quote(chordText(b.chord));
    }
    return out + "]";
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

// The provider owns the preferences, including any changes from outside the page.
std::string SettingsProvider::pageState(bool light) const
{
    std::string json = "{";
    auto field = [&](const char* name, std::string value) {
        if (json.size() > 1) json += ',';
        json += quote(name) + ":" + value;
    };
    auto flag = [&](const char* name, bool value) { field(name, value ? "true" : "false"); };
    field("style", std::to_string(static_cast<int>(style_)));
    field("gap", std::to_string(offset_));
    field("tabs", tabsOnTop_ ? "0" : "1");
    field("themeName", quote(theme_));
    field("glass", !hooks_.setGlass || !glass_ ? "0" : liquid_ ? "2" : "1");
    field("glassMax", !hooks_.setGlass ? "0" : hooks_.setGlassStyle ? "2" : "1");
    field("opacity", std::to_string(static_cast<int>(transparency_)));
    field("fade", std::to_string(2 - static_cast<int>(fadeSpeed_)));
    field("window", light ? "1" : "2");
    flag("idle", visibility_.idle);
    flag("wave", musicWave_);
    flag("cover", coverColours_);
    flag("compact", compactColours_);
    flag("start", hooks_.startsWithWindows && hooks_.startsWithWindows());
    field("keys", keys(shortcuts_));
    field("defaults", keys(defaultBindings()));
    int record = -1;
    for (std::size_t i = 0; i < commands().size(); ++i)
        if (recording_ == commands()[i].command) record = static_cast<int>(i);
    field("record", std::to_string(record));
    field("note", quote(recording_ ? "" : shortcutNote_));
    flag("undo", beforeReset_.has_value());
    field("version", quote(hooks_.version));
    field("status", quote(status(updateNote_)));
    flag("checking", updateNote_.checking);
    flag("canCheck", static_cast<bool>(hooks_.checkForUpdates));
    flag("notes", hooks_.openPage && (!hooks_.version.empty() || (offer_ && !offer_->page.empty())));
    field("offer", quote(offer_ ? offer_->version : ""));
    flag("installing", offer_ && offer_->stage == UpdateStage::Installing);
    flag("mandatory", offer_ && offer_->mandatory);
    flag("download", offer_ && offer_->stage == UpdateStage::Failed && !offer_->download.empty());
    field("problem", quote(offer_ ? offer_->problem : ""));
    return json + "}";
}

void SettingsProvider::setLightWindows(bool light)
{
    if (!host_ || !hooks_.applyWindowTheme) return;
    const auto& themes = tokens().themes;
    auto it = std::find_if(themes.begin(), themes.end(), [light](const Theme& t) { return t.light == light; });
    if (it == themes.end()) return;
    pickWindowTheme(WindowThemeMode::Manual, it->name);
    host_->save(kWindowThemeKey, "manual");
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
    if (message == "logs") return hooks_.copyLogs && hooks_.copyLogs() ? "Logs copied" : "Couldn’t copy logs";
    if (message == "check") press(P::kCheckUpdates);
    else if (message == "install") press(P::kInstallUpdate);
    else if (message == "download") press(P::kDownloadUpdate);
    else if (message == "notes") press(P::kWhatsNew);
    else if (message == "releases" && hooks_.openPage) hooks_.openPage("https://github.com/Cuppie24/cup-island/releases");
    else if (message == "cancel") keysPressed(std::nullopt);
    else if (message == "resetkeys") {
        beforeReset_ = shortcuts_;
        press(P::kResetShortcuts);
    } else if (message == "undokeys" && beforeReset_) {
        stopRecording();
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
    } else if (message.starts_with("theme:")) {
        const auto& themes = tokens().themes;
        for (std::size_t i = 0; i < themes.size(); ++i) {
            if (themes[i].name != message.substr(6)) continue;
            press(P::kPickTheme + std::to_string(i));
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
        else if (key == "style" && value <= 2) press(P::kPickStyle + arg);
        else if (key == "tabs" && value <= 1) press(P::kPickTabRow + arg);
        else if (key == "opacity" && value <= 2) press(P::kPickTransparency + arg);
        else if (key == "fade" && value <= 2) press(P::kPickFade + std::to_string(2 - value));
        else if (key == "window" && (value == 1 || value == 2)) setLightWindows(value == 1);
        else if (key == "glass" && value <= 2) {
            if (hooks_.setGlassStyle) press(P::kPickGlass + arg);
            else if (value <= 1 && glass_ != bool(value)) press(P::kToggleGlass);
        } else if (key == "edit" && static_cast<std::size_t>(value) < commands().size()) {
            beforeReset_.reset();
            press(P::kEditShortcut + arg);
        } else if (key == "page" && value <= 5) {
            if (value != 3) keysPressed(std::nullopt);
            // Only count rows actually offered. The app theme now lives in the sidebar.
            for (const auto& setting : hooks_.announced) {
                const auto& id = setting.id;
                int page = id == "hideidle" || id == "islandstyle" ? 0 :
                    id == "musicwave" || id == "musiccolours" || setting.parent == "musiccolours" ? 2 : 1;
                if (page == value || id == "windowtheme" || id == "appglass") seeing_.insert(id);
            }
        } else if (value <= 1) {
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
