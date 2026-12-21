// Settings (decisions 022, 023, 030, 104): a widget that opens the Settings
// window; its pages, the theme page within Appearance, the island's monitor, Copy
// logs, Centre island, Start with Windows, updates. The shortcuts page:
// shortcut_settings_tests.cpp; Tab row, Music colours and "New":
// settings_new_tests.cpp.

#include "expect.h"
#include "panel_host.h"
#include "core/item_metrics.h"
#include "core/tokens.h"
#include "core/window_layout.h"
#include "providers/provider_registry.h"
#include "providers/system/settings_provider.h"
#include "providers/system/settings_lens.h"

#include <algorithm>
#include <memory>

namespace cup::test {
namespace {

namespace P = settings_action;

Action fromWindow(const std::string& actionId, float value = 0, const std::string& text = "")
{
    return { "system.settings", "", actionId, value, text, kSettingsWindowId };
}

// The ticked choice's name on a page within a page, "" if none.
std::string ticked(const WindowPage* page)
{
    if (!page) return "";
    for (const WindowSection& s : page->sections)
        for (const Row& r : s.rows)
            if (auto* b = itemOf<Button>(&r); b && b->glyph == Glyph::Checked) return nameOf(r);
    return "";
}

void widgetAndThemes()
{
    Tokens saved = tokens();
    Tokens themed = saved;
    Theme grape{ .name = "Grape", .colors = { { "islandColor", { 24, 9, 42 } } }, .island = { 24, 9, 42 }, .accent = { 191, 90, 242 } };
    themed.themes = { { "Midnight", {} }, { .name = "Paper", .island = { 246, 246, 248 }, .light = true }, grape,
                      { "Lime", {} }, { .name = "Graphite", .island = { 32, 32, 32 } } };
    setTokens(themed);
    PanelHost sh;
    std::string& stored = sh.store[SettingsProvider::kThemeKey];
    stored = "Lime\r\n";
    std::string applied;
    bool copyWorks = true;
    int copies = 0, centred = 0;
    const int& saves = sh.saves[SettingsProvider::kThemeKey];
    SettingsProvider settings({ .applyTheme = [&](const std::string& name) { applied = name; },
                                .copyLogs = [&] { ++copies; return copyWorks; },
                                .centreIsland = [&] { ++centred; } });
    settings.start(sh);
    const Panel& widget = sh.published.back();
    expect(widget.id == SettingsProvider::kPanelId && widget.tapAction == P::kOpenWindow && !hasCard(widget.content) && !sh.window,
           "settings: a panel whose tap opens the window; no card of its own (decision 104)");
    expect(widget.rowButton == Glyph::Settings && widget.rowSpot == Panel::RowSpot::Corner, "settings: a gear in the page row's right corner (decision 113)");
    expect(applied == "Lime" && saves == 0, "settings: the saved theme applies at start");

    settings.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    expect(sh.window && sh.window->title == "Settings" && sh.window->pages.size() == 3 && sh.window->pages[0].id == kAppearancePage &&
           sh.window->pages[1].id == kGeneralPage && sh.window->pages[2].id == kUpdatesPage && sh.windowSpec->id == kSettingsWindowId,
           "window: opened by the tap, with Appearance, General and Updates in its sidebar");
    expect(sh.windowSpec->resizable && sh.windowSpec->maximizable && sh.windowSpec->minSize == tokens().settingsWindowMinSize,
           "window: resize and maximize Settings while keeping room for the preview and controls");
    const WindowPage* look = pageOf(sh, kAppearancePage);
    expect(look->title == "Appearance" && !look->subtitle.empty() && look->glyph == Glyph::Palette && look->backAction.empty() &&
           look->sections.size() == 2, "window: Appearance, a line about it, and two groups");
    const Row* themeRow = windowRow(sh, "Theme");
    expect(themeRow && themeRow->clickAnywhere && detailOf(sh, "Theme") == "Lime" && itemOf<Button>(themeRow)->actionId == P::kOpenThemes &&
           itemOf<Button>(themeRow)->glyph == Glyph::ChevronRight,
           "window: the Theme row says the theme under its name; a click anywhere on it opens the themes");

    auto press = [&](const std::string& actionId) { settings.onAction(fromWindow(actionId)); };
    press(P::kOpenThemes);
    look = pageOf(sh, kAppearancePage);
    expect(look->title == "Island theme" && look->backAction == P::kBack && look->sections.size() == 2 && look->sections[0].title == "Dark" &&
           look->sections[1].title == "Light",
           "themes: a page within Appearance, with a back arrow: dark ones, then light ones, each under its heading");
    expect(nameOf(look->sections[0].rows[0]) == "Midnight" && nameOf(look->sections[0].rows[1]) == "Grape" &&
           nameOf(look->sections[0].rows[2]) == "Lime" && nameOf(look->sections[1].rows[0]) == "Paper",
           "themes: in tokens.json's order");
    expect(itemOf<Swatch>(&look->sections[0].rows[1]) && *itemOf<Swatch>(&look->sections[0].rows[1]) == Swatch{ .fill = { 24, 9, 42 }, .mark = { 191, 90, 242 } },
           "themes: each starts with a swatch of its island and accent");
    expect(ticked(look) == "Lime", "themes: the picked one ticked");
    press(std::string(P::kPickTheme) + "4");
    expect(look->sections[0].rows.size() == 3 && applied == "Lime" && saves == 0, "Graphite isn't an island theme choice");
    press(std::string(P::kPickTheme) + "1");
    expect(applied == "Paper" && stored == "Paper" && saves == 1 && ticked(pageOf(sh, kAppearancePage)) == "Paper",
           "themes: a pick applies and saves, the page stays, the tick moved: the island and the window are the preview");
    press(P::kBack);
    expect(pageOf(sh, kAppearancePage)->title == "Appearance" && detailOf(sh, "Theme") == "Paper", "themes: back shows Appearance, with the pick");
    press(P::kOpenThemes);
    press(P::kBack);
    press(std::string(P::kPickTheme) + "9");
    expect(applied == "Paper" && saves == 1 && detailOf(sh, "Theme") == "Paper", "themes: back changes nothing; a choice that's gone is ignored");
    settings.onAction({ "system.settings", "elsewhere", P::kCopyLogs, 0 });
    expect(copies == 0, "window: an action from anywhere but its window (or the widget's tap) does nothing");

    stored = "Renamed";
    settings.stop();
    expect(!sh.window, "settings: stopping closes the window");
    settings.start(sh);
    expect(applied == "Midnight", "settings: a saved theme tokens.json no longer has falls back to the default");
    settings.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    themed.themes.erase(themed.themes.begin());
    setTokens(themed);
    settings.refresh();
    expect(applied == "Paper" && detailOf(sh, "Theme") == "Paper", "settings: a reload that drops the theme moves to the new first");

    // Copy logs (General): a note over the window says how it went; the row stays (decision 207).
    expect(windowRow(sh, "Copy logs") && !sh.wake, "logs: idle, nothing scheduled");
    expect(settings.pageAction("logs").empty(), "Copy logs uses the provider's toast instead of returning duplicate feedback");
    expect(copies == 1 && sh.toasts.size() == 1 && sh.toasts.back().text == "Logs copied" &&
               sh.toasts.back().windowId == kSettingsWindowId && sh.toasts.back().actionLabel.empty(),
           "logs: a click copies and says so in a note over the Settings window, with no button");
    expect(windowRow(sh, "Copy logs") && !windowRow(sh, "Logs copied") && !sh.wake, "logs: the row stays Copy logs, nothing to reset");
    press(P::kCentreIsland);
    const Row* centreRow = windowRow(sh, "Centre island");
    expect(centred == 1 && centreRow && centreRow->clickAnywhere && itemOf<Button>(centreRow)->glyph == Glyph::Centre &&
           itemOf<Button>(windowRow(sh, "Copy logs"))->glyph == Glyph::Copy,
           "settings: Copy logs and Centre island are rows like the others; Centre puts a moved island back (decision 026)");
    copyWorks = false;
    press(P::kCopyLogs);
    expect(sh.toasts.size() == 2 && sh.toasts.back().text == "Couldn’t copy logs" && sh.toasts.back().windowId == kSettingsWindowId &&
               sh.toasts.back().kind == ToastKind::Error && sh.toasts.front().kind == ToastKind::Success &&
               windowRow(sh, "Copy logs"),
           "logs: a failed copy says so the same way");
    // In the big centred window (decision 201): under the rows, not the window's middle or the sidebar.
    Windows open;
    open.open.push_back({ .key = { "system.settings", kSettingsWindowId }, .content = *sh.window, .page = kGeneralPage });
    showWindowToast(open, open.open[0].key, sh.toasts.back(), Ms{ 0 });
    Vec2 big = tokens().windowExtraLargeSize;
    WindowScene ws = windowLayout(open.open[0], big, 0, Ms{ 0 });
    float rowsMiddle = ws.pane.x + ws.pane.width / 2;
    expect(!ws.toasts.empty() && !ws.toasts.front().bar.width && std::abs(ws.pane.x + ws.toasts.front().frame.x + ws.toasts.front().frame.width / 2 - rowsMiddle) < 1 &&
               ws.pane.x > tokens().windowCentredSidebarWidth && ws.pane.y + ws.toasts.front().frame.y + ws.toasts.front().frame.height <= big.y,
           "logs: its note centres under the rows, right of the sidebar, inside the window; no bar");
    settings.stop();
    expect(sh.removed.back() == SettingsProvider::kPanelId && !sh.wake, "settings: stop removes the widget, nothing left scheduled");

    themed.themes.clear();
    setTokens(themed);
    settings.start(sh);
    settings.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    expect(!windowRow(sh, "Theme") && windowRow(sh, "Centre island"), "settings: no themes in tokens.json, no theme row");
    settings.stop();
    setTokens(saved);
}

void updatesAndVersion()
{
    // The one updates row (decisions 036, 091): it checks, and says what it found under its name.
    PanelHost uh;
    std::function<void(CheckOutcome, const std::string&)> pending;
    int checks = 0;
    SettingsProvider s({ .version = "0.4.0", .checkForUpdates = [&](std::function<void(CheckOutcome, const std::string&)> reply) {
        ++checks;
        pending = std::move(reply);
    } });
    s.start(uh);
    s.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    auto said = [&] { return detailOf(uh, "Check for updates"); };
    const Row* check = windowRow(uh, "Check for updates");
    expect(check && check->clickAnywhere && said() == "Version 0.4.0" && itemOf<Button>(check)->glyph == Glyph::Refresh &&
           pageOf(uh, kUpdatesPage)->sections[0].rows.size() == 1,
           "updates: one row on Updates, the running version under it until a check, a refresh glyph");
    auto press = [&] { s.onAction(fromWindow(P::kCheckUpdates)); };
    press();
    expect(checks == 1 && said() == "Checking…" && !itemOf<Button>(windowRow(uh, "Check for updates"))->enabled, "updates: checking");
    press();
    expect(checks == 1, "updates: a second click while checking does nothing");
    pending(CheckOutcome::Available, "0.5.1");
    expect(said() == "0.5.1 available", "updates: found");
    press();
    pending(CheckOutcome::UpToDate, "");
    expect(said() == "Up to date", "updates: up to date");
    press();
    pending(CheckOutcome::Failed, "no internet connection");
    expect(said() == "Couldn't check: no internet connection", "updates: failed, and why (decision 037)");
    press();
    pending(CheckOutcome::Failed, "");
    expect(said() == "Couldn't check", "updates: failed, no reason given");
    s.onWindowClosed(kSettingsWindowId);
    s.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    expect(said() == "Version 0.4.0", "updates: reopened, the row starts fresh");
    s.stop();

    // Update and restart (decisions 037, 091): an offer turns the same row into it.
    PanelHost ih;
    int installs = 0;
    SettingsProvider offered({ .version = "0.5.0", .checkForUpdates = [](auto) {}, .installUpdate = [&] { ++installs; } });
    offered.start(ih);
    offered.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    expect(windowRow(ih, "Check for updates") && !windowRow(ih, "Update and restart"), "install: nothing offered, the row checks");
    offered.updateStatusChanged(UpdateStatus{ .version = "0.5.1" });
    const Row* install = windowRow(ih, "Update and restart");
    expect(install && !windowRow(ih, "Check for updates") && detailOf(ih, "Update and restart") == "0.5.0 → 0.5.1" && install->clickAnywhere &&
           itemOf<Button>(install)->glyph == Glyph::Download && itemOf<Button>(install)->enabled && pageOf(ih, kUpdatesPage)->sections[0].rows.size() == 1,
           "install: an offer turns the same row into Update and restart, both versions under it");
    expect(!ih.published.back().content.badge && !itemOf<Button>(install)->badge, "install: no dot in Settings: the Update widget has it (decision 038)");
    offered.onAction(fromWindow(P::kInstallUpdate));
    expect(installs == 1, "install: a click installs it");
    offered.updateStatusChanged(UpdateStatus{ .version = "0.5.1", .stage = UpdateStage::Installing });
    expect(detailOf(ih, "Update and restart") == "Installing…" && !itemOf<Button>(windowRow(ih, "Update and restart"))->enabled, "install: under way, it says so");
    offered.onAction(fromWindow(P::kInstallUpdate));
    expect(installs == 1, "install: a second click while installing does nothing");
    offered.updateStatusChanged(UpdateStatus{ .version = "0.5.1", .stage = UpdateStage::Failed, .problem = "Couldn't download" });
    expect(detailOf(ih, "Try the update again") == "Couldn't download", "install: a failure says why, and offers again");
    offered.updateStatusChanged(std::nullopt);
    expect(windowRow(ih, "Check for updates") && !windowRow(ih, "Try the update again"), "install: withdrawn, the row checks again");
    offered.stop();

    // No way to check: no row, but the version still shows (decision 036).
    PanelHost vh;
    SettingsProvider versioned({ .version = "0.4.0" });
    versioned.start(vh);
    versioned.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    expect(!windowRow(vh, "Check for updates") && detailOf(vh, "Version") == "Cup Island 0.4.0", "updates: no way to check: the version, in a row");
    versioned.stop();
}

void startupAndDisplays()
{
    // Start with Windows (decision 030): on the first time, then as the user leaves it.
    PanelHost sh;
    bool autostart = false;
    int autostartWrites = 0;
    std::string& savedAutostart = sh.store[SettingsProvider::kAutostartKey];
    SettingsProvider startup({ .startsWithWindows = [&] { return autostart; },
                               .setStartsWithWindows = [&](bool on) { autostart = on; ++autostartWrites; } });
    startup.start(sh);
    startup.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    const Row* row = windowRow(sh, "Start with Windows");
    expect(autostart && savedAutostart == "on" && itemOf<Switch>(row)->on && row->clickAnywhere && pageOf(sh, kGeneralPage)->sections[0].rows[0].id == "autostart",
           "startup: on by default, its switch on, first on General");
    startup.onAction(fromWindow(P::kToggleAutostart));
    expect(!autostart && savedAutostart == "off" && !itemOf<Switch>(windowRow(sh, "Start with Windows"))->on, "startup: a click turns it off, saved");
    startup.stop();
    startup.start(sh);
    expect(!autostart && autostartWrites == 2, "startup: off stays off after a restart");
    startup.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    autostart = true; // turned on elsewhere
    startup.onAction(fromWindow(P::kToggleAutostart));
    expect(!autostart && savedAutostart == "off", "startup: the row reads the real state, not the saved one");
    startup.stop();

    // The island's monitor (decisions 023, 178): where it was dragged to, remembered here; not a setting.
    PanelHost dh;
    std::vector<DisplayChoice> monitors{ { "A", "Home LCD" } };
    std::string& savedDisplay = dh.store[SettingsProvider::kDisplayKey];
    savedDisplay = "B\r\n";
    std::string placed = "?";
    const int& displaySaves = dh.saves[SettingsProvider::kDisplayKey];
    SettingsProvider picker({ .copyLogs = [] { return true; },
                              .listDisplays = [&] { return monitors; },
                              .applyDisplay = [&](const std::string& id) { placed = id; } });
    picker.start(dh);
    picker.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    expect(placed.empty(), "display: the saved monitor is unplugged, so the island is on the main display");
    monitors.push_back({ "B", "DELL U2720Q" });
    picker.refreshDisplays();
    expect(placed == "B" && !windowRow(dh, "Display"), "display: the saved monitor plugged back in: the island returns to it; Settings has no row for it");
    placed = "?";
    picker.islandMovedTo("A");
    expect(placed == "?" && savedDisplay == "A" && displaySaves == 1, "display: dragged to another monitor: saved, and not moved again (the drag did)");
    picker.islandMovedTo("A");
    expect(displaySaves == 1, "display: carried back and forth over the same monitor: saved once");
    picker.refreshDisplays();
    expect(placed == "A", "display: a display change puts it back on the one it was dragged to");
    picker.islandMovedTo("B");
    monitors.pop_back(); // B unplugged
    monitors.push_back({ "C", "Projector" });
    picker.refreshDisplays();
    expect(placed.empty() && savedDisplay == "B", "display: the monitor it was dragged to unplugged: main display, but it's remembered");
    monitors.push_back({ "B", "DELL U2720Q" });
    picker.refreshDisplays();
    expect(placed == "B", "display: and back when it's plugged in again");
    picker.stop();
}

// End to end through the registry: the widget's tap is the user acting on
// Settings, so its window may open (decision 104); closing it resets it.
void throughTheRegistry()
{
    IslandState st;
    ProviderRegistry registry{ [&](const Event& e, const char*) { st = reduce(st, e, Ms{ 0 }); }, [] { return Ms{ 0 }; } };
    registry.add(std::make_unique<SettingsProvider>(SettingsHooks{}));
    registry.start("system.settings");
    const Panel tile = *findPanel(st, kSettingsPanelId); // a copy: the state is replaced as events arrive
    const Panel* widget = &tile;
    registry.route({ widget->providerId, widget->id, widget->tapAction, 0 }); // as the app sends a tile's tap
    const OpenWindow* open = findWindow(registry.windows(), { "system.settings", kSettingsWindowId });
    expect(open && open->page == kAppearancePage && open->content.pages.size() == 3, "registry: the tap opens the window on Appearance");
    registry.windowPageShown({ "system.settings", kSettingsWindowId }, kGeneralPage);
    registry.route(fromWindow(P::kOpenShortcuts));
    open = findWindow(registry.windows(), { "system.settings", kSettingsWindowId });
    expect(open->page == kGeneralPage && open->content.pages[1].title == "Keyboard shortcuts", "registry: General picked, its shortcuts opened");
    registry.windowPageShown({ "system.settings", kSettingsWindowId }, kUpdatesPage);
    registry.windowPageShown({ "system.settings", kSettingsWindowId }, kGeneralPage);
    open = findWindow(registry.windows(), { "system.settings", kSettingsWindowId });
    expect(open->content.pages[1].title == "General", "registry: another page in the sidebar, then back: General at its settings");
    registry.route(fromWindow(P::kOpenShortcuts));
    registry.windowClosed({ "system.settings", kSettingsWindowId });
    expect(registry.windows().open.empty(), "registry: the user closes it");
    registry.route({ widget->providerId, widget->id, widget->tapAction, 0 });
    open = findWindow(registry.windows(), { "system.settings", kSettingsWindowId });
    expect(open && open->content.pages[1].title == "General" && open->page == kAppearancePage, "registry: reopened, it starts at its pages again");
    registry.stop("system.settings");
    expect(registry.windows().open.empty(), "registry: Settings stopping takes its window");
}

void settingsFrames()
{
    using settings::Part;
    settings::Scene page;
    const Vec2 size{806, 510};
    page.state.glass = 2;
    page.layout(size, Ms{0});
    auto snapshot = [&](Part part) {
        std::vector<settings::Mark> result;
        for (auto range : page.pixelsFor(part))
            result.insert(result.end(), range.begin(), range.end());
        return result;
    };
    auto preview = snapshot(Part::Preview);
    auto rows = snapshot(Part::Content);
    auto sidebar = snapshot(Part::Sidebar);
    expect(!preview.empty() && !rows.empty() && !sidebar.empty() && !page.needsFrames(), "Settings sleeps with a static preview");
    page.wheel(48, Ms{0});
    page.layout(size, Ms{8});
    float first = page.scroll;
    page.layout(size, Ms{16});
    expect(page.needsFrames() && first > 0 && first < page.scroll && page.scroll < 48, "Settings scroll responds to sub-16 ms ticks");
    expect(page.slice(Part::Preview).offset == -page.scroll && page.slice(Part::Content).offset == -page.scroll &&
           page.hit({495,301-page.scroll}) == "play", "Settings hit testing follows the displayed frame");
    expect(preview == snapshot(Part::Preview) && rows == snapshot(Part::Content) && sidebar == snapshot(Part::Sidebar),
           "Settings reuses static pixels throughout a scroll");
    page.wheel(16, Ms{16});
    page.layout(size, Ms{500});
    expect(!page.needsFrames() && page.scroll == std::min(page.limit,64.f), "wheel input accumulates and stops");
    page.wheel(-48, Ms{501});
    page.scrollTo(0);
    page.layout(size, Ms{508});
    expect(!page.needsFrames() && page.scroll == 0, "direct scroll cancels pending wheel motion");
    page.playing = true;
    page.layout(size, Ms{510});
    page.layout(size, Ms{1510});
    preview = snapshot(Part::Preview);
    auto band = snapshot(Part::Playback);
    page.position += 1;
    page.updatePlayback(Ms{1518});
    expect(page.needsFrames() && !band.empty() && band != snapshot(Part::Playback) && preview == snapshot(Part::Preview),
           "playing updates only the progress strip at display cadence");
    page.navigate(2);
    page.layout(size, Ms{1518});
    expect(page.slice(Part::Content).offset > 0 && page.slice(Part::Preview).offset == 0 &&
           page.slice(Part::Playback).offset == 0 && preview == snapshot(Part::Preview) && page.hit({495,301}) == "play",
           "Appearance to Music moves only the new content, keeping the playing preview and its controls in place");
    page.state.wave = false;
    page.layout(size, Ms{1520});
    page.layout(size, Ms{2520});
    expect(!page.needsFrames(), "plain playback can sleep between time updates");
    Tokens saved = tokens(), reduced = saved;
    reduced.reducedMotion = true;
    setTokens(reduced);
    page.wheel(32, Ms{2600});
    page.state.wave = true;
    page.layout(size, Ms{2600});
    expect(page.scroll == 32 && !page.needsFrames(), "reduced motion cancels wheel and wave animation");
    setTokens(saved);
}

void graphitePreview()
{
    settings::Scene page;
    page.changeSession(false);
    page.state.reducePreview = true;
    auto draw = [&](int ms) { page.layoutPanel({390,624}, Ms{ms}, {Ms{12*3600000+34*60000+ms},true}); };
    auto text = [&](std::string_view value) {
        return std::count_if(page.marks.begin(), page.marks.end(), [&](const auto& m){ return m.text == value; });
    };
    auto action = [&](std::string_view id) {
        return std::any_of(page.targets.begin(),page.targets.end(),[&](const auto& t){ return t.action==id; });
    };
    draw(0);
    expect(text("Nothing playing")==1 && text("Music and videos from any app show here")==1 && !action("play"),
           "WinUI: stopped preview is the app's empty media panel, without transport underneath");
    auto glyphCenter = [&](Glyph glyph) {
        for (const auto& m : page.marks)
            if (m.kind == settings::Kind::CardGlyph && m.style == int(glyph))
                return Vec2{m.rect.x + m.rect.width / 2, m.rect.y + m.rect.height / 2};
        return Vec2{-1, -1};
    };
    expect(page.hit(glyphCenter(Glyph::Sun)) == "islandTheme", "the island theme button uses its real tab target");
    expect(page.hit(glyphCenter(Glyph::Search)) == "previewNoAction" && page.hit(glyphCenter(Glyph::Eye)) == "previewHide",
           "WinUI: Search gives hover feedback without closing the card, and the eye is interactive");
    page.changeSession(true);
    draw(10);
    expect(!text("Nothing playing") && text("House of the Rising Sun")==1 && action("play") && action("seek"),
           "WinUI: starting the sample replaces the empty panel with a live player");
    page.previewHidden = true;
    page.expand(false);
    draw(11);
    expect(page.idleIsland.visibility.manual && page.hit({195, 0}) == "expand" && page.playing,
           "WinUI: hiding the preview shows the shared handle while the sample continues");
    page.previewHidden = false;
    page.expand(true);
    page.playing=false;
    page.position=123;
    draw(250);
    expect(action("play") && page.position==123 && !text("Nothing playing"), "WinUI: paused media keeps its place");
    page.pointer = glyphCenter(volumeGlyph(page.volume, page.muted));
    page.layoutPanel({390,624}, Ms{251}, {});
    const auto volumeDue = Ms{251} + tokens().volumeOpenDelay;
    page.layoutPanel({390,624}, volumeDue - Ms{1}, {});
    expect(!action("volume"), "WinUI: brushing the speaker does not open its volume slider");
    page.layoutPanel({390,624}, volumeDue, {});
    expect(action("volume") && page.volumeHover.open, "WinUI: the desktop speaker delay reveals the volume slider");
    page.pressed = "volume";
    page.pointer.reset();
    page.layoutPanel({390,624}, volumeDue + Ms{1}, {});
    expect(action("volume"), "WinUI: dragging the volume keeps the slider open off the card");
    page.pressed.clear();
    page.layoutPanel({390,624}, volumeDue + Ms{2}, {});
    expect(!action("volume"), "WinUI: ending the drag off the card closes the slider");
    page.changeSession(false);
    page.expand(false);
    auto state=page.state;
    state.idle=false;
    state.light=!state.light;
    state.style=1;
    page.settingChanged(state);
    draw(300);
    expect(!page.open && text("12:34") && !action("play"), "style and window theme preserve the collapsed clock");
    state.gap=48;
    page.settingChanged(state);
    expect(page.open,"WinUI: changing offset expands the card");
    page.expand(false);
    state.idle=true;
    page.settingChanged(state);
    draw(400);
    expect(page.hit({195,0})=="expand" && !text("12:34"),"WinUI: hit the hidden handle against the top edge");
    page.pointer=Vec2{195,0};
    draw(500);
    draw(849);
    expect(!page.idleIsland.peek,"WinUI: respect the handle hover delay");
    draw(850);
    draw(1700);
    expect(page.idleIsland.peek && text("12:34"), "WinUI: large floating gap keeps the revealed clock open");
    page.pointer=Vec2{195,18};
    draw(2200);
    expect(page.idleIsland.peek, "WinUI: crossing the gap stays inside the grace zone");
    page.pointer.reset();
    draw(2300);
    draw(2520);
    expect(!page.idleIsland.peek && !text("12:34"),"WinUI: pointer leaving hides the clock again");
    state.glass=1;
    page.settingChanged(state);
    draw(2600);
    expect(page.open && text("Nothing playing")==1 && !action("seek"),"WinUI: changing glass expands only the stopped panel");
    state.reducePreview=false;
    state.glass=0;
    page.settingChanged(state);
    draw(2601);
    draw(2690);
    for (auto& mark : page.marks)
        if (mark.kind==settings::Kind::Lens) expect(mark.color.a>0 && (mark.style==1 || mark.color.a==255),"WinUI: frosted to solid never drops the island surface");
    page.expand(false);
    state.compact=!state.compact;
    page.settingChanged(state);
    expect(!page.open, "WinUI: a pill-only preference preserves the collapsed view");
    auto lens = [&] {
        for (const auto& mark : page.marks)
            if (mark.kind == settings::Kind::Lens) return mark.color;
        return Color{};
    };
    draw(3000);
    expect(page.moving && lens() != Color{}, "WinUI: a full-size card does not flash white on its way to the idle line");
    draw(4400);
    expect(!page.moving && lens() == Color{}, "WinUI: only the finished handle is white");

    page.state.reducePreview = true;
    page.state.cover = true;
    page.tints[0] = CoverTint{{240, 30, 0}};
    page.changeSession(true);
    page.expand(true);
    auto glow = [&] {
        return std::any_of(page.marks.begin(), page.marks.end(), [](const auto& m) { return m.kind == settings::Kind::Glow; });
    };
    page.page = 2;
    draw(4500);
    expect(glow(), "WinUI: Music demonstrates album colours");
    for (int tab : {0, 1, 3, 4, 5}) {
        page.page = tab;
        draw(4600);
        expect(glow() && page.playing, "WinUI: switching Settings tabs retains the album glow");
    }
    page.state.reducePreview = false;
    page.state.fade = 0;
    page.playing = false;
    draw(4601);
    draw(4801);
    expect(glow(), "WinUI: pausing uses the configured album fade instead of the settings fade");
    const int pausedUntil = 4601 + int(tokens().recolorSlow.count());
    draw(pausedUntil);
    expect(!glow(), "WinUI: the album glow finishes fading to the island theme");
    page.state.reducePreview = true;
    page.playing = true;
    for (float dpi : {1.f, 1.25f, 1.5f}) {
        auto extent = settings::panelIslandExtent();
        Vec2 size{extent.x / dpi + 14, extent.y / dpi + 64};
        page.layoutPanel(size, Ms{pausedUntil + 100}, {}, dpi);
        auto card = std::find_if(page.marks.begin(), page.marks.end(), [](const auto& mark) { return mark.kind == settings::Kind::Lens; });
        expect(card != page.marks.end() && std::abs(card->rect.width * dpi - tokens().expandedSize.x) < .01 &&
                   card->rect.y + card->rect.height <= size.y - 63 && action("play"),
               "WinUI: the full-size island clears Stop music at the largest floating offset");
    }
    page.state.wave = false;
    page.state.reducePreview = false;
    draw(pausedUntil + 1400);
    draw(pausedUntil + 3400);
    expect(!page.moving && page.needsFrames(), "WinUI: the straight playback line follows the display clock too");
    page.state.reducePreview = true;
    draw(pausedUntil + 3500);
    expect(!page.needsFrames(), "WinUI: reduced motion still allows a static player to sleep");
}

void previewProgress()
{
    settings::Scene page;
    page.changeSession(true);
    page.state.wave = true;
    page.state.reducePreview = true;
    page.position = 90;
    page.layoutPanel({510, 550}, Ms{10}, {});
    const auto& rail = page.marks[page.firstPlayback + 2].rect;
    const auto& lap = page.marks[page.firstPlayback + 3].rect;
    expect(rail.x >= lap.x + lap.width, "WinUI: the remaining track starts past the played wave");
    const Rect elapsed = page.marks[page.firstPlayback].rect;
    const Rect remaining = page.marks[page.firstPlayback + 1].rect;
    auto state = page.state;
    state.themeName = "Paper";
    page.settingChanged(state);
    page.layoutPanel({510, 550}, Ms{20}, {});
    expect(page.marks[page.firstPlayback].rect == elapsed && page.marks[page.firstPlayback + 1].rect == remaining,
           "WinUI: changing the theme keeps both time labels anchored");
    const float length = tokens().progressWaveLength;
    const float headBefore = 8 * length, headAfter = headBefore + length / 4;
    const auto before = wavePoints(headBefore, 0, wavePhase(.23f, headBefore));
    const auto after = wavePoints(headAfter, 0, wavePhase(.23f, headAfter));
    expect(std::abs(before[64].y - after[68].y) < .001f, "Dragging the head preserves the wave's phase at the same point on the bar");

    const Vec2 size{510, 550};
    page.state.reducePreview = false;
    page.layoutPanel(size, Ms{30}, {});
    auto settled = Ms{30} + tokens().progressWaveSettle;
    page.layoutPanel(size, settled, {});
    page.playing = false;
    page.layoutPanel(size, settled, {});
    page.layoutPanel(size, settled + tokens().progressWaveSettle / 2, {});
    const float settling = page.marks[page.firstPlayback + 3].value;
    expect(settling > 0 && settling < 1, "WinUI: the wave settles gradually when playback pauses");
    page.layoutPanel(size, settled + tokens().progressWaveSettle, {});
    expect(page.marks[page.firstPlayback + 3].value == 0, "WinUI: wave settles at the desktop duration");
    const Rect band = page.slice(settings::Part::Playback).frame;
    auto meter = page.seek;
    page.pointer = Vec2{meter.x + meter.width / 2, meter.y + meter.height / 2};
    auto hover = settled + tokens().progressWaveSettle + Ms{10};
    page.layoutPanel(size, hover, {});
    page.layoutPanel(size, hover + Ms{1}, {});
    expect(page.moving && band.width > 0 && page.slice(settings::Part::Playback).frame == band &&
               page.marks[page.firstPlayback].rect == elapsed && page.marks[page.firstPlayback + 1].rect == remaining,
           "WinUI: progress hover leaves both time labels on the same drawing surface");

    Vec2 speaker;
    for (const auto& m : page.marks)
        if (m.kind == settings::Kind::CardGlyph && m.style == int(volumeGlyph(page.volume, page.muted)))
            speaker = {m.rect.x + m.rect.width / 2, m.rect.y + m.rect.height / 2};
    page.pointer = speaker;
    hover += Ms{2};
    page.layoutPanel(size, hover, {});
    expect(page.hit(speaker) == "mute", "WinUI: clicking the speaker uses the app's mute action");
    auto opening = hover + tokens().volumeOpenDelay;
    page.layoutPanel(size, opening, {});
    auto pill = [&] {
        for (const auto& m : page.marks)
            if (m.kind == settings::Kind::OpenButton) return m.rect;
        return Rect{};
    };
    page.layoutPanel(size, opening + tokens().openButtonDuration / 2, {});
    Rect mid = pill();
    page.layoutPanel(size, opening + tokens().openButtonDuration, {});
    Rect filled = pill();
    expect(mid.width > mid.height && mid.width < filled.width && mid.x == filled.x,
           "WinUI: the volume pill unrolls from the left over the shared duration");
}

void interruptedPreviewExpansion()
{
    // The clock starts expanding in Hybrid. A style/theme notification can
    // arrive one frame later, before the preview has reached full height.
    settings::Scene page;
    page.changeSession(false);
    page.expand(false);
    page.state.style = 2;
    page.state.idle = false;
    auto draw = [&](int ms) {
        page.layoutPanel({367, 630}, Ms{ms}, {Ms{12 * 3600000 + ms}, true});
        for (const auto& m : page.marks)
            if (m.kind == settings::Kind::Lens) {
                // Exclude the extra pixel painted above an attached notch.
                return m.rect.height + std::min(0.f, m.rect.y);
            }
        return 0.f;
    };
    float clock = draw(0);
    page.expand(true);
    draw(10);
    page.state.style = 0;
    float smallest = clock;
    for (int ms = 12; ms < 300; ++ms) smallest = std::min(smallest, draw(ms));
    expect(clock > 0 && smallest >= clock && draw(1200) > clock,
           "WinUI: switching style during expansion never squeezes the clock to an empty clip");
}

void sharedSettingsPreview()
{
    using settings::Part;
    settings::Scene page;
    const Vec2 size{806,510};
    page.state.style = 2;
    page.state.glass = 2;
    auto offset = [&] { return page.slice(Part::Preview).offset; };
    page.layout(size, Ms{0});
    page.navigate(0);
    page.layout(size, Ms{500});
    page.navigate(2);
    page.layout(size, Ms{555});
    float entering = offset();
    expect(page.open && entering > 0 && entering == page.slice(Part::Content).offset, "fresh Music visit brings in the expanded player");
    page.navigate(1);
    page.layout(size, Ms{555});
    expect(offset() == entering && page.slice(Part::Content).offset > entering, "switching mid-entrance keeps the original preview timeline");
    page.layout(size, Ms{700});
    expect(offset() == 0 && page.moving, "the shared preview settles while the new page finishes entering");
    page.layout(size, Ms{900});
    page.navigate(1);
    page.layout(size, Ms{901});
    expect(!page.needsFrames(), "selecting the current page does not replay the entrance");

    page.scrollTo(60);
    page.layout(size, Ms{1000});
    float scrolled = offset();
    page.navigate(2);
    page.layout(size, Ms{1000});
    expect(scrolled < 0 && offset() == scrolled, "switching from a scrolled page starts at the visible preview position");
    page.layout(size, Ms{1080});
    expect(offset() > scrolled && offset() < 0 && page.hit({495,301+offset()}) == "play",
           "the player returns to the top with its click targets");
    page.layout(size, Ms{1300});
    expect(offset() == 0 && !page.needsFrames(), "return from scroll settles without a second entrance");

    page.expand(false);
    page.layout(size, Ms{1400});
    auto uninterrupted = page;
    page.layout(size, Ms{1440});
    page.navigate(1);
    for (int ms : {1440, 1460, 1510, 1700, 2400}) {
        page.layout(size, Ms{ms});
        uninterrupted.layout(size, Ms{ms});
        auto a = page.pixelsFor(Part::Preview)[0], b = uninterrupted.pixelsFor(Part::Preview)[0];
        expect(!page.open && offset() == 0 && !a.empty() && std::equal(a.begin(), a.end(), b.begin(), b.end()),
               "changing pages during a collapse preserves every preview frame");
    }
    page.query = "music";
    page.layout(size, Ms{2500});
    page.navigate(2);
    page.layout(size, Ms{2500});
    expect(page.open && offset() > 0 && page.query.empty(), "a search result opens a fresh preview");
}

void previewRefraction()
{
    // A bright stripe OUTSIDE the left wall. Its image must be visible
    // through the curved rim but diffuse away before reaching the text.
    ImageData stripes{240,160};
    stripes.bgra.resize(240*160*4, 255);
    for (int y = 0; y < 160; ++y)
        for (int x = 0; x < 240; ++x)
            for (int i = 0; i < 3; ++i)
                stripes.bgra[(y*240+x)*4+i] = x >= 16 && x < 28 ? 240 : 16;
    settings::PreviewLens glass;
    glass.prepare(stripes,240,160);
    Rect card{48,20,144,120};
    auto pixels = glass.liquid(card,24,0,1).bgra;
    auto value = [&](int x) { return pixels[(80*240+x)*4]; };
    expect(value(50) > value(88) + 35 && value(80) == value(120), "Liquid refracts outside detail only near the wall");
    auto moved = glass.liquid({24,0,180,130},24,8,1).bgra;
    expect(pixels != moved && pixels == glass.liquid(card,24,0,1).bgra, "moving the preview does not leave stale refraction behind");
    const auto& wide = glass.liquid({-32,0,360,180},24,8,1);
    expect(wide.bgra.size() == pixels.size(), "overshooting the preview stays within the wallpaper");
}

void nativeScene()
{
    using settings::Kind;
    settings::Scene page;
    const Vec2 viewport{806,650};
    page.state.style = 2;
    page.state.glass = 2;
    page.state.keys = {"Ctrl+Q","Ctrl+Alt+Q","Double Ctrl","Ctrl+Alt+H"};
    auto action = [&](const std::string& name) {
        return std::any_of(page.targets.begin(),page.targets.end(),[&](const auto& target) { return target.action == name; });
    };
    auto lens = [&] {
        for (const auto& m : page.marks)
            if (m.kind == Kind::Lens) return m;
        return settings::Mark{};
    };
    page.layout(viewport, Ms{0});
    expect(!page.moving && page.open && lens().style == 2 && lens().value == 0,
           "native Settings: Hybrid opens with floating Liquid and sleeps at rest");
    expect(action("play") && action("tabs:1") && action("glass:2") && action("opacity:2") && page.limit>0,
           "native Settings: preview controls and full appearance page");
    expect(page.hit({495,301}) == "play", "native Settings: preview Play takes precedence over collapse");
    expect(page.hit({495,301}) == "play" && action("prev") && action("next") && action("mute") && action("shuffle") && action("repeat"),
           "native Settings: shared music controls route to local playback");
    auto playerTitle = [&] {
        for (const auto& mark : page.marks)
            if (mark.kind == Kind::CardText && mark.text == "House of the Rising Sun") return mark.rect;
        return Rect{};
    };
    Rect original = playerTitle();
    page.state.tabs=1;
    page.layout(viewport,Ms{1});
    page.layout(viewport,Ms{501});
    float scale=lens().rect.width/tokens().expandedSize.x;
    float shift=tokens().tabRowInset+tokens().tabHeight+tokens().tabRowGap-tokens().expandedPadding;
    expect(original.width>0 && std::abs(original.y-playerTitle().y-scale*shift)<.1f,
           "native Settings: moving the tab row follows the real card layout");
    page.state.tabs=0;
    page.expand(false);
    page.layout(viewport, Ms{502});
    expect(page.moving && lens().style == 1, "native Settings: immediately leave Liquid on collapse");
    page.layout(viewport, Ms{1501});
    expect(!page.moving && lens().value > 0 && !action("play"), "native Settings: Hybrid at rest has flares and no invisible controls");
    page.playing = true;
    page.layout(viewport, Ms{1600});
    expect(page.playback.width < 30 && page.lastPlayback-page.firstPlayback==tokens().waveformBarCount, "native Settings: only pill bars need playback frames");
    page.updatePlayback(Ms{1700});
    page.navigate(2);
    page.layout(viewport, Ms{1750});
    expect(!page.open && page.playing && !action("play") && page.playback.width > 0,
           "native Settings: Music keeps a deliberately collapsed shared pill playing");
    page.expand(true);
    for (int ms = 1750; ms <= 3100; ms += 16) page.layout(viewport, Ms{ms});
    expect(page.open && action("wave:0") && action("fade:0") && action("play"), "native Settings: Music controls remain available after expanding");
    expect(page.playback.height > 27 && page.playback.height <= 28 && page.lastPlayback-page.firstPlayback==5, "native Settings: update just the playhead strip");
    page.position = 42;
    page.updatePlayback(Ms{3200});
    expect(page.marks[page.firstPlayback].text=="0:42", "native Settings: cached playback time changes");
    page.state.confirm=Dialog{.title = "Turn on liquid glass?", .confirmLabel = "Turn on"};
    page.layout(viewport, Ms{3300});
    expect(page.targets.size()==2 && action("confirm") && action("cancel") && !page.playback.width,
           "native Settings: only the confirmation receives input above a playing preview");
    page.state.confirm.reset();
    page.playing=false;
    page.navigate(0);
    page.layout(viewport, Ms{4000});
    expect(action("gap") && action("style:2") && action("hidekeys"), "native Settings: hybrid position and hide settings");
    page.hover="style:2";
    page.layout(viewport, Ms{4001});
    expect(page.moving, "native Settings: hovering starts the style preview");
    page.layout(viewport, Ms{4400});
    expect(!page.moving, "native Settings: hovering stops drawing when the animation ends");
    page.query="HoTKeY";
    page.layout(viewport, Ms{5000});
    expect(!action("gap") && page.hit({350,80})=="page:3", "native Settings: case insensitive shortcut search");
    page.navigate(3);
    page.layout(viewport, Ms{6000});
    expect(action("edit:3") && action("resetkeys"), "native Settings: edit and restore shortcuts");
    page.navigate(4);
    page.layout(viewport, Ms{7000});
    expect(action("start:1") && action("logs"), "native Settings: startup and diagnostics");
    page.navigate(5);
    page.state.canCheck=true;
    page.layout(viewport, Ms{8000});
    expect(action("check") && action("releases"), "native Settings: update check and release history");
}

void interactiveSettings()
{
    PanelHost host;
    bool recording = false, wave = true;
    GlassStyle glass = GlassStyle::Frosted;
    FadeSpeed speed = FadeSpeed::Medium;
    SettingsProvider settings({ .captureKeys = [&](bool active) { recording = active; },
                                .setMusicWave = [&](bool on) { wave = on; },
                                .setFadeSpeed = [&](FadeSpeed s) { speed = s; },
                                .setGlass = [](bool) {},
                                .setGlassStyle = [&](GlassStyle style) { glass = style; },
                                .nativePage = true });
    settings.start(host);
    settings.pageAction("wave:0");
    expect(wave, "settings page: ignore actions while closed");
    settings.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    settings.pageAction("style:2");
    settings.pageAction("gap:48");
    expect(settings.pageState(false).gap == 48, "WinUI: maximum floating offset");
    settings.pageAction("gap:0");
    expect(settings.pageState(false).gap == 0, "WinUI: no gap is allowed for floating styles");
    settings.pageAction("gap:18");
    settings.pageAction("gap:49");
    settings.pageAction("gap:4px");
    settings.pageAction("style:-1");
    settings.pageAction("fade:0");
    settings.pageAction("wave:0");
    auto state = settings.pageState(true);
    expect(state.style == 2 && state.gap == 18 && state.light && speed == FadeSpeed::Slow && !wave,
           "settings page: valid choices round-trip through the provider, malformed ones are ignored");
    settings.pageAction("glass:2");
    expect(glass == GlassStyle::Frosted && !host.questions.empty(), "settings page: Liquid needs confirmation");
    settings.onAction(fromWindow(P::kConfirmLiquid));
    expect(glass == GlassStyle::Liquid, "settings page: confirmed Liquid");
    settings.pageAction("edit:1");
    expect(recording, "settings page: record keys");
    settings.pageAction("key:Ctrl+Alt+J");
    expect(!recording && settings.pageState(false).keys.at(1) == "Ctrl+Alt+J", "settings page: key saved");
    settings.pageAction("resetkeys");
    expect(settings.pageState(false).keys.at(1) == "Ctrl+Alt+J" && !host.questions.empty() && host.questions.back().confirmAction == P::kConfirmResetShortcuts,
           "settings page: reset asks before changing a shortcut");
    settings.onAction(fromWindow(P::kConfirmResetShortcuts));
    expect(settings.pageState(false).keys.at(1) != "Ctrl+Alt+J", "settings page: restore defaults");
    settings.pageAction("reduce:1");
    expect(settings.pageState(false).reducePreview && host.store[SettingsProvider::kPreviewMotionKey] == "on",
           "WinUI: remember the window motion choice");
    settings.pageAction("resetkeys");
    settings.pageAction("edit:1");
    settings.pageAction("cancel");
    expect(settings.pageState(false).undo, "settings page: repeated reset and cancelling a recording preserve undo");
    settings.pageAction("undokeys");
    expect(settings.pageState(false).keys.at(1) == "Ctrl+Alt+J", "settings page: undo restores the saved keys");
    settings.onWindowClosed(kSettingsWindowId);
    settings.pageAction("wave:1");
    expect(!wave, "settings page: stale messages ignored");
    settings.stop();
}

} // namespace

void runSettingsTests()
{
    widgetAndThemes();
    interactiveSettings();
    nativeScene();
    settingsFrames();
    graphitePreview();
    previewProgress();
    interruptedPreviewExpansion();
    sharedSettingsPreview();
    previewRefraction();
    updatesAndVersion();
    startupAndDisplays();
    throughTheRegistry();
}

} // namespace cup::test
