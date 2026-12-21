#include "providers/system/settings_scene.h"
#include "core/hit_test.h"
#include "core/tabs.h"
#include "providers/system/settings_window.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace cup::settings {
namespace {
constexpr const char* pages[] = {"Behaviour", "Appearance", "Music", "Shortcuts", "General", "Updates"};
constexpr int icons[] = {0xe7f4, 0xe790, 0xe8d6, 0xe765, 0xe9e9, 0xe72c};
constexpr const char* terms[] = {"Island style, notch, floating, hybrid, offset, position, centre, hide when idle, visibility",
                                 "Island colours, theme, glass effect, frosted, liquid, transparency, tab row, layout",
                                 "Music wave, playback, progress bar, album colours, cover, pill, colour fade",
                                 "Global shortcuts, keys, hotkeys, keyboard, toggle island hiding",
                                 "Startup, start with Windows, diagnostic logs, support",
                                 "Version, check for updates, release history, download"};
bool playerPage(int index)
{
    return index == 1 || index == 2; // Appearance and Music share one player.
}
std::string lower(std::string s)
{
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
} // namespace

Color mix(Color a, Color b, float p)
{
    auto channel = [p](int u, int v) { return static_cast<uint8_t>(std::lround(u + (v - u) * p)); };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), channel(a.a, b.a)};
}
Color alpha(Color c, float p)
{
    c.a = static_cast<uint8_t>(std::lround(c.a * std::clamp(p, 0.f, 1.f)));
    return c;
}

float Scene::animate(const std::string& id, float value, int ms)
{
    auto& t = tweens.try_emplace(id, Tween{value, value}).first->second;
    auto elapsed = now - t.began;
    float p = t.duration.count() ? std::clamp(float(elapsed.count()) / t.duration.count(), 0.f, 1.f) : 1;
    float current = std::lerp(t.from, t.to, p * p * (3 - 2 * p));
    if (value != t.to) t = {current, value, now, Ms{ms}};
    if (reduced() || !ms) { t = {value, value}; current = value; }
    if (current != value) moving = true;
    return current;
}
void Scene::box(Rect r, Color c, float radius)
{
    marks.push_back({Kind::Box, r, c, radius});
}
void Scene::text(Rect r, std::string label, Color c, float size, int style)
{
    marks.push_back({Kind::Label, r, c, size, std::move(label), style});
}
void Scene::icon(Rect r, int glyph, Color c, float size)
{
    marks.push_back({Kind::Icon, r, c, size, {}, glyph});
}
void Scene::target(Rect r, const std::string& id)
{
    if (id.empty()) return;
    if (focus == id) marks.push_back({Kind::Outline, r, {60, 125, 255}, 8});
    targets.push_back({r, id});
}
std::string Scene::hit(Vec2 p) const
{
    if (panelOnly) {
        if (inCollapseZone(playerInput, p)) return "collapse";
        if (playerInput.tabs) {
            if (const auto* tab = tabAt(*playerInput.tabs, p)) {
                if (tab->id == "#panel/search") return "collapse";
                if (tab->id == "#panel/theme") return "islandTheme";
                if (tab->id == kHideTab) return "previewHide";
                return "previewNoAction";
            }
        }
        if (auto hit = hitTest(playerInput, p)) {
            const auto& id = hit->action.actionId;
            if (id == media_action::kPlayPause) return "play";
            if (id == media_action::kPrevious) return "prev";
            if (!id.empty()) return id;
        }
        if (onDisabledControl(playerInput, p)) return "previewNoAction";
    }
    for (auto i = targets.rbegin(); i != targets.rend(); ++i)
        if (i->rect.contains(p)) return i->action;
    return {};
}

float Scene::playerFraction(std::string_view action, float x) const
{
    for (const auto& item : playerInput.elements)
        if (const auto* bar = std::get_if<Progress>(&item.item); bar && seekAction(*bar) == action)
            return seekFraction(item, x);
    return 0;
}
std::array<std::span<const Mark>, 2> Scene::pixelsFor(Part part) const
{
    auto range = std::span<const Mark>{marks};
    const auto& group = slice(part);
    const auto& band = slice(Part::Playback);
    if (part == Part::Preview && band.last > band.first)
        return {range.subspan(group.first, band.first - group.first), range.subspan(band.last, group.last - band.last)};
    return {range.subspan(group.first, group.last - group.first), std::span<const Mark>{}};
}

