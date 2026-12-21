#pragma once
// Native client of a provider window. Shares the island's graphics device.
#include "platform/graphics_device.h"
#include "providers/system/settings_scene.h"
#include <functional>
#include <memory>

namespace cup::platform {
namespace graphite { struct Window; }

class SettingsSurface {
  public:
    using Action = std::function<std::string(const std::string&)>;
    SettingsSurface(HWND parent, GraphicsDevice& device, wuc::ContainerVisual const& root, Action act);
    ~SettingsSurface();
    SettingsSurface(const SettingsSurface&) = delete;
    SettingsSurface& operator=(const SettingsSurface&) = delete;
    void sync(int top, SettingsState state);
    void visible(bool shown);
    static void shutdown(); // after the last window, before the UI queue stops

  private:
    void failed();
    HWND parent_;
    std::unique_ptr<graphite::Window> page_;
};
} // namespace cup::platform
