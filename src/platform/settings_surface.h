#pragma once
// Native client of a provider window. Shares the island's graphics device.
#include "platform/graphics_device.h"
#include "providers/system/settings_scene.h"
#include <functional>
#include <memory>

namespace cup::platform {
namespace graphite { struct Window; }
// A native window without a XAML page hosts the shared flyout only while open.
class ThemePopup {
  public:
    ThemePopup();
    ~ThemePopup();
    bool dismiss();
    void prepare(HWND parent, GraphicsDevice& device, bool light, bool system, std::function<void(int)> choose);
    void show(HWND parent, GraphicsDevice& device, Rect button, bool light, bool system,
              std::function<void(int)> choose);
  private:
    struct Host;
    std::unique_ptr<Host> host_;
};

class SettingsSurface {
  public:
    using Action = std::function<std::string(const std::string&)>;
    using Notice = std::function<void(Toast)>;
    SettingsSurface(HWND parent, GraphicsDevice& device, wuc::ContainerVisual const& root, Action act, Notice notice);
    ~SettingsSurface();
    SettingsSurface(const SettingsSurface&) = delete;
    SettingsSurface& operator=(const SettingsSurface&) = delete;
    void sync(Rect themeButton, SettingsState state);
    void showThemeMenu();
    void dismissThemeMenu();
    void syncToasts(Rect pane, const std::vector<ToastScene>& toasts);
    std::optional<Color> paperColor() const;
    void visible(bool shown);
    static void shutdown(); // after the last window, before the UI queue stops

  private:
    void failed();
    HWND parent_;
    std::unique_ptr<graphite::Window> page_;
};
} // namespace cup::platform