bool Scene::needsFrames() const
{
    const auto& strip = slice(Part::Playback);
    float y = strip.frame.y + strip.offset;
    bool visible = strip.frame.width > 0 && y < (panelOnly ? preview.height : slice(Part::Sidebar).frame.height) && y + strip.frame.height > 0;
    return moving || (playing && visible && !reduced() && (panelOnly || state.wave || !open));
}

void Scene::scrollTo(float y)
{
    scroll = std::clamp(y, 0.f, limit);
    scrolling = {};
}

bool Scene::scrollFrame(Ms time)
{
    if (!scrolling.duration.count()) return false;
    if (time >= scrolling.began + scrolling.duration || tokens().reducedMotion) {
        scrollTo(scrolling.to);
        return false;
    }
    float left = 1 - std::clamp(float((time - scrolling.began).count()) / scrolling.duration.count(), 0.f, 1.f);
    scroll = std::lerp(scrolling.to, scrolling.from, left * left * left);
    return true;
}

void Scene::wheel(float delta, Ms time)
{
    if (state.confirm || !delta) return;
    bool active = scrollFrame(time);
    float target = std::clamp((active ? scrolling.to : scroll) + delta, 0.f, limit);
    if (active && target == scrolling.to) return;
    if (target == scroll || tokens().reducedMotion || tokens().scrollDuration <= Ms{0}) return scrollTo(target);
    scrolling = {scroll, target, time, tokens().scrollDuration};
}

