#include "platform/settings_surface.h"
#include "platform/watchdog.h"
#include "platform/winui/graphite.h"
#include <winrt/Microsoft.UI.Interop.h>
#include <utility>

namespace cup::platform {
struct ThemePopup::Host {
    graphite::host::DesktopWindowXamlSource source;
    graphite::Grid root;
    graphite::ui::Border anchor;
    graphite::ui::Flyout menu{nullptr};
    bool light = false, system = false;
    float scale = 0;
    std::uint64_t generation = 0;

    ~Host() { guardedTask("Closing theme popup", [&] { source.Close(); }); }
};

ThemePopup::ThemePopup() = default;
ThemePopup::~ThemePopup() = default;

bool ThemePopup::dismiss()
{
    if (host_ && host_->menu && host_->menu.IsOpen()) {
        host_->menu.Hide();
        return true;
    }
    return false;
}

void ThemePopup::prepare(HWND parent, GraphicsDevice& device, bool light, bool system, std::function<void(int)> choose)
{
    guardedTask("Preparing timer theme menu", [&] {
        if (!host_) {
            graphite::ensureRuntime();
            auto host = std::make_unique<Host>();
            host->source.Initialize(winrt::Microsoft::UI::GetWindowIdFromWindow(parent));
            host->anchor.Width(1);
            host->anchor.Height(1);
            host->anchor.HorizontalAlignment(graphite::H::Left);
            host->anchor.VerticalAlignment(graphite::V::Top);
            host->root.Children().Append(host->anchor);
            host->source.Content(host->root);
            host->source.SiteBridge().Hide();
            host_ = std::move(host);
        }
        auto& h = *host_;
        const float scale = GetDpiForWindow(parent) / 96.f;
        if (h.menu && h.menu.IsOpen()) return;
        if (h.menu && h.light == light && h.system == system && h.scale == scale && h.generation == device.generation()) return;
        h.menu = nullptr;
        h.root.RequestedTheme(light ? graphite::x::ElementTheme::Light : graphite::x::ElementTheme::Dark);
        auto menu = graphite::makeThemeFlyout(light, system, [&device, scale](settings::Mark mark) {
            graphite::Image image;
            image.Stretch(graphite::media::Stretch::Fill);
            image.IsHitTestVisible(false);
            graphite::ControlInk ink{winrt::make_weak(image), std::move(mark)};
            SettingsPaint paint(device);
            graphite::paintControlInk(device, paint, scale, ink, image);
            return image;
        }, choose);
        menu.Closed([weak = winrt::make_weak(h.source)](auto&&, auto&&) {
            if (auto source = weak.get()) source.SiteBridge().Hide();
        });
        h.menu = menu;
        h.light = light;
        h.system = system;
        h.scale = scale;
        h.generation = device.generation();
    });
}

void ThemePopup::show(HWND parent, GraphicsDevice& device, Rect button, bool light, bool system,
                      std::function<void(int)> choose)
{
    const int centre = int(button.x + button.width / 2);
    const int top = int(button.height);
    bool opened = false;
    guardedTask("Opening timer theme menu", [&] {
        if (dismiss()) {
            opened = true;
            return;
        }
        prepare(parent, device, light, system, choose);
        if (!host_ || !host_->menu) return;
        auto& h = *host_;
        RECT client{};
        GetClientRect(parent, &client);
        auto bridge = h.source.SiteBridge();
        bridge.MoveAndResize({0, top, client.right, client.bottom - top});
        h.anchor.Margin({centre / h.scale, 0, 0, 0});
        bridge.Show();
        h.root.UpdateLayout();
        h.menu.ShowAt(h.anchor);
        opened = true;
    });
    if (opened) return;
    host_.reset();
    // Keep all three choices available when the Windows App SDK cannot start.
    auto menu = CreatePopupMenu();
    if (!menu) return;
    const int selected = system ? 0 : light ? 1 : 2;
    constexpr const wchar_t* labels[]{L"System", L"Light", L"Dark"};
    for (int i : {1, 2, 0}) AppendMenuW(menu, MF_STRING | (i == selected ? MF_CHECKED : 0), i + 1, labels[i]);
    POINT at{centre, top};
    ClientToScreen(parent, &at);
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_CENTERALIGN | TPM_NONOTIFY, at.x, at.y, 0, parent, nullptr);
    DestroyMenu(menu);
    if (id && id - 1 != selected) choose(id - 1);
}

SettingsSurface::SettingsSurface(HWND window, GraphicsDevice& device, wuc::ContainerVisual const& root, Action act, Notice notice)
    : parent_(window)
{
    guardedTask("starting WinUI Settings", [&] {
        graphite::ensureRuntime();
        page_ = std::make_unique<graphite::Window>(window, device, root, std::move(act), std::move(notice));
    });
    if (!page_) failed();
}

SettingsSurface::~SettingsSurface() = default;

void SettingsSurface::shutdown()
{
    guardedTask("stopping WinUI Settings", graphite::shutdownRuntime);
}

void SettingsSurface::dismissThemeMenu()
{
    if (page_) guardedTask("Closing window theme menu", [&] { page_->dismissThemeMenu(); });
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

void SettingsSurface::sync(Rect themeButton, SettingsState state)
{
    if (!page_) return;
    bool drawn = false;
    guardedTask("drawing WinUI Settings", [&] {
        page_->sync(themeButton, std::move(state));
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

void SettingsSurface::showThemeMenu()
{
    if (page_) guardedTask("Opening window theme menu", [&] { page_->showThemeMenu(); });
}

void SettingsSurface::syncToasts(Rect pane, const std::vector<ToastScene>& toasts)
{
    if (page_) page_->syncToasts(pane, toasts);
}

std::optional<Color> SettingsSurface::paperColor() const
{
    if (!page_) return std::nullopt;
    const auto rgb = page_->colors.paper;
    return Color{uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)};
}
} // namespace cup::platform
