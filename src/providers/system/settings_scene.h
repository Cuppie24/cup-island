#pragma once
#include "core/motion.h"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace cup {

// Preferences stay with SettingsProvider. Only transient presentation state
// (scroll, animation, playback) belongs to the window.
struct SettingsState {
    int style = 0, gap = 10, tabs = 0, glass = 0, glassMax = 2, opacity = 0, fade = 1, record = -1;
    bool light = true, idle = true, wave = true, cover = false, compact = false, start = false;
    bool undo = false, checking = false, canCheck = false, notes = false, installing = false;
    bool mandatory = false, download = false, confirm = false;
    std::string themeName, note, version, status, offer, problem;
    std::vector<std::string> keys, defaults;
    bool operator==(const SettingsState&) const = default;
};

namespace settings {
enum class Kind
{
    Box,
    Outline,
    Label,
    Icon,
    Picture,
    Clip,
    EndClip,
    Lens,
    Glow,
    CardGlyph,
    CardText,
    Wave,
    Shine
};
struct Mark {
    Kind kind;
    Rect rect;
    Color color;
    float size = 0; // corner radius, type size or stroke
    std::string text;
    int style = 0;
    float value = 0;
};
struct Target {
    Rect rect;
    std::string action;
};
struct Tween {
    float from = 0, to = 0;
    Ms began{}, duration{};
};
struct Scene {
    SettingsState state;
    int page = 1, track = 0;
    bool open = true, playing = false, muted = false, repeat = false, shuffle = false;
    bool moving = false, searching = false;
    float scroll = 0, limit = 0, position = 90, duration = 306.5f;
    std::string query, hover, pressed, focus, toast;
    Ms now{}, toastUntil{};
    std::map<std::string, Tween> tweens;
    std::vector<Mark> marks;
    std::vector<Target> targets;
    Rect preview{}, slider{}, seek{}, thumb{}, playback{};
    std::size_t firstPlayback = 0, lastPlayback = 0;
    void updatePlayback(Ms time);
    std::array<std::optional<CoverTint>, 2> tints;
    float animate(const std::string& id, float value, int milliseconds = 175);
    void layout(Vec2 size, Ms time);
    void hero(Rect r);
    std::string hit(Vec2 p) const;
    void navigate(int index);
    void expand(bool expanded);
    void target(Rect r, const std::string& id);
    void box(Rect r, Color c, float radius = 0);
    void text(Rect r, std::string label, Color c, float size = 14, int style = 0);
    void icon(Rect r, int glyph, Color c, float size = 16);

  private:
    std::array<cup::Scene, 3> music;
    int layoutKey = -1;
    float mediaScale = 1;
    void prepareMusic();
    void drawPlayer(Vec2 centre, float scale, Color title, Color fill, Color accent, bool glass, float reveal);
    Motion motion{};
    Rect from{}, to{};
    Ms started{}, revealDelay{};
    std::string palette;
    Color album{}, progress{}, base{};
};
Color mix(Color a, Color b, float share);
Color alpha(Color c, float opacity);
} // namespace settings
} // namespace cup
