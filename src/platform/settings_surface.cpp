#include "platform/settings_surface.h"
#ifdef CUP_WINUI_SETTINGS
#include "platform/winui/graphite.h"
#include <winrt/Microsoft.UI.Interop.h>
#endif
#include "platform/settings_media.h"
#include "platform/settings_layers.h"
#include "platform/interaction_layer.h"
#include "platform/watchdog.h"
#include "core/cover_palette.h"
#include "providers/system/settings_window.h"

#include <commctrl.h>
#include <algorithm>
#include <chrono>
#include <utility>

namespace cup::platform {
namespace {
Ms currentTime()
{
    return std::chrono::duration_cast<Ms>(std::chrono::steady_clock::now().time_since_epoch());
}
constexpr UINT_PTR settingsId = 0x435550;

struct DirectPage {
    using Action = SettingsSurface::Action;
    HWND window;
    SettingsLayers layers;
    SettingsMedia media;
    settings::Scene ui;
    Action act;
    SettingsSurface::Notice notice;
    std::vector<Rect> toastFrames;
    Vec2 pixels{}, size{};
    int top = 0;
    float scale = 1, dragY = 0, dragStart = 0;
    bool shown = true, tracking = false, captured = false, initialized = false;
    UINT timer = 0;
    bool dirty = false;
    std::optional<Vec2> pendingDrag;

