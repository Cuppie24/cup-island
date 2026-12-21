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
    graphite::ensureRuntime();
    graphite::Window window(host.hwnd(), device, [](const std::string&) { return std::string{}; });
    SettingsProvider settings(SettingsHooks{});
    auto state = settings.pageState(light);
    state.glassMax = 2;
    state.reducePreview = true;
    host.drawThenShow([&] { window.sync(36, state); });
    for (int page = 0; page < 6; ++page) {
        if (page) window.navigate(page, false);
        window.stage.UpdateLayout();
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        window.frame(true);
        if (!window.stage.XamlRoot() || !window.art.source || window.panel.ActualHeight() <= 0 || !IsWindowVisible(host.hwnd()))
            throw std::runtime_error("Settings did not show its controls and island preview");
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
        openSettings(compositor, device, false);
        openSettings(compositor, device, true);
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
