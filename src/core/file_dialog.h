#pragma once
// A file dialog (Windows' Open or Save) in front of the user, and the island
// of its own that hangs from it (decision 181): a second island, with one
// card, Search picking a file for the dialog. Pure: the platform gathers
// window facts (class names, rectangles) and moves the windows; this decides.

#include "core/geometry.h"


#include <optional>
#include <string>
#include <vector>

namespace cup {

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

// --- Where its island is ------------------------------------------------------
// The island's render layer there, and where in it the island's edge is. The
// layer is moved as a window, with the dialog, at once; the island moves in
// it as it does on a screen, animated by the renderer. So what should glide
// (a lean, a move to the list's other end) is a change of `line` alone.
struct DialogPlace {
    Vec2 origin;      // the layer's top left corner, screen pixels, on whole ones
    float height = 0; // the layer's; as wide as the canvas
    // The island's fixed edge, px down the layer: its top (it hangs, and
    // grows down), or with `above` its bottom (it stands, layout.h:
    // standingOn, and grows upward).
    float line = 0;
    bool above = false;
    // Inside the dialog, touching none of its edges: a pill round all over,
    // with no flares (Scene::floating).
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

// Kept between runs (decision 186): "<shift, whole px> top|bottom". The lean
// isn't part of it. Unreadable text is the middle of the bottom; a number
// alone (as it was first kept) is that far sideways, at the bottom.
std::string formatSpot(DialogSpot spot);
DialogSpot parseSpot(const std::string& text);

// `dialog`: its frame; `list`: its file list's (screen pixels), if the
// platform found it; `workArea`: its monitor less the taskbar; `pill`: the
// resting island's size; `spot`: where the user put it.
//   - With the file list found it floats inside the dialog, always: a round
//     pill pickerFloatGap inside the list's bottom edge (clear of the list's
//     scrollbar), standing, so its card opens upward over the list; or, at
//     DialogSpot::top, as far inside its top edge, hanging, its card opening
//     down. The layer takes in both places and a card's room at each, so
//     going from one to the other, and leaning (`spot.pull`), move the
//     island in it and never the layer. Sideways it's `spot.shift` from the
//     dialog's middle, kept inside the dialog. The rest is for a dialog
//     whose list wasn't found, in a layer the canvas's size:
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

// The floating pill being dragged (decision 186): `was` is where the island
// is now, `shift` where the drag has taken it sideways (its shift when
// pressed, plus how far the pointer has gone), `cursorY` where the pointer is
// on the screen.
//   - Sideways it follows the pointer, as far as the dialog's edges.
//   - Up or down it doesn't: it only leans toward the list's other end, up
//     to pickerPullMax, the nearer the pointer is to the middle of the way
//     the more, to say there's somewhere to go.
//   - Which end it's at is which side of that middle the pointer is on: over
//     it, the island goes to the other end (`moved`); back over it, it comes
//     back. (dragStartDistance either side of the middle changes nothing, so
//     a pointer resting on the line doesn't send it to and fro.)
struct SpotDrag {
    DialogSpot spot;
    bool moved = false; // to the list's other end
};
SpotDrag dragSpot(DialogSpot was, float shift, float cursorY, Rect dialog, Rect list, Vec2 pill);

} // namespace cup
