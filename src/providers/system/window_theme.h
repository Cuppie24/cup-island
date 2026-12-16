#pragma once
// The app theme (decisions 150, 226): Settings and providers' other windows
// drawn in Windows' light or dark mode, or in a theme picked for them; never
// the island's, which has its own. Which theme that comes to is decided here,
// purely: the app reads Windows' mode and draws the windows in what this returns.

#include "core/tokens.h"

#include <optional>
#include <string>
#include <vector>

namespace cup {

// Where windows take their colours: Windows' app mode, or a theme of their own.
enum class WindowThemeMode { System, Manual };

// As the store keeps it: "system", "manual". Anything else is Manual: nothing
// saved, or "island" from before decision 226, whose theme is then the island's.
const char* windowThemeText(WindowThemeMode mode);
WindowThemeMode parseWindowThemeMode(const std::string& text);

// The theme windows are drawn in, by name; nothing: the island's theme.
// System: the first light theme in tokens.json's order when Windows' apps are
// light, else the first dark one (none of that kind: the island's).
// Manual: `manual` if tokens.json has it, else the first theme.
std::optional<std::string> windowThemeFor(WindowThemeMode mode, const std::string& manual, bool systemLight, const std::vector<Theme>& themes);

} // namespace cup
