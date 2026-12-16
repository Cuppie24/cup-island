#include "app/live_tokens.h"
#include "platform/log.h"

#include "core/cover_palette.h"
#include "core/tokens_json.h"
#include "platform/win.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace cup::app {
namespace {

std::string g_lastText; // skip the duplicate change notifications one save produces
float g_scale = 1.0f;   // display scale: tokens.json is logical pixels
Tokens g_file;          // tokens.json as last read without problems, before the theme and scaling
std::string g_theme;    // the app theme (decision 022)
std::optional<CoverTint> g_tint; // the playing cover's colours, over the theme (decisions 051, 054)
FadeSpeed g_fadeSpeed = FadeSpeed::Medium; // Settings' pick (decision 053)
std::optional<Ms> g_recolorFor;             // one recolour over the morph's time (decision 193)
bool g_reducedMotion = false;               // Windows' animation setting (decision 080)
GlassStyle g_glassStyle = GlassStyle::Frosted; // which glass (decision 165)
bool g_glass = false;                       // glass picked, and Windows' transparency on (decision 089)
Transparency g_transparency = Transparency::Medium; // Settings' pick (decision 096)
std::optional<std::string> g_windowTheme;   // the app theme (decisions 150, 226); nothing: the island's theme
bool g_windowGlass = false;                 // the windows' own glass, and Windows' transparency on (decision 226)
Transparency g_windowTransparency = Transparency::Medium; // ...and how see-through
std::optional<Tokens> g_window;             // the tokens those give them: commit() keeps it in step

void log(const std::string& message)
{
    platform::logLine("%s", message.c_str());
}

void warnIfClipped(const Tokens& t)
{
    struct Named { const char* name; Vec2 size; };
    for (auto [name, size] : { Named{ "idleSize", t.idleSize }, Named{ "compactSize", t.compactSize },
                               Named{ "alertSize", t.alertSize }, Named{ "expandedSize", t.expandedSize },
                               Named{ "receptiveSize", t.receptiveSize }, Named{ "hiddenSize", t.hiddenSize } }) {
        if (size.x > t.canvas.x || size.y > t.canvas.y)
            log(std::string("tokens.json: ") + name + " is larger than canvasSize and will be clipped");
    }
    if (t.searchCardWidth > t.canvas.x) log("tokens.json: searchCardWidth is wider than canvasSize; the search card is cut to it");
}

} // namespace

std::filesystem::path findTokensFile()
{
    wchar_t exePath[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    auto besideExe = std::filesystem::path(exePath).parent_path() / "tokens.json";
    if (std::filesystem::exists(besideExe)) return besideExe;
    return std::filesystem::path(CUP_TOKENS_SOURCE_PATH);
}

namespace {

// Everything over a theme's colours that isn't one: the display's scale and
// Settings' picks. Glass and how see-through are the island's or the windows' (decision 226).
Tokens finished(const Tokens& themed, bool glass, Transparency transparency)
{
    Tokens next = scaleTokens(themed, g_scale);
    next.fadeSpeed = g_fadeSpeed;
    next.recolorFor = g_recolorFor;
    next.reducedMotion = g_reducedMotion;
    next.glassTransparency = transparency;
    next.glassStyle = g_glassStyle;
    return withGlass(next, glass); // not on a light theme's island (decision 089)
}

// The file's tokens, the theme's colours over them, the cover's over those,
// at the display's scale. The windows' too, always a set of their own
// (decision 226): their theme (the island's while they have none), their
// glass and transparency, and no cover colours, which are the island's. True if either changed.
bool commit(const std::string& message)
{
    Tokens themed = withTheme(g_file, g_theme);
    themed.islandSecondColor = themed.islandColor; // one colour, unless a two-colour cover says otherwise (decision 054)
    // On a dark theme, glass or not, the cover glows along the bottom of a Midnight island: the
    // file's colours as written (decisions 090, 169). A light theme takes the cover's colours whole.
    if (g_tint) themed = withColors(themed, islandCoverColors(*g_tint, themed, g_file));
    Tokens next = finished(themed, g_glass, g_transparency);
    Tokens own = withTheme(g_file, g_windowTheme ? *g_windowTheme : g_theme);
    own.islandSecondColor = own.islandColor;
    std::optional<Tokens> window = finished(own, g_windowGlass, g_windowTransparency);
    window->recolorFor.reset(); // the island's morph: a window recolours at once (decision 224), and needn't be redrawn for it
    bool windowChanged = window != g_window;
    g_window = std::move(window);
    if (next == tokens()) {
        if (windowChanged) log(message);
        return windowChanged;
    }
    warnIfClipped(next);
    setTokens(next);
    log(message);
    return true;
}

// `resize`: canvasSize may change too (startup, or a new display scale).
bool apply(const std::filesystem::path& file, bool startup, bool resize)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        if (startup) log("no tokens.json at " + file.string() + ", using built-in defaults");
        if (!resize) return false;
        g_file = Tokens{};
        return commit("built-in defaults applied");
    }
    std::string text{ std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
    if (text == g_lastText && !resize) return false;
    g_lastText = text;

    TokensParse parsed = parseTokens(text);
    if (!parsed.ok()) {
        log("tokens.json has problems, keeping previous values:");
        for (const auto& problem : parsed.problems) log("  " + problem);
        return false;
    }

    // canvasSize (and islandScale, which scales it) apply live: the app
    // resizes the render layer when the canvas changes.
    g_file = parsed.tokens;
    return commit(startup ? "loaded " + file.string() : resize ? "tokens.json re-applied for the new display scale" : "tokens.json reloaded");
}

} // namespace

