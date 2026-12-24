#include "platform/provider_window.h"

#include "core/toast_stack.h"
#include "core/tokens.h"
#include "core/window_float.h"
#include "platform/element_parts.h"
#include "platform/log.h"
#include "platform/render_layer.h"
#include "platform/theme_reveal.h"

#include <dwmapi.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <exception>

namespace cup::platform {
namespace {

constexpr wchar_t kClassName[] = L"CupIslandProviderWindow";

// Windows 10 20H1+ and 11 read it; older builds refuse it, harmlessly (decision 015).
constexpr DWORD kImmersiveDarkMode = 20;
// Windows' own backdrop behind a top-level window (DWMWA_SYSTEMBACKDROP_TYPE):
// Windows 11 22H2 and later. Older builds refuse it, and the window stays solid.
constexpr DWORD kSystemBackdropType = 38;
// Mica, not acrylic (decision 155): acrylic re-blurs what's behind on every
// frame of a drag, minimize or maximize; Mica blurs the wallpaper once.
constexpr int kBackdropNone = 1, kBackdropMica = 2; // DWMSBT_NONE, DWMSBT_MAINWINDOW
constexpr DWORD kCloak = 13;                          // DWMWA_CLOAK: composed, not seen (Windows 8+)

// A pale island (a light theme): Windows' light frame and Mica, else its dark ones.
BOOL lightTheme() { const Color& c = tokens().islandColor; return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b > 128 ? TRUE : FALSE; }

void registerClass(HINSTANCE instance, WNDPROC proc)
{
    static bool registered = false;
    if (registered) return;
    WNDCLASSEXW wc{ sizeof wc };
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE));
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = kClassName;
    registered = RegisterClassExW(&wc) != 0;
}

wuc::SpriteVisual colourRect(wuc::Compositor const& c, Rect r, const Color& color)
{
    auto v = c.CreateSpriteVisual();
    v.Brush(c.CreateColorBrush(toUiColor(color)));
    v.Size({ r.width, r.height });
    v.Offset({ std::round(r.x), std::round(r.y), 0 });
    return v;
}

wuc::ShapeVisual roundedRect(wuc::Compositor const& c, Rect r, float radius, const Color& color)
{
    auto geometry = c.CreateRoundedRectangleGeometry();
    geometry.Size({ r.width, r.height });
    geometry.CornerRadius({ radius, radius });
    auto shape = c.CreateSpriteShape(geometry);
    shape.FillBrush(c.CreateColorBrush(toUiColor(color)));
    auto v = c.CreateShapeVisual();
    // Antialiased corners (decision 161): Inherit resolved to Hard up the window's
    // tree, so a question's panel (radius 28) stepped round its corners, as 133's did.
    v.BorderMode(wuc::CompositionBorderMode::Soft);
    v.Size({ r.width, r.height });
    v.Offset({ std::round(r.x), std::round(r.y), 0 });
    v.Shapes().Append(shape);
    return v;
}

wuc::ShapeVisual dot(wuc::Compositor const& c, Vec2 centre, float radius, const Color& color)
{
    auto geometry = c.CreateEllipseGeometry();
    geometry.Radius({ radius, radius });
    geometry.Center({ radius, radius });
    auto shape = c.CreateSpriteShape(geometry);
    shape.FillBrush(c.CreateColorBrush(toUiColor(color)));
    auto v = c.CreateShapeVisual();
    v.Size({ 2 * radius, 2 * radius });
    v.Offset({ centre.x - radius, centre.y - radius, 0 });
    v.Shapes().Append(shape);
    return v;
}

wuc::ContainerVisual layer(wuc::Compositor const& c, wuc::ContainerVisual const& parent)
{
    auto v = c.CreateContainerVisual();
    parent.Children().InsertAtTop(v);
    return v;
}

} // namespace

