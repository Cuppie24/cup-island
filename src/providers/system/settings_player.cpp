#include "providers/system/settings_scene.h"

#include "core/easing.h"
#include "core/item_metrics.h"
#include "core/liquid_glass.h"
#include "core/waveform.h"
#include "providers/media/now_playing.h"

#include <algorithm>
#include <cmath>

namespace cup::settings {
namespace {
namespace action = media_action;
std::string previewAction(const Button& b)
{
    if (!b.enabled) return {};
    if (b.actionId == action::kPlayPause) return "play";
    if (b.actionId == action::kPrevious) return "prev";
    return b.actionId;
}
float barHeight(std::size_t i, Ms now, float width, float height, bool playing)
{
    if (!playing || tokens().reducedMotion) return width;
    Ms period = waveformPeriod(i, tokens());
    float phase = float((now % period).count()) / period.count();
    return std::lerp(width, waveformPeak(i, height, width), cubicBezierEase(kWaveBreath, 1 - std::abs(2 * phase - 1)));
}
} // namespace

NowPlaying Scene::sampleMedia() const
{
    return {.title = track ? "The Entertainer" : "House of the Rising Sun",
            .artist = track ? "Scott Joplin" : "HoliznaCC0",
            .source = track ? "Frog Legs · Ragtime Era Favorites" : "Free Music Archive",
            .timeline = {.position = Ms{int(position * 1000)}, .duration = Ms{int(duration * 1000)}, .playing = playing},
            .canSeek = true,
            .canShuffle = true,
            .shuffle = shuffle,
            .canRepeat = true,
            .repeat = repeat ? Repeat::One : Repeat::Off,
            .lyricsOn = false,
            .lyricsMissing = true,
            .volume = .45f,
            .muted = muted};
}

// The same content, row layout and tab slots as the desktop player. No
// registered providers or global token swaps are needed for the preview.
void Scene::prepareMusic()
{
    const auto& t = tokens();
    const bool pale = std::any_of(t.themes.begin(), t.themes.end(), [&](const Theme& theme) {
        return theme.name == state.themeName && theme.light;
    });
    int key = 128 * session + track + 2 * playing + 4 * muted + 8 * shuffle + 16 * repeat + 32 * pale + 64 * state.wave;
    if (layoutKey == key && music[1].size.x == t.expandedSize.x) return;
    IslandState island;
    if (session) {
        auto content = state.live ? nowPlayingContent(*state.live) : nowPlayingContent(sampleMedia());
        liveTint = content.tint;
        island = reduce({}, ActivityStarted{{.id = "music", .content = std::move(content)}}, Ms{});
    }
    island.musicWave = state.wave;
    island.panels = {{.id = "music", .content = nothingPlayingContent(), .icon = Glyph::Music},
                     {.id = "timer", .content = {.expandedCenter = {row({Icon{Glyph::Timer}})}}, .icon = Glyph::Timer},
                     {.id = "tasks", .content = {.expandedCenter = {row({Icon{Glyph::Tasks}})}}, .icon = Glyph::Tasks},
                     {.id = "search", .rowButton = Glyph::Search, .rowSpot = Panel::RowSpot::LeftCorner},
                     {.id = "theme", .rowButton = pale ? Glyph::Moon : Glyph::Sun, .rowSpot = Panel::RowSpot::BesideCorner},
                     {.id = "gear", .rowButton = Glyph::Settings}};
    if (session) music[0] = cup::layout(island, Ms{});
    island = reduce(island, CardOpened{"music"}, Ms{});
    music[1] = cup::layout(island, Ms{});
    island.tabsOnTop = false;
    music[2] = cup::layout(island, Ms{});
    mediaScale = music[1].size.x / 480;
    layoutKey = key;
}

void Scene::drawPlayer(Vec2 centre, float k, Color title, Color fill, Color accent, float shine, float reveal)
{
    auto& player = music[open ? 1 : 0];
    const auto& t = tokens();
    // Keep the selector and the card on one clock, even during a collapse.
    float tabs = animate("tabs", float(state.tabs));
    auto placed = [&](Rect b) { return Rect{centre.x + (b.x - player.size.x / 2) * k, centre.y + b.y * k, b.width * k, b.height * k}; };
    auto fg = alpha(title, reveal);
    Rect elapsed{}, remaining{};
    for (const auto& e : player.elements) {
        Rect r = placed(e.frame), hitBox = placed(e.hitFrame);
        if (open && tabs > 0) {
            const auto& bottom = music[2].elements;
            auto it = std::find_if(bottom.begin(), bottom.end(), [&](const Placed& p) { return p.key == e.key; });
            if (it != bottom.end()) {
                r.y = std::lerp(r.y, placed(it->frame).y, tabs);
                hitBox.y = std::lerp(hitBox.y, placed(it->hitFrame).y, tabs);
            }
        }
        if (const auto* b = std::get_if<Button>(&e.item)) {
            auto id = previewAction(*b);
            bool lit = b->on.value_or(false) || (id == "mute" && (state.live ? state.live->muted : muted));
            bool hot = !id.empty() && hover == id;
            float radius = e.cornerRadius * k;
            if (b->primary || lit || hot) box(r, b->primary ? fg : alpha(accent, (lit ? .25f : .14f) * reveal), radius);
            if (shine > 0 && !b->primary && buttonShines(*b, lit || hot))
                marks.push_back({Kind::Shine, r, alpha(fg, t.glassLiquidShineOpacity * shine), radius});
            float font = b->primary ? primaryGlyphOf(*b) : b->large ? t.largeButtonGlyphSize : t.buttonGlyphSize;
            Color ink = b->primary ? alpha(fill, reveal) : alpha(fg, !b->enabled ? .32f : lit ? .96f : .76f);
            marks.push_back({Kind::CardGlyph, r, ink, font * k, {}, int(b->glyph), b->primary ? 1.f : 0.f});
            if (!state.live && reveal > .5f) target(hitBox, id);
        }
        else if (const auto* g = std::get_if<Icon>(&e.item)) {
            bool selected = g->glyph == Glyph::Music && e.key.starts_with("tab/");
            float d = t.tabHeight * k;
            Rect slot{r.x + (r.width - d) / 2, r.y + (r.height - d) / 2, d, d};
            if (selected) box(slot, alpha(accent, .24f * reveal), d / 2);
            marks.push_back({Kind::CardGlyph, r, alpha(fg, selected ? 1.f : .7f), t.iconSize * k, {}, int(g->glyph)});
            if (g->glyph == Glyph::Moon || g->glyph == Glyph::Sun) target(slot, panelOnly ? "islandTheme" : "window");
        }
        else if (std::holds_alternative<Image>(e.item)) {
            if (state.live && !state.live->art)
                marks.push_back({Kind::CardGlyph, r, fg, t.iconSize * k, {}, int(Glyph::Music)});
            else
                marks.push_back({Kind::Picture, r, alpha({}, reveal), e.cornerRadius * k, {}, state.live ? 0 : 307 + track,
                                 0, state.live ? state.live->art : nullptr});
        }
        else if (const auto* label = std::get_if<Text>(&e.item)) {
            if (session && (e.ticking || e.key.starts_with("expandedBottom/bar/"))) {
                if (r.x < centre.x) elapsed = r;
                else remaining = r;
                continue;
            }
            auto ink = alpha(fg, (label->style == TextStyle::CardTitle || label->style == TextStyle::Title || e.key == "clock") ? 1.f : label->style == TextStyle::Caption ? .6f : .75f);
            marks.push_back({Kind::CardText, r, ink, k, label->value, int(label->style), label->centred ? 1.f : 0.f});
        }
        else if (auto* bar = std::get_if<Progress>(&e.item); bar && e.key.starts_with("expandedBottom/bar/")) {
            seek = r;
            if (!state.live && reveal > .5f) target(hitBox, "seek");
        }
        else if (std::holds_alternative<Waveform>(e.item)) {
            playback = r;
            firstPlayback = marks.size();
            float width = t.waveformBarWidth * k, step = (t.waveformBarWidth + t.waveformBarGap) * k;
            int count = std::max(1, int(t.waveformBarCount));
            float left = r.x + (r.width - (count - 1) * step - width) / 2;
            for (int i = 0; i < count; i++) {
                float h = barHeight(i, now, width, r.height, playing && !reduced());
                box({left + i * step, r.y + (r.height - h) / 2, width, h}, alpha(accent, reveal), width / 2);
            }
            lastPlayback = marks.size();
        }
    }
    if (!open || seek.width <= 0) return;
    float h = t.progressHeight * k, mid = seek.y + seek.height / 2;
    playback = {elapsed.x - 3, mid - 14 * mediaScale * k, remaining.x + remaining.width - elapsed.x + 6, 28 * mediaScale * k};
    firstPlayback = marks.size();
    text(elapsed, "", alpha(fg, .65f), fontSize(TextStyle::Caption) * k, 2);
    text(remaining, "", alpha(fg, .65f), fontSize(TextStyle::Caption) * k, 2);
    box({seek.x, mid - h / 2, seek.width, h}, alpha(accent, .28f * reveal), h / 2);
    float wave = animate("musicWave", state.wave && playing && !reduced(), int(t.progressWaveSettle.count()));
    marks.push_back({Kind::Wave, {seek.x, mid - h / 2, 0, h}, alpha(accent, reveal), k, {}, 0, wave});
    float pin = t.progressPinHeight * k;
    box({seek.x, mid - pin / 2, t.progressPinWidth * k, pin}, alpha(accent, reveal), h / 2);
    lastPlayback = marks.size();
    updatePlayback(now);
}

// During ordinary playback all other marks, hit regions and labels stay put.
void Scene::updatePlayback(Ms time)
{
    if (playback.width <= 0) return;
    now = time;
    if (open) {
        const auto elapsed = state.live ? state.live->timeline.positionAt(time) : Ms{int(position * 1000)};
        const auto total = state.live ? state.live->timeline.duration : Ms{int(duration * 1000)};
        if (state.live) position = elapsed.count() / 1000.f;
        marks[firstPlayback].text = formatDuration(elapsed);
        marks[firstPlayback + 1].text = "-" + formatDuration(total - elapsed);
        auto& wave = marks[firstPlayback + 3];
        wave.rect.width = seek.width * std::clamp(position / duration, 0.f, 1.f);
        wave.style = wave.value > 0 ? int((time % std::max(Ms{1}, tokens().progressWavePeriod)).count()) : 0;
        auto& pin = marks[firstPlayback + 4].rect;
        pin.x = seek.x + wave.rect.width - pin.width / 2;
    }
    else {
        for (std::size_t i = firstPlayback; i < lastPlayback; i++) {
            auto& r = marks[i].rect;
            r.height = barHeight(i - firstPlayback, now, r.width, playback.height, playing && !reduced());
            r.y = playback.y + (playback.height - r.height) / 2;
        }
    }
}
} // namespace cup::settings
