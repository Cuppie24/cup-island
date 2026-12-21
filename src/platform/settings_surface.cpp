#include "platform/settings_surface.h"
#include "platform/watchdog.h"
#include "platform/winui/graphite.h"
#include <utility>

namespace cup::platform {
SettingsSurface::SettingsSurface(HWND window, GraphicsDevice& device, wuc::ContainerVisual const& root, Action act)
    : parent_(window)
{
    guardedTask("starting WinUI Settings", [&] {
        graphite::ensureRuntime();
        page_ = std::make_unique<graphite::Window>(window, device, root, std::move(act));
    });
    if (!page_) failed();
}

SettingsSurface::~SettingsSurface() = default;

void SettingsSurface::shutdown()
{
    guardedTask("stopping WinUI Settings", graphite::shutdownRuntime);
}

void SettingsSurface::failed()
{
    // The provider owns the HWND. Let its normal close path unregister it
    // after the current creation or layout callback has returned.
    PostMessageW(parent_, WM_CLOSE, 0, 0);
    guardedTask("reporting Settings failure", [] {
        auto queue = winrt::Windows::System::DispatcherQueue::GetForCurrentThread();
        if (queue) queue.TryEnqueue([] {
            MessageBoxW(nullptr, L"Settings could not open. Restart Cup Island and try again. If the problem persists, reinstall Cup Island.",
                        L"Cup Island", MB_OK | MB_ICONERROR);
        });
    });
}

void SettingsSurface::sync(int top, SettingsState state)
{
    if (!page_) return;
    bool drawn = false;
    guardedTask("drawing WinUI Settings", [&] {
        page_->sync(top, std::move(state));
        drawn = true;
    });
    if (!drawn) {
        page_.reset();
        failed();
    }
}

void SettingsSurface::visible(bool shown)
{
    if (page_) page_->visible(shown);
}
} // namespace cup::platform