ProviderWindow::~ProviderWindow()
{
    if (hwnd_) {
        SetWindowLongPtrW(hwnd_, GWLP_USERDATA, 0); // nothing reaches this object while it goes
        if (ownIdentity_) takeWindowIdentity(hwnd_);
        DestroyWindow(hwnd_);
    }
}

void ProviderWindow::raiseToastsAboveChildren()
{
    if (toastTarget_) return;
    // A second target on the same HWND puts the shared toast layer above XAML.
    auto target = createWindowTarget(compositor_, hwnd_, true);
    auto above = compositor_.CreateContainerVisual();
    target.Root(above);
    root_.Children().Remove(toast_.frame());
    above.Children().InsertAtTop(toast_.frame());
    toastTarget_ = target;
}

void ProviderWindow::setIdentity(const WindowIdentity& identity)
{
    if (hwnd_) ownIdentity_ = giveWindowIdentity(hwnd_, identity);
}

bool ProviderWindow::create(HINSTANCE instance, wuc::Compositor const& compositor, GraphicsDevice& device, Rect frame, Vec2 minSize,
                            bool keepOnTop, bool resizable, bool maximizable, ProviderWindowCallbacks callbacks)
{
    callbacks_ = std::move(callbacks);
    minSize_ = minSize;
    resizable_ = resizable;
    maximizable_ = maximizable && resizable;
    compositor_ = compositor;
    device_ = &device;
    registerClass(instance, proc);
    // An ordinary window, its whole area ours (WM_NCCALCSIZE): no GDI surface
    // under the Composition content, so nothing white flashes as it opens or resizes.
    // Not resizable: no sizing frame, so Windows doesn't snap it either.
    // Not maximizable: no maximize box, so dragging it to the screen's top doesn't (WM_SYSCOMMAND and
    // the edges' double clicks are refused in provider_window_messages.cpp).
    DWORD style = WS_OVERLAPPEDWINDOW;
    if (!resizable) style &= ~WS_THICKFRAME;
    if (!maximizable_) style &= ~WS_MAXIMIZEBOX;
    DWORD exStyle = WS_EX_NOREDIRECTIONBITMAP | (keepOnTop ? WS_EX_TOPMOST : 0);
    hwnd_ = CreateWindowExW(exStyle, kClassName, L"", style, static_cast<int>(std::lround(frame.x)), static_cast<int>(std::lround(frame.y)),
                            static_cast<int>(std::lround(frame.width)), static_cast<int>(std::lround(frame.height)), nullptr, nullptr, instance, this);
    if (!hwnd_) {
        logLine("a provider's window failed (0x%08lx)", GetLastError());
        return false;
    }
    BOOL dark = !lightTheme();
    DwmSetWindowAttribute(hwnd_, kImmersiveDarkMode, &dark, sizeof dark);
    MARGINS shadow{ 0, 0, 0, 1 }; // a sliver of frame kept: Windows' shadow and snap animations stay
    DwmExtendFrameIntoClientArea(hwnd_, &shadow);
    SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    normal_ = frame;

    target_ = createWindowTarget(compositor_, hwnd_, false); // Child HWNDs (Settings) paint above the scene.
    auto stage = compositor_.CreateContainerVisual();
    target_.Root(stage);
    root_ = layer(compositor_, stage);
    buildLayers();
    background_.Size(toFloat2(clientSize()));
    return true;
}

