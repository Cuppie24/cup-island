#include "platform/winui/graphite.h"
#include "platform/log.h"
#include "platform/provider_window.h"
#include "platform/watchdog.h"
#include <commctrl.h>
#include <winrt/Microsoft.UI.Interop.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <winrt/Microsoft.UI.Input.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <cmath>
#include <tuple>

namespace cup::platform::graphite
{
namespace
{
constexpr UINT_PTR timerId = 0x435550;
LRESULT CALLBACK messages(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data)
{
    auto& window = *reinterpret_cast<Window*>(data);
    if (msg == WM_GETMINMAXINFO) {
        const auto result = DefSubclassProc(hwnd, msg, wp, lp);
        auto& info = *reinterpret_cast<MINMAXINFO*>(lp);
        info.ptMinTrackSize.x = std::max(info.ptMinTrackSize.x, LONG(window.minTrack.x));
        info.ptMinTrackSize.y = std::max(info.ptMinTrackSize.y, LONG(window.minTrack.y));
        return result;
    }
    if (msg == WM_DPICHANGED) {
        const auto result = DefSubclassProc(hwnd, msg, wp, lp);
        if (window.ready) guardedTask("Settings display scale", [&] { window.sync(window.themeFrame, window.s); });
        return result;
    }
    if (msg != WM_TIMER || wp != timerId) return DefSubclassProc(hwnd, msg, wp, lp);
    guardedTask("WinUI preview", [&] { window.frame(); });
    return 0;
}

auto updateRows(const SettingsState& s)
{
    return std::tie(s.offer, s.installing, s.problem, s.mandatory, s.download, s.canCheck, s.checking, s.status, s.version, s.notes);
}

// A code-only Win32 host has no App.xaml compiler to generate this adapter.
// WinUI queries the application for types while loading its theme dictionaries,
// before a Grid or a DesktopWindowXamlSource can supply local resources.
struct IslandApp : x::ApplicationT<IslandApp, x::Markup::IXamlMetadataProvider>
{
    x::XamlTypeInfo::XamlControlsXamlMetaDataProvider controls;