    DirectPage(HWND parent, GraphicsDevice& graphics, wuc::Compositor const& c, wuc::ContainerVisual const& root, Action action,
               SettingsSurface::Notice post)
        : window(parent), layers(graphics, c, root), act(std::move(action)), notice(std::move(post))
    {
        winrt::check_bool(SetWindowSubclass(window, handle, settingsId, reinterpret_cast<DWORD_PTR>(this)));
    }
    ~DirectPage()
    {
        requestSettingsFrames(window, false);
        KillTimer(window, settingsId);
        RemoveWindowSubclass(window, handle, settingsId);
    }
    void schedule(bool frames, UINT interval = 0)
    {
        requestSettingsFrames(window, frames);
        if (frames) interval = 0;
        if (timer == interval) return;
        if (interval) SetTimer(window, settingsId, interval, nullptr);
        else KillTimer(window, settingsId);
        timer = interval;
    }
    void invalidate()
    {
        dirty = true;
        if (shown) schedule(true);
    }
    void resize(int title, SettingsState state)
    {
        RECT rect{};
        GetClientRect(window, &rect);
        Vec2 extent{float(rect.right), float(rect.bottom - title)};
        if (extent.x <= 0 || extent.y <= 0) return;
        float dpi = std::min(GetDpiForWindow(window) / 96.f, extent.x / 695.f);
        if (initialized && title == top && pixels == extent && scale == dpi && state == ui.state && layers.current()) return;
        if (state.confirm != ui.state.confirm) {
            ui.focus = state.confirm ? "cancel" : "";
            ui.searching = false;
        }
        ui.state = std::move(state);
        scale = dpi;
        top = title;
        pixels = extent;
        size = {pixels.x / scale, pixels.y / scale};
        layers.resize(top, pixels, scale);
        if (!initialized) {
            initialized = true;
            act("page:1");
        }
        render();
    }
    void notify(std::string text, ToastKind kind = ToastKind::Neutral)
    {
        if (notice && !text.empty()) notice({.text = std::move(text), .kind = kind});
    }
    void audio(bool seek = false)
    {
        try {
            media.sync(ui, seek);
        }
        catch (const winrt::hresult_error&) {
            media.stop();
            ui.playing = false;
            notify("Playback unavailable", ToastKind::Error);
        }
    }
    void render()
    {
        if (!initialized || !shown) return;
        if (ui.page == 2 && ui.state.cover && !ui.tints[ui.track]) ui.tints[ui.track] = coverTint(layers.image(307 + ui.track));
        ui.layout(size, currentTime());
        dirty = !layers.draw(ui);
        if (dirty) {
            schedule(false, 100); // retry device recovery
            return;
        }
        schedule(ui.needsFrames(), ui.playing ? 250 : 0);
    }
    void navigate(int page)
    {
        ui.now = currentTime();
        ui.navigate(page);
        if (page != 1 && page != 2 && ui.playing) {
            ui.playing = false;
            audio();
        }
        act("page:" + std::to_string(page));
    }
    void activate(std::string id)
    {
        if (id.empty()) return;
        if (id == "search" || id == "clear") {
            if (ui.state.record >= 0) act("cancel");
            if (ui.playing) {
                ui.playing = false;
                audio();
            }
            if (id == "clear") ui.query.clear();
            ui.searching = true;
            ui.scrollTo(0);
        }
        else if (id.starts_with("page:")) navigate(id.back() - '0');
        else if (id == "hidekeys") {
            navigate(3);
            ui.focus = "edit:3";
            act("edit:3");
        }
        else if (id == "collapse") ui.expand(false);
        else if (id == "expand") ui.expand(!ui.open);
        else if (id == "play" || id == "mute" || id == "prev" || id == "next" || id == "repeat" || id == "shuffle") {
            if (id == "play") ui.playing = !ui.playing;
            if (id == "mute") ui.muted = !ui.muted;
            if (id == "repeat") ui.repeat = !ui.repeat;
            if (id == "shuffle") ui.shuffle = !ui.shuffle;
            if (id == "prev" || id == "next") {
                ui.track = 1 - ui.track;
                ui.position = 0;
                ui.duration = ui.track ? 156.888f : 306.504f;
            }
            audio();
        }
        else if (id != "seek" && id != "gap" && id != "scroll") {
            if (id == "window") id = ui.state.systemTheme ? "window:1" : ui.state.light ? "window:2" : "window:0";
            if (id.starts_with("compact:")) ui.expand(false);
            if (id.starts_with("theme:") || id.starts_with("tabs:") || id.starts_with("glass:") || id.starts_with("opacity:") ||
                id.starts_with("wave:") || id.starts_with("cover:") || id.starts_with("fade:"))
                ui.expand(true);
            notify(act(id));
        }
    }
    void drag(Vec2 point)
    {
        auto fraction = [&](Rect r) { return std::clamp((point.x - r.x) / std::max(1.f, r.width), 0.f, 1.f); };
        if (ui.pressed == "gap") {
            int gap = kMinOffset + int(std::round(fraction(ui.slider) * (kMaxOffset - kMinOffset)));
            if (gap != ui.state.gap) {
                ui.state.gap = gap;
                act("gap:" + std::to_string(gap));
            }
        }
        else if (ui.pressed == "seek") {
            ui.position = ui.duration * fraction(ui.seek);
            audio(true);
        }
        else if (ui.pressed == "scroll") {
            ui.scrollTo(dragStart + (point.y - dragY) * ui.limit / std::max(1.f, size.y - 10 - ui.thumb.height));
        }
    }
    bool key(WPARAM key)
    {
        if (ui.state.record >= 0) return false; // existing app shortcut recorder
        if (key == VK_ESCAPE) {
            if (ui.state.confirm) act("cancel");
            else if (ui.searching || !ui.query.empty()) {
                ui.query.clear();
                ui.searching = false;
            }
            else act("close");
        }
        else if (key == VK_TAB) {
            auto& items = ui.targets;
            if (items.empty()) return true;
            int i = 0, n = int(items.size());
            while (i < n && items[i].action != ui.focus) ++i;
            int step = GetKeyState(VK_SHIFT) < 0 ? -1 : 1;
            const auto& next = items[i == n ? (step < 0 ? n - 1 : 0) : (i + step + n) % n];
            ui.focus = next.action;
            ui.searching = ui.focus == "search";
            if (next.rect.x > 155 && !ui.state.confirm) {
                auto r = next.rect;
                ui.scrollTo(ui.scroll + std::min(0.f, r.y - 6) + std::max(0.f, r.y + r.height + 6 - size.y));
            }
        }
        else if (key == 'F' && GetKeyState(VK_CONTROL) < 0 && !ui.state.confirm) activate("search");
        else if (ui.searching && key == VK_BACK) {
            if (!ui.query.empty()) ui.query.pop_back();
        }
        else if (ui.searching && key == VK_RETURN && !ui.query.empty()) {
            for (const auto& target : ui.targets)
                if (target.rect.x > 155 && target.action.starts_with("page:")) {
                    activate(target.action);
                    break;
                }
        }
        else if (key == VK_RETURN || (key == VK_SPACE && !ui.searching)) activate(ui.focus);
        else if ((key == VK_LEFT || key == VK_RIGHT) && ui.focus == "gap")
            act("gap:" + std::to_string(std::clamp(ui.state.gap + (key == VK_RIGHT ? 1 : -1), kMinOffset, kMaxOffset)));
        else if ((key == VK_LEFT || key == VK_RIGHT) && ui.focus == "seek") {
            ui.position = std::clamp(ui.position + (key == VK_RIGHT ? 2.f : -2.f), 0.f, ui.duration);
            audio(true);
        }
        else if (!ui.state.confirm && (key == VK_UP || key == VK_DOWN || key == VK_PRIOR || key == VK_NEXT)) {
            float by = (key == VK_DOWN || key == VK_UP) ? 50.f : size.y * .8f;
            ui.wheel(key == VK_UP || key == VK_PRIOR ? -by : by, currentTime());
        }
        else return ui.state.confirm.has_value() || ui.searching;
        render();
        return true;
    }
    bool message(UINT msg, WPARAM wp, LPARAM lp)
    {
        if (!initialized) return false;
        Vec2 point{GET_X_LPARAM(lp) / scale, (GET_Y_LPARAM(lp) - top) / scale};
        if (msg == kSettingsFrame || (msg == WM_TIMER && wp == settingsId)) {
            if (!shown || (msg == WM_TIMER && !timer)) return true;
            if (pendingDrag) {
                drag(*pendingDrag);
                pendingDrag.reset();
            }
            const auto now = currentTime();
            auto previousTrack = ui.track;
            if (ui.playing && ui.pressed != "seek") {
                try {
                    media.tick(ui, now);
                }
                catch (const winrt::hresult_error&) {
                    media.stop();
                    ui.playing = false;
                    notify("Playback unavailable", ToastKind::Error);
                }
            }
            if (!dirty && !ui.moving && ui.playing && ui.track == previousTrack && ui.playback.width > 0 && layers.current()) {
                ui.updatePlayback(now);
                if (layers.draw(ui, true)) return true;
            }
            render();
        }
        else if (msg == WM_MOUSEMOVE) {
            if (!tracking) {
                TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, window, 0};
                tracking = TrackMouseEvent(&t) != FALSE;
            }
            auto hit = ui.hit(point);
            bool change = hit != ui.hover;
            ui.hover = hit;
            if (captured && (ui.pressed == "gap" || ui.pressed == "seek" || ui.pressed == "scroll")) pendingDrag = point;
            if (change || pendingDrag) invalidate();
            if (!hit.empty()) SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(hit == "search" ? 32513 : 32649)));
            return captured;
        }
        else if (msg == WM_MOUSELEAVE) {
            tracking = false;
            if (!ui.hover.empty()) {
                ui.hover.clear();
                invalidate();
            }
            return false;
        }
        else if (msg == WM_LBUTTONDOWN && point.y >= 0) {
            Vec2 px{float(GET_X_LPARAM(lp)), float(GET_Y_LPARAM(lp))};
            if (std::any_of(toastFrames.begin(), toastFrames.end(), [&](Rect frame) { return frame.contains(px); })) return false;
            captured = true;
            SetCapture(window);
            ui.focus.clear();
            ui.pressed = ui.hit(point);
            ui.searching = ui.pressed == "search";
            dragY = point.y;
            ui.scrollTo(ui.scroll); // freeze the wheel motion at the hit point
            dragStart = ui.scroll;
            drag(point);
            render();
        }
        else if (msg == WM_LBUTTONUP && captured) {
            if (pendingDrag) drag(point);
            pendingDrag.reset();
            auto id = std::exchange(ui.pressed, {});
            captured = false;
            ReleaseCapture();
            if (ui.hit(point) == id) activate(id);
            render();
        }
        else if (msg == WM_CAPTURECHANGED && captured) {
            captured = false;
            pendingDrag.reset();
            ui.pressed.clear();
            render();
        }
        else if (msg == WM_MOUSEWHEEL) {
            if (!ui.state.confirm) {
                ui.wheel(-GET_WHEEL_DELTA_WPARAM(wp) * 64.f / WHEEL_DELTA, currentTime());
                invalidate();
            }
        }
        else if (msg == WM_KEYDOWN) return key(wp);
        else if (msg == WM_CHAR && ui.searching && !ui.state.confirm) {
            if (wp >= 32 && wp < 127 && ui.query.size() < 56) {
                ui.query += char(wp);
                ui.scrollTo(0);
                render();
            }
        }
        else return false;
        return true;
    }
    static LRESULT CALLBACK handle(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data)
    {
        bool handled = false;
        guardedTask("Settings input", [&] { handled = reinterpret_cast<DirectPage*>(data)->message(msg, wp, lp); });
        return handled ? 0 : DefSubclassProc(hwnd, msg, wp, lp);
    }
};

} // namespace