void ProviderWindow::buildLayers()
{
    auto& device = *device_;
    background_ = colourRect(compositor_, {}, tokens().islandColor);
    root_.Children().InsertAtTop(background_);
    paneBackground_ = colourRect(compositor_, {}, tokens().windowPaneColor);
    root_.Children().InsertAtTop(paneBackground_);
    pick_.build(compositor_, root_, paneBackground_);
    sidebarDecor_ = layer(compositor_, root_);
    sidebarLayer_ = layer(compositor_, root_);
    pane_ = layer(compositor_, root_);
    pane_.Clip(compositor_.CreateInsetClip()); // the page shows only in the pane
    scroller_ = layer(compositor_, pane_);
    headerRule_ = colourRect(compositor_, {}, tokens().trackColor);
    scroller_.Children().InsertAtTop(headerRule_);
    pageLayer_ = layer(compositor_, scroller_);
    pageDots_ = layer(compositor_, scroller_); // buttons' dots (decision 038), over them
    rowHover_ = layer(compositor_, scroller_); // over the row's items: a faint tint, like the island's lit rows
    footerLayer_ = layer(compositor_, root_);
    toast_.build(compositor_, device, root_, footerLayer_); // over the page and footer, under the title bar's buttons
    floating_.build(compositor_, device, root_, footerLayer_); // ...and the floating timer under the toast (decision 199)
    floating_.setFloating(); // the board's edge and shadow (decision 206)
    dialogDecor_ = layer(compositor_, root_); // a question over all of that (decision 122), still under the title bar's buttons
    dialogLayer_ = layer(compositor_, root_);
    dialog_.init(compositor_, device, dialogLayer_);
    chromeLayer_ = layer(compositor_, root_);
    focusLayer_ = layer(compositor_, root_); // the keyboard's ring, over everything
    menu_.build(compositor_, device, root_);  // a card's menu (decision 142), over even that
    wheel_.build(compositor_, device, root_); // a chip's wheel (decision 213), likewise
    sidebar_.init(compositor_, device, sidebarLayer_);
    page_.init(compositor_, device, pageLayer_);
    footer_.init(compositor_, device, footerLayer_);
    chrome_.init(compositor_, device, chromeLayer_);
    // A window's text, either theme, without the island's edge contrast (decision 218).
    for (ElementVisuals* v : { &sidebar_, &page_, &footer_, &chrome_, &floating_.elements(), &dialog_ }) v->setWindowText();
    menu_.setWindowText();
}

void ProviderWindow::beginThemeReveal(Rect button, Ms now)
{
    if (!hwnd_ || !IsWindowVisible(hwnd_) || IsIconic(hwnd_) || button.width <= 0) return;
    // Render the outgoing palette once. Keep the live scene, input and timer
    // running above it while the clip exposes the incoming palette.
    ProviderWindow previous;
    previous.compositor_ = compositor_;
    previous.device_ = device_;
    previous.root_ = compositor_.CreateContainerVisual();
    previous.buildLayers();
    previous.draw(scene_, now);

    auto stage = root_.Parent();
    auto batch = compositor_.CreateScopedBatch(wuc::CompositionBatchTypes::Animation);
    auto clip = revealTheme(root_, {button.x + button.width / 2, button.height / 2}, scene_.size);
    batch.End();
    stage.Children().InsertBelow(previous.root_, root_);
    batch.Completed([root = root_, old = previous.root_, clip](auto&&, auto&&) {
        if (auto parent = old.Parent()) parent.Children().Remove(old);
        if (root.Clip() == clip) root.Clip(nullptr);
    });
}