    x::Markup::IXamlType GetXamlType(winrt::Windows::UI::Xaml::Interop::TypeName const& type)
    {
        return controls.GetXamlType(type);
    }
    x::Markup::IXamlType GetXamlType(winrt::hstring const& name) { return controls.GetXamlType(name); }
    winrt::com_array<x::Markup::XmlnsDefinition> GetXmlnsDefinitions() { return controls.GetXmlnsDefinitions(); }
};

// One XAML lifetime per UI thread. Closing Settings closes only its source,
// so reopening it can use the same dispatcher and XAML manager.
struct Runtime
{
    winrt::Microsoft::UI::Dispatching::DispatcherQueueController controller{nullptr};
    winrt::com_ptr<IslandApp> application;
    host::WindowsXamlManager manager{nullptr};
    Runtime()
    {
        using namespace winrt::Microsoft::UI::Dispatching;
        winrt::check_bool(
            LoadLibraryExW(L"Microsoft.WindowsAppRuntime.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32));
        if (!DispatcherQueue::GetForCurrentThread()) controller = DispatcherQueueController::CreateOnCurrentThread();
        application = winrt::make_self<IslandApp>();
        // An island has no XAML Window or application event loop. The XAML
        // thread is not available for Application properties until this call.
        manager = host::WindowsXamlManager::InitializeForCurrentThread();
        x::Application::Current().UnhandledException([](auto&&, x::UnhandledExceptionEventArgs const& e) {
            logLine("Unhandled WinUI Settings error 0x%08x: %ls", static_cast<unsigned>(e.Exception()), e.Message().c_str());
        });
        application->Resources().MergedDictionaries().Append(ui::XamlControlsResources());
    }
};
thread_local std::unique_ptr<Runtime> runtime;
} // namespace

void ensureRuntime()
{
    if (!runtime) runtime = std::make_unique<Runtime>();
}

// Close XAML while the thread can still dispatch work. Waiting for thread
// teardown to release these objects can fail fast inside the framework.
void shutdownRuntime()
{
    if (!runtime) return;
    auto closing = std::move(runtime);
    closing->manager.Close();
    if (closing->controller) closing->controller.ShutdownQueue();
}

Window::Window(HWND hwnd, GraphicsDevice& graphics, wuc::ContainerVisual const& hostRoot, SettingsSurface::Action action,
               SettingsSurface::Notice post)
    : parent(hwnd), device(graphics), act(std::move(action)), notice(std::move(post)), paint(graphics)
{
    using namespace winrt::Microsoft::UI;
    stage.UseLayoutRounding(true);
    stage.PreviewKeyDown([this, life = alive](auto&&, x::Input::KeyRoutedEventArgs const& e) {
        if (!*life || s.confirm) return;
        auto key = static_cast<WPARAM>(e.OriginalKey());
        // The existing recorder owns modifiers, conflicts and double taps.
        if (s.record >= 0) {
            SendMessageW(parent, WM_KEYDOWN, key, 0);
            e.Handled(true);
        }
        else if (key == VK_TAB && GetKeyState(VK_CONTROL) < 0) {
            navigate((scene.page + (GetKeyState(VK_SHIFT) < 0 ? 5 : 1)) % 6);
            tabs[scene.page].Focus(x::FocusState::Keyboard);
            e.Handled(true);
        }
        else if (key == 'T' && GetKeyState(VK_CONTROL) < 0) {
            showThemeMenu();
            e.Handled(true);
        }
        else if (key == 'W' && GetKeyState(VK_CONTROL) < 0) {
            act("close");
            e.Handled(true);
        }
        else if (key == VK_ESCAPE) {
            if (scene.open) {
                scene.expand(false);
                frame(true);
            }
            else
                act("close");
            e.Handled(true);
        }
    });
    scene.volume = 0;
    scene.changeSession(true);
    try {
        source.Initialize(GetWindowIdFromWindow(parent));
        source.Content(stage);
        paper = hostRoot.Compositor().CreateSpriteVisual();
        hostRoot.Children().InsertAtTop(paper);
        winrt::check_bool(SetWindowSubclass(parent, messages, timerId, reinterpret_cast<DWORD_PTR>(this)));
    }
    catch (...) {
        *alive = false;
        guardedTask("Closing incomplete WinUI Settings", [&] {
            if (paper && paper.Parent()) paper.Parent().Children().Remove(paper);
            source.Close();
        });
        throw;
    }
}

Window::~Window()
{
    *alive = false;
    if (rendering) media::CompositionTarget::Rendering(rendering);
    KillTimer(parent, timerId);
    RemoveWindowSubclass(parent, messages, timerId);
    audio.stop();
    guardedTask("Closing WinUI Settings", [&] {
        if (paper && paper.Parent()) paper.Parent().Children().Remove(paper);
        if (question) question.Hide();
        source.Close();
    });
}

void Window::schedule()
{
    // Render just before XAML commits. One callback covers all active samples,
    // pointer updates and the player, and is detached when the window rests.
    const bool hovering = std::any_of(samples.begin(), samples.end(), [](auto& tile) {
        return tile.image && tile.progress != tile.hover.to;
    });
    const bool active = shown && ready && (previewDirty || scene.needsFrames() || hovering);
    if (active && rendering) return;
    KillTimer(parent, timerId);
    if (active) {
        rendering = media::CompositionTarget::Rendering([this, life = alive](auto&&, auto&&) {
            if (*life && shown) guardedTask("Settings motion", [&] { renderMotion(); });
        });
        return;
    }
    if (rendering) {
        media::CompositionTarget::Rendering(rendering);
        rendering = {};
    }
    if (!shown) return;
    const auto time = now();
    Ms delay = scene.playing ? 250ms : 61s;
    if (!scene.session && !scene.open && (!s.idle || scene.idleIsland.peek)) {
        if (auto wall = timeOfDay(scene.idleIsland, time)) delay = std::min(delay, nextMinute(*wall, time) - time);
    }
    if (scene.idleIsland.handleDue) delay = std::min(delay, *scene.idleIsland.handleDue - time);
    if (scene.volumeHover.deadline) delay = std::min(delay, *scene.volumeHover.deadline - time);
    if (revealEnd.count()) delay = std::min(delay, revealEnd - time);
    if (delay <= 60s) SetTimer(parent, timerId, UINT(std::max(Ms{1}, delay).count()), nullptr);
}

void Window::visible(bool value)
{
    // WM_SIZE also fires throughout a resize. SizeChanged repaints the new
    // preview, so don't render the old size again on each mouse movement.
    if (shown == value) return;
    shown = value;
    if (value) {
        source.SiteBridge().Show();
        frame(true);
    }
    else {
        source.SiteBridge().Hide();
        scene.playing = false;
        audio.stop();
        schedule();
    }
}

void Window::updateMinimum(int top, float displayScale)
{
    const auto island = settings::panelIslandExtent();
    // DIPs around the pane, between the two columns, and for the settings.
    constexpr float widthOutsidePreview = 12 + 14 + 24 + 420;
    // Resize edge, top tabs, pane margins and Start/Stop music with clearance.
    constexpr float heightOutsideIsland = 6 + 56 + 12 + 14 + 64;
    const double width = std::ceil(island.x / displayScale + 14);
    if (previewWidth != width) {
        previewWidth = width;
        if (previewColumn) previewColumn.MinWidth(width);
    }
    const auto base = tokens().settingsWindowMinSize;
    const Vec2 minimum{std::ceil(std::max(base.x, (float(width) + widthOutsidePreview) * displayScale)),
                       std::ceil(std::max(base.y, top + island.y + heightOutsideIsland * displayScale))};
    if (minTrack == minimum) return;
    minTrack = minimum;

    // Old saved bounds may be smaller. Resize after the current layout pass
    // so WM_SIZE can safely lay out the provider window at the new dimensions.
    winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().TryEnqueue([this, life = alive] {
        if (!*life || IsZoomed(parent) || IsIconic(parent)) return;
        RECT r{};
        if (!GetWindowRect(parent, &r)) return;
        const LONG w = std::max(r.right - r.left, LONG(minTrack.x));
        const LONG h = std::max(r.bottom - r.top, LONG(minTrack.y));
        if (w == r.right - r.left && h == r.bottom - r.top) return;
        MONITORINFO monitor{sizeof(MONITORINFO)};
        if (GetMonitorInfoW(MonitorFromWindow(parent, MONITOR_DEFAULTTONEAREST), &monitor)) {
            const auto& work = monitor.rcWork;
            r.left = std::clamp(r.left, work.left, std::max(work.left, work.right - w));
            r.top = std::clamp(r.top, work.top, std::max(work.top, work.bottom - h));
        }
        SetWindowPos(parent, nullptr, r.left, r.top, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    });
}

void Window::sync(Rect themeButton, SettingsState next)
{
    const int top = static_cast<int>(themeButton.height);
    RECT client{};
    GetClientRect(parent, &client);
    if (client.right <= 0 || client.bottom <= top) return;
    // Reserve real HWND space for the native resize loop. A XAML input
    // child can consume the press even when its bridge returns HTTRANSPARENT.
    const auto scale = GetDpiForWindow(parent);
    updateMinimum(top, scale / 96.f);
    const int edge = IsZoomed(parent) ? 0 : MulDiv(6, scale, 96);
    const winrt::Windows::Graphics::RectInt32 bounds{edge, top, client.right - 2 * edge, client.bottom - top - edge};
    if (bounds.Width <= 0 || bounds.Height <= 0) return;
    const bool resized = !ready || bounds != viewport || dpi != scale / 96.f;
    const auto& style = tokens();
    const bool rasterChanged = dpi != scale / 96.f || inkGeneration != device.generation() ||
                               lastIconEmbolden != style.windowIconEmbolden || lastTextContrast != style.windowTextContrast;
    const bool theme = ready && next.light != s.light;
    const bool changedMode = ready && next.systemTheme != s.systemTheme;
    if (resized) {
        dpi = scale / 96.f;
        viewport = bounds;
        paper.Offset({0, float(top), 0});
        paper.Size({float(client.right), float(client.bottom - top)});
        source.SiteBridge().MoveAndResize(bounds);
        if (shown) source.SiteBridge().Show();
    }
    if (resized || themeFrame != themeButton) {
        themeFrame = themeButton;
        if (themeAnchor) themeAnchor.Margin({themeCentre().X, 0, 0, 0});
    }
    if (rasterChanged) {
        inkGeneration = device.generation();
        lastIconEmbolden = style.windowIconEmbolden;
        lastTextContrast = style.windowTextContrast;
        std::erase_if(controlInk, [](const ControlInk& ink) { return !ink.image.get(); });
        for (auto& ink : controlInk)
            if (auto image = ink.image.get()) drawControlInk(ink, image);
    }
    if (!ready || theme) {
        const auto rgb = (next.light ? day : night).paper;
        paper.Brush(paper.Compositor().CreateColorBrush(brush(rgb).Color()));
    }
    const bool rebuild = ready && ((scene.page == 1 && s.glassMax != next.glassMax) ||
                                   (scene.page == 5 && updateRows(s) != updateRows(next)));
    if (ready && s == next && art.generation == device.generation()) {
        if (resized) requestPreview();
        return;
    }
    scene.settingChanged(next);
    if (!ready || theme) {
        ready = true;
        build(theme && motion());
    }
    else {
        if (changedMode) themeMenu();
        if (rebuild) refreshPanel();
        update();
    }
    if (s.confirm && !question)
        confirm();
    else if (!s.confirm && question) {
        question.Hide();
        question = nullptr;
    }
    requestPreview();
}

void Window::navigate(int index, bool animate)
{
    if (index == scene.page || index < 0 || index >= int(tabs.size()) || s.confirm) return;
    int direction = index > scene.page ? 1 : -1;
    scene.page = index;
    if (index == 1 || index == 2) scene.expand(true);
    act("page:" + std::to_string(index));
    const bool transition = animate && motion();
    refreshPanel(transition ? direction : 0);
    update();
    scroll.ChangeView(nullptr, winrt::box_value(0.).as<wf::IReference<double>>(), nullptr, true);
    selectTab(transition);
    requestPreview();
}

void Window::notify(std::string message, ToastKind kind)
{
    if (notice && !message.empty()) notice({.text = std::move(message), .kind = kind});
}

void Window::syncToasts(Rect pane, const std::vector<ToastScene>& toasts)
{
    if (!toastCanvas) return;
    auto children = toastCanvas.Children();
    for (auto it = toastTargets.begin(); it != toastTargets.end();) {
        if (std::any_of(toasts.begin(), toasts.end(), [&](const auto& toast) { return toast.id == it->first; })) {
            ++it;
            continue;
        }
        unsigned index;
        if (children.IndexOf(it->second, index)) children.RemoveAt(index);
        it = toastTargets.erase(it);
    }
    for (const auto& toast : toasts) {
        auto [it, added] = toastTargets.try_emplace(toast.id, nullptr);
        auto& hit = it->second;
        if (added) {
            // The host draws the toast above XAML. This transparent element
            // forwards input to the same hit and capture path as other toasts.
            hit = ui::Border();
            hit.Background(brush(0, 0));
            auto relay = [this, life = alive](UINT msg, x::Input::PointerRoutedEventArgs const& e) {
                if (!*life) return;
                auto point = e.GetCurrentPoint(stage);
                if (msg == WM_LBUTTONDOWN && !point.Properties().IsLeftButtonPressed()) return;
                auto at = point.Position();
                const auto x = std::lround(at.X * dpi) + viewport.X;
                const auto y = std::lround(at.Y * dpi) + viewport.Y;
                e.Handled(true);
                SendMessageW(parent, msg, 0, MAKELPARAM(x, y));
            };
            hit.PointerEntered([relay](auto&&, auto&& e) { relay(ProviderWindow::kOverlayPointerMoved, e); });
            hit.PointerMoved([relay](auto&&, auto&& e) { relay(ProviderWindow::kOverlayPointerMoved, e); });
            hit.PointerExited([relay](auto&&, auto&& e) { relay(ProviderWindow::kOverlayPointerLeft, e); });
            hit.PointerPressed([relay](auto&&, auto&& e) { relay(WM_LBUTTONDOWN, e); });
            hit.PointerReleased([relay](auto&&, auto&& e) { relay(WM_LBUTTONUP, e); });
            for (const auto& placed : toast.elements)
                if (const auto* text = std::get_if<Text>(&placed.item)) { name(hit, text->value); break; }
            children.Append(hit);
        }
        ui::Canvas::SetLeft(hit, (pane.x + toast.frame.x - viewport.X) / dpi);
        ui::Canvas::SetTop(hit, (pane.y + toast.frame.y - viewport.Y) / dpi);
        hit.Width(toast.frame.width / dpi);
        hit.Height(toast.frame.height / dpi);
    }
}

void Window::run(std::string message)
{
    if (s.confirm || message == "previewNoAction") return;
    if (message.starts_with("page:")) return navigate(message.back() - '0');
    if (message == "hidekeys") {
        navigate(3);
        if (hideKeys) hideKeys.Focus(x::FocusState::Keyboard);
        return;
    }
    if (message == "expand" || message == "collapse") {
        scene.expand(message == "expand" && !scene.open);
        return frame(true);
    }
    if (message == "previewHide") {
        scene.previewHidden = !scene.previewHidden;
        return frame(true);
    }
    if (message == "session" || message == "play" || message == "prev" || message == "next" || message == "mute" || message == "repeat" ||
        message == "shuffle")
        return playback(message);
    if (message == "resetPreview") {
        scene.changeSession(false);
        scene.track = 0;
        scene.duration = 306.504f;
        scene.muted = scene.repeat = scene.shuffle = false;
        scene.previewHidden = false;
        scene.volume = 0;
        lastAudibleVolume = defaultAudibleVolume;
        if (s.reducePreview) act("reduce:0");
        audio.stop();
        scene.expand(false);
        update();
        notify("Preview reset", ToastKind::Success);
        return frame(true);
    }
    if (message == "islandTheme") {
        bool pale = false;
        for (const auto& t : tokens().themes)
            if (t.name == s.themeName) pale = t.light;
        (pale ? lastLight : lastDark) = s.themeName;
        const auto& saved = pale ? lastDark : lastLight;
        const auto preferred = saved.empty() ? (pale ? "Midnight" : "Paper") : saved;
        std::string target;
        for (const auto& t : tokens().themes) {
            if (t.light == pale || !isIslandTheme(t)) continue;
            if (target.empty() || t.name == preferred) target = t.name;
        }
        if (target.empty()) return;
        message = "theme:" + target;
    }
    if (message == "less" || message == "more")
        message = "gap:" + std::to_string(std::clamp(s.gap + (message == "less" ? -1 : 1), kMinOffset, kMaxOffset));
    notify(act(message));
}
} // namespace cup::platform::graphite
