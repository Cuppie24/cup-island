#pragma once
// The page row's system button (decision 165): the theme toggle. The presenter turns
// plain readings into a panel: no WinRT here, so every rule is tested on
// Linux; the Windows provider only reads and feeds readings in. It publishes
// only on change, and removes the panel when there's nothing to show.

#include "core/provider.h"

#include <optional>
#include <string>

namespace cup {

// Windows' light/dark mode (apps and system together), as a toggle button
// and a command that does what the button's tap does.
class ThemePresenter {
public:
    explicit ThemePresenter(Host& host) : host_(host) {}
    void show(std::optional<bool> dark, bool island = false); // nullopt = can't tell (no such setting): no button
    static constexpr const char* kPanelId = "system.theme";
    static constexpr const char* kToggle = "toggle"; // the button's tap action

private:
    Host& host_;
    std::optional<bool> last_;
    bool island_ = false;
};

// Content, pure.
Panel themePanel(bool dark);
// The switch as a command (decision 160): named for the mode it switches to.
CommandSpec themeCommand(bool dark);

} // namespace cup
