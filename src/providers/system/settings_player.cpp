#include "providers/system/settings_scene.h"

#include "core/easing.h"
#include "core/hit_test.h"
#include "core/item_metrics.h"
#include "core/liquid_glass.h"
#include "core/tabs.h"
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
            .volume = volume,
            .muted = muted,
            .volumeOpen = volumeHover.open};
}

// The same content, row layout and tab slots as the desktop player. No
// registered providers, SMTC sessions, desktop state or global token swaps.
void Scene::prepareMusic()
{
    const auto& t = tokens();
    int key = 128 * session + track + 2 * playing + 4 * muted + 8 * shuffle + 16 * repeat + 64 * state.wave +
              256 * volumeHover.open + 512 * int(volumeGlyph(volume, muted));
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
                     {.id = "theme", .rowButton = Glyph::Sun, .rowSpot = Panel::RowSpot::BesideCorner},
                     {.id = "gear", .rowButton = Glyph::Settings}};
    if (session) music[0] = cup::layout(island, Ms{}, measure);
    island = reduce(island, CardOpened{"music"}, Ms{});
    music[1] = cup::layout(island, Ms{}, measure);
    island.tabsOnTop = false;
    music[2] = cup::layout(island, Ms{}, measure);
    mediaScale = music[1].size.x / 480;
    layoutKey = key;
}

