// CTest runs the actual, unpackaged executable so the manifest, runtime,
// resources and both UI queues are the same as when the gear is clicked.
#include "platform/winui/graphite.h"
#include "platform/provider_window.h"
#include "platform/render_layer.h"
#include "providers/system/settings_provider.h"
#include "core/tokens_json.h"

#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <cstdio>
#include <fstream>
#include <stdexcept>

namespace {
using namespace cup;
using namespace cup::platform;

template <class T> auto waitFor(T const& op)
{
    while (op.Status() == wf::AsyncStatus::Started) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        MsgWaitForMultipleObjectsEx(0, nullptr, 10, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }
    return op.GetResults();
}
void capture(graphite::Window& win, const std::string& id)
{
    using namespace winrt::Windows::Graphics::Imaging;
    using namespace winrt::Windows::Storage::Streams;
    graphite::media::Imaging::RenderTargetBitmap target;
    waitFor(target.RenderAsync(win.stage));
    auto pixels = waitFor(target.GetPixelsAsync());
    InMemoryRandomAccessStream stream;
    auto encoder = waitFor(BitmapEncoder::CreateAsync(BitmapEncoder::PngEncoderId(), stream));
    encoder.SetPixelData(BitmapPixelFormat::Bgra8, BitmapAlphaMode::Ignore, target.PixelWidth(), target.PixelHeight(), 96, 96,
                         winrt::array_view<const uint8_t>(pixels.data(), pixels.data() + pixels.Length()));
    waitFor(encoder.FlushAsync());
    stream.Seek(0);
    auto buf = waitFor(stream.ReadAsync(Buffer(uint32_t(stream.Size())), uint32_t(stream.Size()), InputStreamOptions::None));
    std::ofstream(id + ".png", std::ios::binary).write(reinterpret_cast<char*>(buf.data()), buf.Length());
}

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
    state.version="0.20.1";
    state.notes=state.canCheck=true;
    state.glass=state.style=1;
    state.cover=true;
    state.keys = state.defaults;
    state.keys[3] = "Ctrl + Shift + Alt + F12";
    state.record=light?2:-1;
    state.undo=true;
    state.idle=true;
    state.offer = "0.20.2";
    state.status="0.20.2 available";
    state.mandatory=true;
    state.themeName="Graphite";
    state.notices={{"style","style",0},{"music","wave",2}};
    if (light) SetWindowPos(host.hwnd(), nullptr, 0, 0, 720, 600, SWP_NOZORDER);

    state.reducePreview = true;
    std::fprintf(stderr, "Showing Settings\n");
    host.drawThenShow([&] { window.sync(36, state); });
    for (int page = 0; page < 6; ++page) {
        std::fprintf(stderr, "Opening %s\n", graphite::pages[page]);
        window.navigate(page, false);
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
        capture(window, (light ? "compact-" : "dark-") + std::to_string(page));
        if (page == 1) { window.scene.changeSession(true); window.update(); window.frame(true); }
    }
    state.reducePreview=false;
    window.sync(36,state);
    window.navigate(1);
    auto settle=[&] {
        auto end = GetTickCount64()+700;
        while (GetTickCount64()<end) {
            MSG msg{};
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            window.stage.UpdateLayout();
            window.frame(true);
            MsgWaitForMultipleObjectsEx(0, nullptr, 16, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
    };
    settle();
    window.scroll.ChangeView(nullptr,winrt::box_value(150.).as<wf::IReference<double>>(),nullptr,true);
    settle();
    state.light = !light;
    window.sync(36, state);
    settle();
    capture(window,light?"compact-theme":"dark-theme");
    window.navigate(0);
    window.scene.changeSession(false);
    window.scene.expand(false);
    state.style=2;
    state.glass=1;
    state.idle=false;
    window.sync(36,state);
    settle();
    capture(window,light?"compact-back":"dark-back");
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
