#include "providers/system/settings_scene.h"
#include "core/easing.h"
#include "core/hit_test.h"
#include "core/tabs.h"
#include "providers/system/settings_window.h"

#include <algorithm>
#include <cmath>

namespace cup::settings {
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

float Scene::animate(const std::string& id, float value, int ms, std::optional<Bezier> curve)
{
    auto& t = tweens.try_emplace(id, Tween{value, value}).first->second;
    auto elapsed = now - t.began;
    float p = t.duration.count() ? std::clamp(float(elapsed.count()) / t.duration.count(), 0.f, 1.f) : 1;
    float current = std::lerp(t.from, t.to, curve ? cubicBezierEase(*curve, p) : p * p * (3 - 2 * p));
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
void Scene::target(Rect r, const std::string& id)
{
    if (!id.empty()) targets.push_back({r, id});
}
std::string Scene::hit(Vec2 p) const
{
    if (inCollapseZone(playerInput, p)) return "collapse";
    if (playerInput.tabs) {
        if (const auto* tab = tabAt(*playerInput.tabs, p)) {
            if (tab->id == "#panel/theme") return "islandTheme";
            if (tab->id == kHideTab) return "previewHide";
            return "previewNoAction";
        }
    }
    if (auto hit = hitTest(playerInput, p)) {
        if (state.live) return "previewNoAction";
        const auto& id = hit->action.actionId;
        if (id == media_action::kPlayPause) return "play";
        if (id == media_action::kPrevious) return "prev";
        if (!id.empty()) return id;
    }
    if (onDisabledControl(playerInput, p)) return "previewNoAction";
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
    const auto& strip = slice(Part::Playback).frame;
    return moving || (playing && !reduced() && strip.width > 0 && strip.y < preview.height && strip.y + strip.height > 0);
}
} // namespace cup::settings
