#include "providers/system/settings_scene.h"
#include "providers/system/settings_window.h"

namespace cup::settings
{

// Only changes which affect card contents or its placement open it. A style
// change keeps the current view so all three pill shapes can be compared.
void Scene::settingChanged(const SettingsState& next)
{
    if (next.themeName != state.themeName || next.gap != state.gap || next.tabs != state.tabs || next.glass != state.glass ||
        next.opacity != state.opacity || next.wave != state.wave || next.cover != state.cover || next.fade != state.fade)
        expand(true);
    state = next;
}

void Scene::changeSession(bool start)
{
    session = playing = start;
    position = 0;
    layoutKey = -1;
    palette.clear();
}

// WinUI owns scrolling and navigation. This viewport has one persistent
// scene, with its own clock, activity and hover state, across all six pages.
void Scene::layoutPanel(Vec2 size, Ms time, ClockSynced clock)
{
    panelOnly = true;
    now = time;
    moving = false;
    slices = {};
    targets.clear();
    marks.clear();
    seek = playback = {};
    firstPlayback = lastPlayback = 0;
    preview = {0, 0, size.x, size.y};
    if (size.x < 32 || size.y < 32) return;
    if (!session && !open) {
        auto& idle = idleIsland;
        idle.style = static_cast<IslandStyle>(state.style);
        idle.floatingOffsetFactor = float(state.gap) / kDefaultOffset;
        idle.visibility.idle = state.idle;
        idle = reduce(idle, clock, time);
        auto pill = cup::layout(idle, time);
        if (pointer && previewScale > 0) {
            Vec2 p{(pointer->x - size.x / 2) / previewScale + pill.offset.x + pill.size.x / 2, pointer->y / previewScale};
            idle = reduce(idle, HandleHovered{pillHitBounds(pill).contains(p) || inHandleGrace(idle, pill, p)}, time);
        }
        else
            idle = reduce(idle, HandleHovered{false}, time);
        music[0] = cup::layout(idle, time);
    }
    else
        idleIsland = {};
    target(preview, "collapse");
    hero(preview);
    slice(Part::Preview) = {preview, 0, marks.size()};
    if (playing && !moving && playback.width > 0) slice(Part::Playback) = {playback, firstPlayback, lastPlayback};
}
} // namespace cup::settings
