// CTest runs the actual, unpackaged executable so the manifest, runtime,
// resources and both UI queues are the same as when the gear is clicked.
#include "platform/winui/graphite.h"
#include "platform/element_painting.h"
#include "platform/provider_window.h"
#include "platform/pill_renderer.h"
#include "platform/render_layer.h"
#include "providers/system/settings_provider.h"
#include "core/tokens_json.h"
#include "panel_host.h"

#include <winrt/Microsoft.UI.Interop.h>
#include <winrt/Microsoft.UI.Xaml.Automation.Peers.h>
#include <winrt/Microsoft.UI.Xaml.Automation.Provider.h>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <stdexcept>

namespace {
using namespace cup;
using namespace cup::platform;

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
    auto header = window.root.Children().GetAt(0).as<Grid>();
    auto logo = header.Children().GetAt(0).as<Stack>();
    auto title = logo.Children().GetAt(1).as<Label>();
    auto origin = title.TransformToVisual(window.root).TransformPoint({0, 0});
    auto firstTab = window.tabs.front().TransformToVisual(window.root).TransformPoint({0, 0});
    auto anchor = window.themeAnchor.TransformToVisual(window.root).TransformPoint({0, 0});
    if (title.Text() != L"Cup Island" || logo.Visibility() != x::Visibility::Visible || title.ActualWidth() <= 0 ||
        origin.X < 0 || origin.X + title.ActualWidth() > firstTab.X || header.Children().Size() != 2 ||
        std::abs(anchor.X - window.themeCentre().X) > 1 || anchor.Y != 0 || window.themeCentre().Y >= 0)
        throw std::runtime_error("Misplaced Settings header or title-bar theme menu");
}

