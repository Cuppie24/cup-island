#pragma once
// A card's or a window's toasts, stacked (decision 208): one ToastLayer each,
// by Toast::id. A new one slides up into the bottom place as the others glide
// up out of its way; one that goes fades out (the bottom one slides back down
// as it does) and the others glide into the gap. Hover and press go to the
// toast a key is in (toastIdOf).

#include "core/layout.h"
#include "platform/element_visuals.h"
#include "platform/graphics_device.h"
#include "platform/toast_layer.h"
#include "platform/win.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace cup::platform {

class ToastStack {
public:
    // Added to `parent` right above `below` (the content): it floats over it.
    void build(wuc::Compositor const& compositor, GraphicsDevice& device, wuc::ContainerVisual const& parent, wuc::Visual const& below);
    // Still, clipped to the card or the pane; its owner sizes it. Every toast's layer is as big.
    wuc::ContainerVisual const& frame() const { return frame_; }
    void show(const std::vector<ToastScene>& toasts, Ms now);
    void setShiny(); // on the island: their edges shine on liquid glass (decision 165)
    void refresh(bool coloursOnly);
    // By key ("toast/<id>/..."; "" for none): its button lit, pressed; its pill's key presses the pill.
    void setHovered(const std::string& key);
    void press(const std::string& key);
    void release(const std::string& key);

private:
    ToastLayer* find(const std::string& key);

    wuc::Compositor compositor_{ nullptr };
    GraphicsDevice* device_ = nullptr;
    wuc::ContainerVisual frame_{ nullptr };
    bool shiny_ = false;
    // Shared, not owned alone: a Blob holding this is copied (as its ToastLayer was), the copies
    // naming the same visuals.
    std::map<std::uint64_t, std::shared_ptr<ToastLayer>> shown_;
    struct Leaving {
        std::shared_ptr<ToastLayer> layer;
        Ms goneAt; // faded out by then: taken out of the tree at the next show()
    };
    std::vector<Leaving> leaving_;
};

} // namespace cup::platform
