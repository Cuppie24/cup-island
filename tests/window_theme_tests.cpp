// The app theme (decisions 150, 226): which theme a mode comes to, and
// Settings' App theme: its own Theme row beside the island's, System | Manual
// picked in place, the themes listed only while it's Manual; what an older
// version saved carried over.

#include "expect.h"
#include "panel_host.h"
#include "core/tokens.h"
#include "providers/system/settings_provider.h"
#include "providers/system/window_theme.h"

namespace cup::test {
namespace {

namespace P = settings_action;

std::vector<Theme> someThemes()
{
    return { { .name = "Midnight" }, { .name = "Paper", .island = { 246, 246, 248 }, .light = true }, { .name = "Grape" }, { .name = "Linen", .light = true } };
}

void resolving()
{
    auto themes = someThemes();
    expect(windowThemeFor(WindowThemeMode::System, "", false, themes) == "Midnight" && windowThemeFor(WindowThemeMode::System, "", true, themes) == "Paper",
           "app theme: as Windows, the first dark or light theme in tokens.json's order");
    std::vector<Theme> darkOnly{ { .name = "Midnight" } };
    expect(!windowThemeFor(WindowThemeMode::System, "", true, darkOnly), "app theme: Windows light with no light theme: the island's");
    expect(windowThemeFor(WindowThemeMode::Manual, "Grape", true, themes) == "Grape" && windowThemeFor(WindowThemeMode::Manual, "Gone", false, themes) == "Midnight",
           "app theme: Manual, the picked one; one tokens.json no longer has, the first");
    expect(!windowThemeFor(WindowThemeMode::Manual, "Grape", false, {}), "app theme: no themes at all: the island's");
    expect(parseWindowThemeMode("system") == WindowThemeMode::System && parseWindowThemeMode("manual") == WindowThemeMode::Manual &&
               parseWindowThemeMode("") == WindowThemeMode::Manual && parseWindowThemeMode("island") == WindowThemeMode::Manual &&
               std::string(windowThemeText(WindowThemeMode::Manual)) == "manual",
           "app theme: kept as text; nothing saved, or the island's from before decision 226, is a theme of their own");
}

// The page's Segments row, or nullptr.
const Segments* modeControl(const PanelHost& h)
{
    const Row* r = windowRow(h, "Colours");
    return r ? itemOf<Segments>(r) : nullptr;
}

bool listsThemes(const PanelHost& h)
{
    const WindowPage* page = pageOf(h, kAppearancePage);
    return page && page->sections.size() == 3 && page->sections[1].title == "Dark" && page->sections[2].title == "Light";
}

// The app theme's Theme row on Appearance (the island's has the same name), or nullptr.
const Row* appThemeRow(const PanelHost& h)
{
    const WindowPage* page = pageOf(h, kAppearancePage);
    if (!page) return nullptr;
    for (const WindowSection& s : page->sections)
        for (const Row& r : s.rows)
            if (r.id == "windowtheme") return &r;
    return nullptr;
}

std::string appThemeSays(const PanelHost& h)
{
    const Row* r = appThemeRow(h);
    return r ? std::get<Text>(r->items[0]).detail : "?";
}

void settingsPage()
{
    Tokens saved = tokens();
    Tokens themed = saved;
    themed.themes = someThemes();
    setTokens(themed);
    PanelHost h;
    h.store[SettingsProvider::kThemeKey] = "Grape";
    h.store[SettingsProvider::kSeenKey] = "seen1\nwindowtheme\n";
    std::vector<std::pair<WindowThemeMode, std::string>> applied;
    std::string island;
    SettingsProvider settings({ .applyTheme = [&](const std::string& name) { island = name; },
                                .applyWindowTheme = [&](WindowThemeMode mode, const std::string& manual) { applied.push_back({ mode, manual }); } });
    settings.start(h);
    expect(applied.size() == 1 && applied.back() == std::pair{ WindowThemeMode::Manual, std::string("Grape") } &&
               h.store[SettingsProvider::kWindowThemeKey] == "manual" && h.store[SettingsProvider::kWindowThemeNameKey] == "Grape",
           "app theme: nothing saved, the windows start at the island's theme, saved as their own");
    settings.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    const WindowPage* look = pageOf(h, kAppearancePage);
    const Row* row = appThemeRow(h);
    expect(look->sections.size() == 3 && look->sections[0].title == "Island theme" && look->sections[0].rows[0].id == "theme" &&
               look->sections[1].title == "App theme" && &look->sections[1].rows[0] == row && nameOf(*row) == "Theme" && appThemeSays(h) == "Grape" &&
               itemOf<Button>(row)->actionId == P::kOpenWindowTheme,
           "app theme: Appearance has Island theme and App theme, each with a Theme row saying what it's set to");

    auto press = [&](const std::string& actionId) { settings.onAction({ "system.settings", "", actionId, 0, "", kSettingsWindowId }); };
    press(P::kOpenWindowTheme);
    const WindowPage* page = pageOf(h, kAppearancePage);
    expect(page->title == "App theme" && page->backAction == P::kBack && modeControl(h) && modeControl(h)->picked == 1 &&
               modeControl(h)->options == std::vector<std::string>{ "System", "Manual" } && listsThemes(h) &&
               itemOf<Button>(windowRow(h, "Grape"))->glyph == Glyph::Checked,
           "app theme: its page, System | Manual picked in place; Manual lists the themes, its own ticked");

    press(std::string(P::kPickWindowThemeMode) + "0");
    expect(applied.back().first == WindowThemeMode::System && modeControl(h)->picked == 0 && !listsThemes(h) &&
               h.store[SettingsProvider::kWindowThemeKey] == "system",
           "app theme: System applies and saves; no themes listed");

    press(std::string(P::kPickWindowTheme) + "0");
    expect(applied.back().first == WindowThemeMode::System, "app theme: a theme can't be picked unless it's Manual");
    press(std::string(P::kPickWindowThemeMode) + "2");
    expect(applied.back().first == WindowThemeMode::System, "app theme: there is no third pick");

    press(std::string(P::kPickWindowThemeMode) + "1");
    expect(applied.back() == std::pair{ WindowThemeMode::Manual, std::string("Grape") } && modeControl(h)->picked == 1 && listsThemes(h),
           "app theme: Manual again, the theme it had");
    press(std::string(P::kPickWindowTheme) + "1");
    expect(applied.back() == std::pair{ WindowThemeMode::Manual, std::string("Paper") } && h.store[SettingsProvider::kWindowThemeNameKey] == "Paper" &&
               windowRow(h, "Paper") && itemOf<Button>(windowRow(h, "Paper"))->glyph == Glyph::Checked && island == "Grape" &&
               h.store[SettingsProvider::kThemeKey] == "Grape",
           "app theme: a theme picked applies, saves, and is ticked; the page stays: the window is the preview. The island keeps its own");
    press(P::kBack);
    expect(appThemeSays(h) == "Paper" && detailOf(h, "Theme") == "Grape", "app theme: back on Appearance, each row names its own theme");

    // The other way: the island's pick leaves the windows'.
    std::size_t before = applied.size();
    press(P::kOpenThemes);
    press(std::string(P::kPickTheme) + "0");
    press(P::kBack);
    expect(island == "Midnight" && applied.size() == before && appThemeSays(h) == "Paper" && detailOf(h, "Theme") == "Midnight",
           "island theme: a theme picked for the island isn't the windows'");

    settings.stop();
    settings.start(h);
    expect(applied.back() == std::pair{ WindowThemeMode::Manual, std::string("Paper") } && island == "Midnight", "app theme: both saved themes apply at start");

    // From before decision 226: "like the island" (or nothing) becomes the island's theme, once.
    PanelHost old;
    old.store[SettingsProvider::kThemeKey] = "Paper";
    old.store[SettingsProvider::kWindowThemeKey] = "island";
    old.store[SettingsProvider::kWindowThemeNameKey] = "Grape"; // a Manual pick from earlier, kept while it was the island's
    settings.stop();
    settings.start(old);
    expect(applied.back() == std::pair{ WindowThemeMode::Manual, std::string("Grape") } && old.store[SettingsProvider::kWindowThemeKey] == "manual",
           "app theme: from an older version, the island's with a theme once picked for windows: that theme");
    settings.stop();
    old.store[SettingsProvider::kWindowThemeKey] = "island";
    old.store[SettingsProvider::kWindowThemeNameKey] = "";
    settings.start(old);
    expect(applied.back() == std::pair{ WindowThemeMode::Manual, std::string("Paper") } && old.store[SettingsProvider::kWindowThemeNameKey] == "Paper",
           "app theme: from an older version, like the island: the island's theme, kept as the windows' own");
    settings.stop();
    old.store[SettingsProvider::kWindowThemeKey] = "system";
    settings.start(old);
    expect(applied.back().first == WindowThemeMode::System && old.store[SettingsProvider::kWindowThemeKey] == "system", "app theme: like Windows stays like Windows");
    settings.setWindowAppearance(false);
    expect(applied.back() == std::pair{ WindowThemeMode::Manual, std::string("Midnight") } &&
               old.store[SettingsProvider::kWindowThemeKey] == "manual", "timer can choose Dark with Settings closed");
    settings.setWindowAppearance(true);
    expect(applied.back().second == "Paper", "timer can choose Light with Settings closed");
    settings.setWindowAppearance(std::nullopt);
    expect(applied.back().first == WindowThemeMode::System && old.store[SettingsProvider::kWindowThemeNameKey] == "Paper",
           "timer can follow Windows and keep the last manual choice");
    settings.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    expect(settings.pageState(false).systemTheme && settings.pageState(true).systemTheme, "System remains selected for both Windows colours");
    settings.pageAction("window:1");
    expect(!settings.pageState(true).systemTheme && applied.back() == std::pair{ WindowThemeMode::Manual, std::string("Paper") },
           "choosing Light while Windows is light still leaves System");
    settings.pageAction("window:2");
    expect(!settings.pageState(false).systemTheme && applied.back() == std::pair{ WindowThemeMode::Manual, std::string("Midnight") },
           "choosing Dark sets the first dark window theme");
    settings.pageAction("window:0");
    expect(settings.pageState(false).systemTheme && applied.back().first == WindowThemeMode::System &&
               old.store[SettingsProvider::kWindowThemeKey] == "system" && old.store[SettingsProvider::kWindowThemeNameKey] == "Midnight",
           "System follows Windows and saves the previous manual choice");
    settings.stop();

    SettingsProvider without({ .applyTheme = [](const std::string&) {} });
    PanelHost bare;
    without.start(bare);
    without.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 });
    expect(!appThemeRow(bare) && pageOf(bare, kAppearancePage)->sections.size() == 2, "app theme: an app that can't theme its windows has no row, and no App theme heading");
    setTokens(saved);
}

} // namespace

void runWindowThemeTests()
{
    resolving();
    settingsPage();
}

} // namespace cup::test
