#pragma once
// One black island shape with its content: the pill, or the Split bubble.
// Both hang from the top edge (straight top flaring into the edge, rounded
// bottom; decision 025), so content nests in their corners the same way. Sets targets only; implicit
// animations do the motion (TR §5). As glass (decision 089), the blurred
// desktop shows through its fill.

#include "core/layout.h"
#include "core/motion.h"
#include "core/tokens.h"
#include "platform/badge_dots.h"
#include "platform/toast_stack.h"
#include "platform/top_glow.h"
#include "platform/element_visuals.h"
#include "platform/glass.h"
#include "platform/graphics_device.h"
#include "platform/shine.h"
#include "platform/win.h"

#include <optional>
#include <string>
#include <vector>

namespace cup::platform {

// The island's fill (decision 054): a left-to-right gradient from
// islandColor to islandSecondColor (the same colour unless a cover has
// two), and each ear in its end's colour, so the flared corners join
// without a seam. Static: only a recolour animates it.
struct ShapeFill {
    wuc::CompositionLinearGradientBrush gradient{ nullptr };
    wuc::CompositionColorGradientStop left{ nullptr }, right{ nullptr };
    wuc::CompositionColorBrush leftEar{ nullptr }, rightEar{ nullptr };
};

class Blob {
public:
    void build(wuc::Compositor const& compositor, GraphicsDevice& device, wuc::ContainerVisual const& parent, Vec2 size, Vec2 offset);
    // Tokens changed. Every colour fades to its new value (decision 051);
    // coloursOnly: content is recoloured in place, else rebuilt (new sizes).
    void refreshAnimations(bool coloursOnly);

    // Morphs there along `motion` (decision 080); no-op if unchanged. Following: lands there later.
    void place(Vec2 size, Vec2 offset, const Motion& motion);
    // Stay centred on the cursor (dragged); nullopt springs back to place(),
    // carrying `fling` (pixels per ms: how fast it was let go) into the landing.
    void follow(std::optional<Vec2> centre, Vec2 fling = {});
    // Follow the pill's centre X and top Y during a drag, then land at place().
    void lift(const Scene& scene, Vec2 fling);
    void setEars(bool left, bool right);     // false: that side is flush with the screen edge, no ear (decision 026)
    // Standing on a window's top edge (Scene::standing, decision 181): the
    // same shape the other way up, flat and flared along its bottom. At once.
    void setStanding(bool on);
    // On no edge at all (Scene::floating, decision 181): round all over and
    // without flares, as when it's lifted, but placed as ever.
    void setFloating(const Scene& scene, const Motion& motion);
    void setSnapTint(bool on);
    void setHighlighted(bool on);            // drop target: the background lightens (decision 007)
    void setCard(bool on);                   // an open card: its glow lighter, a line of it along the bottom edge (decision 166)
    void switchContentLayer(bool expanded);
    // `reveal`: new content waits this long (the morph's, decision 080).
    // `glideFor` > 0: what moved glides there over it, and a resized cover grows or shrinks (decision 180).
    void setContent(const std::vector<Placed>& elements, Ms now, Ms reveal, Ms glideFor = Ms{ 0 }, bool fromHandle = false,
                    bool compact = false)
    {
        if (card_) layout_.Offset({ -size_.x / 2, 0, 0 });
        else shape_.InsertScalar(L"CompactWidth", compact ? size_.x : 0.0f);
        elements_.apply(elements, now, reveal, glideFor > Ms{ 0 }, glideFor, fromHandle);
    }
    ElementVisuals& elements() { return elements_; } // hover, press, scrub feedback on content
    // Expanded's page row (pill coordinates; nullopt = none, decision 165):
    // the shape behind the shown page's icon glides to a newly picked one;
    // hover is fainter and just fades.
    void setSelectedTab(std::optional<Rect> tab, float cornerRadius);
    void setHovered(std::optional<Rect> area, float cornerRadius); // a page-row button or a list row under the pointer
    // The top band glowing under the pointer, where a click closes (decision 108).
    void setTopGlow(bool on) { topGlow_.show(on); }
    // The keyboard's focus (decision 033): a ring inside `area`, over the
    // content, so it shows which one Enter clicks even with the pointer elsewhere.
    void setFocusRing(std::optional<Rect> area, float cornerRadius);
    // Notification dots (decision 038), over the content: Scene::badges, and Scene::accentBadges in the accent (decision 152).
    void setBadges(const std::vector<Vec2>& centres, const std::vector<Vec2>& accent)
    {
        badges_.show(centres);
        accentBadges_.show(accent);
    }
    // Toasts floating over the content (decision 071): Scene::toasts, stacked (decision 208).
    void setToasts(const std::vector<ToastScene>& toasts, Ms now) { toast_.show(toasts, now); }
    ToastStack& toasts() { return toast_; } // hover and press on their buttons and pills (decision 200)

