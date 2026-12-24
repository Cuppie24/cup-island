#include "app/provider_windows.h"

#include "app/live_tokens.h"
#include "app/window_typing.h"

#include "core/dialog.h"
#include "core/hit_test.h"
#include "core/menu.h"
#include "core/toast.h"
#include "core/toast_stack.h"
#include "core/tokens.h"
#include "core/tokens_json.h"
#include "core/window_drag.h"
#include "core/window_keys.h"
#include "core/window_layout.h"
#include "core/window_menu.h"
#include "core/window_placement.h"
#include "core/window_wheel.h"
#include "platform/displays.h"
#include "platform/log.h"
#include "platform/provider_window.h"
#include "platform/settings_surface.h"
#include "providers/system/settings_window.h"
#include "providers/pomodoro/pomodoro_card.h"
#include "platform/stay_on_top.h"
#include "platform/text_format.h"
#include "providers/own_apps.h"
#include "providers/provider_registry.h"

#include <algorithm>
#include <exception>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace cup::app {
namespace {

struct Shown {
    WindowKey key;
    std::unique_ptr<platform::ProviderWindow> window;
    std::unique_ptr<platform::SettingsSurface> settings;
    std::unique_ptr<platform::ThemePopup> timerTheme;
    Rect themeFrame{};
    std::optional<std::pair<bool, bool>> preparedTheme;
    std::uint64_t raised = 0; // OpenWindow::raised last acted on
    std::uint64_t focusRequest = 0; // WindowContent::focusRequest last acted on (decision 134)
    std::string page;         // the page laid out: a new one starts at its top
    float scroll = 0;
    WindowScene scene;
    std::optional<Vec2> pointer;
    struct Slider { Placed bar; Action action; };
    std::optional<Slider> slider;
    std::optional<WindowHit> pressed; // what the button went down on
    std::string focus;                // the keyboard's stop (window_keys.h): "" until a key is pressed, and after a click
    bool keys = false;                // the keyboard is in use: a stop that goes (a page opened by Enter) hands focus to the page's first
    WindowTyping typing;              // its fields: the one with the keys, the text left in others (decision 105)
    FieldClicks clicks;
    // A press on something that moves (decision 129): a drag once it's carried dragStartDistance,
    // else a click when let go. While carried, where it would land.
    struct Pick {
        Movable what;
        Vec2 down;
    };
    std::optional<Pick> pick;
    std::optional<WindowDrag> drag;
    DropTarget target;
    std::optional<Menu> menu; // a card's open menu (decision 142): `row` is its card's id
    // A chip's open wheel (decision 213): the chip's action. A turn's part of a step waits in wheelRest.
    std::optional<std::string> wheel;
    float wheelRest = 0;
};

WindowHooks g_hooks;
std::map<WindowKey, std::unique_ptr<Shown>> g_shown;
std::optional<NowPlaying> g_settingsMedia;
Places g_places;
bool g_placesRead = false;
bool g_syncQueued = false;
std::optional<Tokens> g_drawnFor; // what the windows were drawn for: tells a recolour from a resize
bool g_glass = false;              // windows as glass (setWindowsGlass)

// A queued call's work, its errors logged: one escaping a DispatcherQueue
// callback is a stowed exception (0xC000027B) and ends the app.
void guarded(const char* what, const std::function<void()>& work)
{
    try {
        work();
    } catch (winrt::hresult_error const& e) {
        platform::logLine("WinRT error %s: 0x%08x %ls", what, static_cast<unsigned int>(e.code()), e.message().c_str());
    } catch (std::exception const& e) {
        platform::logLine("Exception %s: %s", what, e.what());
    }
}

// Windows in their own theme and glass (decisions 150, 226): while one paints, its tokens
// stand in for the island's, which are back once it's done. Only around
// painting: what a click routes may redraw the island at once, in its own.
struct WindowColours {
    std::optional<Tokens> island;
    explicit WindowColours(const Tokens* own = windowTokens())
    {
        if (own) {
            island = tokens();
            setTokens(*own);
        }
    }
    ~WindowColours()
    {
        if (island) setTokens(*island);
    }
    WindowColours(const WindowColours&) = delete;
    WindowColours& operator=(const WindowColours&) = delete;
};

// What windows are drawn with now: their own theme's tokens, or the island's.
const Tokens& windowColours() { return windowTokens() ? *windowTokens() : tokens(); }

std::string placeKey(const WindowKey& key) { return key.providerId + "/" + key.windowId; }

// Every monitor as a Screen. Tokens are already in the island's display's
// pixels (decision 017), so a screen's scale is 1 here; per-monitor scale is the island's to do first.
std::vector<Screen> screens()
{
    std::vector<Screen> out;
    for (const platform::Display& d : platform::listDisplays()) out.push_back({ d.id, d.workArea, 1.0f });
    return out;
}

const Places& places()
{
    if (!g_placesRead) {
        std::ifstream in(g_hooks.placesFile, std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        g_places = parsePlaces(text.str());
        g_placesRead = true;
    }
    return g_places;
}

void rememberPlace(const Shown& s)
{
    Rect at = s.window->frame();
    auto all = screens();
    if (all.empty() || at.width <= 0) return;
    Vec2 middle{ at.x + at.width / 2, at.y + at.height / 2 };
    const Screen* on = &all.front();
    for (const Screen& screen : all)
        if (screen.workArea.contains(middle)) on = &screen;
    places();
    remember(g_places, placeKey(s.key), s.key.providerId, savedPlace(at, *on));
    if (g_hooks.placesFile.empty()) return;
    std::ofstream out(g_hooks.placesFile, std::ios::binary | std::ios::trunc);
    out << formatPlaces(g_places);
}

// The focus ring where the keyboard's stop is (decision 033), or none: no
// stop, it went (its row or page changed), or a page's item scrolled out of
// the pane by the wheel, where a ring would cover the title bar.
void showFocus(Shown& s)
{
    auto f = findWindowFocus(s.scene, s.focus);
    if (!f && s.keys) { // its page changed under it (Enter opened a page, Esc went back): the new page's first stop
        f = pageEndFocus(s.scene, false);
        if (f) s.focus = f->id;
    }
    if (!f) s.focus.clear();
    WindowColours colours;
    bool shows = f && (!f->inPage || (f->frame.y >= s.scene.pane.y - 0.5f && f->frame.y + f->frame.height <= s.scene.pane.y + s.scene.pane.height + 0.5f));
    s.window->setFocusRing(shows ? std::optional<Rect>(f->frame) : std::nullopt, f ? f->radius : 0);
    s.window->setFocusedRow(windowFocusRow(s.scene, s.focus)); // a task's delete shows while the keys are in its row (decision 225)
}

Shown* find(const WindowKey& key)
{
    auto it = g_shown.find(key);
    return it == g_shown.end() ? nullptr : it->second.get();
}

void selectTimerTheme(int mode)
{
    g_hooks.setWindowAppearance(mode == 0 ? std::nullopt : std::optional<bool>{mode == 1});
    syncWindows(); // System and an explicit choice can resolve to the same palette.
}

// Lays it out at its size now and draws it: after any change, and in the
// size message itself while it's resized, so the drawing keeps up.
void showHover(Shown& s);
bool cancelDrag(Shown& s);

void relayout(Shown& s)
{
    const OpenWindow* w = findWindow(g_hooks.registry->windows(), s.key);
    if (!w) return;
    if (w->page != s.page) { // another page: from its top
        s.page = w->page;
        s.scroll = 0;
    }
    Ms now = g_hooks.now();
    bool maximized = s.window->maximized();
    if (s.settings) {
        // The Settings client owns its confirmation layer as well as its page.
        OpenWindow chrome;
        chrome.key = w->key;
        chrome.spec = w->spec;
        chrome.content.title = w->content.title;
        if (!w->dialog) chrome.toasts = w->toasts;
        s.scene = windowLayout(chrome, s.window->clientSize(), 0, now, g_hooks.measure, nullptr, maximized);
        s.scene.toastUntil = toastsEnd(w->toasts);
        auto data = g_hooks.settingsState(pale(windowColours().islandColor));
        data.live = g_settingsMedia;
        data.confirm = w->dialog;
        const auto glyph = data.systemTheme ? Glyph::SystemTheme : data.light ? Glyph::Sun : Glyph::Moon;
        s.settings->sync(addWindowThemeButton(s.scene, glyph), std::move(data));
        s.settings->syncToasts(s.scene.pane, s.scene.toasts);
        WindowColours colours;
        s.window->setClientPaper(s.settings->paperColor());
        s.window->draw(s.scene, now);
        const auto end = s.scene.toastUntil;
        s.window->armTick(end ? std::optional<Ms>(std::max(*end - now, Ms{1})) : std::nullopt);
        showHover(s);
        return;
    }
    WindowScene shown = s.drag ? s.scene : WindowScene{}; // what the pointer is over now
    s.scene = windowLayout(*w, s.window->clientSize(), s.scroll, now, g_hooks.measure, &s.typing, maximized);
    if (dropGoneField(s.typing, s.scene)) // the field with the keys went: laid out without it
        s.scene = windowLayout(*w, s.window->clientSize(), s.scroll, now, g_hooks.measure, &s.typing, maximized);
    // A question with a field (decision 142) takes the keys as it appears: laid out focused.
    bool dialogHadKeys = s.typing.draft && s.typing.draft->actionId == kDialogField;
    std::optional<Action> leftForDialog = dialogTakesKeys(s.typing, s.scene);
    if (!dialogHadKeys && s.typing.draft && s.typing.draft->actionId == kDialogField)
        s.scene = windowLayout(*w, s.window->clientSize(), s.scroll, now, g_hooks.measure, &s.typing, maximized);
    if (leftForDialog) g_hooks.registry->route(*leftForDialog); // what was being written under it is added (decision 132)
    if (focusArrived(s.typing, s.scene)) // a row opened to be written takes the keys (decision 132): laid out focused
        s.scene = windowLayout(*w, s.window->clientSize(), s.scroll, now, g_hooks.measure, &s.typing, maximized);
    if (s.drag) { // carried (decision 129): laid out as if it were where it lands, following the pointer
        s.target = dropTarget(shown, *s.drag, s.target); // from the page as shown, the others already making room (decisions 135, 136)
        OpenWindow preview = *w;
        preview.content = withMove(w->content, w->page, *s.drag, s.target);
        s.scene = windowLayout(preview, s.window->clientSize(), s.scroll, now, g_hooks.measure, &s.typing, maximized);
        follow(s.scene, *s.drag);
    }
    // A card's menu (decision 142): under its "…"; a question, or its card or items gone, closes it.
    if (s.menu && !s.scene.dialog && !s.drag) s.scene.menu = placeWindowMenu(*w, s.scene, *s.menu, now, g_hooks.measure);
    if (!s.scene.menu) s.menu.reset();
    // A chip's wheel (decision 213): over its chip, at the option it has picked; a question, or the chip gone or dim, closes it.
    if (s.wheel && !s.drag) s.scene.wheel = placeWheel(s.scene, *s.wheel);
    if (!s.scene.wheel) s.wheel.reset(), s.wheelRest = 0;
    if (g_hooks.setWindowAppearance) {
        const bool light = pale(windowColours().islandColor);
        auto glyph = light ? Glyph::Moon : Glyph::Sun;
        if (s.timerTheme) {
            const bool system = g_hooks.systemTheme();
            glyph = system ? Glyph::SystemTheme : light ? Glyph::Sun : Glyph::Moon;
            // Build the timer's XAML host and choices off the press path, including after a theme change.
            if (s.preparedTheme != std::pair{light, system}) {
                s.preparedTheme = std::pair{light, system};
                auto queue = winrt::Windows::System::DispatcherQueue::GetForCurrentThread();
                if (queue) queue.TryEnqueue(winrt::Windows::System::DispatcherQueuePriority::Low, [key = s.key] {
                    if (auto* current = find(key); current && current->timerTheme)
                        current->timerTheme->prepare(current->window->hwnd(), *g_hooks.device, pale(windowColours().islandColor),
                                                     g_hooks.systemTheme(), selectTimerTheme);
                });
            }
        }
        s.themeFrame = addWindowThemeButton(s.scene, glyph);
    }
    s.scroll = s.scene.scroll;
    {
        WindowColours colours;
        s.window->draw(s.scene, now);
    }
    showFocus(s);
    // Its own timer (decision 121): the next second of a time on its page, or its toast's end.
    std::optional<Ms> next = windowDeadline(s.scene);
    s.window->armTick(next ? std::optional<Ms>(std::max(*next - now, Ms{ 1 })) : std::nullopt);
    showHover(s); // what's lit follows the new layout: a row under the pointer, a focused field's (decision 122)
}

// The pointer on one of its toasts holds it (decision 199): its clock and countdown bar stop until it
// leaves; the others run on (decision 208). Worked out first: each change lays the windows out again.
void holdToastUnder(Shown& s)
{
    const ToastScene* on = s.pointer && !s.drag ? toastAt(s.scene.toasts, { s.pointer->x - s.scene.pane.x, s.pointer->y - s.scene.pane.y }) : nullptr;
    std::vector<std::pair<std::uint64_t, bool>> changes;
    for (const ToastScene& x : s.scene.toasts)
        if ((on == &x) != x.heldLeft.has_value()) changes.emplace_back(x.id, on == &x);
    WindowKey key = s.key; // `s` may be laid out again in between
    for (auto [id, held] : changes) g_hooks.registry->holdWindowToast(key, id, held, g_hooks.now());
}

void showHover(Shown& s)
{
    std::string key;
    std::optional<std::size_t> nav;
    std::optional<Rect> row;
    float radius = 0;
    std::string pageRow;
    std::string pageCard;
    if (s.pointer && !s.drag && !s.menu && !s.wheel) { // carrying something, a menu or a wheel open: nothing under it lights
        pageRow = windowRowAt(s.scene, *s.pointer);
        pageCard = windowCardAt(s.scene, *s.pointer);
        WindowHit hit = windowHitTest(s.scene, *s.pointer);
        if (hit.hit) key = hit.hit->key;
        // Lit only over its shape (decision 130): a click still takes all of its area. On the page, in page coordinates.
        for (const Placed& p : s.scene.page)
            if (p.key == key && !lightsAt(p, toPage(s.scene, *s.pointer))) key.clear();
        if (hit.part == WindowPart::Page) // its entry, not the floating timer that shows the same page (decision 202)
            for (std::size_t i = 0; i < s.scene.nav.size(); ++i)
                if (s.scene.nav[i].page == hit.page && s.scene.nav[i].frame.contains(*s.pointer)) nav = i;
        // A list item lights as a whole wherever the pointer is on it, between its items too (decisions 090, 121).
        for (const Placed& p : s.scene.page)
            if (p.listRow && !pageRow.empty() && p.key.rfind(pageRow + "/", 0) == 0 && p.key.find('/', pageRow.size() + 1) == std::string::npos)
                row = p.listRow, radius = p.listRowRadius; // that row's own items, not a card's every row (decision 134)
    }
    {
        WindowColours colours;
        s.window->setHovered(key, nav, row, radius, pageRow, pageCard);
        // The floating timer's body lights as a whole: a click there opens its page (decision 210).
        s.window->setFloatHovered(s.pointer && !s.drag && !s.menu && !s.wheel && overFloatingBody(s.scene, *s.pointer));
    }
    // The grab cursor (decisions 143, 144): a closed hand carrying a card, an open one over what picks one up.
    using Grab = platform::ProviderWindow::Grab;
    bool over = !s.drag && s.pointer && !s.menu && !s.wheel && [&] {
        auto what = movableAt(s.scene, *s.pointer);
        return what && what->card;
    }();
    s.window->setGrabCursor(s.drag && s.drag->what.card ? Grab::Closed : over ? Grab::Open : Grab::None);
}

// A window's question answered (decision 122): `button` is kDialogConfirm, kDialogSecond (decision 197)
// or kDialogCancel. Not cancelled, with its field's text, if it has one (decision 142).
void answer(Shown& s, const char* button)
{
    std::string text = dialogFieldText(s.typing, s.scene);
    bool cancel = std::string_view(button) == kDialogCancel;
    g_hooks.registry->route({ s.key.providerId, "", button, 0, cancel ? "" : text, s.key.windowId });
}

// The question over it, as the registry keeps it (its choice picked, decision 197).
const Dialog* windowQuestion(const Shown& s)
{
    const OpenWindow* w = findWindow(g_hooks.registry->windows(), s.key);
    return w && w->dialog ? &*w->dialog : nullptr;
}

bool answersDialog(const std::string& actionId) { return actionId == kDialogConfirm || actionId == kDialogSecond || actionId == kDialogCancel; }

// A card's menu item chosen (decision 142): it closes, then its action goes.
void chooseMenu(Shown& s, std::size_t index)
{
    if (!s.menu) return;
    std::optional<Action> chosen = menuChoice(s.scene, *s.menu, index);
    if (!chosen) return; // a dim one: it stays open
    s.menu.reset();
    relayout(s);
    g_hooks.registry->route(*chosen);
}

// A card's "…" (decision 142): its menu opens, or closes if it was open.
bool openMenu(Shown& s, const std::string& actionId)
{
    auto card = cardMenuOf(actionId);
    if (!card) return false;
    const OpenWindow* w = findWindow(g_hooks.registry->windows(), s.key);
    bool same = s.menu && s.menu->row == *card;
    s.menu = same || !w ? std::nullopt : openCardMenu(*w, *card);
    s.wheel.reset(); // one thing open at a time (decision 213)
    relayout(s);
    showHover(s);
    return true;
}

// A chip with a wheel (decision 213): its wheel opens over it, or closes if it was open.
bool openWheel(Shown& s, const std::string& actionId)
{
    auto chip = wheelChipOf(s.scene, actionId);
    if (!chip) return false;
    bool same = s.wheel == *chip;
    s.wheel = same ? std::nullopt : chip;
    s.wheelRest = 0;
    s.menu.reset();
    relayout(s);
    showHover(s);
    return true;
}

// The wheel closes: it shrinks back into its chip.
void closeWheel(Shown& s)
{
    s.wheel.reset();
    s.wheelRest = 0;
    relayout(s);
    showHover(s);
}

// The wheel turned or an option on it picked: the chip's action goes at once, and the provider's
// republished chip turns the wheel (placeWheel follows its `picked`).
void turnWheel(Shown& s, const std::optional<Action>& action)
{
    if (action) g_hooks.registry->route(*action);
}

// A right-click (decision 196): on a card's header, its menu at the pointer;
// anywhere else, an open menu closes.
void rightClick(Shown& s, Vec2 p)
{
    const OpenWindow* w = findWindow(g_hooks.registry->windows(), s.key);
    auto card = cardHeaderAt(s.scene, p);
    std::optional<Menu> menu = card && w ? openCardMenu(*w, s.scene, *card, p) : std::nullopt;
    if (!menu && !s.menu && !s.wheel) return;
    s.menu = menu;
    s.wheel.reset();
    relayout(s);
    showHover(s);
}

void changeTheme(Shown& s)
{
    if (s.settings) return s.settings->showThemeMenu();
    if (!g_hooks.setWindowAppearance || s.scene.dialog) return;
    const bool light = pale(windowColours().islandColor);
    if (!s.timerTheme) return g_hooks.setWindowAppearance(!light);
    s.timerTheme->show(s.window->hwnd(), *g_hooks.device, s.themeFrame, light, g_hooks.systemTheme(), selectTimerTheme);
}

void act(Shown& s, const WindowHit& hit)
{
    ProviderRegistry& registry = *g_hooks.registry;
    switch (hit.part) {
    case WindowPart::Content:
        if (auto id = dismissedToast(hit.hit->action)) // a toast's pill clicked (decision 200): that one goes, its provider untold
            registry.closeWindowToast(s.key, *id);
        else if (s.scene.dialog && answersDialog(hit.hit->action.actionId))
            answer(s, hit.hit->action.actionId == kDialogConfirm ? kDialogConfirm : hit.hit->action.actionId == kDialogSecond ? kDialogSecond : kDialogCancel); // its field's text with it
        else if (!openMenu(s, hit.hit->action.actionId) && !openWheel(s, hit.hit->action.actionId))
            registry.route(hit.hit->action);
        break;
    case WindowPart::Page: registry.windowPageShown(s.key, hit.page); break;
    case WindowPart::Close: registry.windowClosed(s.key); break;
    case WindowPart::Theme: changeTheme(s); break;
    case WindowPart::Minimize: s.window->minimize(); break;
    case WindowPart::Maximize: s.window->toggleMaximized(); break;
    case WindowPart::Caption:
    case WindowPart::None: break;
    }
}

// The keyboard lands on `f`: scrolled into view, its ring drawn.
void focusOn(Shown& s, const std::optional<WindowFocus>& f)
{
    if (!f) return;
    s.keys = true;
    s.focus = f->id;
    s.scroll = scrollToShow(s.scene, *f);
    keysOn(s.typing, s.scene, f->id, *g_hooks.registry); // a field landed on gets the keys (decision 105)
    relayout(s);
    showHover(s);
}

// Keys in a window (decision 104), the island's own (decisions 031, 033):
// the arrows move between the page's stops and the sidebar's pages, Tab and
// Shift+Tab through all of them, Home and End to the page's first and last;
// Enter and Space click what has focus. Esc steps back from a page within a
// page, else closes it, as Ctrl+W does; Ctrl+Tab goes through its pages;
// Page Up and Page Down, Ctrl+Home and Ctrl+End scroll it.
void key(const WindowKey& id, WPARAM vk)
{
    if (g_hooks.takeKey && g_hooks.takeKey(id, vk)) return;
    Shown* s = find(id);
    if (!s) return;
    ProviderRegistry& registry = *g_hooks.registry;
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    if (alt) return; // Alt's keys are Windows' (Alt+Space, Alt+F4)
    if (ctrl && vk == 'T' && (s->timerTheme || s->settings) && !s->menu && !s->wheel && !s->drag)
        return changeTheme(*s);
    if (vk == VK_ESCAPE && cancelDrag(*s)) return; // carrying something: Esc puts it back (decision 129)
    // A card's menu (decision 142) takes the keys while it's open, as the island's does (decision 086).
    if (s->menu) {
        std::optional<std::size_t> lit = s->menu->lit;
        if (vk == VK_ESCAPE) s->menu.reset();
        else if (vk == VK_UP || vk == VK_DOWN) lit = menuStep(*s->menu, vk == VK_UP ? -1 : 1);
        else if (vk == VK_HOME || vk == VK_END) lit = menuEnd(*s->menu, vk == VK_END);
        else if ((vk == VK_RETURN || vk == VK_SPACE) && lit) return chooseMenu(*s, *lit);
        if (s->menu) s->menu->lit = lit;
        relayout(*s);
        showHover(*s);
        return;
    }
    // A chip's wheel (decision 213) takes the keys while it's open: Up and Down turn it, Home and End
    // go to its ends, Esc, Enter, Space and Tab close it, the option it's on kept.
    if (s->wheel && s->scene.wheel) {
        const WheelScene& w = *s->scene.wheel;
        if (vk == VK_UP || vk == VK_DOWN) turnWheel(*s, wheelStep(s->scene, w, vk == VK_UP ? -1 : 1));
        else if (vk == VK_HOME || vk == VK_END) turnWheel(*s, wheelPick(s->scene, w, vk == VK_HOME ? 0 : w.options.size() - 1));
        else if (vk == VK_PRIOR || vk == VK_NEXT) turnWheel(*s, wheelStep(s->scene, w, vk == VK_PRIOR ? -3 : 3));
        else if (vk == VK_ESCAPE || vk == VK_RETURN || vk == VK_SPACE || vk == VK_TAB) closeWheel(*s);
        return;
    }
    // A question (decision 122) takes the keys: Esc cancels, Enter confirms, nothing reaches the page under it.
    if (s->scene.dialog) {
        if (vk == VK_ESCAPE || vk == VK_RETURN) return answer(*s, vk == VK_RETURN ? kDialogConfirm : kDialogCancel);
        // Its choices (decision 197), with no field to take the arrows: left and right pick the one beside.
        if (const Dialog* d = windowQuestion(*s); d && !d->field && !d->choices.empty() && (vk == VK_LEFT || vk == VK_RIGHT)) {
            std::size_t next = vk == VK_LEFT ? (d->chosen == 0 ? 0 : d->chosen - 1) : std::min(d->chosen + 1, d->choices.size() - 1);
            registry.route({ s->key.providerId, "", kDialogChoice + std::to_string(next), 0, "", s->key.windowId });
            return;
        }
        // Its field (decision 142) takes a text box's keys; Tab, the arrows up and down and the page's keys go nowhere.
        bool windowKey = vk == VK_TAB || vk == VK_UP || vk == VK_DOWN || vk == VK_PRIOR || vk == VK_NEXT || (ctrl && vk == 'W');
        if (!windowKey && s->typing.draft && s->typing.draft->actionId == kDialogField &&
            typingKey(s->typing, s->scene, s->window->hwnd(), vk, registry) == Typed::Changed)
            relayout(*s);
        return;
    }
    s->keys = true;
    // A field with the keys takes a text box's (decision 105); the rest go on to the window.
    switch (typingKey(s->typing, s->scene, s->window->hwnd(), vk, registry)) {
    case Typed::Changed: relayout(*s); return;
    case Typed::Taken: return;
    case Typed::PassOn: break;
    }
    auto arrow = vk == VK_UP ? std::optional<Arrow>(Arrow::Up) : vk == VK_DOWN ? std::optional<Arrow>(Arrow::Down)
               : vk == VK_LEFT ? std::optional<Arrow>(Arrow::Left) : vk == VK_RIGHT ? std::optional<Arrow>(Arrow::Right) : std::nullopt;
    if (arrow && !ctrl) return focusOn(*s, moveWindowFocus(s->scene, s->focus, *arrow));
    if (vk == VK_TAB && !ctrl) return focusOn(*s, stepWindowFocus(s->scene, s->focus, shift));
    if ((vk == VK_HOME || vk == VK_END) && !ctrl) return focusOn(*s, pageEndFocus(s->scene, vk == VK_END));
    if ((vk == VK_RETURN || vk == VK_SPACE) && !ctrl) {
        auto f = findWindowFocus(s->scene, s->focus);
        if (!f) return focusOn(*s, moveWindowFocus(s->scene, "", Arrow::Down)); // nothing focused: show where it is first
        s->keys = true;
        if (f->id.rfind("el:", 0) == 0 && isField(s->scene, f->id.substr(3))) { // a field: it gets the keys, nothing is sent
            keysOn(s->typing, s->scene, f->id, registry);
            relayout(*s);
            return;
        }
        act(*s, activateFocus(s->scene, *f));
        return;
    }
    if (vk == VK_ESCAPE && !s->scene.backAction.empty()) registry.route({ id.providerId, "", s->scene.backAction, 0, "", id.windowId });
    else if (vk == VK_ESCAPE || (ctrl && vk == 'W')) registry.windowClosed(id);
    else if (ctrl && vk == VK_TAB && !s->scene.nav.empty()) {
        std::size_t at = 0, n = s->scene.nav.size();
        for (std::size_t i = 0; i < n; ++i)
            if (s->scene.nav[i].picked) at = i;
        registry.windowPageShown(id, s->scene.nav[(at + (shift ? n - 1 : 1)) % n].page);
    } else if (vk == VK_NEXT || vk == VK_PRIOR || vk == VK_HOME || vk == VK_END) { // Home and End with Ctrl
        float page = s->scene.pane.height * 0.9f;
        s->scroll = vk == VK_HOME ? 0 : vk == VK_END ? s->scene.maxScroll : s->scroll + (vk == VK_NEXT ? page : -page);
        relayout(*s);
        showHover(*s);
    }
}

// A press, as it always was: a field takes the keys (decision 105), anything else is pressed.
void pressAt(Shown& s, Vec2 p)
{
    s.keys = false;
    if (!s.focus.empty()) { // the pointer's turn: the ring goes until a key is pressed again
        s.focus.clear();
        showFocus(s);
    }
    bool hadKeys = s.typing.draft.has_value();
    if (pressField(s.typing, s.clicks, s.scene, *s.window, p, g_hooks.now(), *g_hooks.registry)) { // a field: the caret goes there (decision 105)
        relayout(s);
        return;
    }
    if (hadKeys) relayout(s); // a field let go of the keys
    WindowHit hit = windowHitTest(s.scene, p);
    if (hit.part == WindowPart::None || hit.part == WindowPart::Caption) return;
    if (hit.hit && !s.scene.dialog) {
        for (const Placed& item : s.scene.page) {
            auto* bar = std::get_if<Progress>(&item.item);
            if (item.key != hit.hit->key || !bar || !bar->level || !bar->seekable) continue;
            s.slider = Shown::Slider{ item, hit.hit->action };
            g_hooks.registry->route(hit.hit->action);
            return;
        }
    }
    s.pressed = hit;
    if (hit.hit) {
        WindowColours colours;
        s.window->press(hit.hit->key);
    }
}

// Still what the button went down on? A segment's index may differ: it's the one let go on that acts.
bool samePress(const WindowHit& was, const WindowHit& now)
{
    return now.part == was.part && now.page == was.page && (!now.hit || (was.hit && now.hit->key == was.hit->key));
}

void releaseAt(Shown& s, Vec2 p, bool inside)
{
    s.clicks.selecting.clear(); // a drag selecting in a field ends
    if (!s.pressed) return;
    WindowHit was = *std::exchange(s.pressed, std::nullopt);
    if (was.hit) {
        WindowColours colours;
        s.window->release(was.hit->key);
    }
    if (!inside) return;
    // Only a release on what was pressed counts; a press that left it isn't here at all (pressMoved).
    WindowHit now = windowHitTest(s.scene, p);
    if (samePress(was, now)) act(s, now); // the segment let go on, not the one pressed: its index is the release's
}

// The held pointer left what it went down on: that springs back now, and
// the release clicks nothing, back on it or not (decision 185).
void pressMoved(Shown& s, Vec2 p)
{
    if (!s.pressed || samePress(*s.pressed, windowHitTest(s.scene, p))) return;
    WindowHit was = *std::exchange(s.pressed, std::nullopt);
    if (was.hit) s.window->release(was.hit->key);
}

// The field with the keys is under `p`: a press there places its caret, never picks its row up.
bool onFocusedField(const Shown& s, Vec2 p)
{
    WindowHit hit = windowHitTest(s.scene, p);
    if (!hit.hit) return false;
    for (const Placed& placed : s.scene.page)
        if (placed.key == hit.hit->key)
            if (auto* field = std::get_if<TextInput>(&placed.item)) return field->focused;
    return false;
}

// The pointer moved with something held (decision 129): carried once it's gone dragStartDistance,
// the page laid out round it. True if a drag has it.
bool carry(Shown& s, Vec2 p)
{
    if (!s.pick) return false;
    if (!s.drag) {
        Vec2 from = s.pick->down;
        float dx = p.x - from.x, dy = p.y - from.y;
        if (dx * dx + dy * dy < tokens().dragStartDistance * tokens().dragStartDistance) return true; // not yet: a click, maybe
        if (auto left = blurField(s.typing, s.scene)) g_hooks.registry->route(*left); // what was being typed is let go first
        s.drag = startDrag(s.scene, s.pick->what, from);
        s.target = origin(*s.drag);
    }
    s.drag->at = toPage(s.scene, p);
    relayout(s);
    return true;
}

// Esc while carrying: it goes back where it was.
bool cancelDrag(Shown& s)
{
    if (!s.drag && !s.pick) return false;
    s.drag.reset();
    s.pick.reset();
    relayout(s);
    return true;
}

platform::ProviderWindowCallbacks callbacksFor(const WindowKey& id)
{
    platform::ProviderWindowCallbacks c;
    c.isCaption = [id](Vec2 p) {
        Shown* s = find(id);
        return s && windowHitTest(s->scene, p).part == WindowPart::Caption;
    };
    c.onOutsideTitlePress = [id] {
        if (auto* s = find(id)) {
            if (s->settings) s->settings->dismissThemeMenu();
            if (s->timerTheme) s->timerTheme->dismiss();
        }
    };
    c.onPointerMoved = [id](Vec2 p) {
        if (Shown* s = find(id)) {
            s->pointer = p;
            holdToastUnder(*s);
            if (s->slider) {
                auto action = s->slider->action;
                action.value = seekFraction(s->slider->bar, toPage(s->scene, p).x);
                g_hooks.registry->route(action);
                return;
            }
            if (carry(*s, p)) return; // a drag (decision 129)
            pressMoved(*s, p);
            if (s->wheel) return; // a wheel open (decision 213): nothing under it lights
            if (s->menu) { // the item under the pointer lights (decision 142)
                std::optional<std::size_t> lit = s->scene.menu ? menuItemAt(*s->scene.menu, p) : std::nullopt;
                if (lit && lit != s->menu->lit) {
                    s->menu->lit = lit;
                    relayout(*s);
                }
                return;
            }
            if (dragInField(s->typing, s->clicks, s->scene, *s->window, p)) relayout(*s); // selecting by dragging (decision 043)
            showHover(*s);
        }
    };
    c.onPointerLeft = [id] {
        if (Shown* s = find(id)) {
            s->pointer.reset();
            holdToastUnder(*s);
            showHover(*s);
        }
    };
    c.onPressDown = [id](Vec2 p) {
        Shown* s = find(id);
        if (!s) return;
        // A card's menu open (decision 142): an item is chosen; anywhere else closes it, and does nothing more.
        if (s->menu) {
            std::optional<std::size_t> item = s->scene.menu ? menuItemAt(*s->scene.menu, p) : std::nullopt;
            if (item) return chooseMenu(*s, *item);
            if (s->scene.menu && s->scene.menu->frame.contains(p)) return; // its padding, a dim item
            s->menu.reset();
            relayout(*s);
            showHover(*s);
            return;
        }
        // A chip's wheel open (decision 213): an option on it is picked, the one in its band closes it;
        // anywhere else closes it, and does nothing more (its own chip too: a second click closes it).
        if (s->wheel) {
            const std::optional<WheelScene>& w = s->scene.wheel;
            if (w && w->frame.contains(p)) {
                std::optional<std::size_t> option = wheelOptionAt(*w, p);
                if (option && *option != w->picked) return turnWheel(*s, wheelPick(s->scene, *w, *option));
                if (option) return closeWheel(*s);
                return; // its padding
            }
            return closeWheel(*s);
        }
        // Something that moves (decision 129): held until it's carried far enough to be a drag,
        // or let go (a click, as before). Not text being edited: a press there places the caret.
        if (auto what = movableAt(s->scene, p); what && !onFocusedField(*s, p)) {
            s->pick = Shown::Pick{ *what, p };
            return;
        }
        pressAt(*s, p);
    };
    c.onPressRelease = [id](Vec2 p, bool inside) {
        Shown* s = find(id);
        if (!s) return;
        if (auto slider = std::exchange(s->slider, std::nullopt)) {
            if (inside) {
                slider->action.value = seekFraction(slider->bar, toPage(s->scene, p).x);
                g_hooks.registry->route(slider->action);
            }
            return;
        }
        if (s->drag) { // let go: its provider moves it, unless it lands where it was or outside the window
            WindowDrag carried = *std::exchange(s->drag, std::nullopt);
            s->pick.reset();
            std::optional<Action> moved;
            if (inside) moved = dropAction(s->scene, carried, s->target);
            // Its provider moves it first (its update lands in the registry at once), then the page is
            // laid out: from the preview straight to the moved page, the carried thing gliding into its
            // place. Laid out first, the page showed the old order for a frame, and everything slid
            // back and then forward again when the update came (decision 137).
            if (moved) g_hooks.registry->route(*moved);
            relayout(*s);
            return;
        }
        if (auto pick = std::exchange(s->pick, std::nullopt)) { // never carried: the click it held back
            // A handle does nothing clicked; what its wider band reaches over (a group's name) takes the click (decision 134).
            if (pick->what.card) {
                WindowHit hit = windowHitTest(s->scene, pick->down);
                if (!hit.hit || hit.hit->key.ends_with("/handle")) return;
            }
            pressAt(*s, pick->down);
        }
        releaseAt(*s, p, inside);
    };
    c.onRightClick = [id](Vec2 p) {
        if (Shown* s = find(id); s && !s->drag && !s->pick) rightClick(*s, p);
    };
    c.onWheel = [id](Vec2, float notches) {
        Shown* s = find(id);
        if (!s) return;
        if (s->wheel && s->scene.wheel) { // a chip's wheel open (decision 213): the wheel turns, not the page
            int steps = wheelSteps(notches, s->wheelRest);
            if (steps != 0) turnWheel(*s, wheelStep(s->scene, *s->scene.wheel, steps));
            return;
        }
        s->scroll -= notches * 3 * tokens().smallButtonSize; // three small rows a notch
        relayout(*s);
        showHover(*s);
    };
    c.onKeyDown = [id](WPARAM vk) { key(id, vk); };
    c.onChar = [id](wchar_t ch) {
        if (Shown* s = find(id); s && typingChar(s->typing, s->scene, ch, *g_hooks.registry)) relayout(*s);
    };
    c.onCloseRequested = [id] { g_hooks.registry->windowClosed(id); };
    c.onVisibility = [id](bool visible) {
        if (Shown* s = find(id); s && s->settings) s->settings->visible(visible);
    };
    c.onResized = [id](Vec2) {
        if (Shown* s = find(id)) {
            relayout(*s);
            showHover(*s);
        }
    };
    c.onMoved = [id] {
        if (Shown* s = find(id)) rememberPlace(*s);
    };
    c.onTick = [id] {
        g_hooks.registry->expireWindowToasts(g_hooks.now()); // a toast whose time is up: the windows sync after
        if (Shown* s = find(id)) { // a time label's next second: drawn, and the next tick armed
            relayout(*s);
            showHover(*s);
        }
    };
    return c;
}

void openWindowFor(const OpenWindow& w)
{
    if (!g_drawnFor) g_drawnFor = windowColours();
    std::vector<Rect> taken;
    for (const auto& [key, s] : g_shown) taken.push_back(s->window->frame());
    Rect frame = placeWindow(w.spec, screens(), g_hooks.islandScreen(), g_hooks.pill(), recall(places(), placeKey(w.key), w.key.providerId), taken);
    auto shown = std::make_unique<Shown>();
    shown->key = w.key;
    shown->window = std::make_unique<platform::ProviderWindow>();
    bool created = false;
    {
        WindowColours colours; // its backgrounds are made as it's created
        created = shown->window->create(g_hooks.instance, g_hooks.compositor, *g_hooks.device, frame, windowMinSizeOf(w.spec), w.spec.keepOnTop,
                                        w.spec.resizable, w.spec.maximizable, callbacksFor(w.key));
    }
    if (!created) {
        g_hooks.registry->windowClosed(w.key); // logged; closed for its provider, not tried again and again
        return;
    }
    // An app of its own (decision 198): its own taskbar button and pin, before it's shown.
    if (const OwnApp* app = ownAppOf(w.key))
        shown->window->setIdentity({ .appUserModelId = platform::widen(app->appUserModelId),
                                     .name = platform::widen(app->name),
                                     .relaunchArguments = L"--app " + platform::widen(app->id),
                                     .iconResource = app->iconResource });
    Shown& s = *shown;
    s.raised = w.raised;
    s.focusRequest = w.content.focusRequest; // asked before it opened: not acted on now
    g_shown[w.key] = std::move(shown); // before anything that sends messages finds it
    {
        WindowColours colours;
        s.window->setGlass(g_glass);
    }
    // Drawn in the next queue turn (decision 012), so the click that opened it
    // is answered at once: building every row's text first froze it. Shown
    // once that's committed: shown first, it flashed what was behind it.
    WindowKey key = w.key;
    bool onTop = w.spec.keepOnTop;
    if (key.providerId == "pomodoro" && key.windowId == kPomodoroWindowId && g_hooks.systemTheme)
        s.timerTheme = std::make_unique<platform::ThemePopup>();
    if (key.providerId == kSettingsPanelId && key.windowId == kSettingsWindowId && g_hooks.settingsState) {
        s.settings = std::make_unique<platform::SettingsSurface>(
            s.window->hwnd(), *g_hooks.device, s.window->root(),
            [key](const std::string& msg) -> std::string {
                Shown* current = find(key);
                if (!current || !g_hooks.registry) return {};
                if (windowQuestion(*current)) {
                    if (msg == "confirm" || msg == "cancel") answer(*current, msg == "confirm" ? kDialogConfirm : kDialogCancel);
                    return {};
                }
                if (msg == "close") {
                    PostMessageW(current->window->hwnd(), WM_CLOSE, 0, 0);
                    return {};
                }
                std::string reply = g_hooks.settingsAction(msg);
                // Native page changes only record seen notices. Any cancelled
                // shortcut capture publishes its own window update.
                if (!msg.starts_with("page:")) syncWindows();
                return reply;
            },
            [key](Toast toast) {
                if (g_hooks.registry) g_hooks.registry->postWindowToast(key, std::move(toast));
            });
        guarded("Settings toast overlay", [&] { s.window->raiseToastsAboveChildren(); });
    }
    auto draw = [key, onTop] {
        guarded("drawing a new window", [&] {
            Shown* shown = find(key);
            if (!shown) return;
            shown->window->drawThenShow([shown] { relayout(*shown); }, [onTop] {
                if (onTop) platform::raiseIsland(); // the island stays over its windows
            });
        });
    };
    auto queue = winrt::Windows::System::DispatcherQueue::GetForCurrentThread();
    if (!queue || !queue.TryEnqueue(winrt::Windows::System::DispatcherQueuePriority::Low, draw)) draw();
    platform::logLine("window opened: %s", placeKey(w.key).c_str());
}

void applyWindows()
{
    g_syncQueued = false;
    if (!g_hooks.registry) return;
    const Windows& windows = g_hooks.registry->windows();
    std::vector<WindowKey> gone;
    for (const auto& [key, s] : g_shown)
        if (!findWindow(windows, key)) gone.push_back(key);
    for (const WindowKey& key : gone) {
        auto& closing = *g_shown[key];
        if (closing.settings) ShowWindow(closing.window->hwnd(), SW_HIDE);
        rememberPlace(closing);
        g_shown.erase(key); // its window is destroyed with it
        platform::logLine("window closed: %s", placeKey(key).c_str());
    }
    std::vector<OpenWindow> open = windows.open; // a copy: opening one may change the registry's
    for (const OpenWindow& w : open) {
        Shown* s = find(w.key);
        if (!s) {
            openWindowFor(w);
            continue;
        }
        relayout(*s);
        // A field the provider gives the keys (a group just made, decision 134): its text selected.
        if (w.content.focusRequest != s->focusRequest) {
            s->focusRequest = w.content.focusRequest;
            if (!w.content.focus.empty()) {
                if (auto left = focusByAction(s->typing, s->scene, w.content.focus)) g_hooks.registry->route(*left);
                relayout(*s);
            }
        }
        showHover(*s);
        if (w.raised != s->raised) {
            s->raised = w.raised;
            s->window->raise();
            if (w.spec.keepOnTop) platform::raiseIsland();
        }
    }
}

} // namespace

void setWindowHooks(WindowHooks hooks) { g_hooks = std::move(hooks); }

void syncWindows()
{
    if (g_syncQueued) return;
    g_syncQueued = true;
    auto queue = winrt::Windows::System::DispatcherQueue::GetForCurrentThread();
    auto apply = [] { guarded("updating windows", applyWindows); };
    if (!queue || !queue.TryEnqueue(apply)) apply(); // no queue (shutting down): now
}

void setSettingsMedia(const NowPlaying* media, Ms clockOrigin)
{
    auto next = settings::previewMedia(media, clockOrigin);
    if (next == g_settingsMedia) return;
    g_settingsMedia = std::move(next);
    if (auto* window = find({kSettingsPanelId, kSettingsWindowId}); window && window->settings)
        guarded("updating Settings media", [&] { relayout(*window); });
}

void refreshWindows()
{
    if (g_drawnFor && *g_drawnFor == windowColours()) return; // the island's changed, not theirs (a cover, in their own theme)
    bool coloursOnly = g_drawnFor && onlyColorsDiffer(*g_drawnFor, windowColours());
    if (g_drawnFor && !windowColours().reducedMotion && pale(g_drawnFor->islandColor) != pale(windowColours().islandColor)) {
        for (auto& [key, s] : g_shown) {
            if (!s->timerTheme) continue;
            guarded("Timer theme reveal", [&] {
                Tokens previous = *g_drawnFor;
                previous.reducedMotion = true;
                previous.contentFadeDuration = Ms{0};
                WindowColours colours(&previous);
                s->window->beginThemeReveal(s->themeFrame, g_hooks.now());
            });
        }
    }
    g_drawnFor = windowColours();
    for (auto& [key, s] : g_shown) {
        {
            WindowColours colours;
            // At once, not over the island's recolour time (decision 224): a window's background (Mica,
            // its fill) switches at once, and text fading after it sat white on white for a moment.
            Tokens now = tokens();
            std::optional<Ms> fade = now.recolorFor;
            now.recolorFor = Ms{ 0 };
            setTokens(now);
            s->window->refresh(coloursOnly);
            now.recolorFor = fade;
            setTokens(now);
        }
        relayout(*s);
    }
}

void setWindowsGlass(bool on)
{
    if (on == g_glass) return;
    g_glass = on;
    WindowColours colours; // light or dark Mica, by the windows' own island colour
    for (auto& [key, s] : g_shown) s->window->setGlass(on);
}

HWND windowHwnd(const WindowKey& key)
{
    Shown* s = find(key);
    return s ? s->window->hwnd() : nullptr;
}

void closeAllWindows()
{
    for (auto& [key, s] : g_shown) rememberPlace(*s);
    g_shown.clear();
}

} // namespace cup::app
