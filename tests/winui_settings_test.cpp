// CTest runs the actual, unpackaged executable so the manifest, runtime,
// resources and both UI queues are the same as when the gear is clicked.
#include "platform/winui/graphite.h"
#include "platform/provider_window.h"
#include "platform/render_layer.h"
#include "providers/system/settings_provider.h"
#include "core/tokens_json.h"
#include "panel_host.h"

#include <winrt/Microsoft.UI.Interop.h>
#include <winrt/Microsoft.UI.Xaml.Automation.Peers.h>
#include <winrt/Microsoft.UI.Xaml.Automation.Provider.h>
#include <cmath>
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
void capture(graphite::Element const& visual, const std::string& id)
{
    using namespace winrt::Windows::Graphics::Imaging;
    using namespace winrt::Windows::Storage::Streams;
    graphite::media::Imaging::RenderTargetBitmap target;
    waitFor(target.RenderAsync(visual));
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

void checkLabels(graphite::x::DependencyObject const& node)
{
    using namespace graphite;
    if (auto e = node.try_as<Element>(); e && e.Visibility() == x::Visibility::Collapsed) return;
    if (auto text = node.try_as<Label>(); text && text.IsTextTrimmed())
        throw std::runtime_error("Clipped Settings label: " + winrt::to_string(text.Text()));
    for (int i = 0; i < media::VisualTreeHelper::GetChildrenCount(node); ++i)
        checkLabels(media::VisualTreeHelper::GetChild(node, i));
}

// XAML posts bridge resizes and dialog events to the UI thread.
void settle(graphite::Window& window, const std::function<bool()>& ready)
{
    auto deadline = GetTickCount64() + 5000;
    for (;;) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        window.stage.UpdateLayout();
        window.frame(true);
        if (ready()) return;
        if (GetTickCount64() >= deadline) throw std::runtime_error("Timed out waiting for Settings layout or dialog");
        MsgWaitForMultipleObjectsEx(0, nullptr, 16, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }
}

void checkHeader(graphite::Window& window)
{
    using namespace graphite;
    auto logo = window.mode.Parent().as<Grid>().Children().GetAt(0).as<Stack>();
    auto title = logo.Children().GetAt(1).as<Label>();
    auto origin = title.TransformToVisual(window.root).TransformPoint({0, 0});
    auto pos = window.mode.TransformToVisual(window.root).TransformPoint({0, 0});
    auto firstTab = window.tabs.front().TransformToVisual(window.root).TransformPoint({0, 0});
    if (title.Text() != L"Cup Island" || logo.Visibility() != x::Visibility::Visible || title.ActualWidth() <= 0 ||
        origin.X < 0 || origin.X + title.ActualWidth() > pos.X || pos.X + window.mode.ActualWidth() > firstTab.X ||
        window.mode.ActualWidth() < 32 || window.mode.ActualWidth() > 36 || window.mode.ActualHeight() > 36 ||
        window.mode.Background().as<Brush>().Color().A || !window.mode.IsHitTestVisible())
        throw std::runtime_error("Missing app name or misplaced Settings theme switch");
}

void openSettings(wuc::Compositor const& compositor, GraphicsDevice& device, bool light)
{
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
    ProviderWindow host;
    const auto& spec = storage.windowSpec.value();
    if (!host.create(GetModuleHandleW(nullptr), compositor, device, {0, 0, 1070, 802}, spec.minSize.value(), false,
                     spec.resizable, spec.maximizable, {}))
        throw std::runtime_error("could not create the Settings host");
    std::string answer;
    graphite::Window window(host.hwnd(), device, [&](const std::string& command) {
        if (command == "cancel" || command == "confirm") answer = command;
        return provider.pageAction(command);
    });
    auto sync = [&] { window.sync(36, provider.pageState(light)); };
    auto waitForLayout = [&] {
        RECT client{};
        GetClientRect(host.hwnd(), &client);
        settle(window, [&] {
            return window.stage.XamlRoot() && window.art.source && window.panel.ActualHeight() > 0 && IsWindowVisible(host.hwnd()) &&
                   std::abs(window.stage.ActualWidth() * window.dpi - client.right) < 2 &&
                   std::abs(window.stage.ActualHeight() * window.dpi - (client.bottom - 36)) < 2;
        });
        std::fprintf(stderr, "Stage %.1fx%.1f\n",window.stage.ActualWidth(),window.stage.ActualHeight());
        checkHeader(window);
        checkLabels(window.root);
    };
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
        waitForLayout();
        if (window.scene.page != page || window.selection.ActualWidth() != window.tabs[page].ActualWidth())
            throw std::runtime_error("Wrong active Settings tab");
        if (page < 2) { auto end = GetTickCount64()+450; settle(window,[&]{return GetTickCount64()>end;}); capture(window.stage,(light?"light-":"dark-")+std::to_string(page)); }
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
    auto child = winrt::Microsoft::UI::GetWindowFromWindowId(window.source.SiteBridge().WindowId());
    for (auto [width, height] : {std::pair{910, 680}, std::pair{1280, 760}, std::pair{720, 480}}) {
        SetWindowPos(host.hwnd(), nullptr, 0, 0, width, height, SWP_NOZORDER);
        sync();
        waitForLayout();
        // Windows may clamp the requested width to the monitor's tracking limit.
        RECT bounds{};
        GetClientRect(host.hwnd(), &bounds);
        window.navigate(0, false);
        waitForLayout();
        capture(window.stage,(light?"light-":"dark-")+std::to_string(width));
        window.navigate(3, false);
        waitForLayout();
        POINT corner{bounds.right - 2, bounds.bottom - 2};
        ClientToScreen(host.hwnd(), &corner);
        auto point = MAKELPARAM(corner.x, corner.y);
        auto target = WindowFromPoint(corner);
        std::ofstream("edges.txt", std::ios::app) << width << " corner " << (target==host.hwnd()?"host":target==child?"child":IsChild(host.hwnd(), target)?"nested":"outside") << std::endl;
        std::fprintf(stderr,"Corner routed to %s\n", target==child?"child":target==host.hwnd()?"host":"other");
        if (SendMessageW(child, WM_NCHITTEST, 0, point) != HTTRANSPARENT ||
            SendMessageW(host.hwnd(), WM_NCHITTEST, 0, point) != HTBOTTOMRIGHT || window.scene.page != 3)
            throw std::runtime_error("Resizing Settings lost its page or blocked its resize corner");
    }
    const auto normal = host.frame();
    for (bool maximize : {true, false}) {
        host.toggleMaximized();
        sync();
        waitForLayout();
        if (host.maximized() != maximize || host.frame() != normal)
            throw std::runtime_error("Maximizing Settings lost the restored window size");
    }
    // A theme reveal must survive a second click before the first one ends.
    for (int i = 0; i < 2; ++i) {
        light = !light;
        sync();
        window.stage.UpdateLayout();
        checkHeader(window);
        if (window.root.RequestedTheme() != (light ? graphite::x::ElementTheme::Light : graphite::x::ElementTheme::Dark) ||
            window.stage.Children().Size() > 2 || window.scene.page != 3)
            throw std::runtime_error("Theme reveal lost the active settings page");
    }
    window.run("reduce:1");
    light = !light;
    sync();
    window.stage.UpdateLayout();
    checkHeader(window);
    if (window.revealEnd.count() || window.stage.Children().Size() != 1)
        throw std::runtime_error("Reduced motion left a theme transition running");
    window.run("page:1");
    for (bool accept : {false, true}) {
        auto state = provider.pageState(light);
        state.confirm = true;
        answer.clear();
        window.sync(36, state);
        auto card = window.question.Content().as<graphite::Stack>();
        settle(window, [&] { return card.ActualHeight() > 0; });
        checkLabels(card);
        if (!accept) {
            auto element = card.as<graphite::x::DependencyObject>();
            while (auto parent = graphite::media::VisualTreeHelper::GetParent(element)) {
                element = parent;
                if (auto e = element.try_as<graphite::Element>(); e && e.Name() == L"BackgroundElement") {
                    capture(e, light?"light-confirm":"dark-confirm");
                    break;
                }
            }
            capture(card, light?"light-card":"dark-card");
        }
        auto actions = card.Children().GetAt(2).as<graphite::Stack>();
        auto action = actions.Children().GetAt(accept ? 1 : 0).as<graphite::Button>();
        if (card.ActualWidth() > 360 || action.ActualWidth() > 120)
            throw std::runtime_error("Liquid glass confirmation lost its compact layout");
        graphite::x::Automation::Peers::ButtonAutomationPeer(action).Invoke();
        settle(window, [&] { return !answer.empty(); });
        if (answer != (accept ? "confirm" : "cancel")) throw std::runtime_error("Wrong liquid glass action");
        sync();
    }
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
