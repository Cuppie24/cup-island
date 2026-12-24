#include "providers/system/settings_window.h"

#include "core/groups.h"
#include "core/shortcuts.h"
#include "core/tokens.h"

#include <algorithm>

namespace cup {
namespace {

namespace P = settings_action;

// A setting with choices (decision 030): its name, what it's set to under it
// (decision 090), and a chevron: the whole row opens its choices.
Row settingRow(const char* name, const std::string& value, const char* openAction)
{
    return groupItem(itemText(name, value), { Button{ .glyph = Glyph::ChevronRight, .actionId = openAction, .compact = true } });
}

// One choice: its name, and a tick on the one picked. The whole row picks it.
// A theme's starts with a swatch of it: its island, and its accent in the middle.
Row choiceRow(const std::string& name, bool picked, std::string action, const Theme* theme = nullptr)
{
    Row r = groupItem(itemText(name), { Button{ .glyph = picked ? Glyph::Checked : Glyph::Unchecked, .actionId = std::move(action), .compact = true } });
    if (theme) r.items.insert(r.items.begin(), Swatch{ .fill = theme->island, .mark = theme->accent });
    return r;
}

// The one updates row (decisions 036, 091). Nothing offered: "Check for
// updates", and under it what the last check found, until then the running
// version. An update offered (by any check): "Update and restart", the
// running and offered versions under it. The only place updates are offered (decision 152).
Row updateRow(const UpdateNote& note, const std::string& running, const std::optional<UpdateStatus>& offer)
{
    if (offer) {
        bool installing = offer->stage == UpdateStage::Installing;
        std::string versions = running.empty() ? offer->version : running + " → " + offer->version;
        std::string said = installing                            ? "Installing…"
                           : offer->stage == UpdateStage::Failed ? offer->problem
                           : offer->mandatory                    ? versions + ", required: installs at the next start" // decision 041
                                                                 : versions;
        return groupItem(itemText(offer->stage == UpdateStage::Failed ? "Try the update again" : "Update and restart", said),
                         { Button{ .glyph = Glyph::Download, .actionId = P::kInstallUpdate, .enabled = !installing, .compact = true } });
    }
    std::string said = note.checking ? "Checking…" : !note.found ? (running.empty() ? "" : "Version " + running) : *note.found == CheckOutcome::UpToDate ? "Up to date"
                     : *note.found == CheckOutcome::Available ? note.version + " available"
                     : *note.found == CheckOutcome::Failed    ? (note.why.empty() ? "Couldn't check" : "Couldn't check: " + note.why)
                                                              : "Not in dev builds";
    return groupItem(itemText("Check for updates", said),
                     { Button{ .glyph = Glyph::Refresh, .actionId = P::kCheckUpdates, .enabled = !note.checking, .compact = true } });
}

// A row that does one thing when clicked: its name, and a glyph for what it does.
Row actionRow(const std::string& name, Glyph glyph, const char* action, std::string description = "")
{
    return groupItem(itemText(name, std::move(description)), { Button{ .glyph = glyph, .actionId = action, .compact = true } });
}

// An on/off setting: its name and a switch (decision 053); a click anywhere on the row flips it.
Row toggleRow(const char* name, bool on, const char* actionId, std::string description = "")
{
    return groupItem(itemText(name, std::move(description)), { Switch{ .on = on, .actionId = actionId } });
}

// A few options picked in place (decision 093).
Row segmentsRow(const char* name, const char* description, std::vector<std::string> options, std::size_t picked, const char* action)
{
    return groupItem(itemText(name, description), { Segments{ .options = std::move(options), .picked = picked, .actionId = action } });
}

// Marks an announced setting's row (decision 048): its id, a "New" tag after
// its name while unseen, and a dot on its chevron while something on its
// page is. An empty Text after the tag keeps it beside the name.
Row marked(Row r, const std::string& id, const SettingsView& v)
{
    bool announced = std::any_of(v.announced.begin(), v.announced.end(), [&](const SettingItem& s) { return s.id == id; });
    bool childUnseen = std::any_of(v.announced.begin(), v.announced.end(), [&](const SettingItem& s) { return s.parent == id && v.unseen.count(s.id); });
    r.id = id; // every setting's row is named: what's seen is counted by it
    if (!announced && !childUnseen) return r;
    if (v.unseen.count(id)) {
        auto name = std::find_if(r.items.begin(), r.items.end(), [](const Item& item) { return std::holds_alternative<Text>(item); });
        if (name != r.items.end()) {
            bool aloneText = std::count_if(r.items.begin(), r.items.end(), [](const Item& item) { return std::holds_alternative<Text>(item); }) == 1;
            auto after = r.items.insert(name + 1, Tag{ "New" });
            if (aloneText) r.items.insert(after + 1, Text{ "" });
        }
    }
    if (childUnseen)
        for (Item& item : r.items)
            if (auto* b = std::get_if<Button>(&item); b && b->glyph == Glyph::ChevronRight) b->badge = true;
    return r;
}

const char* fadeName(FadeSpeed speed) { return speed == FadeSpeed::Fast ? "Fast" : speed == FadeSpeed::Slow ? "Slow" : "Medium"; }
const char* transparencyName(Transparency level) { return level == Transparency::Low ? "Low" : level == Transparency::High ? "High" : "Medium"; }

// What the app theme's Theme row says it's set to (decisions 150, 226).
std::string windowThemeValue(const SettingsView& v)
{
    return v.windowTheme == WindowThemeMode::System ? "Like Windows" : v.windowThemeName;
}

// --- The sidebar's pages ------------------------------------------------------

WindowPage appearancePage(const SettingsView& v)
{
    WindowPage page{ .id = kAppearancePage, .title = "Appearance", .subtitle = "How the island and the windows look.", .glyph = Glyph::Palette };
    // The island's look and the windows', each under its own heading with its
    // own theme and glass (decision 226): neither follows the other.
    std::vector<Row> look;
    if (!tokens().themes.empty()) look.push_back(marked(settingRow("Theme", v.theme, P::kOpenThemes), "theme", v));
    if (v.glass) look.push_back(marked(settingRow("Glass", !*v.glass ? "Off" : v.liquidGlass.value_or(false) ? "Liquid" : "On", P::kOpenGlass), "glass", v)); // decisions 089, 096
    if (v.coverColours) look.push_back(marked(settingRow("Music colours", *v.coverColours ? "On" : "Off", P::kOpenMusicColours), "musiccolours", v));
    if (!look.empty()) page.sections.push_back({ .title = "Island theme", .rows = std::move(look) });
    std::vector<Row> app;
    if (!tokens().themes.empty() && v.windowTheme) app.push_back(marked(settingRow("Theme", windowThemeValue(v), P::kOpenWindowTheme), "windowtheme", v));
    if (v.appGlass) app.push_back(marked(settingRow("Glass", *v.appGlass ? "On" : "Off", P::kOpenAppGlass), "appglass", v));
    if (!app.empty()) page.sections.push_back({ .title = "App theme", .rows = std::move(app) });
    std::vector<Row> island;
    island.push_back(marked(segmentsRow("Island style", v.style == IslandStyle::Hybrid ? "Floats when expanded" : "Position at the top of the screen", { "Notch", "Floating", "Hybrid" }, static_cast<std::size_t>(v.style), P::kPickStyle), "islandstyle", v));
    if (v.style != IslandStyle::Notch) {
        float fraction = float(v.offset - kMinOffset) / (kMaxOffset - kMinOffset);
        Progress slider{ .timeline = levelTimeline(fraction), .seekable = true, .level = true, .stretchLevel = true, .actionId = P::kSetOffset };
        island.push_back(groupItem(itemText("Floating offset", std::to_string(v.offset) + " px"), { slider }));
    }
    island.push_back(marked(segmentsRow("Tab row", "Pages, Search and Settings", { "Top", "Bottom" }, v.tabsOnTop ? 0u : 1u, P::kPickTabRow), "tabrow", v));
    island.push_back(marked(toggleRow("Music wave", v.musicWave, P::kToggleMusicWave, "Animate the progress bar on the music card"), "musicwave", v));
    island.push_back(marked(toggleRow("Hide island if no activities", v.hideIdle, P::kToggleIdleHide, "Hover over the line to reveal the island"), "hideidle", v));
    island.push_back(marked(actionRow("Centre island", Glyph::Centre, P::kCentreIsland), "centre", v));
    page.sections.push_back({ .rows = std::move(island) });
    return page;
}

WindowPage generalPage(const SettingsView& v)
{
    WindowPage page{ .id = kGeneralPage, .title = "General", .subtitle = "Starting with Windows, shortcuts and logs.", .glyph = Glyph::Sliders };
    std::vector<Row> rows;
    if (v.startsWithWindows) rows.push_back(marked(toggleRow("Start with Windows", *v.startsWithWindows, P::kToggleAutostart), "autostart", v));
    rows.push_back(marked(settingRow("Keyboard shortcuts", "Anywhere, and on the island", P::kOpenShortcuts), "shortcuts", v));
    rows.push_back(marked(actionRow("Copy logs", Glyph::Copy, P::kCopyLogs, "For a bug report"), "logs", v));
    page.sections.push_back({ .rows = std::move(rows) });
    return page;
}

WindowPage updatesPage(const SettingsView& v)
{
    WindowPage page{ .id = kUpdatesPage, .title = "Updates", .subtitle = "Which version this is, and newer ones.", .glyph = Glyph::Download };
    // With no way to check, which build this is still shows: what a bug report needs (decision 036).
    std::vector<Row> rows;
    if (v.update) rows.push_back(marked(updateRow(*v.update, v.version, v.offer), "updates", v));
    else if (!v.version.empty()) rows.push_back(groupItem(itemText("Version", "Cup Island " + v.version)));
    // What's new (decision 152): the offer's release notes, or this version's.
    if (v.opensPages && !whatsNewPage(v).empty()) {
        std::string in = v.offer && !v.offer->page.empty() ? v.offer->version : v.version;
        rows.push_back(actionRow("What's new", Glyph::OpenApp, P::kWhatsNew, "In " + in + ", on GitHub"));
    }
    // An install that failed: the same installer, to download and run by hand (it can't get stuck the same way).
    if (v.opensPages && v.offer && v.offer->stage == UpdateStage::Failed && !v.offer->download.empty())
        rows.push_back(actionRow("Download installer", Glyph::Download, P::kDownloadUpdate, "Cup Island " + v.offer->version + ", to run yourself"));
    if (!rows.empty()) page.sections.push_back({ .rows = std::move(rows) });
    return page;
}

// --- Pages within a page: one setting's choices, with a back arrow --------------

WindowPage within(WindowPage parent, const char* title, std::string subtitle)
{
    parent.title = title;
    parent.subtitle = std::move(subtitle);
    parent.backAction = P::kBack;
    parent.sections.clear();
    return parent;
}

// Every theme, dark ones then light ones under their headings, `picked` ticked; a click sends `action` + its index.
void themeList(WindowPage& page, const std::string& picked, const char* action, bool island)
{
    const auto& themes = tokens().themes;
    for (const ThemeListRow& r : themeListRows(island)) {
        if (!r.heading.empty()) page.sections.push_back({ .title = r.heading });
        else page.sections.back().rows.push_back(choiceRow(themes[r.theme].name, themes[r.theme].name == picked, action + std::to_string(r.theme), &themes[r.theme]));
    }
}

void themesPage(WindowPage& page, const SettingsView& v) { themeList(page, v.theme, P::kPickTheme, true); }

// The app theme (decisions 150, 226): like Windows, or picked, chosen in
// place (decision 093); the themes to pick from only while it's Manual.
void windowThemePage(WindowPage& page, const SettingsView& v)
{
    WindowThemeMode mode = v.windowTheme.value_or(WindowThemeMode::Manual);
    const char* says = mode == WindowThemeMode::System ? "Light or dark, as Windows' apps are" : "The theme picked below";
    page.sections.push_back({ .rows = { segmentsRow("Colours", says, { "System", "Manual" }, mode == WindowThemeMode::System ? 0u : 1u, P::kPickWindowThemeMode) } });
    if (mode == WindowThemeMode::Manual) themeList(page, v.windowThemeName, P::kPickWindowTheme, false);
}

// The island in the music's colours (decisions 052, 053): on or off, in the
// small island too or only open (decision 192), and how fast colours fade from one cover (or theme) to the next, picked in place.
void musicColoursPage(WindowPage& page, const SettingsView& v)
{
    WindowSection rows;
    if (v.coverColours) rows.rows.push_back(marked(toggleRow("Colours from music", *v.coverColours, P::kToggleCoverColours), "covercolours", v));
    // Only while there are colours to keep off it (decision 192).
    if (v.coverColours.value_or(false) && v.compactColours)
        rows.rows.push_back(marked(toggleRow("In the small island", *v.compactColours, P::kToggleCompactColours, "Off: the theme's colours until it opens"),
                                   "compactcolours", v));
    if (v.fadeSpeed) {
        std::size_t picked = *v.fadeSpeed == FadeSpeed::Fast ? 0 : *v.fadeSpeed == FadeSpeed::Slow ? 2 : 1;
        rows.rows.push_back(marked(segmentsRow("Colour fade", "From one cover to the next",
                                               { fadeName(FadeSpeed::Fast), fadeName(FadeSpeed::Medium), fadeName(FadeSpeed::Slow) }, picked, P::kPickFade),
                                   "fade", v));
    }
    page.sections.push_back(std::move(rows));
}

// The island as glass (decisions 089, 096): on or off, and how see-through.
void glassPage(WindowPage& page, const SettingsView& v)
{
    WindowSection rows;
    // Where liquid glass can be drawn, three picks in place (decision 165);
    // elsewhere the switch (decision 089). Light themes stay solid either way.
    if (v.glass && v.liquidGlass)
        // While Liquid is picked the row says what it costs (decision 165).
        rows.rows.push_back(marked(segmentsRow("Glass effect",
                                               *v.glass && *v.liquidGlass ? "Uses more GPU and battery. Hides the island from screenshots" : "Only in dark themes",
                                               { "Off", "Frosted", "Liquid" },
                                               !*v.glass ? 0u : *v.liquidGlass ? 2u : 1u, P::kPickGlass),
                                   "liquidglass", v));
    else if (v.glass) rows.rows.push_back(toggleRow("Glass effect", *v.glass, P::kToggleGlass, "Only in dark themes"));
    if (v.transparency) {
        std::size_t picked = *v.transparency == Transparency::Low ? 0 : *v.transparency == Transparency::High ? 2 : 1;
        rows.rows.push_back(marked(segmentsRow("Transparency", "How much shows through",
                                               { transparencyName(Transparency::Low), transparencyName(Transparency::Medium), transparencyName(Transparency::High) },
                                               picked, P::kPickTransparency),
                                   "transparency", v));
    }
    page.sections.push_back(std::move(rows));
}

// The windows as glass (decisions 104, 226): on or off, and how see-through,
// their own picks beside the island's.
void appGlassPage(WindowPage& page, const SettingsView& v)
{
    WindowSection rows;
    if (v.appGlass) rows.rows.push_back(toggleRow("Glass effect", *v.appGlass, P::kToggleAppGlass, "Only in dark themes"));
    if (v.appTransparency) {
        std::size_t picked = *v.appTransparency == Transparency::Low ? 0 : *v.appTransparency == Transparency::High ? 2 : 1;
        rows.rows.push_back(marked(segmentsRow("Transparency", "How much shows through",
                                               { transparencyName(Transparency::Low), transparencyName(Transparency::Medium), transparencyName(Transparency::High) },
                                               picked, P::kPickAppTransparency),
                                   "apptransparency", v));
    }
    page.sections.push_back(std::move(rows));
}

// The shortcuts (decision 032): the system-wide ones, each a row that takes
// new keys when clicked and goes back to its default (decision 103), then the
// fixed keys on the island. Keys as key caps (decision 092).
void shortcutsPage(WindowPage& page, const SettingsView& v)
{
    auto keyRow = [](const std::string& does, Item keys, std::vector<Item> end) {
        end.insert(end.begin(), std::move(keys));
        return groupItem(itemText(does), std::move(end));
    };
    WindowSection anywhere{ .title = "Anywhere" }, island{ .title = "On the island" };
    const auto& all = commands();
    bool anyChanged = false;
    for (std::size_t i = 0; i < all.size(); ++i) {
        Item keys = v.recording == all[i].command ? Item{ Text{ .value = "Press keys…", .style = TextStyle::Caption, .alignEnd = true } }
                                                  : Item{ Keys{ chordText(chordOf(v.shortcuts, all[i].command)) } };
        bool changed = chordOf(v.shortcuts, all[i].command) != all[i].standard; // dimmed while the keys are the default
        anyChanged = anyChanged || changed;
        anywhere.rows.push_back(keyRow(all[i].does, std::move(keys),
                                       { Button{ .glyph = Glyph::Reset, .actionId = P::kResetShortcut + std::to_string(i), .enabled = changed, .compact = true },
                                         Button{ .glyph = Glyph::Edit, .actionId = P::kEditShortcut + std::to_string(i), .compact = true } }));
    }
    anywhere.rows.push_back(groupItem(itemText("Reset all to defaults"),
                                      { Button{ .glyph = Glyph::Reset, .actionId = P::kResetShortcuts, .enabled = anyChanged, .compact = true } }));
    for (const FixedKey& k : fixedKeys()) island.rows.push_back(keyRow(k.does, Keys{ k.keys }, {})); // nothing to click, nothing lit
    page.sections.push_back(std::move(anywhere));
    page.sections.push_back(std::move(island));
}

} // namespace

std::vector<SettingItem> announcedSettings()
{
    return {
        { "islandstyle", "" },
        { "musicwave", "" },
        { "hideidle", "" },
        { "themeswitch", "" },
        { "tabrow", "" }, // decision 048
        { "covercolours", "musiccolours" }, // decision 052; on Music colours' page since 053
        { "musiccolours", "" },            // decision 053
        { "fade", "musiccolours" },        // decision 053
        { "glass", "" },                   // decision 089
        { "transparency", "glass" },       // decision 096
        { "liquidglass", "glass" },        // decision 165
        { "windowtheme", "" },             // decision 150
        { "compactcolours", "musiccolours" }, // decision 192
        { "appglass", "" },                // decision 226: the windows' own glass, where "glasswindows" (104) was a row on the island's
    };
}

std::string pageOfSetting(const std::string& id)
{
    if (id == "autostart" || id == "shortcuts" || id == "logs") return kGeneralPage;
    if (id == "updates") return kUpdatesPage;
    return kAppearancePage;
}

std::set<std::string> offeredSettings(const SettingsView& view)
{
    std::set<std::string> offered;
    for (SettingsPage page : { SettingsPage::List, SettingsPage::Themes, SettingsPage::WindowTheme, SettingsPage::Shortcuts,
                               SettingsPage::MusicColours, SettingsPage::Glass, SettingsPage::AppGlass }) {
        SettingsView v = view;
        v.page = page;
        WindowContent window = settingsWindow(v);
        for (const WindowPage& p : window.pages)
            for (const std::string& id : shownSettings(window, p.id, view.announced)) offered.insert(id);
    }
    return offered;
}

std::vector<std::string> shownSettings(const WindowContent& window, const std::string& page, const std::vector<SettingItem>& announced)
{
    std::vector<std::string> shown;
    for (const WindowPage& p : window.pages)
        if (p.id == page)
            for (const WindowSection& section : p.sections)
                for (const Row& r : section.rows)
                    if (std::any_of(announced.begin(), announced.end(), [&](const SettingItem& s) { return s.id == r.id; })) shown.push_back(r.id);
    return shown;
}

bool updateWaiting(const SettingsView& v) { return v.offer && v.offer->stage != UpdateStage::Installing; }

std::string whatsNewPage(const SettingsView& v)
{
    if (v.offer && !v.offer->page.empty()) return v.offer->page;
    if (auto running = parseVersion(v.version)) return releasePage(*running);
    return ""; // a dev build: no release of its own
}

bool isIslandTheme(const Theme& theme)
{
    // Existing picks can still resolve their original colours.
    return theme.name != "Graphite";
}

std::vector<ThemeListRow> themeListRows(bool island)
{
    const auto& themes = tokens().themes;
    std::vector<ThemeListRow> rows;
    for (bool light : { false, true }) {
        bool headed = false;
        for (std::size_t i = 0; i < themes.size(); ++i) {
            if (themes[i].light != light || (island && !isIslandTheme(themes[i]))) continue;
            if (!headed) rows.push_back({ .heading = light ? "Light" : "Dark" });
            headed = true;
            rows.push_back({ .theme = i });
        }
    }
    return rows;
}

// A gear, like Windows' own Settings, in the page row right of the pin
// (decision 113). A tap opens the window; it has no card
// of its own (decision 104).
Panel settingsPanel(const SettingsView& view)
{
    Content content{
        .label = "Settings",
        .badge = !view.unseen.empty(), // something new in it: a dot on its button (decision 048)
        .badgeAccent = updateWaiting(view), // an update to install: the dot in the accent instead (decision 152)
    };
    return { .id = kSettingsPanelId, .content = content, .tapAction = P::kOpenWindow, .rowButton = Glyph::Settings };
}

WindowContent settingsWindow(const SettingsView& v)
{
    WindowContent window{ .title = "Settings", .centred = true }; // a big window, its pages in the middle (decision 201)
    window.pages = { appearancePage(v), generalPage(v), updatesPage(v) };
    // A page within a page takes its parent's place in the sidebar.
    auto& appearance = window.pages[0];
    auto& general = window.pages[1];
    switch (v.page) {
    case SettingsPage::Themes: appearance = within(appearance, "Island theme", "The island's colours. Dark ones, then light ones."), themesPage(appearance, v); break;
    case SettingsPage::WindowTheme: appearance = within(appearance, "App theme", "Settings and other windows' colours."), windowThemePage(appearance, v); break;
    case SettingsPage::AppGlass: appearance = within(appearance, "App glass", "Settings and other windows as glass."), appGlassPage(appearance, v); break;
    case SettingsPage::MusicColours: appearance = within(appearance, "Music colours", ""), musicColoursPage(appearance, v); break;
    case SettingsPage::Glass: appearance = within(appearance, "Island glass", ""), glassPage(appearance, v); break;
    case SettingsPage::Shortcuts: general = within(general, "Keyboard shortcuts", v.shortcutNote), shortcutsPage(general, v); break;
    case SettingsPage::List: break;
    }
    // A dot beside a page that holds something new (decision 048); an update waiting, in the accent (decision 152).
    window.pages[2].badgeAccent = updateWaiting(v);
    for (WindowPage& page : window.pages)
        for (const SettingItem& s : v.announced)
            if (v.unseen.count(s.id) && pageOfSetting(s.parent.empty() ? s.id : s.parent) == page.id) page.badge = true;
    return window;
}

} // namespace cup
