#pragma once
// A file dialog (Windows' Open or Save) in front of the user, and the island
// of its own that hangs from it (decision 181): a second island, with one
// card, Search picking a file for the dialog. Pure: the platform gathers
// window facts (class names, rectangles) and moves the windows; this decides.

#include "core/geometry.h"

#include <chrono>

#include <optional>
#include <string>
#include <vector>

namespace cup {

using Ms = std::chrono::milliseconds;

// --- Which window is one ----------------------------------------------------
// `windowClass`: the foreground window's own; `inside`: its descendants'.
// Windows has no event for "a file dialog opened", but both kinds are a
// dialog ("#32770") with Explorer's file view in it.
bool isFileDialog(const std::string& windowClass, const std::vector<std::string>& inside);
// A dialog that isn't one yet: old-style dialogs build their file view after
// they're shown, so the platform looks once more, pickerRecheck later.
bool mayBecomeFileDialog(const std::string& windowClass, const std::vector<std::string>& inside);
// `chain`: the classes from the dialog's child down to a control. True for
// its "File name" field: an Edit that isn't the address bar's or search's.
bool isFileNameField(const std::vector<std::string>& chain);
// ...and for its address bar while it's being typed in (an Edit only then):
// where a folder's path, entered, takes the dialog without confirming it.
bool isAddressField(const std::vector<std::string>& chain);

// --- Where its island hangs --------------------------------------------------
// The island's render layer there: `canvas` big, the island centred along its
// top edge, as on a screen.
struct DialogPlace {
    Vec2 origin;        // the layer's top left corner, screen pixels, on whole ones
    // Standing on the dialog's top edge instead of hanging from its bottom
    // one: the layer's bottom edge is the dialog's top, and the island is
    // laid out standing on it (layout.h: standingOn), growing upward.
    bool above = false;
    // Inside the dialog, touching none of its edges: a pill round all over,
    // with no flares (Scene::floating). Standing too: it grows upward.
    bool floating = false;
    bool operator==(const DialogPlace&) const = default;
};
// Where in the dialog the user has put its island (decision 186): dragged
// sideways it stays where it's let go; dragged far enough up or down it's by
// the other end of the file list.
struct DialogSpot {
    float shift = 0;  // px right of the dialog's middle (left: negative)
    bool top = false; // by the top of the file list, hanging; not by its bottom, standing
    // While a drag leans it toward the other end: this many px that way, a
    // hint that it can go there. 0 at rest.
    float pull = 0;
    bool operator==(const DialogSpot&) const = default;
};

// `dialog`: its frame; `list`: its file list's (screen pixels), if the
// platform found it; `workArea`: its monitor less the taskbar; `pill`: the
// resting island's size; `spot`: where the user put it.
//   - With the file list found it floats inside the dialog, always: a round
//     pill pickerFloatGap inside the list's bottom edge (clear of the list's
//     scrollbar), standing, so its card opens upward over the list; or, at
//     DialogSpot::top, as far inside its top edge, hanging, its card opening
//     down. Sideways it's `spot.shift` from the dialog's middle, kept inside
//     the dialog. The rest is for a dialog whose list wasn't found:
//   - It hangs from the dialog's bottom edge. With no room for the pill
//     between there and the bottom of the work area, it stands on the
//     dialog's top edge instead, and its card opens upward from there, as
//     far as the screen goes.
//   - With no room above either (a dialog as tall as the screen), it hangs
//     inside, from the dialog's top edge, over the title bar, opening down.
//   - Hanging under the dialog, an open card needs pickerCardRoom above the
//     bottom of the work area: it moves up over the dialog's lower part to have it.
// Always kept on the screen sideways.
DialogPlace placeByDialog(Rect dialog, std::optional<Rect> list, Rect workArea, Vec2 canvas, Vec2 pill, bool cardOpen, DialogSpot spot = {});

// A drag of the floating pill, `drag` from where it was pressed with the
// island at `from` (decision 186).
//   - Sideways it follows the pointer, as far as the dialog's edges.
//   - Up or down it doesn't: it only leans, up to pickerPullMax, the further
//     the more, to say there's somewhere to go. Carried half the way to the
//     list's other end, it's there (`moved`): the caller measures the drag
//     from that point on, so carried half the way back, it's back.
struct SpotDrag {
    DialogSpot spot;
    bool moved = false; // to the list's other end
    // ...and then how far that is from where it was, leaning: what it has
    // still to travel, eased out by the caller (easedOut) so it glides there.
    float travel = 0;
};
SpotDrag dragSpot(DialogSpot from, Vec2 drag, Rect dialog, Rect list, Vec2 pill);

// What's left of `distance`, `since` it started easing out over `over`:
// quick at first, then slowing in; 0 from then on. A lean let go eases
// upright this way over pickerSettle, and a pill sent to the list's other
// end glides there over pickerMove, as a pull that shrinks to nothing.
float easedOut(float distance, Ms since, Ms over);

} // namespace cup