bool loadTokens(const std::filesystem::path& file, bool startup) { return apply(file, startup, startup); }

void setDisplayScale(float scale)
{
    g_scale = scale > 0 ? scale : 1.0f;
    log("display scale " + std::to_string(static_cast<int>(g_scale * 100 + 0.5f)) + "%");
}

bool rescaleTokens(const std::filesystem::path& file, float scale)
{
    if (scale <= 0 || scale == g_scale) return false;
    setDisplayScale(scale);
    return apply(file, /* startup */ false, /* resize */ true);
}

bool setTheme(const std::string& name)
{
    g_theme = name;
    return commit("theme: " + (name.empty() ? std::string("none") : name));
}

bool setWindowTheme(std::optional<std::string> name)
{
    g_windowTheme = std::move(name);
    return commit("app theme: " + (g_windowTheme ? *g_windowTheme : std::string("the island's")));
}

bool setWindowGlass(bool on)
{
    g_windowGlass = on;
    return commit(on ? "app glass: on" : "app glass: off");
}

bool setWindowTransparency(Transparency level)
{
    g_windowTransparency = level;
    const char* name = level == Transparency::Low ? "low" : level == Transparency::High ? "high" : "medium";
    return commit(std::string("app glass transparency: ") + name);
}

const Tokens* windowTokens() { return g_window ? &*g_window : nullptr; }

bool setTint(std::optional<CoverTint> cover, std::optional<Ms> over)
{
    g_tint = cover;
    g_recolorFor = over;
    if (!cover) return commit("cover colours off");
    char rgb[64];
    std::snprintf(rgb, sizeof rgb, "%d, %d, %d%s", cover->main.r, cover->main.g, cover->main.b, cover->second ? " + a second" : "");
    return commit(std::string("cover colours: ") + rgb);
}

void settleRecolor()
{
    if (!g_recolorFor) return;
    g_recolorFor.reset();
    commit("colour fade back"); // only the flag differs: nothing to redraw
}

bool setFadeSpeed(FadeSpeed speed)
{
    g_fadeSpeed = speed;
    const char* name = speed == FadeSpeed::Fast ? "fast" : speed == FadeSpeed::Slow ? "slow" : "medium";
    return commit(std::string("colour fade: ") + name);
}

bool setReducedMotion(bool reduced)
{
    g_reducedMotion = reduced;
    return commit(reduced ? "motion: reduced (Windows' animation effects are off)" : "motion: full");
}

bool setTransparency(Transparency level)
{
    g_transparency = level;
    const char* name = level == Transparency::Low ? "low" : level == Transparency::High ? "high" : "medium";
    return commit(std::string("glass transparency: ") + name);
}

bool setGlassStyle(GlassStyle style)
{
    g_glassStyle = style;
    return commit(style == GlassStyle::Liquid ? "glass style: liquid" : "glass style: frosted");
}

bool setGlass(bool on)
{
    g_glass = on;
    bool changed = commit("glass re-applied");
    // Said every time, changed or not: why the island is or isn't glass.
    log(!on ? "glass: off" : tokens().glass ? "glass: on" : "glass: picked, but the island is light (a light theme): solid");
    return changed;
}

} // namespace cup::app