void openSettings(wuc::Compositor const& compositor, GraphicsDevice& device, bool light)
{
    // Exercise WinUI directly so a broken resource dictionary or empty XAML root fails the test.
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
    auto themeFrame = [&] {
        OpenWindow chrome;
        chrome.spec = spec;
        auto scene = windowLayout(chrome, host.clientSize(), 0, Ms{0});
        return addWindowThemeButton(scene, Glyph::SystemTheme);
    };
    if (!host.create(GetModuleHandleW(nullptr), compositor, device, {0, 0, 1070, 802}, spec.minSize.value(), false,
                     spec.resizable, spec.maximizable, {.onPressRelease = [&](Vec2 p, bool inside) {
                         if (client && inside && client->themeFrame.contains(p)) client->showThemeMenu();
                     }, .onResized = [&](Vec2) {
                         if (client) client->sync(themeFrame(), provider.pageState(light));
                     }, .onOutsideTitlePress = [&] {
                         if (client) client->dismissThemeMenu();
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
    auto sync = [&] { window.sync(themeFrame(), provider.pageState(light)); };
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
    // The bundled songs can fit the full card. Exercise overflow in each
    // real layout without changing the sample's metadata.
    const bool reduce = window.s.reducePreview;
    window.s.reducePreview = true;
    for (bool expanded : {false, true}) {
        window.scene.expand(expanded);
        window.frame(true);
        auto& marks = window.scene.marks;
        auto title = std::find_if(marks.begin(), marks.end(), [](const auto& m) { return m.marquee; });
        if (title == marks.end()) throw std::runtime_error("Missing preview title");
        title->kind = settings::Kind::CardText;
        title->text = std::string(100, 'W');
        window.syncMarquee();
        if (!window.titleVisual || title->kind != settings::Kind::ScrollingTitle)
            throw std::runtime_error("Long preview title did not scroll");
        title->kind = settings::Kind::CardText;
        title->text = "Hi";
        window.syncMarquee();
        if (window.titleVisual) throw std::runtime_error("Short preview title scrolled");
    }
    window.s.reducePreview = reduce;
    window.run("session");
    const auto appearance = window.panel;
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
        if (page == 1) {
            using namespace graphite;
            if (window.panel != appearance) throw std::runtime_error("Appearance was rebuilt on navigation");
            int menus = 0;
            bool icons = false;
            for (const auto& child : window.panel.Children()) {
                auto line = child.try_as<Grid>();
                if (!line || line.Children().Size() != 2) continue;
                auto control = line.Children().GetAt(1);
                if (auto combo = control.try_as<ui::ComboBox>()) {
                    if (combo.SelectedIndex() < 0) throw std::runtime_error("Missing default theme selection");
                    ++menus;
                }
                if (x::Automation::AutomationProperties::GetName(control) != L"Island theme") continue;
                auto group = control.as<Grid>().Children();
                auto buttons = group.GetAt(1).as<Stack>().Children();
                icons = buttons.Size() == 3;
                for (const auto& item : buttons) {
                    auto button = item.as<graphite::Button>();
                    icons = icons && button.Content().as<Grid>().Children().Size() == 2;
                    auto hover = button.Resources().Lookup(winrt::box_value(L"ButtonBackgroundPointerOver")).as<Brush>();
                    auto pressed = button.Resources().Lookup(winrt::box_value(L"ButtonBackgroundPressed")).as<Brush>();
                    if (hover.Color().A != 20 || pressed.Color().A != 28)
                        throw std::runtime_error("Segment hover or press background missing");
                }
            }
            if (menus != 3 || !icons) throw std::runtime_error("Missing island theme controls");
        }
        if (page == 2 && !window.s.cover) throw std::runtime_error("Music colour controls did not open");
        if (page == 2) {
            auto state = provider.pageState(light);
            state.reducePreview = true;
            state.live = NowPlaying{.title = "Preview track",
                                    .art = std::make_shared<ImageData>(ImageData{1, 1, {20, 60, 90, 255}}),
                                    .timeline = {.duration = Ms{60000}, .anchoredAt = graphite::now(), .playing = true}};
            window.sync(themeFrame(), state);
            window.frame(true);
            if (!window.scene.playing || window.music.Visibility() != graphite::x::Visibility::Collapsed ||
                !std::any_of(window.scene.marks.begin(), window.scene.marks.end(), [&](const auto& m) { return m.art == state.live->art; }))
                throw std::runtime_error("Live media did not replace the sample");
            window.run("collapse");
            auto pillTitle = window.titleVisual;
            window.run("expand");
            if (!window.scene.open || (pillTitle && pillTitle.IsVisible()) || window.previousPlayer.Children().Size())
                throw std::runtime_error("Expanded preview retained the compact title");
            sync();
            window.frame(true);
            if (window.scene.playing || !window.scene.session || window.music.Visibility() != graphite::x::Visibility::Visible)
                throw std::runtime_error("Sample player did not return after live media");
        }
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
    OpenWindow chrome;
    chrome.spec = spec;
    auto scene = windowLayout(chrome, host.clientSize(), 0, Ms{0});
    const auto button = addWindowThemeButton(scene, Glyph::SystemTheme);
    host.draw(scene, graphite::now());
    const auto point = MAKELPARAM(int(button.x + button.width / 2), int(button.height / 2));
    // Follow Windows without a palette change, then explicitly pick the same colour.
    for (bool system : {true, false}) {
        auto root = window.root;
        window.run(system ? "window:0" : light ? "window:1" : "window:2");
        sync();
        auto menu = window.themeFlyout;
        auto choices = menu.Content().as<graphite::Stack>();
        if (menu.AreOpenCloseAnimationsEnabled())
            throw std::runtime_error("Default popup transition would stack with the theme menu animation");
        if (system) settle(window, [&] { return choices.Children().Size() == 3; });
        SendMessageW(host.hwnd(), WM_LBUTTONDOWN, MK_LBUTTON, point);
        if (menu.IsOpen()) throw std::runtime_error("Theme menu opened before a completed click");
        SendMessageW(host.hwnd(), WM_LBUTTONUP, 0, point);
        settle(window, [&] { return menu.IsOpen() && choices.ActualHeight() > 0; });
        auto items = choices.Children();
        if (items.Size() != 3 || window.s.systemTheme != system || window.root != root ||
            menu.Placement() != graphite::ui::Primitives::FlyoutPlacementMode::Bottom)
            throw std::runtime_error("System preference did not update in the dropdown below the theme button");
        for (unsigned i = 0; i < items.Size(); ++i) {
            auto item = items.GetAt(i).as<graphite::Button>();
            auto caption = item.Content().as<graphite::Stack>();
            auto icon = caption.Children().GetAt(0).as<graphite::Image>();
            if (!icon.Source()) throw std::runtime_error("Missing theme option icon");
            const bool active = i == (system ? 2u : light ? 0u : 1u);
            if (bool(item.Background().as<graphite::Brush>().Color().A) != active)
                throw std::runtime_error("The theme dropdown highlights the wrong row");
        }
        if (system) {
            SendMessageW(host.hwnd(), WM_LBUTTONDOWN, MK_LBUTTON, point);
            if (!menu.IsOpen()) throw std::runtime_error("Theme button dismissed its menu before release");
            SendMessageW(host.hwnd(), WM_LBUTTONUP, 0, point);
        } else {
            // Exercise non-client dismissal without entering the OS move loop.
            SendMessageW(host.hwnd(), WM_NCLBUTTONDOWN, HTNOWHERE, 0);
        }
        settle(window, [&] { return !menu.IsOpen(); });
        if (window.s.systemTheme != system) throw std::runtime_error("Dismissing the menu changed the theme");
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
        window.sync(themeFrame(), state);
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
        window.sync(themeFrame(), state);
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
    // Exercise real compositor paths with no desktop capture or registry writes.
    if (light) {
        auto stage = compositor.CreateContainerVisual();
        stage.RelativeSizeAdjustment({1, 1});
        host.root().Children().InsertAtTop(stage);
        auto renderer = std::make_unique<PillRenderer>();
        renderer->setWindow(host.hwnd());
        const Tokens saved = tokens();
        Tokens original = saved;
        original.reducedMotion = false;
        setTokens(original);
        if (!IsWindowVisible(host.hwnd())) throw std::runtime_error("Island test host is hidden");
        Scene pill;
        pill.size = {160, 36};
        pill.offset = {48, 0};
        std::fprintf(stderr, "Building the desktop island\n");
        renderer->build(compositor, stage, pill);
        // A single message pump can finish before the first content callback.
        auto queue = winrt::Windows::System::DispatcherQueue::GetForCurrentThread();
        bool ready = false;
        if (!queue.TryEnqueue(winrt::Windows::System::DispatcherQueuePriority::Low, [&] { ready = true; }))
            throw std::runtime_error("Island queue unavailable");
        settle(window, [&] { return ready; });
        auto change = [&](Tokens palette) {
            setTokens(palette);
            renderer->changeTheme(pill);
        };
        std::fprintf(stderr, "Switching the desktop theme\n");
        change(withTheme(original, "Paper"));
        if (stage.Children().Count() != 2) throw std::runtime_error("Missing outgoing island");
        std::fprintf(stderr, "Interrupting the desktop reveal\n");
        change(original);
        if (stage.Children().Count() != 2) throw std::runtime_error("Interrupted theme left an extra island");
        settle(window, [&] { return stage.Children().Count() == 1; });
        std::fprintf(stderr, "Checking reduced motion\n");
        Tokens reduced = original;
        reduced.reducedMotion = true;
        change(reduced);
        if (stage.Children().Count() != 1) throw std::runtime_error("Reduced motion started a reveal");
        setTokens(saved);
        host.root().Children().Remove(stage);
    }
    std::fprintf(stderr, "Closing Settings\n");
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