void ProviderWindow::draw(const WindowScene& scene, Ms now)
{
    if (hwnd_ && (scene.title != scene_.title || title_.empty())) { // not on every frame of a resize
        title_ = winrt::to_hstring(scene.title).c_str();
        SetWindowTextW(hwnd_, title_.c_str()); // the taskbar's and Alt-Tab's name
    }
    // A change to the page, not a resize or another page: what moved glides (decision 132).
    auto picked = [](const WindowScene& s) {
        auto it = std::find_if(s.nav.begin(), s.nav.end(), [](const NavEntry& n) { return n.picked; });
        return it == s.nav.end() ? std::string{} : it->page;
    };
    bool glide = scene.size.x == scene_.size.x && scene.size.y == scene_.size.y && picked(scene) == picked(scene_) && !scene_.page.empty();
    // The sidebar collapsing or opening (decision 206): its items glide and fade, the pane and
    // what's on it slide and stretch with it, all on one curve over windowSidebarDuration.
    bool toggled = scene.rail != scene_.rail;
    Ms slide = glide && toggled ? tokens().windowSidebarDuration : Ms{ 0 };
    auto onPixels = [](Rect r) { return Rect{ std::round(r.x), std::round(r.y), r.width, r.height }; }; // or every item in it is resampled (blurred)
    Rect wasFill = scene_.paneFill, wasPane = onPixels(scene_.pane);
    scene_ = scene;
    background_.Size(toFloat2(scene.size));
    // Set only when changed: a re-set would stop a slide in flight (decision 008).
    if (slide > Ms{ 0 }) {
        slideFrame(compositor_, paneBackground_, wasFill, scene.paneFill, slide);
        slideFrame(compositor_, pane_, wasPane, onPixels(scene.pane), slide);
    } else {
        if (scene.paneFill != wasFill) {
            paneBackground_.Size({ scene.paneFill.width, scene.paneFill.height });
            paneBackground_.Offset({ scene.paneFill.x, scene.paneFill.y, 0 });
        }
        if (onPixels(scene.pane) != wasPane) {
            pane_.Size({ scene.pane.width, scene.pane.height });
            pane_.Offset({ std::round(scene.pane.x), std::round(scene.pane.y), 0 });
        }
    }
    scroller_.Offset({ 0, -std::round(scene.scroll), 0 }); // the page moves as a whole: scrolling redraws nothing
    Rect rule = scene.headerRule.value_or(Rect{});
    headerRule_.Size({ rule.width, rule.height }); // a resize stretches it: nothing to repaint
    headerRule_.Offset({ std::round(rule.x), std::round(rule.y), 0 });
    drawDecor(slide);
    sidebar_.apply(scene.sidebarItems, now, Ms{ 0 }, slide > Ms{ 0 }, slide);
    // Toggled, the page is laid out for its new width at once and moves with the pane: nothing on it glides on
    // its own. (Gliding, a card's "…" and handle flew across while its background took its new width at once.)
    page_.apply(scene.page, now, Ms{ 0 }, glide && !toggled);
    footer_.apply(scene.footer, now);
    chrome_.apply(scene.chrome, now);
    toast_.frame().Offset({ std::round(scene.pane.x), std::round(scene.pane.y), 0 }); // pane coordinates; hidden under its bottom edge
    toast_.frame().Size({ scene.pane.width, scene.pane.height });
    toast_.show(scene.toasts, now); // stacked (decision 208)
    floating_.frame().Offset({ std::round(scene.pane.x), std::round(scene.pane.y), 0 }); // as the toast: it slides up from the pane's bottom
    floating_.frame().Size({ scene.pane.width, scene.pane.height });
    floating_.show(scene.floating, now);
    // A question (decision 122): the window dimmed under the title bar, a panel, its words and buttons.
    dialogDecor_.Children().RemoveAll();
    if (scene.dialog) {
        dialogDecor_.Children().InsertAtTop(colourRect(compositor_, scene.dialog->scrim, tokens().windowScrimColor));
        dialogDecor_.Children().InsertAtTop(roundedRect(compositor_, scene.dialog->panel, scene.dialog->radius, tokens().islandHighlightColor));
    }
    dialog_.apply(scene.dialog ? scene.dialog->elements : std::vector<Placed>{}, now);
    menu_.show(scene.menu, { 0, 0 }, now); // window coordinates already
    wheel_.show(scene.wheel, now);
}

