#pragma once
// A provider's window on Windows (decision 104): one ordinary top-level
// window (taskbar, Alt-Tab, snapping, behind other apps unless kept on top)
// whose whole area is ours: our own title bar and buttons, drawn with
// Composition on the island's Compositor by the island's element painters.
// It draws a WindowScene and reports input; what input means is the app's
// and core's (windowHitTest), never decided here.

#include "core/window_layout.h"
#include "platform/app_identity.h"
#include "platform/element_visuals.h"
#include "platform/graphics_device.h"
#include "platform/menu_layer.h"
#include "platform/wheel_layer.h"
#include "platform/nav_pick.h"
#include "platform/toast_layer.h"
#include "platform/toast_stack.h"
#include "platform/win.h"

#include <functional>
#include <optional>
#include <string>

namespace cup::platform {

struct ProviderWindowCallbacks {
    std::function<void(Vec2 point)> onPointerMoved; // client px
    std::function<void()> onPointerLeft;
    std::function<void(Vec2 point)> onPressDown;
    std::function<void(Vec2 point, bool inside)> onPressRelease; // inside: let go over the window
    std::function<void(Vec2 point)> onRightClick;                // the right button let go over it (decision 196)
    std::function<void(Vec2 point, float notches)> onWheel;      // positive: away from the user
    std::function<void(WPARAM key)> onKeyDown;
    std::function<void(wchar_t character)> onChar; // typed text (WM_CHAR), for a focused field (decision 105)
    std::function<void()> onCloseRequested;  // Alt+F4, the taskbar's Close: the app decides
    std::function<void(bool)> onVisibility;
    std::function<void(Vec2 size)> onResized; // the client area's new size: lay it out again now
    std::function<void()> onMoved;           // the user let go after moving or resizing it
    std::function<bool(Vec2 point)> isCaption; // the title bar's empty part: it drags the window
    // Native caption presses are outside the XAML flyout's light-dismiss area.
    std::function<bool(bool theme)> onTitlePress; // true consumes the theme press before capture
    std::function<void()> onTick;            // armTick's time came: lay it out again (a time label, a toast's end)
};

class ProviderWindow {
public:
    ProviderWindow() = default;
    ProviderWindow(const ProviderWindow&) = delete;
    ProviderWindow& operator=(const ProviderWindow&) = delete;
    ~ProviderWindow();

    // A window at `frame` (screen px), hidden until show(). False: logged, nothing made.
    // `resizable` and `maximizable` as the provider asked (WindowSpec).
    bool create(HINSTANCE instance, wuc::Compositor const& compositor, GraphicsDevice& device, Rect frame, Vec2 minSize,
                bool keepOnTop, bool resizable, bool maximizable, ProviderWindowCallbacks callbacks);
    // An app of its own on the taskbar (decision 198): after create(), before
    // it's shown. Given back to Windows as it's destroyed.
    void setIdentity(const WindowIdentity& identity);
    void draw(const WindowScene& scene, Ms now); // its backgrounds and items, at once
    void raiseToastsAboveChildren();
    void setClientPaper(std::optional<Color> fill);
    // The first time: `draw` builds its content, and the window shows, with
    // the keys, once the compositor has committed what it drew. Shown before
    // that, a window with no GDI surface showed what was behind it for a frame.
    // `shown`: after it shows (the island raised over a window kept on top).
    void drawThenShow(const std::function<void()>& draw, std::function<void()> shown = {});
    void reveal(); // uncloaked, once its first frame is in (or windowRevealLatest later): drawThenShow's end

