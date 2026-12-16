#pragma once
// Loads tokens.json at startup and on every save, so sizes, timings and
// curves can be tuned while the island runs. The picked app theme's colours
// go on top (decision 022).

#include "core/content.h"
#include "core/tokens.h"

#include <filesystem>
#include <optional>
#include <string>

namespace cup::app {

// tokens.json next to the exe if present (packaged builds), otherwise the
// source tree's assets/tokens.json (dev builds), so edits apply directly.
std::filesystem::path findTokensFile();

// Reads, validates and applies the file. Prints problems and keeps the
// previous values if anything is wrong. Returns true if tokens changed;
// if the canvas changed too (canvasSize, islandScale), the caller resizes
// the render layer.
bool loadTokens(const std::filesystem::path& file, bool startup);

// The display's scale, 1.0 = 100%: tokens.json is in logical pixels and
// every length is multiplied by it (scaleTokens). Set before the first load.
void setDisplayScale(float scale);

// The display's scale changed (Settings > Display > Scale, or another
// monitor): re-applies tokens.json at the new scale, canvasSize included.
// Returns true if tokens changed; the caller resizes the render layer.
bool rescaleTokens(const std::filesystem::path& file, float scale);

// The app theme (a name in tokens.json's "themes"): its colours go over the
// file's, now and after every reload. Returns true if tokens changed.
bool setTheme(const std::string& name);

// The app theme (decisions 150, 226): a name in "themes" that providers'
// windows are drawn in, or nothing: the island's theme (never its cover
// colours). Kept over every reload. Returns true if the windows' tokens changed.
bool setWindowTheme(std::optional<std::string> name);

// The windows' own glass and how see-through it is (decision 226), apart from
// the island's: Settings' picks, kept over every reload. True if the windows' tokens changed.
bool setWindowGlass(bool on);
bool setWindowTransparency(Transparency level);

// The tokens windows are drawn with: the file's with the app theme's colours
// and the windows' glass picks. nullptr only before the first load.
const Tokens* windowTokens();

// The playing cover's colour (decision 051): its palette goes over the
// theme's, now and after every reload; nullopt = the theme alone. Returns true if tokens changed.
// `over`: this recolour over that time, not the picked fade's (decision 193); call
// settleRecolor() once its visuals have been recoloured, so later fades take theirs again.
bool setTint(std::optional<CoverTint> cover, std::optional<Ms> over = std::nullopt);
void settleRecolor();

// How fast colours fade (decision 053): the Settings pick, kept over every
// reload like the theme. Returns true if tokens changed.
bool setFadeSpeed(FadeSpeed speed);

// Windows' "Animation effects" (decision 080): off, motion is reduced
// (tokens().reducedMotion), kept over every reload. Returns true if tokens changed.
bool setReducedMotion(bool reduced);

// Glass (decision 089): the island drawn as glass (tokens().glass) unless
// the theme is light, kept over every reload. Returns true if tokens changed.
bool setGlass(bool on);

// Which glass (decision 165): frosted or liquid, the Settings pick, kept
// over reloads. True if the tokens changed.
bool setGlassStyle(GlassStyle style);

// How see-through the glass is (decision 096): the Settings pick, kept over
// every reload like the theme. Returns true if tokens changed.
bool setTransparency(Transparency level);

} // namespace cup::app