void Scene::drawPlayer(Vec2 centre, float k, Color title, Color fill, Color accent, int glass, float reveal)
{
    const auto& player = visiblePlayer();
    const auto& t = tokens();
    // Keep the selector and the card on one clock, even during a collapse.
    float tabs = animate("tabs", float(state.tabs));
    auto placed = [&](Rect b) { return Rect{centre.x + (b.x - player.size.x / 2) * k, centre.y + b.y * k, b.width * k, b.height * k}; };
    auto fg = alpha(title, reveal);
    auto frames = [&](const Placed& e) {
        Rect r = placed(e.frame), hitBox = placed(e.hitFrame);
        if (open && tabs > 0) {
            const auto& bottom = music[2].elements;
            auto it = std::find_if(bottom.begin(), bottom.end(), [&](const Placed& p) { return p.key == e.key; });
            if (it != bottom.end()) {
                r.y = std::lerp(r.y, placed(it->frame).y, tabs);
                hitBox.y = std::lerp(hitBox.y, placed(it->hitFrame).y, tabs);
            }
        }
        return std::pair{r, hitBox};
    };
    if (reveal > .5f) {
        if (player.collapseZone) playerInput.collapseZone = placed(*player.collapseZone);
        for (auto const& e : player.elements) {
            if (!std::holds_alternative<Button>(e.item) && !std::holds_alternative<Progress>(e.item)) continue;
            auto& input = playerInput.elements.emplace_back(e);
            auto [frame, hitFrame] = frames(e);
            input.frame = frame;
            input.hitFrame = hitFrame;
        }
        if (player.tabs && music[2].tabs) {
            playerInput.tabs = player.tabs;
            auto placeTabs = [&](std::vector<Tab>& row, const std::vector<Tab>& lower) {
                for (size_t i = 0; i < row.size(); ++i) {
                    auto blend = [&](Rect top, Rect bottom) {
                        return placed({top.x, std::lerp(top.y, bottom.y, tabs), top.width,
                                       std::lerp(top.height, bottom.height, tabs)});
                    };
                    row[i].frame = blend(row[i].frame, lower[i].frame);
                    row[i].hitFrame = blend(row[i].hitFrame, lower[i].hitFrame);
                    row[i].lit = blend(row[i].lit, lower[i].lit);
                    row[i].radius *= k;
                }
            };
            placeTabs(playerInput.tabs->tabs, music[2].tabs->tabs);
            placeTabs(playerInput.tabs->buttons, music[2].tabs->buttons);
        }
    }
    const bool hoverInside = pointer && !inCollapseZone(playerInput, *pointer);
    const auto* hoveredTab = hoverInside && playerInput.tabs ? tabAt(*playerInput.tabs, *pointer) : nullptr;
    if (hoveredTab && hoveredTab->id != "music") box(hoveredTab->lit, alpha(t.hoverColor, reveal), hoveredTab->radius);
    const auto pointerHit = hoverInside && !hoveredTab ? hitTest(playerInput, *pointer) : std::nullopt;
    std::string_view litControl;
    if (pointerHit) {
        for (const auto& control : playerInput.elements)
            if (control.key == pointerHit->key && lightsAt(control, *pointer)) {
                litControl = control.key;
                break;
            }
    }
    const bool lightTheme = state.switchSystem ? state.windowsLight : state.themeName.empty() ? pale(fill) : state.themeName == state.lightTheme;
    const bool volumeOpened = open && session && volumeHover.open;
    const float volumeWidth = animate("volumeWidth", volumeOpened, int(t.openButtonDuration.count()), t.morphEase);
    const float volumeAlpha = animate("volumePill", volumeOpened, int((volumeOpened ? t.contentFadeDuration : t.openButtonDuration).count()), t.morphEase);
    const int quickFade = int((t.contentFadeDuration / 2).count());
    const float trackAlpha = animate("volumeTrack", volumeOpened, volumeOpened ? int(t.contentFadeDuration.count()) : quickFade, t.morphEase);
    const float shuffleAlpha = animate("volumeShuffle", !volumeOpened, volumeOpened ? quickFade : int(t.contentFadeDuration.count()), t.morphEase);
    for (const auto& e : player.elements) {
        if (const auto* group = std::get_if<GroupFill>(&e.item); group && group->unrolls)
            volumePill = frames(e).first;
        if (const auto* bar = std::get_if<Progress>(&e.item); bar && bar->level)
            volumeTrack = frames(e).first;
        if (const auto* button = std::get_if<Button>(&e.item); button && button->actionId == media_action::kShuffle)
            shuffleIcon = frames(e).first;
    }
    if (open && session && volumePill.width > 0 && volumeAlpha > 0) {
        Rect r = volumePill;
        r.width = openButtonWidth({r.width, r.height}, volumeWidth);
        marks.push_back({Kind::OpenButton, r, alpha(t.tileColor, reveal * volumeAlpha), r.height / 2, {}, 0, r.width / volumePill.width});
        if (glass == 2) marks.push_back({Kind::Shine, r, alpha(fg, volumeAlpha * t.glassLiquidShineOpacity), r.height / 2});
    }
    if (open && session && volumeTrack.width > 0 && trackAlpha > 0) {
        auto r = volumeTrack;
        const float h = t.progressHeight * k, mid = r.y + r.height / 2;
        const float filled = r.width * (muted ? 0.f : volume);
        box({r.x, mid - h / 2, r.width, h}, alpha(t.trackColor, reveal * trackAlpha), h / 2);
        box({r.x, mid - h / 2, filled, h}, alpha(accent, reveal * trackAlpha), h / 2);
        if (pressed == media_action::kVolume || (pointerHit && pointerHit->action.actionId == media_action::kVolume)) {
            const float knob = t.progressKnobSize * k;
            box({r.x + filled - knob / 2, mid - knob / 2, knob, knob}, alpha(t.knobColor, reveal * trackAlpha), knob / 2);
        }
    }
    if (volumeOpened && shuffleIcon.width > 0 && shuffleAlpha > 0)
        marks.push_back({Kind::CardGlyph, shuffleIcon, alpha(fg, .76f * shuffleAlpha), t.buttonGlyphSize * k, {}, int(Glyph::Shuffle)});
    Rect elapsed{}, remaining{};
    for (const auto& e : player.elements) {
        auto [r, hitBox] = frames(e);
        if (const auto* b = std::get_if<Button>(&e.item)) {
            auto id = previewAction(*b);
            bool lit = b->on.value_or(false) || (id == "mute" && (state.live ? state.live->muted : muted));
            bool hot = !state.live && litControl == e.key;
            float radius = e.cornerRadius * k;
            if (b->primary || lit || hot) box(r, b->primary ? fg : alpha(accent, (lit ? .25f : .14f) * reveal), radius);
            if (glass && !b->primary && buttonShines(*b, lit || hot))
                marks.push_back({Kind::Shine, r, alpha(fg, t.glassLiquidShineOpacity), radius});
            float font = b->primary ? primaryGlyphOf(*b) : b->large ? t.largeButtonGlyphSize : t.buttonGlyphSize;
            Color ink = b->primary ? alpha(fill, reveal) : alpha(fg, !b->enabled ? .32f : lit ? .96f : .76f);
            if (id == media_action::kShuffle) ink = alpha(ink, shuffleAlpha);
            marks.push_back({Kind::CardGlyph, r, ink, font * k, {}, int(b->glyph), b->primary ? 1.f : 0.f});
            if (!state.live && reveal > .5f) target(hitBox, id);
        }
        else if (const auto* g = std::get_if<Icon>(&e.item)) {
            bool selected = g->glyph == Glyph::Music && e.key.starts_with("tab/");
            float d = t.tabHeight * k;
            Rect slot{r.x + (r.width - d) / 2, r.y + (r.height - d) / 2, d, d};
            if (selected) box(slot, alpha(accent, .24f * reveal), d / 2);
            Glyph icon = g->glyph;
            if (icon == Glyph::Sun && lightTheme) icon = Glyph::Moon;
            if (icon == Glyph::Eye && previewHidden) icon = Glyph::EyeOff;
            bool hot = hoveredTab && hoveredTab->id == e.activityId;
            marks.push_back({Kind::CardGlyph, r, alpha(fg, selected || hot ? 1.f : t.tabMutedOpacity), t.iconSize * k, {}, int(icon)});
        }
        else if (std::holds_alternative<Image>(e.item)) {
            if (state.live && !state.live->art)
                marks.push_back({Kind::CardGlyph, r, fg, t.iconSize * k, {}, int(Glyph::Music)});
            else
                marks.push_back({Kind::Picture, r, alpha({}, reveal), e.cornerRadius * k, {}, state.live ? 0 : 307 + track,
                                 0, false, state.live ? state.live->art : nullptr});
        }
        else if (const auto* label = std::get_if<Text>(&e.item)) {
            if (session && (e.ticking || e.key.starts_with("expandedBottom/bar/"))) {
                if (r.x < centre.x) elapsed = r;
                else remaining = r;
                continue;
            }
            auto ink = alpha(fg, (label->style == TextStyle::CardTitle || label->style == TextStyle::Title || e.key == "clock") ? 1.f : label->style == TextStyle::Caption ? .6f : .75f);
            marks.push_back({Kind::CardText, r, ink, k, label->value, int(label->style), label->centred ? 1.f : 0.f, label->marquee});
        }
        else if (auto* bar = std::get_if<Progress>(&e.item)) {
            if (bar->level) {
                if (!state.live && reveal > .5f) target(hitBox, media_action::kVolume);
            }
            else if (e.key.starts_with("expandedBottom/bar/")) {
                seek = r;
                if (!state.live && reveal > .5f) target(hitBox, "seek");
            }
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
    marks.push_back({Kind::CardText, elapsed, alpha(fg, .65f), k, {}, int(TextStyle::Caption)});
    marks.push_back({Kind::CardText, remaining, alpha(fg, .65f), k, {}, int(TextStyle::Caption), 2});
    box({seek.x, mid - h / 2, seek.width, h}, alpha(t.trackColor, reveal), h / 2);
    float wave = animate("musicWave", state.wave && playing && !reduced(), int(t.progressWaveSettle.count()));
    marks.push_back({Kind::Wave, {seek.x, mid - h / 2, 0, h}, alpha(accent, reveal), k, {}, 0, wave});
    bool hot = pressed == media_action::kSeek || (pointerHit && pointerHit->action.actionId == media_action::kSeek);
    const float pinScale = animate("progressPin", state.wave ? (hot ? t.progressPinGrow : 1.f) : (hot ? 1.f : 0.f),
                                   int(t.hoverFadeDuration.count()));
    const float pinHeight = (state.wave ? t.progressPinHeight : t.progressKnobSize) * k * pinScale;
    const float pinWidth = (state.wave ? t.progressPinWidth : t.progressKnobSize) * k * pinScale;
    box({seek.x, mid - pinHeight / 2, pinWidth, pinHeight}, alpha(t.knobColor, reveal), pinWidth / 2);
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
        auto& track = marks[firstPlayback + 2].rect;
        const float start = (state.wave || wave.value > 0) ? std::min(seek.width, wave.rect.width + progressPinGap() * previewScale) : 0.f;
        track.x = seek.x + start;
        track.width = seek.width - start;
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