    static constexpr UINT kRevealMessage = WM_APP + 21; // posted after drawing its first frame: handled once that's committed
    static constexpr UINT kOverlayPointerMoved = WM_APP + 26;
    static constexpr UINT kOverlayPointerLeft = WM_APP + 27;
    static constexpr UINT_PTR kRevealTimer = 1;
    static constexpr UINT_PTR kTickTimer = 2;
    // Its own one-shot timer (decision 121): onTick after `delay`, replacing the one armed; none: disarmed.
    // A window's time labels and toast keep time with it, not with the island's timer.
    void armTick(std::optional<Ms> delay);
    void raise();                                // to the front, with the keys; restored if minimized
    void minimize();
    void toggleMaximized();      // the title bar's middle button: as big as the screen, or back (decision 117)
    bool maximized() const;
    void beginThemeReveal(Rect button, Ms now);
    void refresh(bool coloursOnly); // tokens changed: recoloured, or rebuilt on the next draw()
    // The keyboard's focus ring (decision 033) around `frame` (window coordinates), or none.
    void setFocusRing(std::optional<Rect> frame, float radius);
    // The page's row the keyboard's stop is in (windowFocusRow), or "": its buttons shown on hover appear (decision 225).
    void setFocusedRow(const std::string& pageRow) { page_.setFocusedRow(pageRow); }
    // Glass (decision 104): Windows 11's Mica behind it (decision 155), the window see-through over it; off, solid.
    void setGlass(bool on);
    bool glass() const { return glass_; }
    // What's under the pointer: an item's key, a sidebar entry, a lit row (page coordinates), and the
    // page's row (windowRowAt), whose buttons shown on hover appear (decision 120). ""/nullopt: nothing.
    void setFloatHovered(bool on); // the pointer on the floating timer's body (decision 210)
    void setHovered(const std::string& key, std::optional<std::size_t> nav, std::optional<Rect> row, float rowRadius,
                    const std::string& pageRow, const std::string& pageCard = {});
    // Where a click at `point` (page coordinates) puts the caret in `field`
    // (a TextInput, or a Text edited in place), as a byte offset (decision 105).
    std::size_t caretAt(const Placed& field, Vec2 point) const;
    void press(const std::string& key);
    void release(const std::string& key);
    // The grab cursor over the client area (decisions 143, 144): an open hand over a card's header or
    // handle, a closed one while it's carried; None: the arrow.
    enum class Grab { None, Open, Closed };
    void setGrabCursor(Grab grab);

    wuc::ContainerVisual root() const { return root_; }
    HWND hwnd() const { return hwnd_; }
    Rect frame() const { return normal_; } // where it is on screen, px (its restored place when maximized or minimized)
    Vec2 clientSize() const;

private:
    static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam);
    void buildLayers();
    void drawDecor(Ms slide = Ms{ 0 }); // `slide`: the sidebar collapsing or opening, over that long (decision 206)
    ElementVisuals& visualsFor(const std::string& key);
    void rememberNormal(); // its frame now, unless maximized or minimized
    void paintBackground(); // islandColor, see-through as glass

    HWND hwnd_{};
    bool ownIdentity_ = false; // setIdentity() took: cleared before it's destroyed
    ProviderWindowCallbacks callbacks_;
    Vec2 minSize_;
    bool resizable_ = true;
    bool maximizable_ = true;
    bool pressed_ = false;
    bool trackingLeave_ = false;
    Rect normal_;

    wuc::Compositor compositor_{ nullptr };
    GraphicsDevice* device_ = nullptr;
    wuc::Desktop::DesktopWindowTarget target_{ nullptr };
    wuc::Desktop::DesktopWindowTarget toastTarget_{ nullptr };
    wuc::ContainerVisual root_{ nullptr };
    wuc::SpriteVisual background_{ nullptr }, paneBackground_{ nullptr };
    wuc::ContainerVisual sidebarDecor_{ nullptr }, sidebarLayer_{ nullptr };
    wuc::ContainerVisual pane_{ nullptr }, scroller_{ nullptr }, pageLayer_{ nullptr }, pageDots_{ nullptr }, rowHover_{ nullptr };
    wuc::SpriteVisual headerRule_{ nullptr }; // the line under a page's header: one sprite, resized, never redrawn
    wuc::ContainerVisual footerLayer_{ nullptr }, chromeLayer_{ nullptr }, focusLayer_{ nullptr };
    bool glass_ = false;
    std::optional<Color> clientPaper_;
    bool cloaked_ = false;
    std::function<void()> shown_;
    ElementVisuals sidebar_, page_, footer_, chrome_;
    NavPick pick_; // the picked page's highlight: kept, so it slides with the sidebar (decision 206)
    ToastStack toast_; // over the pane, clipped to it (decision 121); stacked (decision 208)
    ToastLayer floating_; // the floating timer (decision 199): a pill like the toast, under it
    // A question (decision 122): its scrim and panel (rebuilt with each draw), its items over them.
    wuc::ContainerVisual dialogDecor_{ nullptr }, dialogLayer_{ nullptr };
    ElementVisuals dialog_;
    MenuLayer menu_; // a card's open menu (decision 142): the island's, over everything
    WheelLayer wheel_; // a chip's open wheel (decision 213), likewise
    Grab grab_ = Grab::None; // WM_SETCURSOR shows its hand (setGrabCursor)
    HCURSOR grabCursor() const; // grab_'s, loaded once from the exe

    WindowScene scene_;
    std::wstring title_; // what Windows has as its title
    std::optional<std::size_t> hoveredNav_;
    std::optional<Rect> hoveredRow_;
    float hoveredRowRadius_ = 0;
};

} // namespace cup::platform
