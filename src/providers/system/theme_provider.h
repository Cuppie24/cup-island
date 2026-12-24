#pragma once
// Settings supplies the island colour or delegates the button to Windows.
// Registry notifications feed external changes back to Settings.
#include "core/provider.h"
#include "providers/system/system_panels.h"

#include <winrt/Windows.Foundation.h>

#include <functional>
#include <memory>

namespace cup {

class ThemeProvider : public Provider {
public:
    using PostToUi = std::function<void(std::function<void()>)>;
    explicit ThemeProvider(PostToUi postToUi) : post_(std::move(postToUi)) {}

    const char* id() const override { return "system.theme"; }
    std::function<void()> toggleIsland;
    std::function<void(bool, bool)> windowsChanged;
    void target(std::optional<bool> islandDark);
    void switchWindows();
    void start(Host& host) override;
    void stop() override;
    void onAction(const Action& action) override; // the button's tap: switch mode

private:
    struct Watch; // the registry key and its change event, shared with the watching coroutine

    void read(bool fromButton = false);
    std::optional<bool> islandDark_;
    winrt::fire_and_forget watch(std::shared_ptr<Watch> watch);
    static winrt::fire_and_forget announce(); // WM_SETTINGCHANGE, off the UI thread: a hung app can't stall the island

    PostToUi post_;
    std::unique_ptr<ThemePresenter> presenter_;
    std::shared_ptr<Watch> watch_;
    std::optional<bool> dark_;
};

} // namespace cup
