#include "core/toast_stack.h"

#include "core/card_overlays.h"
#include "core/toast.h"
#include "core/tokens.h"

#include <algorithm>
#include <charconv>

namespace cup {

const std::vector<Toast>* toastsOn(const IslandState& s, const std::string& activityId)
{
    const CardOverlays* over = overlaysOf(s, activityId);
    return over ? &over->toasts : nullptr;
}

void pushToast(std::vector<Toast>& stack, Toast toast, std::uint64_t id, Ms now)
{
    const Tokens& t = tokens();
    if (!toast.actionId.empty())
        for (Toast& old : stack) {
            if (old.actionId != toast.actionId) continue;
            old.actionId.clear();
            old.actionLabel.clear(); // a note now: no button, no bar (decision 204)
            old.duration = t.toastNoteDuration;
            if (old.heldLeft) old.heldLeft = std::min(*old.heldLeft, t.toastNoteDuration);
            else old.until = std::min(old.until, now + t.toastNoteDuration);
        }
    toast.id = id;
    startToast(toast, now);
    stack.push_back(std::move(toast));
    std::size_t most = std::max<std::size_t>(1, t.toastStackMax);
    if (stack.size() > most) stack.erase(stack.begin(), stack.end() - static_cast<std::ptrdiff_t>(most)); // the oldest go
}

bool closeToast(std::vector<Toast>& stack, std::uint64_t id)
{
    return std::erase_if(stack, [&](const Toast& x) { return x.id == id; }) > 0;
}

bool holdToast(std::vector<Toast>& stack, std::uint64_t id, bool held, Ms now)
{
    for (Toast& x : stack)
        if (x.id == id && x.heldLeft.has_value() != held) {
            holdToast(x, held, now);
            return true;
        }
    return false;
}

bool expireToasts(std::vector<Toast>& stack, Ms now)
{
    return std::erase_if(stack, [&](const Toast& x) { return toastDone(x, now); }) > 0;
}

std::optional<Ms> toastsEnd(const std::vector<Toast>& stack)
{
    std::optional<Ms> next;
    for (const Toast& x : stack)
        if (auto end = toastEnd(x); end && (!next || *end < *next)) next = end;
    return next;
}

std::optional<std::uint64_t> toastWithAction(const std::vector<Toast>& stack, const std::string& actionId)
{
    if (actionId.empty()) return std::nullopt;
    for (auto it = stack.rbegin(); it != stack.rend(); ++it)
        if (it->actionId == actionId) return it->id;
    return std::nullopt;
}

std::string toastKey(std::uint64_t id) { return "toast/" + std::to_string(id); }

namespace {
std::optional<std::uint64_t> parseId(std::string_view text)
{
    std::uint64_t id = 0;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
    if (error != std::errc{} || end != text.data() + text.size()) return std::nullopt;
    return id;
}
} // namespace

std::optional<std::uint64_t> toastIdOf(const std::string& key)
{
    if (key.rfind("toast/", 0) != 0) return std::nullopt;
    std::string_view rest = std::string_view(key).substr(6);
    return parseId(rest.substr(0, rest.find('/')));
}

bool isToastPill(const std::string& key) { return toastIdOf(key) && key.find('/', 6) == std::string::npos; }

std::optional<std::uint64_t> dismissedToast(const Action& action)
{
    if (action.actionId != kToastDismiss) return std::nullopt;
    return parseId(action.text);
}

std::vector<ToastScene> placeToasts(const std::vector<Toast>& stack, const Source& source, Vec2 cardSize, float bottom, Ms now,
                                    const MeasureText& measure, TextStyle style)
{
    std::vector<ToastScene> out;
    for (auto it = stack.rbegin(); it != stack.rend(); ++it) { // the newest first, at the bottom
        ToastScene scene = placeToast(*it, source, cardSize, bottom, now, measure, style);
        if (it != stack.rbegin()) scene.slide = 0; // only the bottom one slides in and out past the edge; the others fade in place
        bottom = scene.frame.y - tokens().toastStackGap;
        out.push_back(std::move(scene));
    }
    std::reverse(out.begin(), out.end()); // as the stack: oldest first
    return out;
}

const ToastScene* toastAt(const std::vector<ToastScene>& toasts, Vec2 point)
{
    for (const ToastScene& x : toasts)
        if (x.frame.contains(point)) return &x;
    return nullptr;
}

std::optional<Hit> toastsHit(const std::vector<ToastScene>& toasts, Vec2 point)
{
    const ToastScene* on = toastAt(toasts, point);
    return on ? toastHit(*on, point) : std::nullopt;
}

} // namespace cup
