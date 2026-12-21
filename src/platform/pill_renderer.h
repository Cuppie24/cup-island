#pragma once
// Draws the island: the pill, the Split bubble beside it, the liquid neck
// between them, and a row's open menu over them (decision 086). apply() sets targets and implicit animations do the
// morph (TR §5), so this never redraws per frame.

#include "core/layout.h"
#include "core/motion.h"
#include "core/toast_stack.h"
#include "core/tokens.h"
#include "platform/blob.h"
#include "platform/graphics_device.h"
#include "platform/liquid_bridge.h"
#include "platform/liquid_glass.h"
#include "platform/menu_layer.h"
#include "platform/win.h"

#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace cup::platform {

class PillRenderer {
public:
    void build(wuc::Compositor const& compositor, wuc::ContainerVisual const& root, const Scene& initial);
    // The render layer's window, before build(): liquid glass captures its
    // monitor and leaves it out of the picture (decision 165).
    void setWindow(HWND layer) { window_ = layer; }
    // The layer was resized or moved to another monitor: liquid glass starts over there.
    void layerChanged();
    void setSnapTint(bool on) { pill_.setSnapTint(on); bubble_.setSnapTint(on); }
    GraphicsDevice& device() { return device_; } // shared with providers' windows, on the same Compositor (decision 104)
    // Starts the morph now, along `motion` (decision 080); content follows in a
    // queued call, so building it doesn't hold back the frame the morph starts on (decision 012).
    void apply(const Scene& scene, const SceneMotion& motion);
    void moveLift(const Scene& scene);

    // Rebuilds the implicit animations from the current tokens() (after a
    // reload, a theme, a cover's colours). Colours fade; if only colours
    // changed, content is recoloured in place instead of rebuilt.
    // `everything`: rebuilt whatever changed (the screen came back, decision 187).
    void refreshAnimations(bool everything = false);
    void changeTheme(const Scene& scene);

    // A Text's width with the real font, for layout() (core's MeasureText).
    // Cached per string and style; a tokens reload clears it (font sizes).
    float measure(const Text& text);

    // Where a click at `point` (pill coordinates) in a field or an editable
    // Text puts the caret: a byte offset into its text (decisions 043, 045).
    std::size_t caretAt(const Placed& element, Vec2 point);
    // A wrapped field's caret a line up (-1) or down (+1); nothing if there's no line there.
    std::optional<std::size_t> caretOnLine(const Placed& field, int direction);

    // Tactile click feedback: squash on press, spring back on release.
    void pressDown(bool bubble) { (bubble ? bubble_ : pill_).pressDown(); }
    void pressRelease(bool bubble) { (bubble ? bubble_ : pill_).pressRelease(); }

    // Pointer feedback on one of the pill's content elements (see ElementVisuals).
    // A floating toast's elements (keys "toast/<id>/...", decisions 071, 208) are its stack's; the rest are the content's.
    void setHovered(const std::string& key)
    {
        bool onToast = isToast(key);
        pill_.elements().setHovered(onToast ? std::string() : key);
        pill_.toasts().setHovered(onToast ? key : std::string());
    }
    void setHoveredRow(const std::string& row) { pill_.elements().setHoveredRow(row); }
    void setHoveredTab(const std::optional<std::string>& tab) { pill_.elements().setHoveredTab(tab); } // decision 072
    // A toast's (its pill pressed as a whole, decision 200) go to its stack; anything else is an element.
    void pressElement(const std::string& key)
    {
        if (isToast(key)) pill_.toasts().press(key);
        else pill_.elements().press(key);
    }
    void releaseElement(const std::string& key)
    {
        if (isToast(key)) pill_.toasts().release(key);
        else pill_.elements().release(key);
    }
    void scrubElement(const std::string& key, float fraction, Ms now) { elementsFor(key).scrub(key, fraction, now); }
    void endScrub(const std::string& key, std::optional<float> seekTo, Ms now) { elementsFor(key).endScrub(key, seekTo, now); }

    // Expanded's page-row buttons and list rows: light up the one under the pointer (pill coordinates), or none.
    void setAreaHovered(std::optional<Rect> area, float cornerRadius) { pill_.setHovered(area, cornerRadius); }
    // The expanded top band under the pointer (decision 108): it glows; nullopt: it doesn't.
    void setTopGlow(bool on) { pill_.setTopGlow(on); }
    // The keyboard's focus ring (decision 033): around what has focus (pill coordinates), or none.
    void setFocusRing(std::optional<Rect> area, float cornerRadius) { pill_.setFocusRing(area, cornerRadius); }

private:
    void buildLayers(GraphicsDevice& device, const wuc::ContainerVisual& root, const Scene& initial);
    void placeLayers(const Scene& scene, const SceneMotion& motion);
    void revealPalette(const Scene& scene);
    void cancelReveal();
    wuc::ContainerVisual live_{nullptr}, outgoing_{nullptr};
    Rect revealBounds_{};
    void applyContent(); // the latest pending scene's content, for both blobs
    static bool isToast(const std::string& key) { return toastIdOf(key).has_value(); }
    ElementVisuals& elementsFor(const std::string&) { return pill_.elements(); } // scrubbing: a toast has no bar to scrub

    // Liquid glass on or off as tokens() say (glass, glassStyle), handed to
    // both blobs; a failed start isn't tried again until it's picked anew.
    void syncLiquid();
    void placeLiquid(const Scene& scene, const Motion& morph); // where the shapes are heading, for its shader
    wuc::Compositor compositor_{ nullptr };
    HWND window_ = nullptr;
    LiquidGlass liquid_;
    bool liquidFailed_ = false;
    bool cardOpen_ = false; // the scene shown is an open card: liquid glass is drawn (decision 172)
    void activateLiquid();  // drawn or paused, by cardOpen_

    GraphicsDevice device_;
    Blob pill_;
    Blob bubble_;
    LiquidBridge bridge_;
    MenuLayer menu_; // a row's open menu, over all of it (decision 086)
    std::map<std::pair<std::string, TextStyle>, float> measured_;
    Tokens applied_; // what the visuals were last built or recoloured for: tells a recolour from a resize
    winrt::Windows::System::DispatcherQueue queue_{ nullptr };
    std::optional<Scene> pendingContent_; // set: an applyContent() call is queued
    std::optional<Scene> shownContent_;   // the scene whose content was applied last: what a cover's resize is told from (decision 180)
    // When the latest morph that grew the pill is far enough along for new
    // content (decision 080). Kept as a time, not a delay: the content is
    // built later (queued), and that wait counts toward it.
    std::chrono::steady_clock::time_point revealAt_{};
};

} // namespace cup::platform