// The shapes around the items: the picked page's highlight (and the hovered
// one's), the sidebar's dots, and the lit row. Groups' backgrounds are items
// (GroupFill), drawn with the rest. Rebuilt whole: a handful of shapes.
void ProviderWindow::drawDecor(Ms slide)
{
    const Tokens& t = tokens();
    sidebarDecor_.Children().RemoveAll();
    std::optional<Rect> picked;
    for (std::size_t i = 0; i < scene_.nav.size(); ++i) {
        const NavEntry& n = scene_.nav[i];
        if (n.picked) picked = n.frame;
        else if (hoveredNav_ == i) sidebarDecor_.Children().InsertAtTop(roundedRect(compositor_, n.frame, scene_.navRadius, t.hoverColor));
        if (n.badge) sidebarDecor_.Children().InsertAtTop(dot(compositor_, { n.frame.x + n.frame.width - 12, n.frame.y + n.frame.height / 2 },
                                                              t.badgeSize / 2, n.accent ? t.liveColor : t.badgeColor));
    }
    pick_.place(picked, scene_.navRadius, slide);
    // A button's dot: a setting with something new inside (decision 048), where the island draws one.
    pageDots_.Children().RemoveAll();
    for (Vec2 c : scene_.badges) pageDots_.Children().InsertAtTop(dot(compositor_, c, t.badgeSize / 2, t.badgeColor));
    // The row under the pointer, lit over its group's background (a grouped row's listRow).
    rowHover_.Children().RemoveAll();
    if (hoveredRow_) rowHover_.Children().InsertAtTop(roundedRect(compositor_, snapToPixels(*hoveredRow_), hoveredRowRadius_, t.hoverColor));
}

// Shown cloaked (DWMWA_CLOAK, Windows 8+): Windows composes it but nobody
// sees it, so its first frame can be drawn. What `draw` changed is
// committed when this queue turn ends; the message posted here comes after
// that, and waits for DWM's next frame (DwmFlush) before uncloaking. A
// timer reveals it anyway. (Kept hidden instead, it was never composed;
// the commit batch API waited on, it threw in a queued call and ended the app.)
void ProviderWindow::drawThenShow(const std::function<void()>& draw, std::function<void()> shown)
{
    shown_ = std::move(shown);
    BOOL cloak = TRUE;
    cloaked_ = SUCCEEDED(DwmSetWindowAttribute(hwnd_, kCloak, &cloak, sizeof cloak));
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    draw();
    if (!cloaked_) return reveal(); // Windows wouldn't cloak it: as it is
    PostMessageW(hwnd_, kRevealMessage, 0, 0);
    SetTimer(hwnd_, kRevealTimer, static_cast<UINT>(tokens().windowRevealLatest.count()), nullptr);
}

void ProviderWindow::reveal()
{
    KillTimer(hwnd_, kRevealTimer);
    if (cloaked_) {
        BOOL cloak = FALSE;
        DwmSetWindowAttribute(hwnd_, kCloak, &cloak, sizeof cloak);
        cloaked_ = false;
    }
    if (auto shown = std::exchange(shown_, nullptr)) shown();
}

void ProviderWindow::raise()
{
    if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
    SetForegroundWindow(hwnd_);
}

void ProviderWindow::minimize() { ShowWindow(hwnd_, SW_MINIMIZE); }

void ProviderWindow::toggleMaximized()
{
    if (maximizable_) ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE);
}

bool ProviderWindow::maximized() const { return hwnd_ && IsZoomed(hwnd_); }

void ProviderWindow::armTick(std::optional<Ms> delay)
{
    if (!hwnd_) return;
    if (!delay) {
        KillTimer(hwnd_, kTickTimer);
        return;
    }
    // At least a millisecond: USER_TIMER_MINIMUM rounds anything shorter up anyway.
    SetTimer(hwnd_, kTickTimer, static_cast<UINT>(std::clamp<long long>(delay->count(), 1, 0x7FFFFFFF)), nullptr); // replaces it
}

