#pragma once
// Optional child surface for the host's Settings window. The normal window
// remains usable if the WebView2 runtime is missing (decision 104).
#include "platform/win.h"
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace cup::platform {
class SettingsSurface {
public:
    using Action = std::function<std::string(const std::string&)>;
    SettingsSurface(HWND parent, const std::filesystem::path& profile, Action act, std::function<void()> fallback);
    ~SettingsSurface();
    SettingsSurface(const SettingsSurface&) = delete;
    SettingsSurface& operator=(const SettingsSurface&) = delete;
    void sync(int top, std::string state);
    void visible(bool shown);
    bool available() const;
private:
    struct Page;
    std::shared_ptr<Page> page_;
};
}
