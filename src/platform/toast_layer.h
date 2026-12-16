#pragma once
// The toast (decision 071): a pill floating over the bottom of the card,
// above its content, its text and button on it (Scene::toast). Like a toast
// from a toaster, it slides up from behind the card's bottom edge as it
// fades in, and back down as it fades out, over toastSlideDuration.
// A thin bar along its bottom counts down the time it has left, and stops
// while the pointer holds it (decision 199).

#include "core/layout.h"
#include "platform/element_visuals.h"
#include "platform/graphics_device.h"
#include "platform/win.h"

#include <cstdint>
#include <optional>

namespace cup::platform {

class ToastLayer {
public:
    // Added to `parent` right above `below` (the content): it floats over it. No `below`: on top
    // of `parent`, as big as it (one of a ToastStack's, decision 208).
    void build(wuc::Compositor const& compositor, GraphicsDevice& device, wuc::ContainerVisual const& parent, wuc::Visual const& below);
    void remove(); // out of its parent: gone (a stack's, once it has faded out)
    // The still frame it slides in: clipped to it, so the toast hides below the card's
    // bottom edge. The blob binds its size to the card's.
    wuc::ContainerVisual const& frame() const { return frame_; }
    // nullopt: it slides back down, fading out. Shown already and moved (a stack's pushed up, or
    // closing a gap): it glides there from where it was.
    void show(const std::optional<ToastScene>& toast, Ms now);
    // On the island (not a provider's window): its edge shines on liquid glass (decision 165). After build().
    void setShiny();
    // The floating timer (decision 206): the board's fainter edge (windowFloatEdgeColor) and wider shadow
    // (windowFloatShadowBlur). After build().
    void setFloating();
    // The floating timer with the pointer on its body (decision 210): tinted hoverColor, its shadow
    // windowFloatHoverShadowBlur wide, over hoverFadeDuration; so it reads as something to click.
    void setLifted(bool on);
    void refresh(bool coloursOnly);                            // tokens changed: its fill fades, its content follows
    ElementVisuals& elements() { return elements_; }           // hover and press on its button
    // Held down on its pill (toastKey, decision 200): it shrinks; let go, it springs back
    // (and, let go on it, goes: show(nullopt) fades it out as it does).
    void press(bool down);

private:
    void animate(bool in, float slide);
    void glideFrom(Vec2 by);
    void applyShadow();        // toastShadowBlur, -Offset, -Color
    void placeBar(Rect frame, float radius, Rect bar);
    void runBar(const ToastScene& toast, Ms now); // counting down, or held still
    void paintShadowMask(Vec2 size, float radius); // the pill's shape for the shadow, redrawn when it changes

    wuc::Compositor compositor_{ nullptr };
    wuc::ContainerVisual parent_{ nullptr };
    wuc::ContainerVisual frame_{ nullptr };                   // still, clipped to the card
    wuc::ContainerVisual mover_{ nullptr };                   // glides it from where it was to where it is (a stack's, decision 208)
    wuc::ContainerVisual layer_{ nullptr };                   // slides and fades as one: the pill and its content
    std::optional<Rect> placed_;                              // where it was last shown
    // The shadow (decisions 151, 170): a sprite under the pill that draws nothing itself
    // and casts a DropShadow masked by the pill's shape, as raised art's (decision 094).
    wuc::SpriteVisual caster_{ nullptr };
    wuc::DropShadow shadow_{ nullptr };
    wuc::CompositionDrawingSurface shadowMask_{ nullptr };
    GraphicsDevice* device_ = nullptr;
    Vec2 maskSize_{};             // what shadowMask_ was last painted for...
    float maskRadius_ = 0;
    std::uint64_t maskGeneration_ = 0; // ...and on which device (decision 164)
    wuc::ShapeVisual background_{ nullptr };
    wuc::CompositionRoundedRectangleGeometry shape_{ nullptr };
    wuc::CompositionColorBrush fill_{ nullptr };
    wuc::CompositionColorBrush edge_{ nullptr }; // trackColor, as the menu's
    Shine shine_;                                // over it on liquid glass: a shiny edge (decision 165)
    // The countdown bar (decisions 199, 223): a window onto the pill's bottom strip, with the pill's
    // own shape drawn in it, so its ends follow the pill's curve. The window narrows from the right;
    // Composition never reports how wide it is (decision 008), so each change starts from the
    // fraction worked out here.
    wuc::ShapeVisual barVisual_{ nullptr };
    wuc::CompositionRoundedRectangleGeometry barShape_{ nullptr };
    wuc::CompositionColorBrush barFill_{ nullptr };
    float barLength_ = 0; // ToastScene::bar's, full
    float barHeight_ = 0;
    Ms barUntil_{ -1 };            // what it last ran for: a re-layout with the same doesn't restart it
    std::optional<Ms> barHeld_;
    ElementVisuals elements_;
    bool shown_ = false;
    float slide_ = 0; // the shown one's: how far it goes back down
    bool floating_ = false; // setFloating()'s
    bool lifted_ = false;   // setLifted()'s
    wuc::CompositionColorBrush tint_{ nullptr }; // over the pill, hoverColor when lifted, clear otherwise
};

} // namespace cup::platform
