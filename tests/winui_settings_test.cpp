// CTest runs the actual, unpackaged executable so the manifest, runtime,
// resources and both UI queues are the same as when the gear is clicked.
#include "platform/winui/graphite.h"
#include "platform/provider_window.h"
#include "platform/render_layer.h"
#include "providers/system/settings_provider.h"
#include "core/tokens_json.h"

#include <cstdio>
#include <fstream>
#include <stdexcept>

namespace {
using namespace cup;
using namespace cup::platform;

void openSettings(wuc::Compositor const& compositor, GraphicsDevice& device, bool light)
{
    ProviderWindow host;
    if (!host.create(GetModuleHandleW(nullptr), compositor, device, {0, 0, 1070, 802}, {}, false, false, false, {}))
        throw std::runtime_error("could not create the Settings host");

    // Exercise WinUI directly. A working Direct2D fallback must not mask a
    // broken resource dictionary or an empty XAML root in the native client.
    std::fprintf(stderr, "Starting WinUI (%s)\n", light ? "light" : "dark");
    graphite::ensureRuntime();
    std::fprintf(stderr, "Attaching XAML source\n");
    graphite::Window window(host.hwnd(), device, [](const std::string&) { return std::string{}; });
    SettingsProvider settings(SettingsHooks{});
    auto state = settings.pageState(light);
    state.glassMax = 2;
    state.reducePreview = true;
    std::fprintf(stderr, "Showing Settings\n");
    host.drawThenShow([&] { window.sync(36, state); });
    for (int page = 0; page < 6; ++page) {
        std::fprintf(stderr, "Opening %s\n", graphite::pages[page]);
        if (page) window.navigate(page, false);
        // The XAML bridge posts its first resize. An initially empty Win32
        // message queue doesn't mean the new tree has been measured yet.
        const auto deadline = GetTickCount64() + 5000;
        for (;;) {
            MSG msg{};
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            window.stage.UpdateLayout();
            window.frame(true);
            if (window.stage.XamlRoot() && window.art.source && window.panel.ActualHeight() > 0 && IsWindowVisible(host.hwnd())) break;
            if (GetTickCount64() >= deadline) {
                std::fprintf(stderr, "theme=%d page=%d visible=%d root=%d stage=%.0fx%.0f panel=%.0f preview=%.0fx%.0f image=%d\n",
                             light, page, IsWindowVisible(host.hwnd()), bool(window.stage.XamlRoot()), window.stage.ActualWidth(),
                             window.stage.ActualHeight(), window.panel.ActualHeight(), window.left.ActualWidth(),
                             window.left.ActualHeight(), bool(window.art.source));
                throw std::runtime_error("Settings did not show its controls and island preview");
            }
            MsgWaitForMultipleObjectsEx(0, nullptr, 16, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
    }
}
} // namespace

int testWinUISettings()
{
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        auto queue = createDispatcherQueueForCurrentThread();
        std::ifstream file(CUP_TOKENS_SOURCE_PATH);
        auto parsed = parseTokens(std::string(std::istreambuf_iterator<char>(file), {}));
        if (!parsed.ok() || parsed.tokens.themes.empty()) throw std::runtime_error("could not load the test themes");
        setTokens(parsed.tokens);
        wuc::Compositor compositor;
        GraphicsDevice device;
        device.create(compositor);
        try {
            openSettings(compositor, device, false);
            openSettings(compositor, device, true);
        }
        catch (...) {
            SettingsSurface::shutdown();
            throw;
        }
        std::fprintf(stderr, "Shutting down WinUI\n");
        graphite::shutdownRuntime();
        return 0;
    }
    catch (winrt::hresult_error const& e) {
        std::fprintf(stderr, "WinUI Settings: 0x%08x %ls\n", static_cast<unsigned>(e.code()), e.message().c_str());
    }
    catch (std::exception const& e) {
        std::fprintf(stderr, "WinUI Settings: %s\n", e.what());
    }
    return 1;
}
