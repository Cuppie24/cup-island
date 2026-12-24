#pragma once
#include "core/motion.h"
#include "providers/media/now_playing.h"

#include <array>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cup {

// Several announcements can share a row in the native window. A hidden
// option points at the control which reveals it, until it has its own row.
struct SettingNotice {
    std::string id, row;
    int page;
    bool nested = false;
    bool operator==(const SettingNotice&) const = default;
};

// Preferences stay with SettingsProvider. Only transient presentation state
// (scroll, animation, playback) belongs to the window.
struct SettingsState {
    int style = 0, gap = 10, tabs = 0, glass = 0, glassMax = 2, opacity = 0, fade = 1, record = -1;
    bool reducePreview = false;
    bool light = true, systemTheme = false, idle = true, wave = true, cover = false, compact = false, start = false;
    bool undo = false, checking = false, canCheck = false, notes = false, installing = false;
    bool mandatory = false, download = false;
    std::optional<Dialog> confirm;
    unsigned themeRevision = 0;
    int islandMode = 2; // light, dark, follow Windows
    bool switchSystem = false, windowsLight = false;
    std::string lightTheme, darkTheme;
    std::string themeName, note, version, status, offer, problem;
    std::vector<std::string> keys, defaults;
    std::vector<SettingNotice> notices;
    std::optional<NowPlaying> live;
    bool operator==(const SettingsState&) const = default;
};

namespace settings {
std::optional<NowPlaying> previewMedia(const NowPlaying* media, Ms clockOrigin);
enum class Kind
{
    Box,
    Label,
    WindowIcon,
    WindowLabel,
    Picture,
    Clip,
    EndClip,
    Silhouette,
    Lens,
    Glow,
    GlowEdge,
    OpenButton,
    CardGlyph,
    CardText,
    ScrollingTitle,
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
    bool marquee = false;
    std::shared_ptr<const ImageData> art;
    bool operator==(const Mark&) const = default;
};

// The live preview can redraw its playback strip independently.
enum class Part : std::size_t
{
    Preview,
    Playback,
    Count
};
struct Slice {
    Rect frame;
    std::size_t first = 0, last = 0;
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
    bool changingTheme = false;
    ThemeReveal themeReveal{};
    bool session = false, previewHidden = false, moving = false;
    std::optional<Vec2> pointer;
    IslandState idleIsland;
    void layoutPanel(Vec2 size, Ms time, ClockSynced clock, float pixelsPerDip = 1);
    void changeSession(bool start);
    void syncMedia(const std::optional<NowPlaying>& live);
    void settingChanged(const SettingsState& next);
    bool reduced() const { return state.reducePreview || tokens().reducedMotion; }
    float position = 0, duration = 306.5f;
    float volume = .45f;
    MediaVolumeHover volumeHover;
    float playerFraction(std::string_view action, float x) const;
    std::string pressed;
    Ms now{};
    std::map<std::string, Tween> tweens;
    std::array<Slice, static_cast<std::size_t>(Part::Count)> slices{};
    Slice& slice(Part part) { return slices[static_cast<std::size_t>(part)]; }
    const Slice& slice(Part part) const { return slices[static_cast<std::size_t>(part)]; }
    std::array<std::span<const Mark>, 2> pixelsFor(Part part) const;
    std::vector<Mark> marks;
    std::vector<Target> targets;
    MeasureText measure;
    float previewScale = 1;
    Rect preview{}, seek{}, playback{};
    std::size_t firstPlayback = 0, lastPlayback = 0;
    void updatePlayback(Ms time);
    std::array<std::optional<CoverTint>, 2> tints;
    float animate(const std::string& id, float value, int milliseconds = 175, std::optional<Bezier> curve = std::nullopt);
    void hero(Rect r);
    std::string hit(Vec2 p) const;
    bool needsFrames() const;
    void expand(bool expanded);
    void target(Rect r, const std::string& id);
    void box(Rect r, Color c, float radius = 0);
    void text(Rect r, std::string label, Color c, float size = 14, int style = 0);

  private:
    float panelScale = 1;
    std::array<cup::Scene, 4> music;
    const cup::Scene& visiblePlayer() const;
    cup::Scene playerInput;
    int layoutKey = -1, previousGlass = 0;
    float mediaScale = 1;
    NowPlaying sampleMedia() const;
    void prepareMusic();
    void drawPlayer(Vec2 centre, float scale, Color title, Color fill, Color accent, int glass, float reveal);
    Rect volumePill{}, volumeTrack{}, shuffleIcon{};
    Motion motion{};
    Rect from{}, to{};
    Ms started{}, revealDelay{};
    std::optional<CoverTint> liveTint;
    std::string palette;
    GlowLook albumGlow{{0, 0, 0, 0}};
    bool albumApplied = false;
    Color progress{}, base{};
};
// Physical pixels needed for the full-size player, its flares and floating gap.
Vec2 panelIslandExtent();
Color mix(Color a, Color b, float share);
Color alpha(Color c, float opacity);
} // namespace settings
} // namespace cup
