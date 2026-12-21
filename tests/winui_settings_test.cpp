// CTest runs the actual, unpackaged executable so the manifest, runtime,
// resources and both UI queues are the same as when the gear is clicked.
#include "platform/winui/graphite.h"
#include "platform/element_painting.h"
#include "platform/provider_window.h"
#include "platform/render_layer.h"
#include "providers/system/settings_provider.h"
#include "core/tokens_json.h"
#include "panel_host.h"

#include <winrt/Microsoft.UI.Interop.h>
#include <winrt/Microsoft.UI.Xaml.Automation.Peers.h>
#include <winrt/Microsoft.UI.Xaml.Automation.Provider.h>
#include <cmath>
#include <dwmapi.h>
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
void captureDesktop(HWND hwnd, const std::string& id)
{
    using namespace winrt::Windows::Graphics::Imaging;
    using namespace winrt::Windows::Storage::Streams;
    RECT r{};
    GetWindowRect(hwnd, &r);
    int width = r.right - r.left, height = r.bottom - r.top;
    DwmFlush();
    HDC source = GetDC(nullptr), dest = CreateCompatibleDC(source);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* data = nullptr;
    auto bitmap = CreateDIBSection(source, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    auto old = SelectObject(dest, bitmap);
    auto ok = BitBlt(dest, 0, 0, width, height, source, r.left, r.top, SRCCOPY | CAPTUREBLT);
    std::vector<uint8_t> pixels;
    if (ok) pixels.assign(static_cast<uint8_t*>(data), static_cast<uint8_t*>(data) + width * height * 4);
    SelectObject(dest, old);
    DeleteObject(bitmap);
    DeleteDC(dest);
    ReleaseDC(nullptr, source);
    if (!ok) throw std::runtime_error("Unable to capture popup");
    InMemoryRandomAccessStream stream;
    auto encoder = waitFor(BitmapEncoder::CreateAsync(BitmapEncoder::PngEncoderId(), stream));
    encoder.SetPixelData(BitmapPixelFormat::Bgra8, BitmapAlphaMode::Ignore, width, height, 96, 96, pixels);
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
    auto symbol = window.mode.Content().try_as<graphite::Image>();
    if (title.Text() != L"Cup Island" || logo.Visibility() != x::Visibility::Visible || title.ActualWidth() <= 0 ||
        origin.X < 0 || origin.X + title.ActualWidth() > pos.X || pos.X + window.mode.ActualWidth() > firstTab.X ||
        window.mode.ActualWidth() < 32 || window.mode.ActualWidth() > 36 || window.mode.ActualHeight() > 36 ||
        window.mode.Background().as<Brush>().Color().A || !window.mode.IsHitTestVisible() || !symbol || !symbol.Source())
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
    SettingsProvider provider({.copyLogs = [] { return true; },
                               .captureKeys = [](bool) {},
                               .version = "1.0",
                               .checkForUpdates = [](auto done) { done(CheckOutcome::UpToDate, ""); },
                               .setCoverColours = [](bool) {},
                               .setGlass = [](bool) {},
                               .setGlassStyle = [](GlassStyle) {},
                               .applyWindowTheme = [](WindowThemeMode, const std::string&) {},
                               .nativePage = true});
    provider.start(storage);
    provider.onAction({provider.id(), SettingsProvider::kPanelId, settings_action::kOpenWindow, 0});
    ProviderWindow host;
    const auto& spec = storage.windowSpec.value();
    graphite::Window* client = nullptr;
    if (!host.create(GetModuleHandleW(nullptr), compositor, device, {0, 0, 1070, 802}, spec.minSize.value(), false,
                     spec.resizable, spec.maximizable, {.onResized = [&](Vec2) {
                         if (client) client->sync(36, provider.pageState(light));
                     }}))
        throw std::runtime_error("could not create the Settings host");
    std::string answer;
    graphite::Window window(host.hwnd(), device, host.root(), [&](const std::string& command) {
        if (command == "cancel" || command == "confirm") {
            answer = command;
            if (!storage.questions.empty()) {
                auto question = std::move(storage.questions.back());
                storage.questions.pop_back();
                if (command == "confirm") provider.onAction({provider.id(), {}, question.confirmAction, 0, {}, kSettingsWindowId});
                return std::string{};
            }
        }
        return provider.pageAction(command);
    });
    auto sync = [&] { window.sync(36, provider.pageState(light)); };
    client = &window;
    host.raiseToastsAboveChildren();
    auto waitForLayout = [&] {
        settle(window, [&] {
            return window.stage.XamlRoot() && window.art.source && window.panel.ActualHeight() > 0 && IsWindowVisible(host.hwnd()) &&
                   std::abs(window.stage.ActualWidth() * window.dpi - window.viewport.Width) < 2 &&
                   std::abs(window.stage.ActualHeight() * window.dpi - window.viewport.Height) < 2;
        });
        checkHeader(window);
        checkLabels(window.root);
    };
    if (light) SetWindowPos(host.hwnd(), nullptr, 0, 0, 720, 600, SWP_NOZORDER);
    std::fprintf(stderr, "Showing Settings\n");
    host.drawThenShow(sync);
    waitForLayout();
    if (!window.scene.session || !window.scene.playing || window.scene.volume != 0)
        throw std::runtime_error("Settings did not start the preview sample at zero volume");
    settle(window, [&] { return window.scene.position >= .15f; });
    window.run("session");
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
        settle(window, [&] { return window.panel.Opacity() == 1 && window.panel.Translation().x == 0; });
        if (window.scene.page != page || std::abs(window.selection.ActualWidth() * window.selection.Scale().x - window.tabs[page].ActualWidth()) > .01)
            throw std::runtime_error("Wrong active Settings tab");
        auto& tab = window.tabs[page];
        for (auto key : {L"ButtonBackgroundPointerOver", L"ButtonBackgroundPressed"}) {
            auto fill = tab.Resources().Lookup(winrt::box_value(winrt::hstring(key))).as<graphite::Brush>();
            if (fill.Color().A) throw std::runtime_error("A second tab background covers the moving selection");
        }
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
            for (int i = 0; i < 3; ++i) {
                auto& sample = window.samples[i];
                auto base = sample.background.Color();
                window.hoverStyle(i, true);
                sample.hover.began -= sample.hover.duration / 2;
                window.renderMotion();
                if (sample.progress <= 0 || sample.progress >= 1 || sample.background.Color() == base)
                    throw std::runtime_error("Style hover skipped the intermediate shape or colour");
                window.hoverStyle(i, false);
                if (sample.hover.from != sample.progress) throw std::runtime_error("Style hover jumped on reversal");
            }
            settle(window, [&] { return !window.rendering; });
            for (auto& sample : window.samples)
                if (sample.progress != 0) throw std::runtime_error("Style thumbnail failed to return to rest");
        }
        if (page == 2 && !window.s.cover) throw std::runtime_error("Music colour controls did not open");
        if (page == 3 && (!window.hideKeys || window.s.record != 3)) throw std::runtime_error("Missing shortcut recorder");
        if (page == 4 && window.s.record != -1) throw std::runtime_error("Shortcut capture continued on General");
        if (page == 5 && window.s.status != "Up to date") throw std::runtime_error("Missing update result");
    }
    // Check both button states without depending on the runner's audio device.
    for (bool session : {true, false}) {
        window.scene.changeSession(session);
        window.scene.playing = false;
        window.frame(true);
        if (!window.musicIcon.Source() || window.musicCaption.Text() != (session ? L"Stop music" : L"Start music"))
            throw std::runtime_error("Preview music button lost its icon or label");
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
    MINMAXINFO limits{};
    SendMessageW(host.hwnd(), WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&limits));
    for (auto [width, height] : {std::pair{1280L, 760L}, std::pair{limits.ptMinTrackSize.x, limits.ptMinTrackSize.y}}) {
        SetWindowPos(host.hwnd(), nullptr, 0, 0, width, height, SWP_NOZORDER);
        sync();
        waitForLayout();
        // Windows may clamp the requested width to the monitor's tracking limit.
        RECT bounds{};
        GetClientRect(host.hwnd(), &bounds);
        auto checkEdge = [&](LONG x, LONG y, LRESULT expected) {
            POINT point{x, y};
            if (ChildWindowFromPointEx(host.hwnd(), point, CWP_SKIPINVISIBLE) != host.hwnd())
                throw std::runtime_error("XAML covers a native resize edge");
            ClientToScreen(host.hwnd(), &point);
            if (SendMessageW(host.hwnd(), WM_NCHITTEST, 0, MAKELPARAM(point.x, point.y)) != expected)
                throw std::runtime_error("Wrong resize cursor");
        };
        checkEdge(2, bounds.bottom / 2, HTLEFT);
        checkEdge(bounds.right - 2, bounds.bottom / 2, HTRIGHT);
        checkEdge(bounds.right / 2, bounds.bottom - 2, HTBOTTOM);
        checkEdge(bounds.right - 2, bounds.bottom - 2, HTBOTTOMRIGHT);
        auto right = window.scroll.TransformToVisual(window.root).TransformPoint({float(window.scroll.ActualWidth()), 0});
        if (std::abs(right.X - window.root.ActualWidth()) > 1 || window.scene.page != 3)
            throw std::runtime_error("Resize inset the scrollbar or lost the active page");
        if (bounds.right < limits.ptMinTrackSize.x || bounds.bottom < limits.ptMinTrackSize.y ||
            window.left.ActualWidth() * window.dpi < settings::panelIslandExtent().x ||
            std::abs(window.scene.previewScale * window.dpi - 1.f) > .001f)
            throw std::runtime_error("Settings can shrink the full-size preview");
    }
    const auto normal = host.frame();
    for (bool maximize : {true, false}) {
        host.toggleMaximized();
        sync();
        waitForLayout();
        if (host.maximized() != maximize || host.frame() != normal)
            throw std::runtime_error("Maximizing Settings lost the restored window size");
    }
    // Follow Windows without a palette change, then explicitly pick the same colour.
    for (bool system : {true, false}) {
        auto root = window.root;
        window.run(system ? "window:0" : light ? "window:1" : "window:2");
        sync();
        auto menu = window.mode.Flyout().as<graphite::ui::Flyout>();
        menu.ShowAt(window.mode);
        auto choices = menu.Content().as<graphite::Stack>();
        settle(window, [&] { return choices.Children().Size() > 0 && choices.ActualHeight() > 0; });
        auto items = choices.Children();
        if (items.Size() != 3 || window.s.systemTheme != system || window.root != root ||
            menu.Placement() != graphite::ui::Primitives::FlyoutPlacementMode::Bottom)
            throw std::runtime_error("System preference did not update in the dropdown below the theme button");
        for (unsigned i = 0; i < items.Size(); ++i) {
            auto item = items.GetAt(i).as<graphite::Button>();
            const bool active = i == (system ? 2u : light ? 0u : 1u);
            if (bool(item.Background().as<graphite::Brush>().Color().A) != active)
                throw std::runtime_error("The theme dropdown highlights the wrong row");
        }
        if (!system) {
            auto finish = GetTickCount64() + 325;
            settle(window, [&] { return GetTickCount64() >= finish; });
            captureDesktop(host.hwnd(), light ? "light-popup" : "dark-popup");
            const float realDpi = window.dpi;
            for (float sampleDpi : {1.25f, 1.5f}) {
                window.dpi = sampleDpi;
                for (auto& ink : window.controlInk) {
                    auto glyph = ink.image.get();
                    if (!glyph) continue;
                    window.drawControlInk(ink, glyph);
                    if (std::abs(glyph.Width() * sampleDpi - ink.surface.width) > .001 ||
                        std::abs(glyph.Height() * sampleDpi - ink.surface.height) > .001)
                        throw std::runtime_error("Settings ink raster does not match the physical layout");
                }
                std::ofstream("motion.txt", std::ios::app) << "Verified " << sampleDpi * 100 << "% raster scale, light=" << light << "\n";
            }
            window.dpi = realDpi;
            for (auto& ink : window.controlInk)
                if (auto glyph = ink.image.get()) window.drawControlInk(ink, glyph);
        }
        menu.Hide();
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
        state.confirm = Dialog{.title = "Turn on liquid glass?", .message = "This effect uses more GPU and battery.", .confirmLabel = "Turn on"};
        answer.clear();
        window.sync(36, state);
        auto card = window.question.Content().as<graphite::Stack>();
        settle(window, [&] { return card.ActualHeight() > 0; });
        checkLabels(card);
        auto actions = card.Children().GetAt(2).as<graphite::Stack>();
        auto action = actions.Children().GetAt(accept ? 1 : 0).as<graphite::Button>();
        if (card.ActualWidth() > 360 || action.ActualWidth() > 120)
            throw std::runtime_error("Liquid glass confirmation lost its compact layout");
        graphite::x::Automation::Peers::ButtonAutomationPeer(action).Invoke();
        settle(window, [&] { return !answer.empty(); });
        if (answer != (accept ? "confirm" : "cancel")) throw std::runtime_error("Wrong liquid glass action");
        sync();
    }
    window.run("page:3");
    window.run("edit:1");
    window.run("key:Ctrl+Alt+J");
    for (bool accept : {false, true}) {
        window.run("resetkeys");
        auto state = provider.pageState(light);
        if (state.keys.at(1) != "Ctrl+Alt+J" || storage.questions.size() != 1)
            throw std::runtime_error("Shortcut reset must ask before changing the saved keys");
        state.confirm = storage.questions.back();
        answer.clear();
        window.sync(36, state);
        auto card = window.question.Content().as<graphite::Stack>();
        settle(window, [&] { return card.ActualHeight() > 0; });
        auto actions = card.Children().GetAt(2).as<graphite::Stack>();
        graphite::x::Automation::Peers::ButtonAutomationPeer(actions.Children().GetAt(accept ? 1 : 0).as<graphite::Button>()).Invoke();
        settle(window, [&] { return !answer.empty(); });
        if (answer != (accept ? "confirm" : "cancel") || (provider.pageState(light).keys.at(1) == "Ctrl+Alt+J") == accept)
            throw std::runtime_error("Shortcut reset did not respect the dialog answer");
        sync();
    }
    window.run("logs");
    if (storage.toasts.size() != 1 || storage.toasts.back().text != "Logs copied" || storage.toasts.back().kind != ToastKind::Success)
        throw std::runtime_error("Copy logs skipped the app's success toast");
    const auto time = graphite::now();
    OpenWindow toastWindow;
    toastWindow.content.title = "Settings";
    auto toast = storage.toasts.back();
    toast.id = 1;
    toast.duration = tokens().toastNoteDuration;
    toast.until = time + toast.duration;
    toastWindow.toasts.push_back(toast);
    auto toastScene = windowLayout(toastWindow, host.clientSize(), 0, time, [&](const Text& t) { return measureText(device.dwrite(), t); });
    host.draw(toastScene, time);
    window.syncToasts(toastScene.pane, toastScene.toasts);
    if (toastScene.toasts.size() != 1 || window.toastCanvas.Children().Size() != 1)
        throw std::runtime_error("The native Settings page lost its host toast or pointer target");
    window.syncToasts(toastScene.pane, {});
    if (window.toastCanvas.Children().Size() != 0) throw std::runtime_error("A dismissed toast still covers the Settings page");
    provider.stop();
    client = nullptr;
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