void Scene::navigate(int index)
{
    searching = false;
    if (index == page && query.empty()) return;

    const bool keepPlayer = preview.width > 0 && playerPage(index) && query.empty();
    constexpr Ms duration{185};
    tweens["arrival"] = {10, 0, now, duration};
    if (!keepPlayer) {
        open = true;
        from = to = {};
        tweens["playerArrival"] = tweens["arrival"];
    }
    else if (scroll > 0) {
        // Return from the visible position, even halfway through a wheel scroll.
        tweens["playerArrival"] = {slice(Part::Preview).offset, 0, now, duration};
    }
    // Otherwise leave even an in-flight entrance or morph on its original clock.
    page = index;
    scrollTo(0);
    query.clear();
    hover.clear();
    focus.clear();
}
void Scene::layout(Vec2 size, Ms time)
{
    now = time;
    moving = scrollFrame(time);
    slices = {};
    marks.clear();
    targets.clear();
    slider = seek = preview = thumb = playback = {};
    firstPlayback = lastPlayback = 0;
    const auto& s = state;
    float light = animate("window", s.light, 235);
    auto tone = [light](Color day, Color night) { return mix(night, day, light); };
    Color paper = tone({255, 255, 255}, {21, 24, 32}), side = tone({245, 247, 251}, {29, 34, 45});
    Color row = tone({244, 246, 250}, {42, 49, 65}), ink = tone({21, 33, 56}, {245, 248, 255});
    Color sub = tone({96, 111, 135}, {183, 199, 224}), edge = tone({223, 229, 240}, {64, 74, 96});
    Color active = tone({230, 237, 255}, {48, 68, 114}), accent = tone({49, 96, 248}, {150, 184, 255});
    Color blue{49, 99, 249}, white{};
    const float h = size.y, bar = size.x < 740 ? 166.f : 191.f;
    const float x = bar + 29, w = size.x - x - 36, end = x + w;
    background = paper;
    box({0, 0, bar, h}, side);
    box({bar, 0, 1, h}, edge);
    box({17, 30, 36, 20}, blue, 10);
    box({22, 35, 10, 10}, white, 5);
    for (int j = 0; j < 3; j++) box({36 + 4.f * j, j == 1 ? 35.f : 37.f, 2, j == 1 ? 10.f : 6.f}, white, 1);
    text({65, 20, bar - 66, 40}, "Cup Island", ink, 16, 1);
    Rect search{8, 74, bar - 22, 36};
    box(search, paper, 9);
    marks.push_back({Kind::Outline, search, searching ? accent : edge, 9});
    icon({9, 74, 33, 36}, 0xe721, sub, 13);
    text({41, 74, bar - 78, 36}, query.empty() && !searching ? "Find a setting" : query + (searching ? "│" : ""), query.empty() ? sub : ink, 13);
    target(search, "search");
    if (!query.empty()) {
        icon({bar - 44, 74, 30, 36}, 0xe711, sub, 12);
        target({bar - 44, 74, 30, 36}, "clear");
    }
    auto navY = [](int i) { return 127.f + 44 * i + (i >= 4 ? 26 : 0); };
    if (query.empty()) box({7, animate("nav", navY(page)), bar - 20, 41}, active, 11);
    for (int i = 0; i < 6; i++) {
        float y = navY(i);
        std::string id = "page:" + std::to_string(i);
        Rect r{7, y, bar - 20, 41};
        bool on = page == i && query.empty();
        Color fg = on ? accent : sub;
        if (!on) box(r, alpha(active, animate("nav" + id, hover == id, 125) * .58f), 11);
        icon({9, y, 39, 41}, icons[i], fg);
        text({51, y, bar - 66, 41}, pages[i], fg, 14, on ? 1 : 0);
        if (std::any_of(s.notices.begin(), s.notices.end(), [i](const SettingNotice& n) { return n.page == i; })) {
            float d = tokens().badgeSize;
            box({bar - 33, y + (r.height - d) / 2, d, d}, tokens().badgeColor, d / 2);
        }
        if (i == 5 && !s.offer.empty()) box({bar - 33, y + 17, 7, 7}, accent, 4);
        target(r, id);
    }
    box({16, 314, bar - 37, 1}, edge);
    text({14, h - 55, bar - 75, 36}, s.version, sub, 12);
    Rect mode{bar - 56, h - 55, 36, 36};
    box(mode, hover == "window" ? active : paper, 10);
    marks.push_back({Kind::Outline, mode, edge, 10});
    icon(mode, s.systemTheme ? 0xe7f4 : s.light ? 0xe706 : 0xe708, ink, 17);
    target(mode, "window");

    slice(Part::Sidebar) = {{0, 0, bar + 1, h}, 0, marks.size()};
    const auto content = marks.size(), pageTargets = targets.size();
    float y = 19;
    text({x, y, w, 36}, query.empty() ? pages[page] : "Search results", ink, 24, 1);
    y += 49;
    auto markTitle = [&](const std::string& key) {
        if (key.empty()) return;
        for (const auto& n : s.notices) {
            if (n.page != page || n.row != key) continue;
            marks.back().kind = n.nested ? Kind::DottedLabel : Kind::NewLabel;
            if (!n.nested) break; // one tag even when several announcements share this row
        }
    };
    auto heading = [&](std::string title, const std::string& key = "") {
        text({x, y, w, 22}, std::move(title), ink, 15, 1);
        markTitle(key);
        y += 30;
    };
    auto item = [&](int glyph, std::string title, std::string detail, float space = 0.f, const std::string& key = "") {
        box({x, y, w, 55}, row, 13);
        box({x + 13, y + 10, 35, 35}, paper, 10);
        icon({x + 13, y + 10, 35, 35}, glyph, accent);
        text({x + 60, y + (detail.empty() ? 0 : 6), w - 78 - space, detail.empty() ? 55.f : 21.f}, title, ink, 14, 1);
        markTitle(key);
        if (!detail.empty()) text({x + 60, y + 26, w - 78 - space, 20}, detail, sub, 13);
        y += 60;
    };
    auto button = [&](std::string label, std::string id, float width, bool primary = false) {
        Rect r{end - width - 14, y - 48, width, 31};
        float a = animate("button" + id, pressed == id ? 1.f : hover == id ? .65f : 0.f, 110);
        box(r, primary ? mix(blue, {21, 65, 185}, a) : mix(paper, active, a), 8);
        text(r, label, id.empty() ? sub : primary ? white : ink, 13, 3);
        target(r, id);
    };
    auto toggle = [&](int glyph, std::string title, std::string detail, std::string key, bool on) {
        item(glyph, title, detail, 56, key);
        float t = animate(key, on);
        box({end - 55, y - 44, 40, 24}, mix(sub, blue, t), 12);
        box({end - 52 + 16 * t, y - 41, 18, 18}, white, 9);
        target({x, y - 60, w, 55}, key + (on ? ":0" : ":1"));
    };
    auto segment = [&](int glyph, std::string title, std::string detail, std::string key, int selected, std::vector<std::string> labels) {
        float width = labels.size() == 2 ? 60.f : 67.f, left = end - 14 - width * labels.size();
        item(glyph, title, detail, end - left, key);
        box({left - 3, y - 50, width * labels.size() + 6, 35}, mix(edge, row, .48f), 9);
        box({left + width * animate(key, float(selected)), y - 47, width, 29}, paper, 7);
        for (size_t i = 0; i < labels.size(); i++) {
            Rect r{left + i * width, y - 47, width, 29};
            text(r, labels[i], int(i) == selected ? ink : sub, 13, 2);
            target(r, key + ":" + std::to_string(i));
        }
    };

    if (!query.empty()) {
        int found = 0;
        for (int i = 0; i < 6; i++)
            if (lower(std::string(pages[i]) + " " + terms[i]).find(lower(query)) != std::string::npos) {
                item(icons[i], pages[i], terms[i]);
                target({x, y - 60, w, 55}, "page:" + std::to_string(i));
                found++;
            }
        if (!found) text({x, y, w, 38}, "No matching settings", sub);
    }
    else if (page == 0) {
        heading("Island style", "style");
        const char* styles[] = {"Notch", "Floating", "Hybrid"};
        const char* details[] = {"Always attached", "Always floating", "Floats when expanded"};
        for (int i = 0; i < 3; i++) {
            std::string id = "style:" + std::to_string(i);
            float a = animate("mini" + id, hover == id || focus == id || (pressed == "gap" && s.style == i), 260), cw = (w - 24) / 3,
                  left = x + (cw + 12) * i;
            Rect r{left, y, cw, 166};
            box(r, row, 13);
            marks.push_back({Kind::Picture, {left + 5, y + 5, cw - 10, 96}, white, 10, {}, 306});
            float width = std::lerp(65.f, cw - 46, a), f = i == 0 ? 0.f : i == 1 ? 1.f : a;
            marks.push_back({Kind::Lens,
                             {left + (cw - width) / 2, y + 5 + float(s.gap) * .68f * f, width, 16 + 47 * a},
                             {8, 12, 21},
                             6 + 5 * a,
                             {},
                             0,
                             4 * (1 - f)});
            text({left + 12, y + 103, cw - 46, 28}, styles[i], ink, 14, 1);
            text({left + 12, y + 129, cw - 16, 24}, details[i], sub, 12);
            if (s.style == i) {
                marks.push_back({Kind::Outline, r, accent, 13, {}, 2});
                icon({left + cw - 36, y + 103, 28, 28}, 0xe73e, accent, 15);
            }
            target(r, id);
        }
        y += 185;
        heading("Position & layout");
        if (s.style) {
            item(0xe74a, "Floating offset", s.style == 2 ? "Gap above the expanded card" : "Gap from the top of the screen", 210);
            slider = {end - 201, y - 45, 135, 25};
            float value = float(s.gap - kMinOffset) / (kMaxOffset - kMinOffset);
            box({slider.x, slider.y + 11, 135, 4}, edge, 2);
            box({slider.x, slider.y + 11, 135 * value, 4}, blue, 2);
            box({slider.x + 135 * value - 7, slider.y + 6, 14, 14}, blue, 7);
            text({end - 62, y - 45, 55, 25}, std::to_string(s.gap) + " px", ink, 13, 2);
            target({slider.x - 9, slider.y, 153, 25}, "gap");
        }
        item(0xe739, "Island position", "Move the island back to the middle", 140);
        button("Centre island", "center", 118);
        y += 12;
        heading("Visibility");
        toggle(0xe890, "Hide when idle", "Show a thin line when there are no activities", "idle", s.idle);
        item(0xe765, "Hide shortcut", "Toggle hiding from anywhere", 150);
        button(s.keys.size() > 3 ? s.keys[3] : "Set shortcut", "hidekeys", 141);
    }
    else if (playerPage(page)) {
        preview = {x, y, w, std::min(w * 9 / 16, 325.f)};
        y += preview.height + 12;
        if (page == 1) {
            heading("Island colours");
            int i = 0;
            bool pale = false;
            for (const Theme& theme : tokens().themes) {
                float cell = w / 7, cx = x + (i % 7 + .5f) * cell, cy = y + (i / 7) * 57;
                std::string id = "theme:" + theme.name;
                bool on = s.themeName == theme.name;
                if (on) pale = theme.light;
                float a = animate(id, on, 156);
                box({cx - 27, cy, 54, 23}, theme.island, 12);
                if (theme.light) marks.push_back({Kind::Outline, {cx - 27, cy, 54, 23}, edge, 12});
                box({cx - 12, cy + 9, 24, 4}, theme.accent, 2);
                if (a > 0) marks.push_back({Kind::Outline, {cx - 31, cy - 3, 62, 29}, alpha(accent, a), 15, {}, 2});
                text({cx - cell / 2, cy + 25, cell, 22}, theme.name, on ? accent : sub, 12, on ? 3 : 2);
                target({cx - cell / 2, cy - 4, cell, 54}, id);
                ++i;
            }
            y += 57 * ((i + 6) / 7) + 5;
            heading("Island layout");
            segment(0xe8a1, "Tab row", "Pages, search and settings", "tabs", s.tabs, {"Top", "Bottom"});
            if (s.glassMax) {
                std::vector<std::string> labels{"Off", "Frosted", "Liquid"};
                labels.resize(s.glassMax + 1);
                segment(0xe81e, "Glass effect",
                        pale           ? "Light colours stay solid"
                        : s.glass == 2 ? "Uses more GPU and battery"
                                       : "Available only with dark themes",
                        "glass", s.glass, labels);
                if (s.glass) segment(0xe890, "Transparency", "", "opacity", s.opacity, {"Low", "Medium", "High"});
            }
        }
        else {
            heading("Playback");
            toggle(0xe9d9, "Music wave", "Animate the progress bar on the music card", "wave", s.wave);
            y += 12;
            heading("Album colours");
            toggle(0xe790, "Colours from music", "Match the island to the cover", "cover", s.cover);
            if (s.cover) toggle(0xe8d6, "Use on the pill", "Match the cover when collapsed", "compact", s.compact);
            segment(0xe72c, "Colour fade", "When the cover changes", "fade", s.fade, {"Slow", "Medium", "Fast"});
        }
    }
    else if (page == 3) {
        heading("Global shortcuts");
        const char* names[] = {"Open the island", "Open the activity", "Search apps and files", "Toggle island hiding"};
        int glyphs[] = {0xe7f4, 0xe8d6, 0xe721, 0xe890};
        for (int i = 0; i < 4 && i < int(s.keys.size()); i++) {
            bool recording = s.record == i;
            item(glyphs[i], names[i], recording ? "Press Esc to cancel." : "", 195);
            button(recording ? "Press a key combination…" : s.keys[i], "edit:" + std::to_string(i), 180, recording);
        }
        y += 47;
        text({x, y - 52, w - 176, 34}, s.note, sub, 13);
        button(s.undo ? "Undo" : "Restore defaults", s.undo ? "undokeys" : s.keys == s.defaults ? "" : "resetkeys", 142);
        heading("On the island");
        const char* help[] = {"Move between items", "Next or previous item", "First or last item", "Next tab", "Previous tab"};
        const char* chords[] = {"Arrows", "Tab / Shift + Tab", "Home / End", "Ctrl + Tab", "Ctrl + Shift + Tab"};
        for (int i = 0; i < 5; i++) {
            item(0xe765, help[i], "", 165);
            text({end - 185, y - 60, 175, 55}, chords[i], sub, 13, 2);
        }
    }
    else if (page == 4) {
        heading("Startup");
        toggle(0xe7f4, "Start with Windows", "Launch Cup Island when you sign in", "start", s.start);
        y += 12;
        heading("Support");
        item(0xe8c8, "Diagnostic logs", "Copy the latest logs to the clipboard", 130);
        button("Copy logs", "logs", 112);
    }
    else {
        heading("Cup Island");
        item(0xe72c, "Cup Island " + s.version, s.status, 175);
        if (s.canCheck) button(s.checking ? "Checking…" : "Check for updates", s.checking ? "" : "check", 154, true);
        if (!s.offer.empty()) {
            item(0xe896, "Version " + s.offer,
                 s.installing         ? "Installing…"
                 : !s.problem.empty() ? s.problem
                 : s.mandatory        ? "Required at the next start"
                                      : "Available to install",
                 180);
            if (!s.installing) button(s.problem.empty() ? "Update and restart" : "Try again", "install", 163);
            if (s.download) {
                item(0xe896, "Download installer", "Run the installer manually", 130);
                button("Download", "download", 115);
            }
            if (s.notes) {
                item(0xe8a5, "What’s new", "Release notes on GitHub", 140);
                button("View release", "notes", 123);
            }
        }
        item(0xe81c, "Release history", "View past versions on GitHub", 130);
        button("All releases", "releases", 115);
    }
    limit = std::max(0.f, y + 22 - h);
    if (scroll > limit || scrolling.to > limit) scrollTo(std::min(scroll, limit));
    // Only the new heading and controls enter again. During a return from
    // scroll, keep them alongside the player so they cannot slide over it.
    const float playerArrival = preview.width > 0 ? animate("playerArrival", 0) : 0.f;
    const float offset = animate("arrival", 0) + std::min(0.f, playerArrival) - scroll;
    slice(Part::Content) = {{bar + 1, 0, size.x - bar - 1, h + limit}, content, marks.size(), offset};
    for (auto i = pageTargets; i < targets.size(); ++i) targets[i].rect.y += offset;

    if (preview.width > 0) {
        // A hover in the sidebar must not pull playback into a full page redraw.
        const bool otherMotion = moving;
        moving = false;
        auto first = marks.size(), beforePlayer = targets.size();
        target(preview, "collapse");
        hero(preview);
        const float playerOffset = playerArrival - scroll;
        slice(Part::Preview) = {preview, first, marks.size(), playerOffset};
        if (!playing || moving || s.confirm) playback = {};
        if (playback.width > 0) slice(Part::Playback) = {playback, firstPlayback, lastPlayback, playerOffset};
        for (auto i = beforePlayer; i < targets.size(); ++i) targets[i].rect.y += playerOffset;
        moving |= otherMotion;
        // Keep keyboard traversal in visual order.
        std::rotate(targets.begin() + pageTargets, targets.begin() + beforePlayer, targets.end());
    }
    if (limit > 0) {
        thumb = {size.x - 7, 5 + scroll * (h - 10) / (h + limit), 4, (h - 10) * h / (h + limit)};
        Rect barPixels{thumb.x, 0, thumb.width, thumb.height};
        box(barPixels, alpha(sub, .36f), 2);
        slice(Part::Thumb) = {barPixels, marks.size() - 1, marks.size(), thumb.y};
        targets.push_back({{size.x - 14, thumb.y, 14, thumb.height}, "scroll"});
    }
    auto overlay = marks.size();
    if (now < toastUntil) {
        box({x + w / 2 - 124, h - 62, 248, 42}, ink, 13);
        text({x + w / 2 - 124, h - 62, 248, 42}, toast, paper, 14, 3);
    }
    if (s.confirm) {
        targets.clear();
        box({0, 0, size.x, h}, {0, 0, 0, 110});
        float left = size.x / 2 - 202, top = h / 2 - 116;
        box({left, top, 404, 232}, paper, 18);
        text({left + 25, top + 16, 350, 41}, "Turn on liquid glass?", ink, 21, 1);
        text({left + 25, top + 59, 354, 94},
             "This experimental effect uses more GPU and battery while the screen changes. It also hides the island from screenshots and "
             "recordings.",
             sub, 15, 4);
        for (int i = 0; i < 2; i++) {
            Rect r{left + 25 + 182 * i, top + 169, 172, 40};
            box(r, i ? blue : row, 10);
            text(r, i ? "Turn on" : "Cancel", i ? white : ink, 14, 3);
            target(r, i ? "confirm" : "cancel");
        }
    }
    if (overlay < marks.size()) slice(Part::Overlay) = {{0, 0, size.x, h}, overlay, marks.size()};
}
} // namespace cup::settings
