// CTest runs the actual, unpackaged executable so the manifest, runtime,
// resources and both UI queues are the same as when the gear is clicked.
#include "platform/winui/graphite.h"
#include "platform/provider_window.h"
#include "platform/render_layer.h"
#include "providers/system/settings_provider.h"
#include "core/tokens_json.h"
#include "panel_host.h"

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

void renderSettings(wuc::Compositor const& compositor, GraphicsDevice& device, bool light)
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
    state.keys[3] = "Ctrl+Shift+Alt+F12";
    state.record=light?2:-1;
    state.undo=false;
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
    state.themeName="Lavender";
    state.style=0;
    window.navigate(1);
    window.sync(36,state);
    settle();
    capture(window,light?"compact-lavender":"dark-lavender");
    window.run("hidekeys");
    settle();
    capture(window,light?"compact-keys":"dark-keys");
}
void checkLabels(graphite::x::DependencyObject const& node)
{
    using namespace graphite;
    if (auto e = node.try_as<Element>(); e && e.Visibility() == x::Visibility::Collapsed) return;
    if (auto text = node.try_as<Label>(); text && text.IsTextTrimmed())
        throw std::runtime_error("Clipped Settings label: " + winrt::to_string(text.Text()));
    for (int i = 0; i < media::VisualTreeHelper::GetChildrenCount(node); ++i)
        checkLabels(media::VisualTreeHelper::GetChild(node, i));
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
    // Use the app's real command routing with in-memory preferences only.
    test::PanelHost storage;
    storage.store[SettingsProvider::kStyleKey] = "floating";
    storage.store[SettingsProvider::kThemeKey] = "Graphite";
    SettingsProvider provider({.captureKeys = [](bool) {},
                               .version = "1.0",
                               .checkForUpdates = [](auto done) { done(CheckOutcome::UpToDate, ""); },
                               .setCoverColours = [](bool) {},
                               .setGlass = [](bool) {},
                               .setGlassStyle = [](GlassStyle) {},
                               .nativePage = true});
    provider.start(storage);
    provider.onAction({provider.id(), SettingsProvider::kPanelId, settings_action::kOpenWindow, 0});
    graphite::Window window(host.hwnd(), device, [&](const std::string& command) { return provider.pageAction(command); });
    auto sync = [&] { window.sync(36, provider.pageState(light)); };
    if (light) SetWindowPos(host.hwnd(), nullptr, 0, 0, 720, 600, SWP_NOZORDER);
    std::fprintf(stderr, "Showing Settings\n");
    host.drawThenShow(sync);
    for (int page = 0; page < 6; ++page) {
        std::fprintf(stderr, "Opening %s\n", graphite::pages[page]);
        // Appearance is the initial page. Navigate explicitly to Behaviour
        // and exercise the animations used by a real tab click.
        window.run("page:" + std::to_string(page));
        if (page == 2) window.run("cover:1");
        if (page == 3) window.run("edit:3");
        if (page == 5) window.run("check");
        sync();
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
        if (window.scene.page != page || window.selection.ActualWidth() != window.tabs[page].ActualWidth())
            throw std::runtime_error("Wrong active Settings tab");
        checkLabels(window.root);
        if (page == 0) {
            bool found = false;
            for (auto const& child : window.panel.Children()) {
                if (graphite::x::Automation::AutomationProperties::GetName(child) != L"Island style") continue;
                auto cards = child.as<graphite::Grid>().Children();
                found = cards.Size() == 3;
                for (auto const& card : cards)
                    if (card.as<graphite::Button>().ActualHeight() != child.as<graphite::Grid>().ActualHeight())
                        throw std::runtime_error("Island style cards are misaligned");
            }
            if (!found) throw std::runtime_error("Missing island style choices");
        }
        if (page == 2 && !window.s.cover) throw std::runtime_error("Music colour controls did not open");
        if (page == 3 && (!window.hideKeys || window.s.record != 3)) throw std::runtime_error("Missing shortcut recorder");
        if (page == 4 && window.s.record != -1) throw std::runtime_error("Shortcut capture continued on General");
        if (page == 5 && window.s.status != "Up to date") throw std::runtime_error("Missing update result");
    }
    // An animation or a custom size can produce a zero-height island.
    // Closing that clip must leave the surrounding wallpaper layer intact.
    using settings::Kind;
    settings::Scene empty;
    Rect viewport{0, 0, 80, 40};
    empty.marks = {{Kind::Clip, viewport}, {Kind::Clip, {0, 0, 50, 0}}, {Kind::Clip, viewport}, {Kind::Box, viewport},
                   {Kind::EndClip}, {Kind::EndClip}, {Kind::EndClip}};
    empty.slice(settings::Part::Preview) = {viewport, 0, empty.marks.size()};
    graphite::Surface surface;
    surface.draw(device, window.paint, graphite::Image(), empty, settings::Part::Preview, 1);

    window.run("hidekeys");
    window.stage.UpdateLayout();
    if (window.scene.page != 3 || !window.hideKeys) throw std::runtime_error("Shortcut link did not navigate");
    const auto checkSwitch = [&] {
        auto pos = window.mode.TransformToVisual(window.root).TransformPoint({0, 0});
        auto firstTab = window.tabs.front().TransformToVisual(window.root).TransformPoint({0, 0});
        if (pos.X < 0 || pos.X > 24 || pos.Y < 0 || window.mode.ActualWidth() < 48 || window.mode.ActualHeight() < 44 ||
            pos.X + window.mode.ActualWidth() > firstTab.X || !window.mode.IsHitTestVisible())
            throw std::runtime_error("Theme switch is clipped, too small or misplaced");
    };
    checkSwitch();
    // A theme reveal must survive a second click before the first one ends.
    for (int i = 0; i < 2; ++i) {
        light = !light;
        sync();
        window.stage.UpdateLayout();
        checkSwitch();
        if (window.root.RequestedTheme() != (light ? graphite::x::ElementTheme::Light : graphite::x::ElementTheme::Dark) ||
            window.stage.Children().Size() > 2 || window.scene.page != 3)
            throw std::runtime_error("Theme reveal lost the active settings page");
    }
    window.run("reduce:1");
    light = !light;
    sync();
    window.stage.UpdateLayout();
    checkSwitch();
    if (window.revealEnd.count() || window.stage.Children().Size() != 1)
        throw std::runtime_error("Reduced motion left a theme transition running");
    provider.stop();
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
            renderSettings(compositor, device, false);
            renderSettings(compositor, device, true);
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
