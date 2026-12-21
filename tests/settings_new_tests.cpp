// Settings' Tab row (decisions 048, 104), Music colours (decisions 052, 053),
// and "New" on settings not seen yet: a tag on the row, a dot on its parent's
// while it's on a page not opened, a dot on its page in the sidebar, and seen
// only once the window closes after showing it.

#include "expect.h"
#include "panel_host.h"
#include "core/hit_test.h"
#include "core/keyboard.h"
#include "core/layout.h"
#include "core/segments.h"
#include "core/tokens.h"
#include "core/tokens_json.h"
#include "core/window_dialog.h"
#include "core/window_layout.h"
#include "providers/system/settings_provider.h"

#include <algorithm>
#include <cmath>

namespace cup::test {
namespace {

namespace P = settings_action;

Action fromWindow(const std::string& actionId, float value = 0, const std::string& text = "")
{
    return { "system.settings", "", actionId, value, text, kSettingsWindowId };
}

void openWindow(SettingsProvider& s) { s.onAction({ "system.settings", SettingsProvider::kPanelId, P::kOpenWindow, 0 }); }

// The host's window as the registry would keep it, on the page the user is on.
std::optional<OpenWindow> g_open;
const OpenWindow* findOpen(const PanelHost& h, const std::string& page = kAppearancePage)
{
    g_open = OpenWindow{ .key = { "system.settings", kSettingsWindowId }, .content = *h.window, .page = page };
    return &*g_open;
}

bool tagged(const Row* r)
{
    auto* tag = itemOf<Tag>(r);
    return tag && tag->text == "New";
}

bool dotted(const Row* r)
{
    return r && std::any_of(r->items.begin(), r->items.end(), [](const Item& item) {
        auto* b = std::get_if<Button>(&item);
        return b && b->badge;
    });
}

void islandStyleTests()
{
    PanelHost h;
    IslandState state;
    auto apply = [&](IslandStyle floating) { state = reduce(state, IslandStyleChanged{ floating }, Ms{ 0 }); };
    SettingsProvider settings({ .setIslandStyle = apply });
    settings.start(h);
    openWindow(settings);
    const Segments* style = itemOf<Segments>(windowRow(h, "Island style"));
    expect(style && style->options == std::vector<std::string>{ "Notch", "Floating", "Hybrid" } && style->picked == 0 &&
           style->actionId == P::kPickStyle, "island style: Notch selected by default");
    settings.onAction(fromWindow(std::string(P::kPickStyle) + "1"));
    expect(state.style == IslandStyle::Floating && h.store[SettingsProvider::kStyleKey] == "floating" &&
           itemOf<Segments>(windowRow(h, "Island style"))->picked == 1, "island style: Floating applied and saved");
    settings.stop();
    state = {};
    SettingsProvider restored({ .setIslandStyle = apply });
    restored.start(h);
    expect(state.style == IslandStyle::Floating, "island style: Floating restored on startup");
    openWindow(restored);
    restored.onAction(fromWindow(std::string(P::kPickStyle) + "2"));
    expect(state.style == IslandStyle::Hybrid && h.store[SettingsProvider::kStyleKey] == "hybrid" &&
           itemOf<Segments>(windowRow(h, "Island style"))->picked == 2, "hybrid style applied and saved");
    restored.stop();
    state = {};
    restored.start(h);
    expect(state.style == IslandStyle::Hybrid, "island style: Hybrid restored on startup");
    openWindow(restored);
    restored.onAction(fromWindow(std::string(P::kPickStyle) + "0"));
    expect(state.style == IslandStyle::Notch && h.store[SettingsProvider::kStyleKey] == "notch", "island style: back to Notch");
    restored.stop();
}

void visibilityTests()
{
    PanelHost h;
    IslandState state;
    SettingsHooks hooks{
        .setIslandStyle = [&](IslandStyle on) { state = reduce(state, IslandStyleChanged{ on }, Ms{ 0 }); },
        .setVisibility = [&](IslandVisibility v) { state = reduce(state, v, Ms{ 0 }); },
        .setOffset = [&](float factor) { state = reduce(state, FloatingOffsetChanged{ factor }, Ms{ 0 }); }
    };
    SettingsProvider settings(hooks);
    settings.start(h);
    openWindow(settings);
    auto* idle = itemOf<Switch>(windowRow(h, "Hide island if no activities"));
    expect(idle && idle->on && !state.visibility.manual && layout(state, Ms{ 0 }).handle, "idle hiding defaults on, manual hiding off");
    expect(!windowRow(h, "Floating offset"), "no floating offset in Notch");
    settings.onAction(fromWindow(P::kToggleIdleHide));
    expect(!layout(state, Ms{ 0 }).handle, "idle hiding can be disabled");
    settings.onAction(fromWindow(std::string(P::kPickStyle) + "1"));
    WindowScene scene = windowLayout(*findOpen(h), { 1000, 1000 }, 0, Ms{ 0 });
    bool adjusted = false;
    for (const Placed& e : scene.page) {
        auto* bar = std::get_if<Progress>(&e.item);
        if (!bar || bar->actionId != P::kSetOffset) continue;
        expect(std::abs(e.frame.width - 2.5f * tokens().levelBarWidth) <= 1, "offset slider is capped on wide windows");
        WindowHit hit = windowHitTest(scene, { scene.pane.x + e.frame.x + e.frame.width / 2, scene.pane.y + e.frame.y + e.frame.height / 2 - scene.scroll });
        if (hit.hit && hit.hit->action.actionId == P::kSetOffset && !hit.hit->action.providerId.empty()) {
            settings.onAction(hit.hit->action);
            adjusted = true;
        }
    }
    expect(adjusted && h.store[SettingsProvider::kOffsetKey] == "24", "slider midpoint changes the offset");
    settings.toggleHide();
    settings.stop();
    state = {};
    SettingsProvider restored(hooks);
    restored.start(h);
    expect(state.visibility.manual && !state.visibility.idle, "independent visibility preferences restored");
    restored.toggleHide();
    expect(std::abs(layout(state, Ms{ 0 }).offset.y - 24) < 0.01f, "offset restored");
    restored.stop();
    h.store[SettingsProvider::kOffsetKey] = "60";
    SettingsProvider legacy(hooks);
    legacy.start(h);
    expect(std::abs(layout(state, Ms{ 0 }).offset.y - 48) < 0.01f, "out-of-range offsets are capped at 48 px");
    legacy.stop();
}

void musicWaveTests()
{
    PanelHost h;
    IslandState state;
    auto apply = [&](bool on) { state = reduce(state, MusicWaveChanged{ on }, Ms{ 0 }); };
    SettingsProvider settings({ .setMusicWave = apply });
    settings.start(h);
    openWindow(settings);
    auto* toggle = itemOf<Switch>(windowRow(h, "Music wave"));
    expect(toggle && toggle->on && toggle->actionId == P::kToggleMusicWave, "music wave defaults on in Appearance");
    settings.onAction(fromWindow(P::kToggleMusicWave));
    expect(!state.musicWave && h.store[SettingsProvider::kMusicWaveKey] == "off" &&
           !itemOf<Switch>(windowRow(h, "Music wave"))->on, "wave changes immediately and is saved");
    settings.stop();
    state = {};
    SettingsProvider restored({ .setMusicWave = apply });
    restored.start(h);
    expect(!state.musicWave, "wave stays off across restarts");
    openWindow(restored);
    restored.onAction(fromWindow(P::kToggleMusicWave));
    expect(state.musicWave && h.store[SettingsProvider::kMusicWaveKey] == "on", "wave can be restored");
    restored.stop();
}

void tabRowTests()
{
    // The setting: on Appearance, Top and Bottom side by side; a pick moves the row at once.
    PanelHost h;
    h.store[SettingsProvider::kTabRowKey] = "bottom";
    h.store[SettingsProvider::kSeenKey] = "seen1\ntabrow\n";
    std::vector<bool> placed;
    SettingsProvider s({ .placeTabRow = [&](bool top) { placed.push_back(top); } });
    s.start(h);
    expect(placed == std::vector<bool>{ false }, "tab row: the saved place is applied at start");
    openWindow(s);
    const Segments* choice = itemOf<Segments>(windowRow(h, "Tab row"));
    expect(choice && choice->options == std::vector<std::string>{ "Top", "Bottom" } && choice->picked == 1 && choice->actionId == P::kPickTabRow &&
           detailOf(h, "Tab row") == "Pages, Search and Settings",
           "tab row: a row with Top and Bottom side by side (decision 104), Bottom picked");
    s.onAction(fromWindow(std::string(P::kPickTabRow) + "0"));
    expect(placed.back() && h.store[SettingsProvider::kTabRowKey] == "top" && itemOf<Segments>(windowRow(h, "Tab row"))->picked == 0,
           "tab row: Top picked, applied and kept");

    // Laid out in the window: the options side by side; a click on one picks it.
    {
        WindowScene scene = windowLayout(*findOpen(h), { 900, 700 }, 0, Ms{ 0 });
        const Placed* control = nullptr;
        for (const Placed& e : scene.page)
            if (auto* seg = std::get_if<Segments>(&e.item); seg && seg->actionId == P::kPickTabRow) control = &e;
        Rect bottom = control ? segmentFrame(*itemOf<Segments>(windowRow(h, "Tab row")), control->frame, 1) : Rect{};
        WindowHit hit = windowHitTest(scene, { scene.pane.x + bottom.x + bottom.width / 2, scene.pane.y + bottom.y + bottom.height / 2 - scene.scroll });
        expect(control && control->frame.height == tokens().segmentHeight && hit.hit && hit.hit->action.actionId == std::string(P::kPickTabRow) + "1" &&
                   hit.hit->action.windowId == kSettingsWindowId,
               "segments: in the window, a click on an option sends its pick");
    }
    // ...and on a card: Enter on the control picks the next one (decision 093).
    {
        Panel card{ .id = "seg", .content = { .label = "seg", .card = CardLayout::List,
                                             .expandedCenter = { row({ Text{ "Tab row" }, Segments{ .options = { "Top", "Bottom" }, .actionId = P::kPickTabRow } }) } },
                    .providerId = "p" };
        IslandState st;
        st = reduce(st, PanelPublished{ card }, Ms{ 0 });
        st = reduce(st, CardOpened{ "seg" }, Ms{ 0 });
        Scene scene = layout(st, Ms{ 0 });
        const Placed* control = nullptr;
        for (const Placed& e : scene.elements)
            if (auto* seg = std::get_if<Segments>(&e.item); seg && seg->actionId == P::kPickTabRow) control = &e;
        auto f = control ? findFocusable(scene, "el:" + control->key) : std::nullopt;
        auto pressed = f ? hitTest(scene, f->point) : std::nullopt;
        expect(pressed && pressed->action.actionId == std::string(P::kPickTabRow) + "1", "segments: Enter on Top picks the next one, Bottom");
    }

    // The core side: the strip along the bottom, the content where it is without one.
    IslandState top, bottom;
    for (IslandState* st : { &top, &bottom }) {
        *st = reduce(*st, ActivityStarted{ { .id = "a", .content = { .expandedCenter = { row({ Text{ "x" } }) } } } }, Ms{ 0 });
        *st = reduce(*st, ActivityStarted{ { .id = "b", .content = { .expandedCenter = { row({ Text{ "y" } }) } } } }, Ms{ 0 });
        *st = reduce(*st, PillClicked{}, Ms{ 0 });
    }
    bottom = reduce(bottom, TabRowPlaced{ false }, Ms{ 0 });
    Scene up = layout(top, Ms{ 0 }), down = layout(bottom, Ms{ 0 });
    const Tokens& t = tokens();
    auto rowMiddle = [](const Scene& sc) { return sc.tabs->tabs[0].frame.y + sc.tabs->tabs[0].frame.height / 2; }; // the icons sit on the row's middle
    expect(rowMiddle(up) == t.tabRowInset + t.tabHeight / 2 && rowMiddle(down) == down.size.y - t.tabRowInset - t.tabHeight / 2,
           "tab row: along the top, or the bottom");
    expect(down.size == up.size, "tab row: the card is as tall either way");
    float upText = 0, downText = 0;
    for (const Placed& p : up.elements) if (p.key.rfind("tab/", 0) != 0) upText = p.frame.y;
    for (const Placed& p : down.elements) if (p.key.rfind("tab/", 0) != 0) downText = p.frame.y;
    expect(std::abs(upText - downText - (t.tabRowInset + t.tabHeight + t.tabRowGap - t.expandedPadding)) < 0.01f, "tab row: the content above a bottom strip, under a top one");
    expect(down.tabs->tabs[0].hitFrame.y + down.tabs->tabs[0].hitFrame.height == down.size.y, "tab row: at the bottom, its buttons reach the card's bottom edge");
}

void islandThemeTests()
{
    const Tokens saved = tokens();
    auto test = saved;
    test.themes = {{.name = "Graphite"}, {.name = "Grape"}, {.name = "Midnight"},
                   {.name = "Mint", .light = true}, {.name = "Paper", .light = true}};
    setTokens(test);
    std::string applied;
    std::optional<bool> target;
    int windowsSwitches = 0;
    SettingsHooks hooks{
        .applyTheme = [&](const auto& name) { applied = name; },
        .themeButton = [&](auto dark) { target = dark; },
        .switchWindows = [&] { ++windowsSwitches; },
        .nativePage = true,
        .announced = {{"themeswitch", ""}},
    };
    PanelHost host;
    host.store[SettingsProvider::kThemeKey] = "Grape";
    SettingsProvider provider(hooks);
    provider.windowsChanged(true, false);
    provider.start(host);
    openWindow(provider);
    provider.pageAction("page:1");
    auto state = [&] { return provider.pageState(false); };
    expect(applied == "Grape" && state().islandMode == 1 && target == true && state().lightTheme == "Paper",
           "theme upgrade keeps the existing dark theme even on light Windows");
    expect(state().notices.size() == 1 && state().notices.front().row == "themeswitch", "announce the island button setting");
    provider.pageAction("light:Mint");
    provider.pageAction("light:Grape");
    provider.pageAction("dark:Graphite");
    provider.pageAction("dark:Paper");
    provider.pageAction("islandMode:3");
    expect(applied == "Grape" && state().lightTheme == "Mint" && state().darkTheme == "Grape",
           "only matching island colours are accepted and the inactive choice stays inactive");
    provider.pageAction("islandTheme");
    expect(applied == "Mint" && target == false && !windowsSwitches, "default switch changes the island only");
    provider.toggleIslandTheme();
    expect(applied == "Grape" && target == true, "the island button returns to the saved dark colour");
    provider.pageAction("islandMode:2");
    expect(applied == "Mint", "System uses the current Windows colour");
    provider.pageAction("themeswitch:1");
    provider.pageAction("islandTheme");
    provider.windowsChanged(false, true);
    expect(windowsSwitches == 1 && !target && applied == "Mint" && !state().windowsLight,
           "the Windows switch leaves the island alone, even in System");
    provider.windowsChanged(true, false);
    provider.windowsChanged(false, false);
    expect(applied == "Grape", "subsequent external changes still follow Windows");
    provider.onWindowClosed(kSettingsWindowId);
    provider.stop();

    SettingsProvider reopened(hooks);
    reopened.windowsChanged(true, false);
    reopened.start(host);
    auto restored = reopened.pageState(true);
    expect(restored.islandMode == 2 && restored.switchSystem && restored.darkTheme == "Grape" &&
               restored.lightTheme == "Mint" && applied == "Mint" && restored.notices.empty(),
           "persist both themes, mode, button action and seen notice");
    test.themes.erase(test.themes.begin() + 3);
    setTokens(test);
    reopened.refresh();
    expect(applied == "Paper", "removed light theme falls back within its own category");
    reopened.stop();
    PanelHost fresh;
    SettingsProvider first(hooks);
    first.start(fresh);
    expect(first.pageState(true).islandMode == 2 && target == true && applied == "Midnight",
           "new installs follow the system and default to switching the island");
    first.stop();
    setTokens(saved);
}

void hiddenGraphiteSettings()
{
    Tokens saved = tokens(), test = saved;
    test.themes = {Theme{ .name = "Midnight" }, Theme{ .name = "Paper", .light = true }};
    setTokens(test);
    SettingsHooks hooks{ .setCoverColours = [](bool) {}, .setFadeSpeed = [](FadeSpeed) {},
                         .setGlass = [](bool) {}, .setTransparency = [](Transparency) {}, .nativePage = true,
                         .announced = { {"glass",""}, {"transparency","glass"}, {"fade","musiccolours"} } };
    PanelHost host;
    host.store[SettingsProvider::kSeenKey] = "seen1\n";
    host.store[SettingsProvider::kThemeKey] = "Paper";
    host.store[SettingsProvider::kGlassKey] = "off";
    SettingsProvider provider(hooks);
    provider.start(host);
    openWindow(provider);
    provider.pageAction("page:1");
    provider.pageAction("page:2");
    provider.onWindowClosed(kSettingsWindowId);
    auto hidden = provider.pageState(false).notices;
    expect(hidden.size()==3 && std::all_of(hidden.begin(),hidden.end(),[](const auto& n){return n.nested;}),
           "WinUI: light theme and disabled album colours leave hidden options unseen");
    openWindow(provider);
    provider.pageAction("page:1");
    provider.pageAction("islandMode:1");
    provider.onWindowClosed(kSettingsWindowId);
    auto remaining = provider.pageState(false).notices;
    expect(remaining.size()==2 && remaining[0].row=="glass" && remaining[0].nested,
           "WinUI: showing glass alone leaves its hidden transparency choice new");
    provider.stop();
    SettingsProvider reopened(hooks);
    reopened.start(host);
    expect(reopened.pageState(true).themeName=="Midnight","WinUI: keep the user's island theme after restart");
    reopened.stop();
    setTokens(saved);
}

void nativeTagTests()
{
    SettingsHooks hooks{ .setCoverColours = [](bool) {}, .setCompactColours = [](bool) {}, .nativePage = true,
                         .announced = { { "tabrow", "" }, { "compactcolours", "musiccolours" }, { "liquidglass", "glass" } } };
    PanelHost fresh;
    SettingsProvider first(hooks);
    first.start(fresh);
    expect(first.pageState(false).notices.empty(), "native: a fresh install has no tags");

    PanelHost host;
    host.store[SettingsProvider::kSeenKey] = "seen1\n";
    SettingsProvider provider(hooks);
    provider.start(host);
    openWindow(provider);
    provider.pageAction("page:1");
    auto has = [&](const SettingNotice& expected) {
        const auto notices = provider.pageState(false).notices;
        return std::find(notices.begin(), notices.end(), expected) != notices.end();
    };
    expect(provider.pageState(false).notices.size() == 2 && has({"tabrow", "tabs", 1}),
           "native: only available settings are tagged");
    provider.pageAction("page:2");
    expect(has({"compactcolours", "cover", 2, true}), "native: a hidden child puts a dot beside the parent");
    provider.onWindowClosed(kSettingsWindowId);
    expect(host.published.back().content.badge && provider.pageState(false).notices.size() == 1,
           "native: a hidden setting stays unseen after a visit to its page");
    openWindow(provider);
    provider.pageAction("page:2");
    provider.pageAction("cover:1");
    expect(has({"compactcolours", "compact", 2}) && !has({"compactcolours", "cover", 2, true}),
           "native: revealing the row replaces the parent dot with the child's tag");
    provider.onWindowClosed(kSettingsWindowId);
    expect(!host.published.back().content.badge && provider.pageState(false).notices.empty(),
           "native: closing after a reveal clears the gear and the tag");
}

void newTagTests()
{
    // A fresh install: nothing is new.
    PanelHost fresh;
    SettingsProvider first({});
    first.start(fresh);
    openWindow(first);
    expect(!tagged(windowRow(fresh, "Tab row")) && !fresh.published.back().content.badge, "new: a fresh install tags nothing");
    expect(fresh.store[SettingsProvider::kSeenKey].rfind("seen1\n", 0) == 0, "new: ...and remembers it has seen them");

    // An update from before tags (other settings kept): the announced one is new.
    PanelHost h;
    h.store[SettingsProvider::kAutostartKey] = "on";
    std::vector<SettingItem> tabRowOnly{ { "tabrow", "" } };
    SettingsProvider s({ .announced = tabRowOnly });
    s.start(h);
    expect(h.published.back().content.badge, "new: a dot on the Settings widget");
    openWindow(s);
    expect(tagged(windowRow(h, "Tab row")) && !tagged(windowRow(h, "Copy logs")), "new: the new setting tagged, the others not");
    expect(pageOf(h, kAppearancePage)->badge && !pageOf(h, kGeneralPage)->badge, "new: a dot on its page in the sidebar");
    expect(tagged(windowRow(h, "Tab row")), "new: still tagged while being seen");
    s.onWindowClosed(kSettingsWindowId);
    expect(!h.published.back().content.badge, "new: the window closed after showing it: seen, the widget's dot gone");
    openWindow(s);
    expect(!tagged(windowRow(h, "Tab row")) && !pageOf(h, kAppearancePage)->badge, "new: reopened, the tag is gone");
    SettingsProvider later({ .announced = tabRowOnly });
    later.start(h);
    openWindow(later);
    expect(!tagged(windowRow(h, "Tab row")), "new: and it stays gone after a restart");

    // Only what the shown page has is seen: a new General setting, the window on Appearance.
    PanelHost other;
    other.store[SettingsProvider::kAutostartKey] = "on";
    SettingsProvider o({ .announced = { { "logs", "" } } });
    o.start(other);
    openWindow(o);
    o.onWindowClosed(kSettingsWindowId);
    expect(other.published.back().content.badge, "new: closed without its page shown, still new");
    openWindow(o);
    o.onAction(fromWindow(kWindowPage, 0, kGeneralPage));
    o.onWindowClosed(kSettingsWindowId);
    expect(!other.published.back().content.badge, "new: its page shown, then closed: seen");

    // A new subitem: a dot on its parent's row, the tag on the item itself.
    PanelHost sub;
    sub.store[SettingsProvider::kSeenKey] = "seen1\nmusiccolours\nfade\n";
    std::vector<SettingItem> announced{ { "musiccolours", "" }, { "covercolours", "musiccolours" }, { "fade", "musiccolours" } };
    SettingsProvider n({ .setCoverColours = [](bool) {}, .setFadeSpeed = [](FadeSpeed) {}, .announced = announced });
    n.start(sub);
    openWindow(n);
    expect(dotted(windowRow(sub, "Music colours")) && !tagged(windowRow(sub, "Music colours")), "new subitem: a dot on its parent, no tag there");
    n.onWindowClosed(kSettingsWindowId);
    openWindow(n);
    expect(dotted(windowRow(sub, "Music colours")), "new subitem: its page not opened, reopening keeps the dot");
    n.onAction(fromWindow(P::kOpenMusicColours));
    expect(tagged(windowRow(sub, "Colours from music")), "new subitem: on its page, tagged New");
    n.onWindowClosed(kSettingsWindowId);
    openWindow(n);
    expect(!dotted(windowRow(sub, "Music colours")), "new subitem: seen, the parent's dot is gone");
    n.onAction(fromWindow(P::kOpenMusicColours));
    expect(!tagged(windowRow(sub, "Colours from music")), "new subitem: and so is its tag");
}

// Laid out: the tag sits right after the name; the row's chevron stays at its end.
void tagLayout()
{
    auto measure = [](const Text& text) { return 8.0f * static_cast<float>(text.value.size()); };
    std::vector<Placed> rowOf[2];
    for (int tagged = 0; tagged < 2; ++tagged) {
        SettingsView v{ .coverColours = true, .announced = { { "musiccolours", "" } } };
        if (tagged) v.unseen = { "musiccolours" };
        OpenWindow w{ .key = { "system.settings", kSettingsWindowId }, .content = settingsWindow(v), .page = kAppearancePage };
        WindowScene scene = windowLayout(w, { 900, 700 }, 0, Ms{ 0 }, measure);
        for (const Placed& e : scene.page)
            if (e.key.find("/musiccolours/") != std::string::npos) rowOf[tagged].push_back(e);
    }
    auto find = [](const std::vector<Placed>& row, auto pick) -> const Placed* {
        for (const Placed& e : row) if (pick(e)) return &e;
        return nullptr;
    };
    auto name = [](const Placed& e) { auto* x = std::get_if<Text>(&e.item); return x && x->value == "Music colours"; };
    auto tag = [](const Placed& e) { return std::holds_alternative<Tag>(e.item); };
    auto chevron = [](const Placed& e) { return std::holds_alternative<Button>(e.item); };
    const Placed* n = find(rowOf[1], name);
    const Placed* t = find(rowOf[1], tag);
    expect(n && t && std::abs(t->frame.x - (n->frame.x + n->frame.width + tokens().itemSpacing)) < 0.01f && t->frame.height == tokens().tagHeight,
           "new: the tag right after the name");
    const Placed* plain = find(rowOf[0], chevron);
    const Placed* marked = find(rowOf[1], chevron);
    expect(plain && marked && marked->frame.x == plain->frame.x, "new: and the row's chevron stays at its end");
}

// Music colours (decisions 052, 053): a page within Appearance with Colours
// from music, a switch, and the colour fade's speed, medium by default.
// In the small island (decision 192): on Music colours' page while colours
// from music are on, on by default, saved, and the app told.
void compactColoursTests()
{
    PanelHost h;
    std::vector<bool> applied;
    SettingsProvider settings({ .setCoverColours = [](bool) {}, .setCompactColours = [&](bool on) { applied.push_back(on); } });
    settings.start(h);
    expect(applied == std::vector<bool>{ true }, "small island colours: on by default, and the app told");
    openWindow(settings);
    settings.onAction(fromWindow(P::kOpenMusicColours));
    expect(!windowRow(h, "In the small island"), "small island colours: no row while colours from music are off");
    settings.onAction(fromWindow(P::kToggleCoverColours));
    const Switch* sw = itemOf<Switch>(windowRow(h, "In the small island"));
    expect(sw && sw->on, "small island colours: its switch, on, once colours from music are");
    settings.onAction(fromWindow(P::kToggleCompactColours));
    expect(!applied.back() && h.store[SettingsProvider::kCompactColoursKey] == "off" && !itemOf<Switch>(windowRow(h, "In the small island"))->on,
           "small island colours: a click switches it off, saved, the page stays");
    settings.stop();
    settings.start(h);
    expect(!applied.back(), "small island colours: kept over a restart");
    settings.stop();

    PanelHost bare;
    SettingsProvider without({ .setCoverColours = [](bool) {} });
    without.start(bare);
    openWindow(without);
    without.onAction(fromWindow(P::kOpenMusicColours));
    without.onAction(fromWindow(P::kToggleCoverColours));
    expect(!windowRow(bare, "In the small island"), "small island colours: no hook, no row");
    without.stop();
}

void coverColoursTests()
{
    PanelHost h;
    std::vector<bool> applied;
    std::vector<FadeSpeed> speeds;
    SettingsProvider settings({ .setCoverColours = [&](bool on) { applied.push_back(on); },
                                .setFadeSpeed = [&](FadeSpeed s) { speeds.push_back(s); } });
    settings.start(h);
    expect(applied == std::vector<bool>{ false } && speeds == std::vector<FadeSpeed>{ FadeSpeed::Medium },
           "music colours: off and medium by default (decision 055), and the app told");
    openWindow(settings);
    expect(detailOf(h, "Music colours") == "Off" && !windowRow(h, "Colours from music"), "music colours: one row on Appearance, saying it's off");
    settings.onAction(fromWindow(P::kOpenMusicColours));
    const WindowPage* page = pageOf(h, kAppearancePage);
    expect(page->title == "Music colours" && page->backAction == P::kBack && !itemOf<Switch>(windowRow(h, "Colours from music"))->on,
           "music colours: its page, the switch off");
    const Segments* fade = itemOf<Segments>(windowRow(h, "Colour fade"));
    expect(page->sections.size() == 1 && fade && fade->options == std::vector<std::string>{ "Fast", "Medium", "Slow" } && fade->picked == 1,
           "music colours: the fade's three speeds side by side (decision 093), medium picked");
    settings.onAction(fromWindow(P::kToggleCoverColours));
    expect(applied.back() && h.store[SettingsProvider::kCoverColoursKey] == "on" && itemOf<Switch>(windowRow(h, "Colours from music"))->on,
           "music colours: a click switches it on, saved, the page stays");
    settings.onAction(fromWindow(std::string(P::kPickFade) + "2"));
    expect(speeds.back() == FadeSpeed::Slow && h.store[SettingsProvider::kFadeKey] == "slow" && itemOf<Segments>(windowRow(h, "Colour fade"))->picked == 2,
           "music colours: slow picked, saved, ticked");
    settings.onAction(fromWindow(P::kBack));
    expect(detailOf(h, "Music colours") == "On", "music colours: Appearance says on");
    settings.stop();
    settings.start(h);
    expect(applied.back() && speeds.back() == FadeSpeed::Slow, "music colours: both kept over a restart");
    openWindow(settings);
    settings.onAction(fromWindow(P::kToggleCoverColours));
    expect(!applied.back() && h.store[SettingsProvider::kCoverColoursKey] == "off", "music colours: and back off");
    settings.stop();

    PanelHost bare;
    SettingsProvider without({});
    without.start(bare);
    openWindow(without);
    expect(!windowRow(bare, "Music colours"), "music colours: no hook, no row");
    without.stop();
}

// Glass (decisions 089, 096): a row on the list opening its page, with a
// switch that's on until turned off (after an update too) and how
// see-through, medium by default; only where the app can draw it (Windows
// 11): no hook, no row.
void glassTests()
{
    PanelHost h;
    std::vector<bool> applied;
    std::vector<Transparency> levels;
    SettingsProvider settings({ .setGlass = [&](bool on) { applied.push_back(on); },
                                .setTransparency = [&](Transparency t) { levels.push_back(t); } });
    settings.start(h);
    openWindow(settings);
    expect(applied == std::vector<bool>{ true } && levels == std::vector<Transparency>{ Transparency::Medium } &&
               h.store[SettingsProvider::kGlassKey].empty() && detailOf(h, "Glass") == "On" && !windowRow(h, "Glass effect"),
           "glass: on and medium by default (nothing saved, as after an update), the app told; one row on Appearance");
    settings.onAction(fromWindow(P::kOpenGlass));
    auto level = [&] { return *itemOf<Segments>(windowRow(h, "Transparency")); };
    expect(pageOf(h, kAppearancePage)->title == "Island glass" && itemOf<Switch>(windowRow(h, "Glass effect"))->on &&
               level().options == std::vector<std::string>{ "Low", "Medium", "High" } && level().picked == 1,
           "glass: its page within Appearance, the switch on, three levels side by side, medium picked");
    settings.onAction(fromWindow(std::string(P::kPickTransparency) + "2"));
    expect(levels.back() == Transparency::High && h.store[SettingsProvider::kTransparencyKey] == "high" && level().picked == 2,
           "glass: high picked, saved, the page stays");
    settings.onAction(fromWindow(P::kToggleGlass));
    expect(applied.back() == false && h.store[SettingsProvider::kGlassKey] == "off" && !itemOf<Switch>(windowRow(h, "Glass effect"))->on,
           "glass: a click turns it off, saved");
    settings.onAction(fromWindow(P::kBack));
    expect(detailOf(h, "Glass") == "Off", "glass: Appearance says off");
    settings.stop();
    settings.start(h);
    expect(applied.back() == false && levels.back() == Transparency::High, "glass: off and high kept over a restart");
    openWindow(settings);
    settings.onAction(fromWindow(P::kToggleGlass));
    expect(applied.back() == true && h.store[SettingsProvider::kGlassKey] == "on", "glass: and back on");
    settings.stop();

    // Liquid glass (decision 165): where the app can draw it, the switch is
    // three picks: off, the frosted glass as before, liquid. Saved in the same key.
    PanelHost lh;
    std::vector<std::string> said;
    SettingsProvider liquid({ .setGlass = [&](bool on) { said.push_back(on ? "on" : "off"); },
                              .setGlassStyle = [&](GlassStyle s) { said.push_back(s == GlassStyle::Liquid ? "liquid" : "frosted"); },
                              .setTransparency = [](Transparency) {} });
    liquid.start(lh);
    openWindow(liquid);
    expect(said == std::vector<std::string>{ "frosted", "on" } && detailOf(lh, "Glass") == "On", "liquid glass: frosted and on by default, the style told first");
    liquid.onAction(fromWindow(P::kOpenGlass));
    auto effect = [&] { return *itemOf<Segments>(windowRow(lh, "Glass effect")); };
    expect(effect().options == std::vector<std::string>{ "Off", "Frosted", "Liquid" } && effect().picked == 1,
           "liquid glass: three picks in place of the switch, frosted picked");
    liquid.onAction(fromWindow(std::string(P::kPickGlass) + "2"));
    expect(lh.questions.size() == 1 && lh.questions[0].title == "Turn on liquid glass?" && lh.questions[0].glyph == Glyph::Gauge &&
               lh.questions[0].message.find("GPU and battery") != std::string::npos && lh.questions[0].message.find("experimental") != std::string::npos && lh.questions[0].confirmLabel == "Turn on" &&
               !lh.questions[0].windowId.empty() && !lh.questions[0].destructive && lh.toasts.empty(),
           "liquid glass: picking it asks first, over the window, with a gauge, that it's experimental and what it costs; no toast");
    expect(said.back() == "on" && said[said.size() - 2] == "frosted" && lh.store[SettingsProvider::kGlassKey].empty() && effect().picked == 1,
           "liquid glass: until it's answered nothing changes, and the row still shows frosted");
    liquid.onAction(fromWindow(P::kConfirmLiquid));
    expect(said.back() == "on" && said[said.size() - 2] == "liquid" && lh.store[SettingsProvider::kGlassKey] == "liquid" && effect().picked == 2,
           "liquid glass: answered yes: picked, saved, the page stays");
    expect(detailOf(lh, "Glass effect") == "Uses more GPU and battery. Hides the island from screenshots", "liquid glass: its row keeps saying what it costs");
    liquid.onAction(fromWindow(std::string(P::kPickGlass) + "2"));
    expect(lh.questions.size() == 1, "liquid glass: picked again while on: not asked again");
    // The question laid out: its icon over its title.
    WindowDialogScene asked = placeWindowDialog(lh.questions[0], { 600, 500 }, 40, Source{}, Ms{ 0 }, [](const Text& text) { return 7.0f * text.value.size(); });
    auto iconAt = std::find_if(asked.elements.begin(), asked.elements.end(), [](const Placed& e) { return std::holds_alternative<Icon>(e.item); });
    auto titleAt = std::find_if(asked.elements.begin(), asked.elements.end(), [](const Placed& e) {
        auto* text = std::get_if<Text>(&e.item);
        return text && text->value == "Turn on liquid glass?";
    });
    expect(iconAt != asked.elements.end() && titleAt != asked.elements.end() && std::get<Icon>(iconAt->item).glyph == Glyph::Gauge &&
               iconAt->frame.y < titleAt->frame.y,
           "a window's question with an icon: the icon over the title");
    Dialog plainQuestion = lh.questions[0];
    plainQuestion.glyph.reset();
    WindowDialogScene plainScene = placeWindowDialog(plainQuestion, { 600, 500 }, 40, Source{}, Ms{ 0 }, [](const Text& text) { return 7.0f * text.value.size(); });
    expect(std::none_of(plainScene.elements.begin(), plainScene.elements.end(), [](const Placed& e) { return std::holds_alternative<Icon>(e.item); }) &&
               plainScene.panel.height < asked.panel.height,
           "a window's question without one: no icon, a lower panel");
    liquid.onAction(fromWindow(P::kBack));
    expect(detailOf(lh, "Glass") == "Liquid", "liquid glass: Appearance says so");
    liquid.stop();
    said.clear();
    liquid.start(lh);
    expect(said == std::vector<std::string>{ "liquid", "on" } && lh.questions.size() == 1, "liquid glass: kept over a restart, without asking again");
    openWindow(liquid);
    liquid.onAction(fromWindow(P::kOpenGlass));
    liquid.onAction(fromWindow(std::string(P::kPickGlass) + "0"));
    expect(said.back() == "off" && lh.store[SettingsProvider::kGlassKey] == "off" && effect().picked == 0, "liquid glass: off is the first pick");
    expect(detailOf(lh, "Glass effect") == "Only in dark themes", "liquid glass: off or frosted, the row says what it always said");
    liquid.onAction(fromWindow(std::string(P::kPickGlass) + "1"));
    expect(said.back() == "on" && said[said.size() - 2] == "frosted" && lh.store[SettingsProvider::kGlassKey] == "on" && effect().picked == 1,
           "liquid glass: and frosted again is the old glass, saved as before");
    liquid.stop();
    // Saved as liquid, but this Windows can't draw it: the frosted glass, the switch on.
    SettingsProvider plain({ .setGlass = [&](bool on) { said.push_back(on ? "on" : "off"); }, .setTransparency = [](Transparency) {} });
    lh.store[SettingsProvider::kGlassKey] = "liquid";
    plain.start(lh);
    openWindow(plain);
    plain.onAction(fromWindow(P::kOpenGlass));
    expect(said.back() == "on" && itemOf<Switch>(windowRow(lh, "Glass effect"))->on, "liquid glass: saved where it can't be drawn: glass, on, a switch");
    plain.stop();

    // The windows' glass (decisions 104, 226): its own row under App theme, with its own page; its window changes at once.
    PanelHost wh;
    std::vector<bool> windows;
    std::vector<Transparency> appLevels;
    SettingsProvider glassy({ .setGlass = [](bool) {}, .setTransparency = [](Transparency) {},
                              .setAppGlass = [&](bool on) { windows.push_back(on); }, .setAppTransparency = [&](Transparency t) { appLevels.push_back(t); } });
    glassy.start(wh);
    openWindow(glassy);
    const WindowPage* look = pageOf(wh, kAppearancePage);
    expect(windows == std::vector<bool>{ true } && appLevels == std::vector<Transparency>{ Transparency::Medium } && look->sections.size() == 3 &&
               look->sections[0].title == "Island theme" && look->sections[1].title == "App theme" && look->sections[1].rows.back().id == "appglass" &&
               itemOf<Button>(&look->sections[1].rows.back())->actionId == P::kOpenAppGlass,
           "app glass: on by default, the app told; a Glass row of its own under App theme, apart from the island's");
    glassy.onAction(fromWindow(P::kOpenGlass));
    expect(!windowRow(wh, "Glass for windows") && pageOf(wh, kAppearancePage)->title == "Island glass", "app glass: nothing about windows on the island's Glass page");
    glassy.onAction(fromWindow(P::kBack));
    glassy.onAction(fromWindow(P::kOpenAppGlass));
    const Row* row = windowRow(wh, "Glass effect");
    expect(pageOf(wh, kAppearancePage)->title == "App glass" && row && itemOf<Switch>(row)->on && itemOf<Switch>(row)->actionId == P::kToggleAppGlass &&
               itemOf<Segments>(windowRow(wh, "Transparency"))->picked == 1,
           "app glass: its page, a switch and how see-through, as the island's has");
    glassy.onAction(fromWindow(P::kToggleAppGlass));
    expect(windows.back() == false && wh.store[SettingsProvider::kAppGlassKey] == "off" && !itemOf<Switch>(windowRow(wh, "Glass effect"))->on,
           "app glass: a click turns it off, saved, the app told at once");
    glassy.onAction(fromWindow(std::string(P::kPickAppTransparency) + "2"));
    expect(appLevels.back() == Transparency::High && wh.store[SettingsProvider::kAppTransparencyKey] == "high" && wh.store[SettingsProvider::kTransparencyKey].empty() &&
               itemOf<Segments>(windowRow(wh, "Transparency"))->picked == 2,
           "app glass: its transparency picked in place, saved under its own key; the island's untouched");
    glassy.onAction(fromWindow(P::kBack));
    expect(detailOf(wh, "Glass") == "On" && itemOf<Button>(&pageOf(wh, kAppearancePage)->sections[1].rows.back())->actionId == P::kOpenAppGlass &&
               nameOf(pageOf(wh, kAppearancePage)->sections[1].rows.back()) == "Glass" &&
               std::get<Text>(pageOf(wh, kAppearancePage)->sections[1].rows.back().items[0]).detail == "Off",
           "app glass: back on Appearance, the island's Glass still on, the windows' off");
    glassy.stop();
    glassy.start(wh);
    expect(windows.back() == false && appLevels.back() == Transparency::High, "app glass: off and High kept over a restart");
    glassy.stop();

    // Before decision 226 the windows' glass hung on the island's ("glasswindows", and only while Glass was on):
    // the first start after the update keeps how they looked, as their own picks.
    auto migrated = [](const char* glass, const char* glassWindows, const char* transparency) {
        PanelHost old;
        if (*glass) old.store[SettingsProvider::kGlassKey] = glass;
        if (*glassWindows) old.store[SettingsProvider::kGlassWindowsKey] = glassWindows;
        if (*transparency) old.store[SettingsProvider::kTransparencyKey] = transparency;
        SettingsProvider updated({ .setGlass = [](bool) {}, .setAppGlass = [](bool) {}, .setAppTransparency = [](Transparency) {} });
        updated.start(old);
        updated.stop();
        return old.store[SettingsProvider::kAppGlassKey] + " " + old.store[SettingsProvider::kAppTransparencyKey];
    };
    expect(migrated("on", "", "low") == "on low" && migrated("liquid", "on", "") == "on medium" && migrated("on", "off", "high") == "off high" &&
               migrated("off", "on", "") == "off medium" && migrated("", "", "") == "on medium",
           "app glass: from an older version, glass where the island's and Glass for windows were both on, as see-through as the island");
    PanelHost kept;
    kept.store[SettingsProvider::kGlassKey] = "off";
    kept.store[SettingsProvider::kAppGlassKey] = "on";
    kept.store[SettingsProvider::kTransparencyKey] = "high";
    kept.store[SettingsProvider::kAppTransparencyKey] = "low";
    std::vector<bool> keptGlass;
    std::vector<Transparency> keptLevels;
    SettingsProvider apart({ .setGlass = [](bool) {}, .setAppGlass = [&](bool on) { keptGlass.push_back(on); }, .setAppTransparency = [&](Transparency t) { keptLevels.push_back(t); } });
    apart.start(kept);
    expect(keptGlass.back() && keptLevels.back() == Transparency::Low && kept.store[SettingsProvider::kAppGlassKey] == "on",
           "app glass: once saved it's its own: on and Low beside an island that's solid and High");
    apart.stop();

    PanelHost tagged;
    tagged.store[SettingsProvider::kAutostartKey] = "on"; // an update from before it: new
    tagged.store[SettingsProvider::kSeenKey] = "seen1\nglass\ntransparency\nliquidglass\n";
    SettingsProvider updated({ .setGlass = [](bool) {}, .setTransparency = [](Transparency) {}, .setAppGlass = [](bool) {} });
    updated.start(tagged);
    openWindow(updated);
    const Row* appGlass = &pageOf(tagged, kAppearancePage)->sections[1].rows.back();
    expect(tagged.published.back().content.badge && appGlass->id == "appglass" && itemOf<Tag>(appGlass) && !itemOf<Button>(windowRow(tagged, "Glass"))->badge,
           "app glass: new after an update: tagged New on its own row, no dot on the island's Glass");
    WindowScene laid = windowLayout(*findOpen(tagged), { 900, 700 }, 0, Ms{ 0 });
    expect(laid.nav[0].badge, "app glass: laid out, a dot on Appearance in the sidebar");
    updated.stop();

    PanelHost bare;
    SettingsProvider without({});
    without.start(bare);
    openWindow(without);
    without.onAction(fromWindow(P::kToggleGlass));
    without.onAction(fromWindow(std::string(P::kPickTransparency) + "0"));
    expect(!windowRow(bare, "Glass") && bare.store[SettingsProvider::kGlassKey].empty() && bare.store[SettingsProvider::kTransparencyKey].empty(),
           "glass: no hook (Windows 10), no row, and its actions do nothing");
    without.stop();
}

// The theme page in its window at the app's real scale (islandScale 0.85, decision 105):
// Lagoon's piece of the Dark group ended at 243.5, Ember's began at
// 243.49998, and whole pixels apart they overlapped: a line across the group.
void groupPiecesMeet()
{
    Tokens saved = tokens();
    Tokens real = scaleTokens(saved, 1.0f);
    Theme plain{ "Midnight", {} };
    real.themes = { plain, { "Grape", {} }, { "Lagoon", {} }, { "Ember", {} }, { "Lime", {} }, { "Bubblegum", {} }, { "Sapphire", {} } };
    setTokens(real);
    OpenWindow w{ .key = { "system.settings", kSettingsWindowId }, .content = settingsWindow({ .page = SettingsPage::Themes, .theme = "Midnight" }),
                  .page = kAppearancePage };
    WindowScene scene = windowLayout(w, { 900, 700 }, 0, Ms{ 0 }, [](const Text& text) { return 7.5f * static_cast<float>(text.value.size()); });
    std::vector<Rect> pieces;
    for (const Placed& p : scene.page)
        if (std::holds_alternative<GroupFill>(p.item)) pieces.push_back(snapToPixels(p.frame));
    bool meet = pieces.size() == 7;
    for (std::size_t i = 1; i < pieces.size(); ++i) meet = meet && pieces[i - 1].y + pieces[i - 1].height == pieces[i].y;
    expect(meet, "groups: at the app's scale, each piece of the Dark group ends on the whole pixel the next begins on: no line between them");
    expect(snapToPixels({ 0, 197.59999f, 10, 45.90001f }).y + snapToPixels({ 0, 197.59999f, 10, 45.90001f }).height == snapToPixels({ 0, 243.49998f, 10, 45.9f }).y,
           "snap: 243.5 and 243.49998, one edge computed two ways, are the same pixel");
    setTokens(saved);
}

} // namespace

// A setting this machine doesn't offer (Glass on Windows 10: no hook, no row)
// can never be seen, so it never counts as new: no dot on the gear for it.
void unofferedNeverNew()
{
    PanelHost h;
    h.store[SettingsProvider::kThemeKey] = "Midnight"; // not a fresh install: what's announced is new until seen
    h.store[SettingsProvider::kSeenKey] = "seen1\n";
    for (const SettingItem& item : announcedSettings())
        if (item.id != "glass" && item.id != "transparency" && item.id != "liquidglass") h.store[SettingsProvider::kSeenKey] += item.id + "\n";
    SettingsProvider windows10({ .applyTheme = [](const std::string&) {} }); // no setGlass: Windows 10
    windows10.start(h);
    expect(!h.published.back().content.badge, "new: Glass unseen but not on this machine: no dot on the gear");
    openWindow(windows10);
    const WindowPage* look = pageOf(h, kAppearancePage);
    expect(!look->badge && !windowRow(h, "Glass"), "new: and none beside Appearance");
    windows10.stop();

    PanelHost g;
    g.store = h.store;
    SettingsProvider windows11({ .applyTheme = [](const std::string&) {}, .setGlass = [](bool) {} });
    windows11.start(g);
    expect(g.published.back().content.badge, "new: the same store where Glass is offered: its dot, until it's seen");
    windows11.stop();
}

void runSettingsNewTests()
{
    unofferedNeverNew();
    groupPiecesMeet();
    islandStyleTests();
    visibilityTests();
    musicWaveTests();
    tabRowTests();
    coverColoursTests();
    compactColoursTests();
    glassTests();
    islandThemeTests();
    hiddenGraphiteSettings();
    nativeTagTests();
    newTagTests();
    tagLayout();
}

} // namespace cup::test
