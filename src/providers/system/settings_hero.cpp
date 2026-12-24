#include "providers/system/settings_scene.h"
#include "providers/system/settings_window.h"
#include "core/cover_palette.h"
#include "core/liquid_glass.h"
#include "core/tokens_json.h"

#include <algorithm>
#include <cmath>

namespace cup::settings {
namespace {
Color pick(const std::vector<ThemeColor>& colors, const char* name, Color fallback)
{
    for (const auto& value : colors)
        if (value.token == name) return value.color;
    return fallback;
}
} // namespace

void Scene::expand(bool expanded)
{
    if (open == expanded) return;
    open = expanded;
    // A timer can fire before layout. The pill's waveform and the card's
    // timeline have different marks, so neither can reuse the other's strip.
    playback = {};
    slice(Part::Playback) = {};
    moving = true;
}

void Scene::hero(Rect r)
{
    const auto& t = tokens();
    const auto& s = state;
    const bool floating = s.style == 1 || (s.style == 2 && open);
    prepareMusic();
    const auto& player = visiblePlayer();
    // WinUI works in DIPs, whereas the island layout already uses screen pixels.
    const float gap = t.floatingGap * s.gap / kDefaultOffset;
    const float k = panelScale;
    previewScale = k;
    Rect goal{-player.size.x / 2, player.handle ? player.offset.y : floating ? gap : 0, player.size.x, player.size.y};
    if (to.width == 0 || reduced()) {
        from = to = goal;
        motion.duration = Ms{0};
        revealDelay = Ms{0};
    }
    if (goal != to) {
        from = morphRect(from, to, motion, now - started);
        cup::Scene was, next;
        was.mode = to.width == music[1].size.x ? Mode::Expanded : Mode::Compact;
        next.mode = player.mode;
        was.handle = to.height <= t.handleHoverSize.y;
        next.handle = player.handle;
        was.size = {from.width, from.height};
        next.size = player.size;
        was.offset = {from.x, from.y};
        next.offset = {goal.x, goal.y};
        was.floating = to.y > 0;
        // The style animation winds up in the opposite direction. If an
        // expansion is interrupted, that movement can erase the whole clock.
        // Use the normal resize spring until the two sizes actually match.
        was.floatingDesktop = was.size == next.size ? was.floating : floating;
        next.floating = next.floatingDesktop = floating;
        auto transition = sceneMotion(was, next, {}, t);
        motion = transition.morph;
        revealDelay = transition.reveal;
        to = goal;
        started = now;
    }
    Rect bounds = morphRect(from, to, motion, now - started);
    if (now - started < motion.duration) moving = true;
    float cx = r.x + r.width / 2;
    float top = r.y + bounds.y * k;
    float ear = std::clamp(1 - bounds.y / std::max(gap, 1.f), 0.f, 1.f) * t.flareRadius * k;
    if (player.handle || (floating && !s.gap)) ear = 0;
    Rect body{cx + bounds.x * k, top, bounds.width * k, bounds.height * k};
    float radius = std::min(t.maxCornerRadius, bounds.height / 2) * k;

    Color fill{0, 0, 0}, title{}, accent{}, glow{0, 0, 0, 0}, edge{0, 0, 0, 0};
    bool light = false;
    for (const auto& theme : t.themes)
        if (theme.name == s.themeName) {
            fill = theme.island;
            accent = theme.accent;
            light = theme.light;
            title = pick(theme.colors, "titleTextColor", light ? Color{25, 32, 45} : Color{});
            break;
        }
    const bool cover = playing && session && s.cover && (open || s.compact) && tints[track];
    if (cover) {
        std::string key = s.themeName + std::to_string(track) + (open ? "card" : "pill");
        if (key != palette) {
            palette = key;
            Tokens themed = withTheme(t, s.themeName);
            themed.islandColor = fill;
            themed.islandGlowColor = themed.islandCardGlowColor = themed.islandGlowEdgeColor = {0, 0, 0, 0};
            auto colors = islandCoverColors(*tints[track], themed, Tokens{});
            albumGlow = glowLook(withColors(themed, colors), open);
            base = pick(colors, "islandColor", fill);
            progress = pick(colors, "liveColor", accent);
        }
        fill = base;
        accent = progress;
        glow = albumGlow.color;
        edge = albumGlow.edge;
    }
    const bool albumTransition = open && (cover || albumApplied);
    const Ms fadeFor = changingTheme ? Ms{0} : !albumTransition ? Ms{165} : s.fade == 0 ? t.recolorSlow : s.fade == 2 ? t.recolorFast : t.recolorMedium;
    albumApplied = cover;
    auto fade = [&](std::string id, Color c) {
        auto channel = [&](char name, int value) {
            return static_cast<uint8_t>(std::lround(animate(id + name, float(value), int(fadeFor.count()), t.recolorEase)));
        };
        return Color{channel('r', c.r), channel('g', c.g), channel('b', c.b), channel('a', c.a)};
    };
    fill = fade("base", fill);
    accent = fade("progress", accent);
    title = fade("title", title);
    glow = fade("glow", glow);
    edge = fade("edge", edge);
    int glass = light ? 0 : s.glass == 2 && !open ? 1 : s.glass;
    float tint = s.opacity == 0 ? t.glassDenseOpacity : s.opacity == 1 ? t.glassOpacity : t.glassClearOpacity;
    float opacity = animate("opacityValue", glass ? tint : 1.f, changingTheme ? 0 : 205);
    // Keep the existing backdrop until the opaque theme fill covers it.
    // Dropping the blur first exposes bare wallpaper on the first frame.
    if (!glass && opacity < 1.f && !player.handle) glass = previousGlass;
    else previousGlass = glass;
    // Match Blob's line overlay. During a collapse the destination is a
    // handle immediately, but the current frame can still be a full card.
    if (player.handle) {
        const float relative = std::max(bounds.width / std::max(1.f, t.handleHoverSize.x),
                                        bounds.height / std::max(1.f, t.handleHoverSize.y));
        const float white = std::clamp(3.f - 2.f * relative, 0.f, 1.f);
        fill = mix(fill, Color{}, white);
        opacity = std::lerp(opacity, 1.f, white);
        glow = alpha(glow, 1.f - white);
        if (white == 1.f) glass = 0;
    }
    // The WinUI parent rounds the combined preview once. Both theme layers
    // need opaque corners while one is still visible behind the other.
    const Rect wallpaper{r.x, r.y, std::ceil(r.width / k) * k, std::ceil(r.height / k) * k};
    marks.push_back({Kind::Picture, wallpaper, {}, 0, {}, 306});
    // Overdraw into the wallpaper clip to cover fractional top-edge pixels.
    Rect skin = body;
    if (ear > 0 && bounds.y <= 0) { skin.y -= 1; skin.height += 1; }
    marks.push_back({Kind::Clip, skin, {}, radius, {}, 0, ear});
    marks.push_back({Kind::Lens, skin, alpha(fill, opacity), radius, {}, glass, ear});
    if (glow.a) {
        float gh = std::min(body.height, albumGlow.height * k);
        marks.push_back({Kind::Glow, {body.x, body.y + body.height - gh, body.width, gh}, glow, albumGlow.curve});
    }
    if (edge.a && glass == 1 && !floating && !player.handle)
        marks.push_back({Kind::GlowEdge, skin, edge, radius, {}, 0, ear});
    if (glass == 1) marks.push_back({Kind::Shine, skin, alpha(title, .28f), radius, {}, 0, ear});
    Rect hit = body;
    if (player.handle) { hit.height += 2 * (hit.y - r.y); hit.y = r.y; }
    target(hit, "expand");
    float reveal = motion.duration.count()
                       ? std::clamp(float((now - started - revealDelay).count()) / std::max(1.f, float(t.contentFadeDuration.count())), 0.f, 1.f)
                       : 1;
    if (reveal < 1) moving = true;
    if (reveal > 0) drawPlayer({cx, top}, k, title, fill, accent, glass, reveal);
    themeReveal = islandThemeReveal(body, reveal > .5f && playerInput.tabs ? &*playerInput.tabs : nullptr, {}, ear + 1);
    // The circle clips the whole player layer, including the wallpaper.
    // Leave room for pixel rounding before removing the outgoing layer.
    const auto centre = themeReveal.centre;
    const float dx = std::max(centre.x - r.x, r.x + r.width - centre.x);
    const float dy = std::max(centre.y - r.y, r.y + r.height - centre.y);
    themeReveal.radius = std::max(themeReveal.radius, std::hypot(dx, dy) + 2 * k);
    marks.push_back({Kind::EndClip});
}
} // namespace cup::settings
