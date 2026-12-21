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
#include <thread>
#include <winrt/Microsoft.UI.Input.h>
#include <atomic>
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
void capture(graphite::Window& win, const std::string& id, graphite::Element node = nullptr)
{
    using namespace winrt::Windows::Graphics::Imaging;
    using namespace winrt::Windows::Storage::Streams;
    graphite::media::Imaging::RenderTargetBitmap target;
    waitFor(target.RenderAsync(node ? node : win.stage.as<graphite::Element>()));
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
                               .applyWindowTheme = [](WindowThemeMode, const std::string&) {},
                               .nativePage = true});
    provider.start(storage);
    provider.onAction({provider.id(), SettingsProvider::kPanelId, settings_action::kOpenWindow, 0});
    ProviderWindow host;
    const auto& spec = storage.windowSpec.value();
    if (!host.create(GetModuleHandleW(nullptr), compositor, device, {0, 0, 1070, 802}, spec.minSize.value(), false,
                     spec.resizable, spec.maximizable, {}))
        throw std::runtime_error("could not create the Settings host");
    std::string answer;
    graphite::Window window(host.hwnd(), device, host.root(), [&](const std::string& command) {
        if (command == "cancel" || command == "confirm") answer = command;
        return provider.pageAction(command);
    });
    auto sync = [&] { window.sync(36, provider.pageState(light)); };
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
    for (auto [width, height] : {std::pair{910, 680}, std::pair{1280, 760}, std::pair{720, 480}}) {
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
        auto items = window.mode.Flyout().as<graphite::ui::MenuFlyout>().Items();
        if (items.Size() != 3 || window.s.systemTheme != system || window.root != root ||
            !items.GetAt(system ? 2 : light ? 0 : 1).as<graphite::ui::RadioMenuFlyoutItem>().IsChecked())
            throw std::runtime_error("System preference did not update in place");
    }
    // This pointer probe runs only on the isolated Windows runner.
    SetWindowPos(host.hwnd(), HWND_TOP, 20, 20, 820, 560, SWP_SHOWWINDOW);
    SetForegroundWindow(host.hwnd());
    sync();
    waitForLayout();
    auto pause = [&](unsigned ms) { auto end = GetTickCount64() + ms; settle(window, [&]{ return GetTickCount64() > end; }); };
    std::ofstream log("motion.txt",std::ios::app);
    log << "Light: " << light << std::endl;
    for (int probe : {0,1}) {
        const auto before = host.frame();
        POINT pt{LONG(before.width)-3, probe == 0 ? LONG(before.height/2) : LONG(before.height)-3};
        ClientToScreen(host.hwnd(), &pt);
        if (!SetCursorPos(pt.x, pt.y)) { log << "No interactive cursor " << GetLastError() << std::endl; continue; }
        pause(90);
        POINT real{}; GetCursorPos(&real);
        if (WindowFromPoint(real) != host.hwnd() || std::abs(real.x - pt.x)>1 || std::abs(real.y-pt.y)>1) {
            log << "No cursor at the width grip " << real.x << "," << real.y << std::endl;
            continue;
        }
        std::atomic<bool> done{false};
        std::thread mouse([&]{
            mouse_event(MOUSEEVENTF_LEFTDOWN,0,0,0,0);
            Sleep(70);
            for (int step = 1; step <= 6; ++step) {
                SetCursorPos(pt.x + 6*step, pt.y + (probe ? 6*step : 0));
                Sleep(26);
            }
            mouse_event(MOUSEEVENTF_LEFTUP,0,0,0,0);
            done = true;
        });
        settle(window,[&]{return done.load();});
        mouse.join();
        pause(120);
        sync();
        waitForLayout();
        auto after = host.frame();
        log << "Drag " << probe << " " << before.width << "x" << before.height << " -> " << after.width << "x" << after.height << std::endl;
    }
    window.navigate(0,false);
    sync();
    waitForLayout();
    pause(450);
    capture(window,light?"light":"dark");
    auto& demo=window.samples[2];
    auto onMove=graphite::x::Input::PointerEventHandler([&](auto&&,graphite::x::Input::PointerRoutedEventArgs const& e){
        auto loc=e.GetCurrentPoint(window.stage).Position();
        log<<"Move on "<<winrt::to_string(winrt::get_class_name(e.OriginalSource()))<<" at "<<loc.X<<","<<loc.Y<<" handled="<<e.Handled()<<std::endl;
    });
    window.stage.AddHandler(graphite::x::UIElement::PointerMovedEvent(),onMove,true);
    auto onEnter=graphite::x::Input::PointerEventHandler([&](auto&&,graphite::x::Input::PointerRoutedEventArgs const& e){
        log<<"PointerEntered Hybrid, handled="<<e.Handled()<<std::endl;
    });
    auto parent=demo.image.as<graphite::x::DependencyObject>();
    while(parent && !parent.try_as<graphite::Button>()) parent=graphite::media::VisualTreeHelper::GetParent(parent);
    auto hybrid=parent.as<graphite::Button>();
    hybrid.AddHandler(graphite::x::UIElement::PointerEnteredEvent(),onEnter,true);
    auto move = [&](graphite::Element const& node){
        auto pos=node.TransformToVisual(nullptr).TransformPoint({float(node.ActualWidth()/2),float(node.ActualHeight()/2)});
        POINT pt{window.viewport.X+LONG(pos.X*window.dpi),window.viewport.Y+LONG(pos.Y*window.dpi)};
        ClientToScreen(host.hwnd(),&pt);
        log<<"Target "<<pt.x<<" "<<pt.y<<std::endl;
        mouse_event(MOUSEEVENTF_MOVE|MOUSEEVENTF_ABSOLUTE, (pt.x*65536+32768)/GetSystemMetrics(SM_CXSCREEN),
                    (pt.y*65536+32768)/GetSystemMetrics(SM_CYSCREEN),0,0);
        pause(25);
        mouse_event(MOUSEEVENTF_MOVE,1,1,0,0);
    };
    auto click=[&](graphite::Element const& node){
        move(node);
        pause(70);
        mouse_event(MOUSEEVENTF_LEFTDOWN,0,0,0,0);
        pause(85);
        mouse_event(MOUSEEVENTF_LEFTUP,0,0,0,0);
        pause(65);
    };
    int pacing=0;
    auto token=graphite::media::CompositionTarget::Rendering([&](auto&&, auto&&){++pacing;});
    auto wallStart=GetTickCount64();
    pause(450);
    log<<"Empty XAML rendering callbacks: "<<pacing<<" in "<<GetTickCount64()-wallStart<<"ms"<<std::endl;
    graphite::media::CompositionTarget::Rendering(token);
    move(demo.image);
    auto start=GetTickCount64();
    unsigned ticks=0;
    float prev=demo.progress;
    settle(window,[&]{
        if (prev!=demo.progress) { ++ticks; prev=demo.progress; }
        return demo.progress==1 || GetTickCount64()-start > 900;
    });
    log << "Hybrid intermediate updates: " << ticks << " in " << GetTickCount64()-start << "ms" << std::endl;
    auto buttonParent=demo.image.as<graphite::x::DependencyObject>();
    for(int j=0;j<9 && buttonParent;++j){
        if(auto b=buttonParent.try_as<graphite::Button>()){
            log<<"IsPointerOver: "<<b.IsPointerOver()<<" target: "<<demo.hover.to<<std::endl;
            break;
        }
        buttonParent=graphite::media::VisualTreeHelper::GetParent(buttonParent);
    }
    capture(window,light?"light-hover":"dark-hover");
    move(window.mode);
    pause(130);
    log<<"Mouse-out progress at 130 ms: "<<demo.progress<<std::endl;
    pause(155);
    log<<"Mouse-out at rest: "<<demo.progress<<std::endl;
    for(auto j : {0, 1, 2}){
        auto& sample=window.samples[j];
        move(sample.image);
        pause(120);
        log<<"Card "<<j<<" during hover "<<sample.progress<<std::endl;
        pause(225);
        log<<"Card "<<j<<" at rest "<<sample.progress<<std::endl;
    }
    click(window.samples[2].image);
    sync();
    pause(350);
    log<<"Style after click: "<<window.s.style<<" hover: "<<hybrid.IsPointerOver()<<" progress: "<<demo.progress<<std::endl;
    capture(window,light?"light-style-click":"dark-style-click");
    hybrid.RemoveHandler(graphite::x::UIElement::PointerEnteredEvent(),onEnter);
    window.stage.RemoveHandler(graphite::x::UIElement::PointerMovedEvent(),onMove);
    move(window.mode);
    pause(250);
    window.run("collapse");
    start=GetTickCount64();
    auto last=window.scene.now;
    ticks=0;
    settle(window,[&]{
        if(last!=window.scene.now) { ++ticks; last=window.scene.now; }
        return !window.scene.moving || GetTickCount64()-start > 1200;
    });
    log << "Preview motion: " << ticks << " in " << GetTickCount64()-start << "ms" << std::endl;
    move(window.tabs[3]);
    pause(140);
    capture(window,light?"light-shortcut-hover":"dark-shortcut-hover");
    click(window.tabs[3]);
    log<<"Selected tab after pointer click: "<<window.scene.page<<std::endl;
    capture(window,light?"light-shortcut-click":"dark-shortcut-click");
    pause(390);
    capture(window,light?"light-shortcut-rest":"dark-shortcut-rest");
    click(window.mode);
    pause(420);
    auto menu=window.mode.Flyout().as<graphite::ui::MenuFlyout>();
    auto system=menu.Items().GetAt(2).as<graphite::ui::RadioMenuFlyoutItem>();
    log<<"System menu size: "<<system.ActualWidth()<<" x "<<system.ActualHeight()<<std::endl;
    if(system.ActualWidth()>1){
        try{
            auto item=system.as<graphite::Element>();
            for(int i=0;i<9 && item.Parent();++i){
                if(auto node=item.Parent().try_as<graphite::Element>(); node && node.ActualWidth()<300) item=node;
                else break;
            }
            capture(window,light?"light-menu":"dark-menu",item);
        }catch(...){ log<<"Popup render unavailable"<<std::endl; }
        click(system);
        pause(150);
        sync();
        log<<"System mode on pointer click: "<<window.s.systemTheme<<std::endl;
    }
    menu.Hide();
    pause(250);
    move(window.tabs[0]);
    window.navigate(3,false);
    sync();
    waitForLayout();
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