struct ThemePopup::Host {
#ifdef CUP_WINUI_SETTINGS
    graphite::host::DesktopWindowXamlSource source;
    graphite::Grid root;
    graphite::ui::Border anchor;
    graphite::ui::Flyout menu{nullptr};
    bool light = false, system = false;
    float scale = 0;
    std::uint64_t generation = 0;

    ~Host() { guardedTask("Closing theme popup", [&] { source.Close(); }); }
#endif
};

ThemePopup::ThemePopup() = default;
ThemePopup::~ThemePopup() = default;

bool ThemePopup::dismiss()
{
#ifdef CUP_WINUI_SETTINGS
    if (host_ && host_->menu && host_->menu.IsOpen()) {
        host_->menu.Hide();
        return true;
    }
#endif
    return false;
}

void ThemePopup::prepare(HWND parent, GraphicsDevice& device, bool light, bool system, std::function<void(int)> choose)
{
#ifdef CUP_WINUI_SETTINGS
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
#endif
}

void ThemePopup::show(HWND parent, GraphicsDevice& device, Rect button, bool light, bool system,
                      std::function<void(int)> choose)
{
    const int centre = int(button.x + button.width / 2);
    const int top = int(button.height);
#ifdef CUP_WINUI_SETTINGS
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
#endif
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

// The host registers the HWND before constructing the client. A failed XAML
// startup must still leave it with a usable client on the very first click.
struct SettingsSurface::Page {
    std::unique_ptr<DirectPage> direct;
#ifdef CUP_WINUI_SETTINGS
    std::unique_ptr<graphite::Window> native;
    std::function<std::unique_ptr<DirectPage>()> fallback;
#endif
};

SettingsSurface::SettingsSurface(HWND window, GraphicsDevice& device, wuc::Compositor const& c, wuc::ContainerVisual const& root, Action act,
                                 Notice notice)
    : page_(std::make_unique<Page>())
{
#ifdef CUP_WINUI_SETTINGS
    guardedTask("starting WinUI Settings, falling back to Direct2D on failure", [&] {
        graphite::ensureRuntime();
        page_->native = std::make_unique<graphite::Window>(window, device, root, act, notice);
    });
    if (page_->native) {
        page_->fallback = [window, &device, c, root, act = std::move(act), notice = std::move(notice)] {
            return std::make_unique<DirectPage>(window, device, c, root, act, notice);
        };
        return;
    }
#endif
    page_->direct = std::make_unique<DirectPage>(window, device, c, root, std::move(act), std::move(notice));
}
SettingsSurface::~SettingsSurface() = default;
void SettingsSurface::shutdown()
{
#ifdef CUP_WINUI_SETTINGS
    guardedTask("stopping WinUI Settings", graphite::shutdownRuntime);
#endif
}
void SettingsSurface::dismissThemeMenu()
{
#ifdef CUP_WINUI_SETTINGS
    if (page_->native) page_->native->dismissThemeMenu();
#endif
}

void SettingsSurface::showThemeMenu()
{
#ifdef CUP_WINUI_SETTINGS
    if (page_->native) {
        guardedTask("Opening window theme menu", [&] { page_->native->showThemeMenu(); });
        return;
    }
#endif
    if (!page_->direct->ui.state.confirm) page_->direct->activate("window");
}

void SettingsSurface::sync(Rect themeButton, SettingsState state)
{
#ifdef CUP_WINUI_SETTINGS
    if (page_->native) {
        bool drawn = false;
        guardedTask("drawing WinUI Settings, falling back to Direct2D on failure", [&] {
            page_->native->sync(themeButton, state);
            drawn = true;
        });
        if (drawn) return;
        // Detach the XAML source and its rendering callback before creating the fallback.
        page_->native.reset();
        page_->direct = page_->fallback();
    }
#endif
    page_->direct->resize(static_cast<int>(themeButton.height), std::move(state));
}
void SettingsSurface::visible(bool shown)
{
#ifdef CUP_WINUI_SETTINGS
    if (page_->native) return page_->native->visible(shown);
#endif
    auto& page = *page_->direct;
    page.shown = shown;
    if (shown) page.render();
    else {
        page.schedule(false);
        page.pendingDrag.reset();
        page.ui.playing = false;
        page.media.stop();
    }
}

void SettingsSurface::syncToasts(Rect pane, const std::vector<ToastScene>& toasts)
{
#ifdef CUP_WINUI_SETTINGS
    if (page_->native) return page_->native->syncToasts(pane, toasts);
#endif
    auto& frames = page_->direct->toastFrames;
    frames.clear();
    for (const auto& toast : toasts)
        frames.push_back({pane.x + toast.frame.x, pane.y + toast.frame.y, toast.frame.width, toast.frame.height});
}

std::optional<Color> SettingsSurface::paperColor() const
{
#ifdef CUP_WINUI_SETTINGS
    if (page_->native) {
        const auto rgb = page_->native->colors.paper;
        return Color{uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)};
    }
#endif
    return std::nullopt;
}
} // namespace cup::platform