    // Tactile click feedback: squash on press, spring back on release.
    void pressDown();
    void pressRelease();
    // A new alert in a pill that keeps its size: swells and springs back (core alertPulses).
    void pulse();

    wuc::ShapeVisual const& body() const { return body_; } // for the liquid bridge's expressions

    // Liquid glass (decision 165): `picture` is the bent desktop, as large as
    // the render layer and aligned with it. Kept ready in a sprite of its own
    // over the frosted glass, cut by the same outline; null: none.
    void setLiquid(wuc::ICompositionSurface const& picture);
    // ...and shown or not (decision 172: only while a card is open): it
    // fades in over the frosted glass, which is always under it, and out.
    void showLiquid(bool on);

private:
    void playScale(float scale, Ms duration, Bezier curve);
    void setAttached(bool on, bool styleChange = false, Ms duration = tokens().morphDuration); // to the screen edge: flared top corners; off it (dragged): round
    void startFollowing(std::wstring const& expression); // Offset follows drag_ (the cursor)
    void land(Vec2 fling);                               // ...until let go: springs to offset_

    wuc::Compositor compositor_{ nullptr };
    wuc::ShapeVisual body_{ nullptr };             // Size/Offset morph implicitly
    // Its shadow (decision 018): a sprite under the body that draws nothing
    // itself and casts a DropShadow masked by a live snapshot of the body's outline, so
    // the shadow has the body's shape through every morph, drag and press.
    // Null where Windows can't snapshot a visual (before 1903): no shadow.
    wuc::SpriteVisual caster_{ nullptr };
    wuc::ShapeVisual outline_{ nullptr }; // the snapshot's source: the body's shape without its content
    // ...in a layer of its own. As glass it's the island's see-through tint,
    // over the glass: the layer is made see-through as one (glassShare), so
    // where its ears overlap the body nothing is tinted twice. The snapshot
    // draws the twin without the layer's opacity or scale (decision 097).
    wuc::LayerVisual twin_{ nullptr };
    wuc::CompositionVisualSurface snapshot_{ nullptr }; // ...live: the shadow's mask, and the glass's
    wuc::DropShadow shadow_{ nullptr };
    void buildShadow(wuc::Compositor const& compositor, wuc::ContainerVisual const& parent);
    void applyShadow(); // colour, blur, offset from tokens
    // Glass (decision 089): a sprite between the outline and the body showing
    // the desktop behind, blurred, cut to the outline's snapshot. Made the
    // first time glass is on (only Windows 11 offers it); faded out when off,
    // so the outline under it is the solid island again. The rim: a stroke
    // just inside the body's edge, see-through but for glass.
    wuc::SpriteVisual glass_{ nullptr };
    Look glassLook_ = Look::Plain; // how its brightness is kept in hand (glass.h)
    Darken darkenBuilt_;           // ...Darkened with these (glassDarken*): made again when they change
    wuc::CompositionBrush glassMask_{ nullptr }, glassLuminosity_{ nullptr };
    // The brightness colour, painted on a little surface: the one kind of
    // colour input Windows takes into the effect. Repainted (not faded) when it changes.
    wuc::CompositionDrawingSurface luminosity_{ nullptr };
    Color luminosityPainted_{ 0, 0, 0, 0 };
    void paintLuminosity(Color color);
    GraphicsDevice* device_ = nullptr; // build()'s: draws the brightness surface
    wuc::CompositionBrush frosted_{ nullptr };      // the glass's own brush: Windows' blur, cut (decision 089)
    wuc::ICompositionSurface liquid_{ nullptr };    // setLiquid()'s picture
    wuc::SpriteVisual liquidGlass_{ nullptr };      // ...in its own sprite, over glass_, under the twin's tint
    bool liquidShown_ = false;                      // showLiquid(): faded in
    wuc::CompositionBrush liquidBrush();            // the picture where the desktop is, cut by the outline
    bool glassTried_ = false; // made once, or failed once: not tried again
    bool glassShown_ = false;
    Shine floatingShine_; // diagonal highlights on the same animated outline as the notch rim
    wuc::CompositionSpriteShape rim_{ nullptr };
    wuc::CompositionColorGradientStop rimTop_{ nullptr }, rimBottom_{ nullptr };
    void buildGlass();
    // The glow (decision 090): the cover's colour (islandGlowColor) along the
    // body's bottom edge, fading out glassGlowHeight px up along glowFade's
    // curve, from the bottom stop up. Clear unless glass has a cover's
    // colours.
    std::vector<wuc::CompositionColorGradientStop> glow_;
    bool card_ = false; // an open card's glow (glowLook, decision 166)
    void buildGlow(wuc::Compositor const& compositor, wuc::CompositionGeometry const& outline);
    void fadeGlow(Ms duration);
    // The glow now heading for: the tokens', or going out, the one last shown, clear (glowTowards, decision 173).
    GlowLook glowNow() const { return glowTowards(glowLook(tokens(), card_), glowShown_); }
    GlowLook glowShown_; // the last glow with any colour
    void buildRim(wuc::Compositor const& compositor);
    void applyGlass(Ms duration); // tokens().glass: on or off, and the rim's colour and width
    wuc::CompositionPropertySet shape_{ nullptr }; // MaxRadius, FlareRadius, Attached, Flare, Left/RightEar: read by the shape expressions
    wuc::CompositionPropertySet drag_{ nullptr };  // cursor and live drag targets
    ShapeFill fill_; // opaque on the twin, or painted directly on the body before Windows 10 1903
    Color fillColor(Color color) const;
    void fadeFill(Ms duration); // to the current colours (highlighted: the highlight's, both ends)
    wuc::ImplicitAnimationCollection implicit_{ nullptr }; // the Size/Offset morph, along built_
    Motion motion_; // the latest morph's: a landing uses it too
    Motion built_;  // the one implicit_ runs: rebuilt only when another is needed
    wuc::ContainerVisual content_{ nullptr };
    wuc::ContainerVisual compactLayout_{ nullptr }, layout_{ nullptr };
    struct Mark { // a rounded highlight under content, made on first use
        wuc::ShapeVisual visual{ nullptr };
        wuc::CompositionRoundedRectangleGeometry shape{ nullptr };
        wuc::CompositionColorBrush brush{ nullptr };
        std::optional<Rect> at;
    };
    void showMark(Mark& mark, std::optional<Rect> at, float cornerRadius, const Color& color, bool slide);
    Mark selectedTab_, hovered_;
    struct Ring { // the focus ring: stroked, not filled; over content_, not under it
        wuc::ShapeVisual visual{ nullptr };
        wuc::CompositionRoundedRectangleGeometry shape{ nullptr };
        wuc::CompositionSpriteShape stroke{ nullptr };
        wuc::CompositionColorBrush brush{ nullptr };
        std::optional<Rect> at;
        float radius = 0;
    } focusRing_;
    BadgeDots badges_;
    BadgeDots accentBadges_;
    TopGlow topGlow_;
    ToastStack toast_;
    ElementVisuals elements_;
    Vec2 size_, offset_;
    Vec2 centre_;            // last cursor position while following
    bool following_ = false; // Offset is driven by the cursor expression, not set directly
    bool lifted_ = false;    // centre_.y is the top of a lifted pill
    bool detached_ = false;
    bool leftEar_ = true, rightEar_ = true;
    bool standing_ = false;
    bool floating_ = false;
    bool floatingDesktop_ = false;
    bool handle_ = false;
    bool highlighted_ = false;
};

} // namespace cup::platform
