#include "platform/toast_stack.h"

#include "core/toast_stack.h"
#include "core/tokens.h"

#include <algorithm>

namespace cup::platform {

void ToastStack::build(wuc::Compositor const& c, GraphicsDevice& device, wuc::ContainerVisual const& parent, wuc::Visual const& below)
{
    compositor_ = c;
    device_ = &device;
    frame_ = c.CreateContainerVisual();
    parent.Children().InsertAbove(frame_, below);
}

void ToastStack::show(const std::vector<ToastScene>& toasts, Ms now)
{
    // Those that faded out: out of the tree.
    std::erase_if(leaving_, [&](Leaving& l) {
        if (now < l.goneAt) return false;
        l.layer->remove();
        return true;
    });
    // Gone from the stack: they fade out (the bottom one slides down too: its scene's slide).
    for (auto it = shown_.begin(); it != shown_.end();) {
        bool still = std::any_of(toasts.begin(), toasts.end(), [&](const ToastScene& x) { return x.id == it->first; });
        if (still) {
            ++it;
            continue;
        }
        it->second->show(std::nullopt, now);
        leaving_.push_back({ std::move(it->second), now + tokens().toastSlideDuration + Ms{ 100 } });
        it = shown_.erase(it);
    }
    // The rest where they are now, a new one built on top (decision 208).
    for (const ToastScene& x : toasts) {
        auto& layer = shown_[x.id];
        if (!layer) {
            layer = std::make_shared<ToastLayer>();
            layer->build(compositor_, *device_, frame_, nullptr);
            if (shiny_) layer->setShiny();
            else layer->elements().setWindowText(); // a window's toast (decision 218)
        }
        layer->show(x, now);
    }
}

void ToastStack::setShiny()
{
    shiny_ = true;
    for (auto& [id, layer] : shown_) layer->setShiny();
}

void ToastStack::refresh(bool coloursOnly)
{
    for (auto& [id, layer] : shown_) layer->refresh(coloursOnly);
    for (Leaving& l : leaving_) l.layer->refresh(coloursOnly);
}

ToastLayer* ToastStack::find(const std::string& key)
{
    auto id = toastIdOf(key);
    auto it = id ? shown_.find(*id) : shown_.end();
    return it == shown_.end() ? nullptr : it->second.get();
}

void ToastStack::setHovered(const std::string& key)
{
    ToastLayer* on = find(key);
    for (auto& [id, layer] : shown_) layer->elements().setHovered(layer.get() == on ? key : std::string());
}

void ToastStack::press(const std::string& key)
{
    if (ToastLayer* on = find(key)) {
        if (isToastPill(key)) on->press(true); // the whole pill (decision 200)
        else on->elements().press(key);
    }
}

void ToastStack::release(const std::string& key)
{
    if (ToastLayer* on = find(key)) {
        if (isToastPill(key)) on->press(false);
        else on->elements().release(key);
    }
}

} // namespace cup::platform