void ProviderWindow::setFocusRing(std::optional<Rect> frame, float radius)
{
    focusLayer_.Children().RemoveAll();
    if (!frame) return;
    // Inside what has focus, as on the island (decision 033): half the line each side of a path inset by half its width.
    // The path is offset by that half within the visual, as the island's is: a ShapeVisual clips to its
    // size, so a path at its corner lost the outer half of its top and left strokes.
    float w = tokens().focusRingWidth, half = w / 2;
    auto geometry = compositor_.CreateRoundedRectangleGeometry();
    geometry.Offset({ half, half });
    geometry.Size({ std::max(0.0f, frame->width - w), std::max(0.0f, frame->height - w) });
    geometry.CornerRadius({ std::max(0.0f, radius - half), std::max(0.0f, radius - half) });
    auto shape = compositor_.CreateSpriteShape(geometry);
    shape.StrokeBrush(compositor_.CreateColorBrush(toUiColor(tokens().focusRingColor)));
    shape.StrokeThickness(w);
    auto ring = compositor_.CreateShapeVisual();
    ring.Size({ frame->width, frame->height });
    ring.Offset({ std::round(frame->x), std::round(frame->y), 0 });
    ring.Shapes().Append(shape);
    focusLayer_.Children().InsertAtTop(ring);
}

// Glass (decisions 104, 155): Windows' Mica behind the whole window, our
// background see-through over it as the island's is. Where Windows refuses
// the backdrop (before 11 22H2), solid, as it was.
void ProviderWindow::setGlass(bool on)
{
    int type = on ? kBackdropMica : kBackdropNone;
    bool took = SUCCEEDED(DwmSetWindowAttribute(hwnd_, kSystemBackdropType, &type, sizeof type));
    if (on && !took) logLine("a provider's window: Windows has no backdrop for it (before Windows 11 22H2): solid");
    glass_ = on && took;
    MARGINS frame = glass_ ? MARGINS{ -1, -1, -1, -1 } : MARGINS{ 0, 0, 0, 1 }; // the backdrop shows only where DWM's frame is
    DwmExtendFrameIntoClientArea(hwnd_, &frame);
    // With DWM's frame over the whole window, Windows draws its own caption
    // buttons in it, under ours, for a window with a system menu: none as
    // glass. Alt+F4 is ours (WM_SYSKEYDOWN); Alt+Space has no menu then.
    LONG_PTR style = GetWindowLongPtrW(hwnd_, GWL_STYLE);
    LONG_PTR wanted = glass_ ? (style & ~static_cast<LONG_PTR>(WS_SYSMENU)) : (style | WS_SYSMENU);
    if (wanted != style) {
        SetWindowLongPtrW(hwnd_, GWL_STYLE, wanted);
        SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    paintBackground();
}

void ProviderWindow::paintBackground()
{
    const Tokens& t = tokens();
    BOOL dark = !lightTheme();
    DwmSetWindowAttribute(hwnd_, kImmersiveDarkMode, &dark, sizeof dark); // a theme change: Mica's light or dark too
    // Over Windows' Mica, which evens out what's behind (the wallpaper) as the
    // island's plain blur doesn't: the plain blur's opacities (glassPlainOpacity...), at the Transparency pick.
    Color fill = clientPaper_.value_or(glass_ ? islandFill(t, t.islandColor, false) : t.islandColor);
    background_.Brush(compositor_.CreateColorBrush(toUiColor(fill)));
}

void ProviderWindow::setClientPaper(std::optional<Color> fill)
{
    if (fill == clientPaper_) return;
    clientPaper_ = fill;
    paintBackground();
}

void ProviderWindow::refresh(bool coloursOnly)
{
    for (ElementVisuals* v : { &sidebar_, &page_, &footer_, &chrome_ }) v->refresh(coloursOnly);
    toast_.refresh(coloursOnly);
    floating_.refresh(coloursOnly);
    dialog_.refresh(coloursOnly);
    menu_.refresh(coloursOnly);
    wheel_.refresh(coloursOnly);
    paintBackground();
    paneBackground_.Brush(compositor_.CreateColorBrush(toUiColor(tokens().windowPaneColor)));
    headerRule_.Brush(compositor_.CreateColorBrush(toUiColor(tokens().trackColor)));
    pick_.recolour();
    drawDecor();
}

ElementVisuals& ProviderWindow::visualsFor(const std::string& key)
{
    if (key.rfind("chrome/", 0) == 0) return chrome_;
    if (isFloatKey(key)) return floating_.elements();
    if (key.rfind("dialog/", 0) == 0) return dialog_;
    if (key.rfind("footer/", 0) == 0) return footer_;
    if (key.rfind("side", 0) == 0 || key.rfind("nav", 0) == 0) return sidebar_; // "side/", "side.toggle/" (decision 206)
    return page_;
}

void ProviderWindow::setFloatHovered(bool on) { floating_.setLifted(on); }

void ProviderWindow::setHovered(const std::string& key, std::optional<std::size_t> nav, std::optional<Rect> row, float rowRadius,
                                const std::string& pageRow, const std::string& pageCard)
{
    bool onToast = toastIdOf(key).has_value(); // a toast's: its stack's (decision 208)
    toast_.setHovered(onToast ? key : std::string());
    for (ElementVisuals* v : { &sidebar_, &page_, &footer_, &chrome_, &floating_.elements(), &dialog_ })
        v->setHovered(!onToast && v == &visualsFor(key) ? key : std::string());
    page_.setHoveredRow(pageRow, pageCard); // a task's delete on its row (decision 120), a card's handle on its card (decision 129)
    if (nav != hoveredNav_ || row != hoveredRow_) {
        hoveredNav_ = nav;
        hoveredRow_ = row;
        hoveredRowRadius_ = rowRadius;
        drawDecor();
    }
}

void ProviderWindow::press(const std::string& key) // a toast's (its pill as a whole, decision 200), else an element
{
    if (toastIdOf(key)) toast_.press(key);
    else visualsFor(key).press(key);
}

HCURSOR ProviderWindow::grabCursor() const
{
    // The exe's own hands (cup_island.rc), at the system's cursor size; the move arrows if they can't load.
    static const HCURSOR open = static_cast<HCURSOR>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(2), IMAGE_CURSOR, 0, 0, LR_DEFAULTSIZE));
    static const HCURSOR closed = static_cast<HCURSOR>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(3), IMAGE_CURSOR, 0, 0, LR_DEFAULTSIZE));
    HCURSOR hand = grab_ == Grab::Closed ? closed : open;
    return hand ? hand : LoadCursorW(nullptr, IDC_SIZEALL);
}

