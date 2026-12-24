#include "providers/system/settings_scene.h"
#include "providers/system/settings_window.h"
#include "core/slot_layout.h"
#include "core/hit_test.h"
#include "providers/media/now_playing.h"

#include <algorithm>

namespace cup::settings
{

// Keep the preview on the standard player even when the desktop card
// is showing lyrics or the volume slider.
std::optional<NowPlaying> previewMedia(const NowPlaying* media, Ms clockOrigin)
{
    if (!media || !media->timeline.playing) return {};
    auto copy = *media;
    copy.timeline.anchoredAt += clockOrigin;
    copy.lyrics.reset();
    copy.lyricsPending = copy.lyricsPage = copy.volumeOpen = false;
    copy.lyricsLine = -1;
    copy.showSourceSwitch = copy.canOpenSource = false;
    return copy;
}

void Scene::syncMedia(const std::optional<NowPlaying>& live)
{
    if (live == state.live) return;
    layoutKey = -1;
    palette.clear();
    session = true;
    playing = bool(live);
    position = 0;
    duration = live ? live->timeline.duration.count() / 1000.f : track ? 156.888f : 306.504f;
    volumeHover.close();
    state.live = live;
}

// Only changes which affect card contents or its placement open it. A style
// change keeps the current view so all three pill shapes can be compared.
void Scene::settingChanged(const SettingsState& next)
{
    if (next.themeName != state.themeName) changingTheme = true;
    if (next.themeName != state.themeName || next.gap != state.gap || next.tabs != state.tabs || next.glass != state.glass ||
        next.opacity != state.opacity || next.wave != state.wave || next.cover != state.cover || next.fade != state.fade)
        expand(true);
    syncMedia(next.live);
    state = next;
}

void Scene::changeSession(bool start)
{
    session = playing = start;
    position = 0;
    volumeHover.close();
    layoutKey = -1;
    palette.clear();
}

// WinUI owns scrolling and navigation. This viewport has one persistent
// scene, with its own clock, activity and hover state, across all six pages.
void Scene::layoutPanel(Vec2 size, Ms time, ClockSynced clock, float pixelsPerDip)
{
    panelScale = 1 / pixelsPerDip;
    now = time;
    moving = false;
    auto pointerHit = pointer ? hitTest(playerInput, *pointer) : std::nullopt;
    const bool overVolume = pointerHit && (pointerHit->action.actionId == media_action::kMute ||
                                           pointerHit->action.actionId == media_action::kVolume);
    volumeHover.observe(!state.live && session && open && (overVolume || pressed == media_action::kVolume), time, tokens().volumeOpenDelay);
    volumeHover.advance(time);
    playerInput.elements.clear();
    playerInput.collapseZone.reset();
    playerInput.tabs.reset();
    slices = {};
    targets.clear();
    marks.clear();
    seek = playback = {};
    firstPlayback = lastPlayback = 0;
    preview = {0, 0, size.x, size.y};
    if (size.x < 32 || size.y < 32) return;
    if (!open && (!session || previewHidden)) {
        auto& idle = idleIsland;
        idle.style = static_cast<IslandStyle>(state.style);
        idle.floatingOffsetFactor = float(state.gap) / kDefaultOffset;
        idle.visibility.idle = state.idle;
        idle.visibility.manual = previewHidden;
        idle = reduce(idle, clock, time);
        auto pill = cup::layout(idle, time);
        if (pointer) {
            Vec2 p{(pointer->x - size.x / 2) / panelScale + pill.offset.x + pill.size.x / 2, pointer->y / panelScale};
            idle = reduce(idle, HandleHovered{pillHitBounds(pill).contains(p) || inHandleGrace(idle, pill, p)}, time);
        }
        else
            idle = reduce(idle, HandleHovered{false}, time);
        music[3] = cup::layout(idle, time);
    }
    else
        idleIsland = {};
    target(preview, "collapse");
    hero(preview);
    changingTheme = false;
    slice(Part::Preview) = {preview, 0, marks.size()};
    // Inline only while the island itself morphs and needs to clip the row.
    // Hovering or pausing keeps the row on the same pixel grid as playback.
    if (playback.width > 0 && now - started >= motion.duration) slice(Part::Playback) = {playback, firstPlayback, lastPlayback};
}

const cup::Scene& Scene::visiblePlayer() const
{
    if (open) return music[1];
    if (!session || (previewHidden && !idleIsland.peek)) return music[3];
    return music[0];
}

Vec2 panelIslandExtent()
{
    const auto& t = tokens();
    static const Content playing = nowPlayingContent(NowPlaying{.timeline = {.duration = Ms{1000}}, .canSeek = true});
    static const Content empty = nothingPlayingContent();
    const float card = std::max(standardCardHeight({.content = &playing}, t.expandedSize, t.canvas.y, estimateTextWidth),
                                centredCardHeight({.content = &empty}, t.expandedSize, t.canvas.y, estimateTextWidth));
    const float tabs = std::max(0.f, t.tabRowInset + t.tabHeight + t.tabRowGap - t.expandedPadding);
    return {t.expandedSize.x + 2 * t.flareRadius, card + tabs + t.floatingGap * kMaxOffset / kDefaultOffset};
}
} // namespace cup::settings