void ProviderWindow::setGrabCursor(Grab grab)
{
    if (grab == grab_) return;
    grab_ = grab;
    // Now, not at the next move: WM_SETCURSOR came before the move that changed it. Only while the
    // pointer is over this window's client area, where WM_SETCURSOR would show ours.
    POINT at{};
    if (GetCursorPos(&at) && WindowFromPoint(at) == hwnd_) SetCursor(grab == Grab::None ? LoadCursorW(nullptr, IDC_ARROW) : grabCursor());
}
void ProviderWindow::release(const std::string& key)
{
    if (toastIdOf(key)) toast_.release(key);
    else visualsFor(key).release(key);
}

void ProviderWindow::rememberNormal()
{
    if (!hwnd_ || IsZoomed(hwnd_) || IsIconic(hwnd_)) return;
    RECT r{};
    GetWindowRect(hwnd_, &r);
    normal_ = { static_cast<float>(r.left), static_cast<float>(r.top), static_cast<float>(r.right - r.left), static_cast<float>(r.bottom - r.top) };
}

Vec2 ProviderWindow::clientSize() const
{
    RECT r{};
    GetClientRect(hwnd_, &r);
    return { static_cast<float>(r.right - r.left), static_cast<float>(r.bottom - r.top) };
}

} // namespace cup::platform
